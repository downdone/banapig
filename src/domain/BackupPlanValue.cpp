// CONTRACT owner=domain layer=domain
// invariant: serialization preserves source field presence and excludes scheduler-owned metadata
// forbidden: crossing local and remote password slots, emitting credentials outside the existing command payload
// lifecycle: synchronous pure conversion of caller-owned valid plans; no network or disk
// tests: backup_tests, remote_backup_tests
// spec: docs/adr/0079-typed-backup-plan-values.md
#include "BackupPlanValue.h"
namespace banapig {
BackupPlanValue BackupPlanValue::fromJson(Kind kind,const QJsonObject& source) {
    BackupPlanValue value;value.kind=kind;value.configured=!source.isEmpty();value.complete=false;
    for(auto it=source.begin();it!=source.end();++it)value.present.insert(it.key());
    value.enabled=source.value("enabled").toBool();value.intervalHours=source.value("interval_hours").toInt(24);
    value.beforeChanges=source.value("before_changes").toBool(true);value.retain=source.value("retain").toInt(7);
    value.url=source.value("url").toString();value.username=source.value("username").toString();
    value.accountPassword=kind==Kind::Remote?source.value("password").toString():QString();
    value.backupPassword=source.value(kind==Kind::Local?"password":"backup_password").toString();
    value.route=source.value("route").toString("direct");value.allowPrivate=source.value("allow_private").toBool();
    value.lastSuccessUtc=source.value("last_success_utc").toString();return value;
}
QJsonObject BackupPlanValue::toJson()const {
    QJsonObject result;if(!configured)return result;
    const auto put=[this,&result](const QString& key,const QJsonValue& value){if(complete||present.contains(key))result.insert(key,value);};
    put("enabled",enabled);put("interval_hours",intervalHours);
    if(kind==Kind::Local){put("before_changes",beforeChanges);put("retain",retain);put("password",backupPassword);}
    else{put("url",url);put("username",username);put("password",accountPassword);put("backup_password",backupPassword);put("route",route);put("allow_private",allowPrivate);}
    return result;
}
}
