#pragma once
// CONTRACT owner=domain layer=domain
// invariant: plan kinds isolate credentials; source field presence survives expected-snapshot round trips
// forbidden: I/O, logging credentials, altering persisted schema or treating scheduler metadata as user edits
// lifecycle: ordinary memory values; callers retain ownership of secrets and persistence
// tests: backup_tests, remote_backup_tests
// spec: docs/adr/0079-typed-backup-plan-values.md
#include <QJsonObject>
#include <QSet>
#include <QString>
namespace banapig {
struct BackupPlanValue {
    enum class Kind { Local, Remote };
    Kind kind=Kind::Local;
    bool configured=false,complete=true,enabled=false,beforeChanges=true,allowPrivate=false;
    int intervalHours=24,retain=7;
    QString url,username,accountPassword,backupPassword,route="direct",lastSuccessUtc;
    QSet<QString> present;
    static BackupPlanValue fromJson(Kind,const QJsonObject&);
    QJsonObject toJson()const;
    bool operator==(const BackupPlanValue& other)const {return kind==other.kind&&toJson()==other.toJson();}
};
}
