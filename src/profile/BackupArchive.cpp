#include "domain/LocalizedText.h"
// CONTRACT owner=profile layer=profile
// invariant: restore verifies authenticated archive contents and bounded schema before commit
// forbidden: including plaintext secrets in export or applying an unchecked archive
// lifecycle: staged restore preserves the prior store until its transaction commits
// tests: backup_tests, remote_backup_tests
// spec: docs/architecture.md
#include "BackupArchive.h"
#include "domain/Validation.h"
#include "domain/ProviderEdits.h"
#include "platform/PortableCrypto.h"
#include "common/AtomicFile.h"
#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QJsonDocument>
#include <QSet>
#include <QTemporaryDir>

namespace banapig {
namespace {
constexpr qint64 ArchiveLimit = 64 * 1024 * 1024;
QString hash(const QByteArray& bytes) { return QString::fromLatin1(QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex()); }
Result readArchive(const QString& path, const QString& password, QJsonObject& archive, QString& digest) {
    QByteArray encrypted, plain; auto result = readFile(path, encrypted, ArchiveLimit + 52); if (!result.ok) return result;
    digest = hash(encrypted); result = openPortable(encrypted, password, plain); if (!result.ok) return result;
    if (plain.size() > ArchiveLimit) return Result::fail(localized("BackupErrors","The backup exceeds 64 MiB"));
    const auto document = QJsonDocument::fromJson(plain);
    if (!document.isObject()) return Result::fail(localized("BackupErrors","The backup does not contain a valid object")); archive = document.object();
    if (archive.value("schema").toDouble() != 1 || !archive.value("settings").isObject() || !archive.value("profiles").isArray() || archive.value("profiles").toArray().size() > 256) return Result::fail(localized("BackupErrors","Unsupported backup version or structure"));
    return {};
}
QByteArray decode(const QJsonValue& value) {
    if (!value.isString()) return {};
    const auto result = QByteArray::fromBase64Encoding(value.toString().toLatin1(), QByteArray::AbortOnBase64DecodingErrors);
    return result ? result.decoded : QByteArray{};
}
}
Result BackupArchive::create(ProfileStore& store, const Settings& settings, const QVector<Profile>& profiles, const QString& path, const QString& password, bool includeProfiles) {
    if (QFileInfo(path).suffix().toLower() != "banapigbackup") return Result::fail(localized("BackupErrors","Use the .banapigbackup extension for backup files"));
    QJsonArray bundles; qint64 bytesRead = 0;
    if (includeProfiles) for (const auto& profile : profiles) {
        QJsonArray versions; QSet<QString> included;
        for (const auto& version : {profile.candidate, profile.active, profile.lastGood}) {
            if (version.isEmpty() || included.contains(version)) continue; included.insert(version);
            const auto root = store.versionRoot(profile.id, version); QByteArray source; auto result = readFile(root + "/source.yaml", source); if (!result.ok) return Result::fail(localized("BackupErrors","A subscription version could not be read; an incomplete backup was not created"));
            auto frozen=profile; result=store.versionProfile(profile.id,version,frozen); if (!result.ok) return result; const auto overrides=ProfileStore::overrideDocument(frozen);
            auto built = ConfigBuilder::buildProfile(source, settings, settings.mixedPort == 19090 ? 19091 : 19090, QString(64,'x'), frozen); if (!built.result.ok) return built.result;
            QJsonObject providerFiles;
            QJsonObject snapshotRecords; QByteArray snapshotBytes;
            if (QFileInfo::exists(root + "/work/provider-snapshots.json")) {
                result = readFile(root + "/work/provider-snapshots.json", snapshotBytes, 1024 * 1024); const auto parsed = QJsonDocument::fromJson(snapshotBytes);
                if (!result.ok || !parsed.isObject()) return Result::fail(localized("BackupErrors","The provider manifest is damaged; an incomplete backup was not created")); snapshotRecords = parsed.object();
            }
            bytesRead += source.size()+QJsonDocument(overrides).toJson(QJsonDocument::Compact).size();
            if (bytesRead > ArchiveLimit / 2) return Result::fail(localized("BackupErrors","Backup source data exceeds 32 MiB; back up in smaller batches"));
            for (const auto& value : built.result.data.value("providers").toArray()) {
                const auto provider = value.toObject(); QByteArray payload; result = readFile(root + "/work/" + provider.value("path").toString(), payload); if (!result.ok) return Result::fail(localized("BackupErrors","A provider snapshot is missing; an incomplete backup was not created"));
                const auto checked = ConfigBuilder::checkProvider(payload, provider.value("kind").toString(), provider.value("format").toString(), provider.value("behavior").toString()); if (!checked.result.ok) return checked.result;
                bytesRead += payload.size(); if (bytesRead > ArchiveLimit / 2) return Result::fail(localized("BackupErrors","Backup source data exceeds 32 MiB; back up in smaller batches"));
                const auto relative = provider.value("path").toString(); const auto record = snapshotRecords.value(relative).toObject();
                if ((record.contains("source_sha256")&&record.value("source_sha256").toString()!=providerSourceSignature(provider))||(!record.contains("source_sha256")&&provider.value("kind")=="rule-providers"&&frozen.ruleProviderEdits.contains(provider.value("name").toString()))) return Result::fail(localized("BackupErrors","The provider declaration does not match its snapshot source; an incomplete backup was not created"));
                if (record.contains("sha256") && record.value("sha256").toString() != hash(payload)) return Result::fail(localized("BackupErrors","A provider snapshot hash does not match; an incomplete backup was not created"));
                providerFiles[relative] = QJsonObject{{"payload", QString::fromLatin1(payload.toBase64())}, {"updated_utc", record.value("updated_utc").toString(QFileInfo(root + "/work/" + relative).lastModified().toUTC().toString(Qt::ISODate))}};
            }
            versions.append(QJsonObject{{"id", version}, {"source", QString::fromLatin1(source.toBase64())}, {"providers", providerFiles},{"overrides",overrides}});
        }
        bundles.append(QJsonObject{{"profile", profile.toJson()}, {"versions", versions}});
    }
    auto preferences = settings; preferences.tunEnabled=false; preferences.desiredProxy = false; preferences.restoreProxy = false; preferences.autoStart = false; preferences.startCore = false; preferences.activeProfile.clear(); preferences.corePath.clear(); preferences.previousCorePath.clear(); preferences.remoteBackup={}; preferences.localBackup={};
    const auto plain = QJsonDocument(QJsonObject{{"schema", 1}, {"created_utc", QDateTime::currentDateTimeUtc().toString(Qt::ISODate)}, {"settings", preferences.toJson()}, {"profiles", bundles}}).toJson(QJsonDocument::Compact);
    if (plain.size() > ArchiveLimit) return Result::fail(localized("BackupErrors","The backup exceeds 64 MiB; the existing file was not overwritten"));
    QByteArray encrypted; auto result = sealPortable(plain, password, encrypted); if (!result.ok) return result;
    return writeAtomic(path, encrypted);
}
QStringList restoreProfileNames(const QStringList& names, const QVector<Profile>& current) {
    QSet<QString> occupied; for (const auto& profile:current) occupied.insert(profile.name.toCaseFolded());
    QStringList result; for (const auto& original:names) { const auto base=original.left(120); auto name=base; int index=2; while (occupied.contains(name.toCaseFolded())) { /* Stored names must stay invariant across language changes. */ const auto suffix=QString(" (restored %1)").arg(index++); name=base.left(120-suffix.size())+suffix; } occupied.insert(name.toCaseFolded()); result.append(name); } return result;
}
Result BackupArchive::inspect(const QString& path, const QString& password) {
    QJsonObject archive; QString digest; auto result = readArchive(path, password, archive, digest); if (!result.ok) return result;
    QJsonArray names; for (const auto& value : archive.value("profiles").toArray()) {
        if (!value.isObject() || !value.toObject().value("profile").isObject() || !value.toObject().value("versions").isArray()) return Result::fail(localized("BackupErrors","The backup subscription structure is damaged"));
        names.append(value.toObject().value("profile").toObject().value("name").toString().left(120));
    }
    return {true, {}, {{"profiles", names}, {"created_utc", archive.value("created_utc")}, {"sha256", digest}}};
}
BackupRestore BackupArchive::prepareRestore(ProfileStore& store, const std::shared_ptr<PlatformServices>& platform, const Settings& current, const QVector<Profile>& profiles, const QString& path, const QString& password, const QString& expectedHash, bool restoreSettings, const QJsonValue& selectedProfiles) {
    BackupRestore restored; restored.snapshot.settings = current; restored.snapshot.profiles = profiles;
    QJsonObject archive; QString digest; auto result = readArchive(path, password, archive, digest);
    const auto failed = [&](LocalizedText error) { for (const auto& id : restored.createdProfiles) store.removeProfile(id); restored.createdProfiles.clear(); restored.snapshot.result = Result::fail(error); return restored; };
    if (!result.ok) return failed(result.errorMessage());
    if (expectedHash.isEmpty() || digest != expectedHash) return failed(localized("BackupErrors","The backup changed after preview; preview it again"));
    const auto bundles = archive.value("profiles").toArray(); QSet<int> selected;
    if (selectedProfiles.isUndefined()) { for (int i=0;i<bundles.size();++i) selected.insert(i); }
    else { if (!selectedProfiles.isArray()||selectedProfiles.toArray().size()>256) return failed(localized("BackupErrors","Invalid restore selection; preview the backup again")); for (const auto& value:selectedProfiles.toArray()) { if (!value.isDouble()||value.toDouble()<0||value.toDouble()>=bundles.size()||value.toDouble()!=value.toInt()||selected.contains(value.toInt())) return failed(localized("BackupErrors","Invalid restore selection; preview the backup again")); selected.insert(value.toInt()); } }
    if (selected.isEmpty()&&!restoreSettings) return failed(localized("BackupErrors","Select subscriptions or restore preferences"));
    if (selected.size() + profiles.size() > 256) return failed(localized("BackupErrors","Restoring would exceed 256 subscriptions"));
    QJsonArray metadata;
    for (const auto& value : bundles) { if (!value.isObject() || !value.toObject().value("profile").isObject() || !value.toObject().value("versions").isArray()) return failed(localized("BackupErrors","The backup subscription structure is damaged")); metadata.append(value.toObject().value("profile")); }
    QTemporaryDir staging(store.root() + "/restore-check-XXXXXX"); if (!staging.isValid()) return failed(localized("BackupErrors","Could not create the restore verification folder"));
    result = platform->secureDirectory(staging.path()); if (!result.ok) return failed(result.errorMessage());
    QByteArray index; result = platform->seal(QJsonDocument(QJsonObject{{"schema", 1}, {"settings", archive.value("settings")}, {"profiles", metadata}}).toJson(), index); if (!result.ok) return failed(result.errorMessage());
    result = writeAtomic(staging.path() + "/state.dat", index); if (!result.ok) return failed(result.errorMessage());
    ProfileStore checker(staging.path(), platform); auto validated = checker.load(); if (!validated.result.ok) return failed(localized("BackupErrors","Backup settings or subscription metadata is invalid; current data is unchanged"));
    if (restoreSettings) {
        restored.snapshot.settings = validated.settings; restored.snapshot.settings.autoStart = current.autoStart; restored.snapshot.settings.corePath = current.corePath;
        restored.snapshot.settings.hotkeys=current.hotkeys;
        restored.snapshot.settings.previousCorePath=current.previousCorePath; restored.snapshot.settings.tunEnabled=false;
        restored.snapshot.settings.remoteBackup=current.remoteBackup;
        restored.snapshot.settings.localBackup=current.localBackup;
        restored.snapshot.settings.desiredProxy = false; restored.snapshot.settings.restoreProxy = false; restored.snapshot.settings.startCore = false; restored.snapshot.settings.activeProfile.clear();
    }
    QStringList selectedNames; for (int i=0;i<bundles.size();++i) if (selected.contains(i)) selectedNames.append(validated.profiles[i].name); const auto restoredNames=restoreProfileNames(selectedNames,profiles); int nameIndex=0;
    for (int i = 0; i < bundles.size(); ++i) {
        if (!selected.contains(i)) continue;
        auto profile = validated.profiles[i]; profile.name=restoredNames[nameIndex++]; const auto candidate = profile.candidate, active = profile.active, lastGood = profile.lastGood;
        profile.id = newId(); profile.candidate.clear(); profile.active.clear(); profile.lastGood.clear(); profile.updateError.clear(); profile.lastUpdateAttempt.clear(); profile.autoUpdate = false;
        for (auto it=profile.providerPolicies.begin();it!=profile.providerPolicies.end();++it) { auto policy=it.value().toObject(); policy["automatic"]=false; it.value()=policy; }
        restored.createdProfiles.append(profile.id);
        const auto versions = bundles[i].toObject().value("versions").toArray(); if (versions.isEmpty() || versions.size() > 3) return failed(localized("BackupErrors","Invalid number of backup versions"));
        QHash<QString, QString> mapped; QByteArray candidateSource;
        for (const auto& value : versions) {
            const auto record = value.toObject(); const auto old = record.value("id").toString(); const auto source = decode(record.value("source"));
            if (!value.isObject() || !isId(old) || mapped.contains(old) || !record.value("providers").isObject() || source.isEmpty() || source.size() > 8 * 1024 * 1024) return failed(localized("BackupErrors","A backup configuration version is damaged"));
            auto frozen=profile; if (record.contains("overrides")) { if (!record.value("overrides").isObject()) return failed(localized("BackupErrors","A backup override snapshot is damaged")); const auto applied=ProfileStore::applyOverrides(frozen,record.value("overrides").toObject()); if (!applied.ok) return failed(applied.errorMessage()); }
            auto prepared = store.prepare(frozen, source, restored.snapshot.settings, restored.snapshot.settings.mixedPort == 19090 ? 19091 : 19090, QString(64,'x'), false); if (!prepared.result.ok) return failed(prepared.result.errorMessage());
            const auto files = record.value("providers").toObject(); const auto expected = prepared.result.data.value("providers").toArray(); if (files.size() != expected.size()) return failed(localized("BackupErrors","The backup provider set is incomplete or contains unknown files"));
            for (const auto& item : expected) {
                const auto provider = item.toObject(); const auto saved = files.value(provider.value("path").toString()).toObject(); const auto payload = decode(saved.value("payload")); const auto stamp = saved.value("updated_utc").toString();
                if (!QDateTime::fromString(stamp, Qt::ISODate).isValid()) return failed(localized("BackupErrors","Invalid backup provider timestamp"));
                const auto checked = ConfigBuilder::checkProvider(payload, provider.value("kind").toString(), provider.value("format").toString(), provider.value("behavior").toString()); if (!checked.result.ok) return failed(checked.result.errorMessage());
                result = writeAtomic(prepared.workPath + '/' + provider.value("path").toString(), payload); if (!result.ok) return failed(result.errorMessage());
                result = store.recordProviderSnapshot(prepared.workPath, provider, payload); if (!result.ok) return failed(result.errorMessage());
                QByteArray manifest; result = readFile(prepared.workPath + "/provider-snapshots.json", manifest, 1024 * 1024); if (!result.ok) return failed(result.errorMessage());
                auto records = QJsonDocument::fromJson(manifest).object(); auto metadata = records.value(provider.value("path").toString()).toObject(); metadata["updated_utc"] = stamp; records[provider.value("path").toString()] = metadata;
                result = writeAtomic(prepared.workPath + "/provider-snapshots.json", QJsonDocument(records).toJson(QJsonDocument::Compact)); if (!result.ok) return failed(result.errorMessage());
            }
            mapped.insert(old, prepared.version); if (old == candidate) candidateSource = source;
        }
        if (!mapped.contains(candidate) || (!active.isEmpty() && !mapped.contains(active)) || (!lastGood.isEmpty() && !mapped.contains(lastGood))) return failed(localized("BackupErrors","A referenced configuration version is missing from the backup"));
        profile.candidate = mapped.value(candidate); profile.active = mapped.value(active); profile.lastGood = mapped.value(lastGood);
        if (profile.sourceType == "file") { profile.source = store.root() + "/profiles/" + profile.id + "/restored-source.yaml"; result = writeAtomic(profile.source, candidateSource); if (!result.ok) return failed(result.errorMessage()); }
        restored.snapshot.profiles.append(profile);
    }
    restored.snapshot.result = {}; return restored;
}
}
