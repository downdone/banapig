#include "domain/LocalizedText.h"
// CONTRACT owner=profile layer=profile
// invariant: remote object operations use validated HTTPS plans and verified backup bytes
// forbidden: deleting unknown objects or persisting plaintext credentials
// lifecycle: bounded transfer stages restore before any store mutation
// tests: remote_backup_tests
// spec: docs/architecture.md
#include "RemoteBackup.h"
#include "domain/Validation.h"
#include "common/AtomicFile.h"
#include <QJsonDocument>
#include <QUrl>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
namespace banapig {
QJsonObject remoteBackupUserFields(QJsonObject config) { config.remove("next_due_utc"); config.remove("last_success_utc"); return config; }
bool remoteBackupFileName(const QString& name) { static const QRegularExpression pattern("^[A-Za-z0-9][A-Za-z0-9._-]{0,119}\\.banapigbackup$"); return pattern.match(name).hasMatch()&&!name.contains(".."); }
Result validateRemoteBackup(const QJsonObject& config) {
    if (config.isEmpty()) return {}; if (QJsonDocument(config).toJson(QJsonDocument::Compact).size()>8192) return Result::fail(localized("BackupErrors","Remote backup settings exceed the limit"));
    for (auto item=config.begin();item!=config.end();++item) if (!QStringList{"url","username","password","backup_password","route","allow_private","enabled","interval_hours","next_due_utc","last_success_utc"}.contains(item.key())) return Result::fail(localized("BackupErrors","Remote backup settings contain unknown fields"));
    for (const auto* key:{"url","username","password","backup_password","route","next_due_utc","last_success_utc"}) if (config.contains(key)&&!config.value(key).isString()) return Result::fail(localized("BackupErrors","Invalid remote backup text setting type"));
    for (const auto* key:{"allow_private","enabled"}) if (config.contains(key)&&!config.value(key).isBool()) return Result::fail(localized("BackupErrors","Invalid remote backup switch type"));
    const auto text=config.value("url").toString(); const QUrl url(text,QUrl::StrictMode); if (text.size()>2048||!url.isValid()||url.scheme()!="https"||url.host().isEmpty()||!url.userInfo().isEmpty()||url.hasQuery()||url.hasFragment()||!url.path().endsWith('/')||url.path().contains('\\')||url.path().split('/').contains("..")) return Result::fail(localized("BackupErrors","Use an HTTPS WebDAV folder URL ending in /, without credentials, a query or a fragment"));
    const auto user=config.value("username").toString(),password=config.value("password").toString(),backup=config.value("backup_password").toString(); if (user.size()>256||user.contains(':')||password.size()>1024||(user.isEmpty()&&!password.isEmpty())||backup.size()<8||backup.size()>1024) return Result::fail(localized("BackupErrors","Invalid WebDAV account or backup password length; the backup password requires at least 8 characters"));
    for (const auto ch:text+user+password+backup) if (ch.isNull()||ch.category()==QChar::Other_Control) return Result::fail(localized("BackupErrors","Remote backup settings cannot contain control characters"));
    const auto interval=config.value("interval_hours"); if (!QStringList{"direct","core"}.contains(config.value("route").toString("direct"))||(config.contains("interval_hours")&&(!interval.isDouble()||interval.toDouble()!=interval.toInt()||interval.toInt()<1||interval.toInt()>168))) return Result::fail(localized("BackupErrors","Invalid backup route or interval; use 1–168 hours"));
    for (const auto* key:{"next_due_utc","last_success_utc"}) if (config.contains(key)&&!config.value(key).toString().isEmpty()&&!QDateTime::fromString(config.value(key).toString(),Qt::ISODate).isValid()) return Result::fail(localized("BackupErrors","Invalid backup timestamp")); return {};
}
RemoteBackupPayload createRemoteBackup(ProfileStore& store,const Settings& settings,const QVector<Profile>& profiles) {
    RemoteBackupPayload payload; const auto base=store.root()+"/backups/remote"; if (QFileInfo(store.root()+"/backups").isSymLink()||QFileInfo(base).isSymLink()) { payload.result=Result::fail(localized("BackupErrors","The backup folder cannot be a link")); return payload; } payload.result=store.createPrivateDirectory(base); if (!payload.result.ok) return payload;
    payload.name="banapig-"+QDateTime::currentDateTimeUtc().toString("yyyyMMddTHHmmssZ")+'-'+newId()+".banapigbackup"; payload.path=base+'/'+payload.name; payload.result=BackupArchive::create(store,settings,profiles,payload.path,settings.remoteBackup.value("backup_password").toString()); if (!payload.result.ok) return payload; payload.result=readFile(payload.path,payload.bytes,64*1024*1024+64); if (!payload.result.ok) return payload;
    // Only our generated, regular local snapshots participate in the five-file cache.
    const auto files=QDir(base).entryInfoList({"banapig-*.banapigbackup"},QDir::Files|QDir::NoSymLinks,QDir::Time); int kept=1; for (const auto& file:files) { if (!remoteBackupFileName(file.fileName())||file.absoluteFilePath()==payload.path) continue; if (++kept>5) QFile::remove(file.absoluteFilePath()); } return payload;
}
Result saveRemoteBackupDownload(ProfileStore& store,const QByteArray& bytes,const QString& password,const QString& destination) {
    if (bytes.isEmpty()||bytes.size()>64*1024*1024+64||QFileInfo(destination).suffix().compare("banapigbackup",Qt::CaseInsensitive)!=0) return Result::fail(localized("BackupErrors","Invalid downloaded backup size or destination extension")); const auto base=store.root()+"/backups/remote"; if (QFileInfo(store.root()+"/backups").isSymLink()||QFileInfo(base).isSymLink()) return Result::fail(localized("BackupErrors","The backup folder cannot be a link")); auto result=store.createPrivateDirectory(base); if (!result.ok) return result; const auto temporary=base+"/download-"+newId()+".banapigbackup"; result=writeAtomic(temporary,bytes); if (!result.ok) return result; const auto preview=BackupArchive::inspect(temporary,password); if (preview.ok) result=writeAtomic(destination,bytes); else result=preview; QFile::remove(temporary); if (result.ok) result.data=preview.data; return result;
}
}
