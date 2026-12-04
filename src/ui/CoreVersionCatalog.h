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
        CoreVersionRow row{path,"版本待确认",path.compare(settings.corePath,Qt::CaseInsensitive)==0?QString("当前配置"):QString("上次配置"),{},role};
        for(const auto& entry:settings.coreHistory)if(entry.path.compare(path,Qt::CaseInsensitive)==0){
            row.version=entry.version;row.recordedAt=entry.recordedAt;
            row.source=entry.source=="official"?QString("官方"):entry.source=="bundled"?QString("随包"):entry.source=="rollback"?QString("切换前"):QString("本地");break;
        }
        if(path.compare(settings.corePath,Qt::CaseInsensitive)==0&&state.ready&&!state.coreVersion.isEmpty())row.version=state.coreVersion;
        rows.append(row);
    };
    add(settings.corePath,state.ready?QString("当前 · 运行中"):QString("当前 · 未运行"));
    if(settings.previousCorePath.compare(settings.corePath,Qt::CaseInsensitive)!=0)add(settings.previousCorePath,"上次");
    for(const auto& entry:settings.coreHistory)add(entry.path,{});
    return rows;
}
}
