#include "domain/LocalizedText.h"
// CONTRACT owner=profile layer=profile
// invariant: retention removes only verified owned snapshot pairs
// forbidden: deleting unknown files or recording successful scheduling after failed archive commit
// lifecycle: worker archive succeeds before plan timing advances
// tests: backup_tests
// spec: docs/architecture.md
#include "LocalBackup.h"
#include "domain/Validation.h"
#include "common/AtomicFile.h"
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QRegularExpression>
#include <algorithm>

namespace banapig {
namespace {
QString digest(const QByteArray& bytes) {
    return QString::fromLatin1(QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex());
}
bool ownedName(const QString& name) {
    static const QRegularExpression pattern("^snapshot-[0-9]{8}T[0-9]{6}Z-[a-f0-9-]{36}\\.banapigbackup$");
    return pattern.match(name).hasMatch();
}
Result directory(ProfileStore& store, QString& base) {
    base = store.root() + "/backups/local";
    if (QFileInfo(store.root()+"/backups").isSymLink() || QFileInfo(base).isSymLink())
        return Result::fail(localized("BackupErrors","The local backup folder cannot be a link"));
    return store.createPrivateDirectory(base);
}
Result inspectRecord(const QFileInfo& file) {
    QByteArray metadata, bytes;
    if (!ownedName(file.fileName()) || file.isSymLink() ||
        !readFile(file.absoluteFilePath()+".json", metadata, 4096).ok ||
        QFileInfo(file.absoluteFilePath()+".json").isSymLink()) return Result::fail(localized("BackupErrors","Backup metadata is missing or does not describe an app snapshot"));
    const auto doc = QJsonDocument::fromJson(metadata);
    const auto record = doc.object();
    if (!doc.isObject() || record.size()!=6 || record.value("file")!=file.fileName() ||
        !QDateTime::fromString(record.value("created_utc").toString(),Qt::ISODateWithMs).isValid() ||
        !QStringList{"scheduled","manual","before-change"}.contains(record.value("reason").toString()) ||
        !record.value("profiles").isDouble() || record.value("profiles").toDouble()!=record.value("profiles").toInt() ||
        record.value("profiles").toInt()<0 || record.value("profiles").toInt()>256 ||
        !readFile(file.absoluteFilePath(),bytes,64*1024*1024+64).ok ||
        record.value("bytes").toDouble()!=double(bytes.size()) || record.value("sha256")!=digest(bytes))
        return Result::fail(localized("BackupErrors","Backup integrity verification failed. The file is retained and excluded from automatic cleanup."));
    return {true,{},record};
}
}
QJsonObject localBackupUserFields(QJsonObject config) {
    config.remove("last_success_utc"); config.remove("next_due_utc");
    return config;
}
Result validateLocalBackup(const QJsonObject& config) {
    if (config.isEmpty()) return {};
    if (QJsonDocument(config).toJson(QJsonDocument::Compact).size()>4096) return Result::fail(localized("BackupErrors","Local backup settings exceed the limit"));
    for (auto i=config.begin();i!=config.end();++i)
        if (!QStringList{"enabled","before_changes","interval_hours","retain","password","last_success_utc","next_due_utc"}.contains(i.key()))
            return Result::fail(localized("BackupErrors","Local backup settings contain unknown fields"));
    for (const auto* key:{"enabled","before_changes"})
        if (config.contains(key)&&!config.value(key).isBool()) return Result::fail(localized("BackupErrors","Invalid local backup switch type"));
    for (const auto& field:QList<QPair<QString,int>>{{"interval_hours",168},{"retain",30}}) {
        const auto value=config.value(field.first);
        if (!value.isDouble() || value.toDouble()!=value.toInt() || value.toInt()<1 || value.toInt()>field.second)
            return Result::fail(localized("BackupErrors","Set a local backup interval of 1–168 hours and keep 1–30 copies"));
    }
    const auto password=config.value("password");
    if (!password.isString() || password.toString().size()<8 || password.toString().size()>1024)
        return Result::fail(localized("BackupErrors","The backup password must contain 8–1024 characters"));
    for (const auto ch:password.toString()) if (ch.isNull()||ch.category()==QChar::Other_Control) return Result::fail(localized("BackupErrors","The backup password cannot contain control characters"));
    for (const auto* key:{"last_success_utc","next_due_utc"}) if (config.contains(key) &&
        (!config.value(key).isString() || !QDateTime::fromString(config.value(key).toString(),Qt::ISODate).isValid()))
        return Result::fail(localized("BackupErrors","Invalid local backup time"));
    return {};
}
bool LocalBackup::due(const QJsonObject& config,const QDateTime& now) {
    if (!validateLocalBackup(config).ok || !config.value("enabled").toBool()) return false;
    const auto next=QDateTime::fromString(config.value("next_due_utc").toString(),Qt::ISODate);
    return !next.isValid() || next<=now;
}
Result LocalBackup::list(ProfileStore& store) {
    QString base; auto result=directory(store,base); if (!result.ok) return result;
    QList<QJsonObject> records;
    const auto files=QDir(base).entryInfoList({"snapshot-*.banapigbackup"},QDir::Files|QDir::NoSymLinks,QDir::Name|QDir::Reversed);
    for (const auto& file:files) {
        if (!ownedName(file.fileName())) continue;
        if (records.size()>=128) return Result::fail(localized("BackupErrors","The backup folder contains more than 128 snapshots. Organize it before trying again."));
        const auto checked=inspectRecord(file); auto row=checked.data;
        row["file"]=file.fileName(); row["path"]=file.absoluteFilePath(); row["valid"]=checked.ok;
        if (!checked.ok) row["error"]=checked.error;
        records.append(row);
    }
    std::stable_sort(records.begin(),records.end(),[](const QJsonObject& a,const QJsonObject& b) {
        const auto left=QDateTime::fromString(a.value("created_utc").toString(),Qt::ISODateWithMs);
        const auto right=QDateTime::fromString(b.value("created_utc").toString(),Qt::ISODateWithMs);
        return left==right?a.value("file").toString()>b.value("file").toString():left>right;
    });
    QJsonArray rows; for (const auto& row:records) rows.append(row);
    return {true,{},{{"rows",rows},{"directory",base}}};
}
Result LocalBackup::create(ProfileStore& store,const Settings& settings,const QVector<Profile>& profiles,const QString& reason) {
    const auto config=settings.localBackup;
    auto result=validateLocalBackup(config);
    if (!result.ok || config.isEmpty()) return result.ok?Result::fail(localized("BackupErrors","Save local backup settings first")):result;
    if (!QStringList{"scheduled","manual","before-change"}.contains(reason)) return Result::fail(localized("BackupErrors","Invalid backup reason"));
    QString base; result=directory(store,base); if (!result.ok) return result;
    const auto previous=list(store); if (!previous.ok) return previous;
    const auto now=QDateTime::currentDateTimeUtc();
    const auto name="snapshot-"+now.toString("yyyyMMddTHHmmssZ")+'-'+newId()+".banapigbackup";
    const auto path=base+'/'+name;
    result=BackupArchive::create(store,settings,profiles,path,config.value("password").toString());
    if (!result.ok) return result;
    const auto checked=BackupArchive::inspect(path,config.value("password").toString());
    QByteArray bytes;
    if (!checked.ok || !readFile(path,bytes,64*1024*1024+64).ok) { QFile::remove(path); return Result::fail(localized("BackupErrors","New backup verification failed; existing snapshots are unchanged")); }
    const QJsonObject record{{"file",name},{"created_utc",now.toString(Qt::ISODateWithMs)},
        {"reason",reason},{"profiles",profiles.size()},{"bytes",double(bytes.size())},{"sha256",digest(bytes)}};
    result=writeAtomic(path+".json",QJsonDocument(record).toJson(QJsonDocument::Compact));
    if (!result.ok) { QFile::remove(path); return result; }
    int kept=1,removed=0;
    for (const auto& item:previous.data.value("rows").toArray()) {
        const auto row=item.toObject(); if (!row.value("valid").toBool()) continue;
        if (++kept<=config.value("retain").toInt()) continue;
        const auto old=QFileInfo(row.value("path").toString());
        // Revalidate immediately before deleting only our generated, unmodified files.
        if (!inspectRecord(old).ok) continue;
        if (!QFile::remove(old.absoluteFilePath())) continue;
        QFile::remove(old.absoluteFilePath()+".json"); ++removed;
    }
    auto data=record; data["path"]=path; data["removed"]=removed;
    return {true,{},data};
}
}
