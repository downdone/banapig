#include <QCoreApplication>
#pragma once
#include "domain/Types.h"
namespace banapig {
struct CoreVersionRow {QString path,version,source,recordedAt,status;};
// Projection only: absence from historical receipts must not erase the configured executable.
inline QList<CoreVersionRow> coreVersionRows(const Settings& settings,const AppState& state){
    QList<CoreVersionRow> rows;
    const auto add=[&](const QString& path,const QString& role){
        if(path.isEmpty())return;
        for(auto& row:rows)if(row.path.compare(path,Qt::CaseInsensitive)==0){if(!role.isEmpty())row.status=role;return;}
        CoreVersionRow row{path,QCoreApplication::translate("CoreVersions","Version not verified"),path.compare(settings.corePath,Qt::CaseInsensitive)==0?QCoreApplication::translate("CoreVersions","Current configuration"):QCoreApplication::translate("CoreVersions","Previous configuration"),{},role};
        for(const auto& entry:settings.coreHistory)if(entry.path.compare(path,Qt::CaseInsensitive)==0){
            row.version=entry.version;row.recordedAt=entry.recordedAt;
            row.source=entry.source=="official"?QCoreApplication::translate("CoreVersions","Official"):entry.source=="bundled"?QCoreApplication::translate("CoreVersions","Bundled"):entry.source=="rollback"?QCoreApplication::translate("CoreVersions","Before switch"):QCoreApplication::translate("CoreVersions","Local");break;
        }
        if(path.compare(settings.corePath,Qt::CaseInsensitive)==0&&state.ready&&!state.coreVersion.isEmpty())row.version=state.coreVersion;
        rows.append(row);
    };
    add(settings.corePath,state.ready?QCoreApplication::translate("CoreVersions","Current · running"):QCoreApplication::translate("CoreVersions","Current · stopped"));
    if(settings.previousCorePath.compare(settings.corePath,Qt::CaseInsensitive)!=0)add(settings.previousCorePath,QCoreApplication::translate("CoreVersions","Previous"));
    for(const auto& entry:settings.coreHistory)add(entry.path,{});
    return rows;
}
}
