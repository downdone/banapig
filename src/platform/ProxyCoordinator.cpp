// CONTRACT owner=platform layer=platform
// invariant: recovery intent is durable before OS writes and restore needs exact snapshot ownership
// forbidden: overwriting a foreign proxy or deleting a failed recovery journal
// lifecycle: serialized writes are followed by actual readback; failed recovery remains pending
// tests: engine, proxy_bypass_tests
// spec: docs/architecture.md
#include <QCoreApplication>
#include "domain/LocalizedText.h"
#include "ProxyCoordinator.h"
#include "domain/Validation.h"
#include "common/AtomicFile.h"
#include <QFile>
#include <QJsonDocument>
#include <QDateTime>

namespace banapig {
namespace {
bool validProxySnapshot(const QJsonObject& snapshot) {
    const auto flags = snapshot.value("flags");
    if (snapshot.size() != 4 || !flags.isDouble() || flags.toDouble() < 0 || flags.toDouble() > 15 || flags.toDouble() != flags.toInt()) return false;
    for (const auto* key : {"server", "bypass", "pac"}) if (!snapshot.value(key).isString() || snapshot.value(key).toString().size() > 32768 || snapshot.value(key).toString().contains(QChar::Null)) return false;
    return true;
}
}
ProxyCoordinator::ProxyCoordinator(QString root, std::shared_ptr<PlatformServices> platform)
    : journal_(root + "/recovery/proxy-journal.dat"), platform_(std::move(platform)) {}
bool ProxyCoordinator::hasJournal() const { return QFile::exists(journal_); }
Result ProxyCoordinator::readJournal(QJsonObject& journal) {
    QByteArray bytes, plain;
    auto r = readFile(journal_, bytes); if (!r.ok) return r;
    r = platform_->open(bytes, plain); if (!r.ok) return r;
    QJsonParseError error;
    auto doc = QJsonDocument::fromJson(plain, &error);
    if (error.error != QJsonParseError::NoError || !doc.isObject()) return Result::fail("The recovery journal is corrupt; the system proxy was not changed");
    journal = doc.object();
    if (!journal.value("schema").isDouble() || journal.value("schema").toDouble() != 1 || !isId(journal.value("token").toString()) ||
        !QDateTime::fromString(journal.value("time").toString(), Qt::ISODate).isValid() || !journal.value("before").isObject() || !journal.value("written").isObject() ||
        !validProxySnapshot(journal.value("before").toObject()) || !validProxySnapshot(journal.value("written").toObject()) ||
        (journal.contains("previous_written")&&(!journal.value("previous_written").isObject()||!validProxySnapshot(journal.value("previous_written").toObject()))))
        return Result::fail("Unsupported recovery journal format");
    return {};
}
Result ProxyCoordinator::saveJournal(const QJsonObject& journal) {
    QByteArray bytes;
    auto r = platform_->seal(QJsonDocument(journal).toJson(QJsonDocument::Compact), bytes);
    return r.ok ? writeAtomic(journal_, bytes) : r;
}
Result ProxyCoordinator::inspect() {
    auto current = platform_->readProxy(); if (!current.ok) return current;
    QString state = platform_->proxyEnabled(current.data) ? "external" : "disabled";
    if (hasJournal()) {
        QJsonObject journal;
        auto r = readJournal(journal); if (!r.ok) return r;
        if (current.data == journal.value("written").toObject() || (journal.contains("previous_written")&&current.data==journal.value("previous_written").toObject())) state = "owned";
    }
    return {true, {}, {{"state", state}}};
}
Result ProxyCoordinator::replaceOwned(QJsonObject journal,const QJsonObject& current,const QJsonObject& target) {
    auto previous=journal; previous["written"]=current; previous.remove("previous_written");
    journal["previous_written"]=current; journal["written"]=target; auto result=saveJournal(journal); if (!result.ok) { result.data["state"]="owned"; return result; }
    const auto recheck=platform_->readProxy(); if (!recheck.ok||recheck.data!=current) return {false,QCoreApplication::translate("ProxyCoordinator","The proxy changed before update; the recovery journal was retained and no overwrite occurred"),{{"state",recheck.ok?"external":"unknown"},{"conflict",recheck.ok}}};
    const auto written=platform_->writeProxy(target); auto observed=platform_->readProxy();
    if (written.ok&&observed.ok&&observed.data==target) { journal.remove("previous_written"); result=saveJournal(journal); if (result.ok) return {true,{},{{"state","owned"}}}; return {false,"The proxy was written but journal confirmation failed; the transition journal was retained",{{"state","owned"}}}; }
    if (observed.ok&&observed.data==target) { const auto again=platform_->readProxy(); if (again.ok&&again.data==target) { const auto restored=platform_->writeProxy(current); observed=platform_->readProxy(); if (!restored.ok) return {false,"Proxy update and previous target recovery failed; the journal was retained",{{"state","unknown"}}}; } else return {false,"External changes detected before update recovery; the journal was retained",{{"state","external"},{"conflict",true}}}; }
    if (observed.ok&&observed.data==current) { result=saveJournal(previous); return {false,result.ok?QCoreApplication::translate("ProxyCoordinator","Proxy update failed; the previous target was retained"):"Proxy update failed and the previous target was retained; transition journal recovery is pending",{{"state","owned"}}}; }
    return {false,"Proxy update readback mismatch; external state and the recovery journal were retained",{{"state",observed.ok?"external":"unknown"},{"conflict",observed.ok}}};
}
Result ProxyCoordinator::acquire(int port, bool allowExternal,const std::optional<QString>& bypass) {
    if (port < 1024 || port > 65535) return Result::fail("Invalid system proxy port");
    auto target=platform_->proxyTarget(port); if (bypass) { const auto checked=normalizeProxyBypass(*bypass); if (!checked.ok) return checked; target["bypass"]=checked.data.value("bypass"); } if (!validProxySnapshot(target)) return Result::fail("Invalid system proxy target format");
    if (hasJournal()) {
        auto r = inspect();
        if (!r.ok) return r;
        QJsonObject journal; r = readJournal(journal); if (!r.ok) return r;
        const auto current=platform_->readProxy(); if (!current.ok) return current;
        if (current.data==journal.value("written").toObject() || (journal.contains("previous_written")&&current.data==journal.value("previous_written").toObject())) { if (current.data==target) return {true,{},{{"state","owned"}}}; return replaceOwned(journal,current.data,target); }
        r = release();
        if (!r.ok) {
            if (!allowExternal || !r.data.value("conflict").toBool()) return r;
            // Explicit new takeover snapshots the external writer's current state, not the old journal.
            if (!QFile::rename(journal_, journal_ + ".superseded-" + newId())) return Result::fail(localized("ProxyCoordinator","Could not preserve the previous recovery journal; takeover was not performed"));
        }
    }
    auto before = platform_->readProxy(); if (!before.ok) return before;
    if (platform_->proxyEnabled(before.data) && !allowExternal) {
        auto result=Result::fail(localized("ProxyCoordinator","The system already has a proxy, PAC or auto-detection; explicit takeover consent is required"));
        result.data={{"state","external"},{"conflict",true},{"code","PROXY_CONSENT_REQUIRED"}};return result;
    }
    if (!validProxySnapshot(before.data) || !validProxySnapshot(target)) return Result::fail("Unsupported system proxy snapshot format; not written");
    QJsonObject journal{{"schema", 1}, {"token", newId()}, {"time", QDateTime::currentDateTimeUtc().toString(Qt::ISODate)},
        {"before", before.data}, {"written", target}};
    auto r = saveJournal(journal); if (!r.ok) return r;
    const auto recheck = platform_->readProxy();
    if (!recheck.ok || recheck.data != before.data) {
        if (!QFile::remove(journal_)) return Result::fail("Takeover conflict and recovery journal cleanup failure");
        return {false, QCoreApplication::translate("ProxyCoordinator","The proxy changed externally before takeover; not overwritten"), {{"state", "external"}}};
    }
    r = platform_->writeProxy(target);
    const auto observed = platform_->readProxy();
    if (r.ok && observed.ok && observed.data == target) return {true, {}, {{"state", "owned"}}};
    auto restore = release();
    return {false, (r.ok ? QString("System proxy write readback mismatch") : r.error) + (restore.ok ? "; safe recovery was performed" : "；" + restore.error),
        {{"state", restore.ok ? restore.data.value("state").toString("unknown") : "unknown"}}};
}
Result ProxyCoordinator::release() {
    if (!hasJournal()) return inspect();
    QJsonObject journal;
    auto r = readJournal(journal); if (!r.ok) return r;
    const auto observed = platform_->readProxy(); if (!observed.ok) return observed;
    const auto before = journal.value("before").toObject(), written = journal.value("written").toObject();
    if (observed.data != written && (!journal.contains("previous_written")||observed.data!=journal.value("previous_written").toObject())) {
        if (observed.data == before) {
            if (!QFile::remove(journal_)) return Result::fail("Recovery journal cleanup failed");
            return inspect();
        }
        // A new writer has taken ownership. Retain the journal for diagnosis, never overwrite it.
        return {false, QCoreApplication::translate("ProxyCoordinator","The proxy changed externally; external settings and the recovery journal were retained"), {{"state", "external"}, {"conflict", true}}};
    }
    const auto recheck = platform_->readProxy();
    if (!recheck.ok || recheck.data != observed.data) return {false, QCoreApplication::translate("ProxyCoordinator","The proxy changed externally before recovery"), {{"state", "external"}}};
    r = platform_->writeProxy(before); if (!r.ok) return r;
    const auto confirmed = platform_->readProxy();
    if (!confirmed.ok || confirmed.data != before) return Result::fail(localized("ProxyCoordinator","Proxy recovery readback failed; the recovery journal was retained"));
    if (!QFile::remove(journal_)) return Result::fail("Proxy recovery completed but journal cleanup failed");
    return inspect();
}
}
