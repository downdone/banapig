#pragma once
#include <QCoreApplication>
#include "domain/Types.h"
#include <QSet>
#include <QStringList>
#include <QHash>
#include <functional>
namespace banapig {
// Presentation only. Group routes remain unresolved until runtime.
inline Result chainPreview(const QString& selected,const QJsonObject& source,const QJsonObject& draft,const QSet<QString>& nodes,const QSet<QString>& targets,const QJsonObject& groups={}) {
    if (selected.isEmpty()) return {true,{},{{"preview",QCoreApplication::translate("ChainPreview","Select a node to preview the draft path")}}};
    QHash<QString,int> marks; std::function<bool(const QString&,int)> check=[&](const QString& node,int depth) { if (depth>64||marks.value(node)==1) return false; if (marks.value(node)==2) return true; marks[node]=1; if (nodes.contains(node)) { const auto upstream=draft.contains(node)?draft.value(node).toString():source.value(node).toString(); if (!upstream.isEmpty()&&upstream!="DIRECT"&&!check(upstream,depth+1)) return false; } else for (const auto& value:groups.value(node).toArray()) if (value.toString()!="DIRECT"&&!check(value.toString(),depth+1)) return false; marks[node]=2; return true; };
    if (!check(selected,0)) return Result::fail(QCoreApplication::translate("ChainPreview","The draft chain or a proxy group contains a cycle or exceeds 64 levels; adjust its upstream links"));
    QStringList path{selected}; QSet<QString> visited{selected}; QString cursor=selected,group;
    for (int hop=0;;++hop) {
        const auto next=draft.contains(cursor)?draft.value(cursor).toString():source.value(cursor).toString(); if (next.isEmpty()||next=="DIRECT") break; if (hop>=64) return Result::fail(QCoreApplication::translate("ChainPreview","The chain exceeds 64 levels; adjust its upstream links"));
        if (visited.contains(next)) return Result::fail(QCoreApplication::translate("ChainPreview","The draft chain contains a cycle; adjust its upstream links"));
        if (!targets.contains(next)) return Result::fail(QCoreApplication::translate("ChainPreview","The upstream is not a current node or proxy group; select it again"));
        visited.insert(next); path.prepend(next); if (!nodes.contains(next)) { group=next; break; } cursor=next;
    }
    QStringList display; for (int i=0;i<path.size();++i) { if (path.size()>4&&i==2) { display.append(QCoreApplication::translate("ChainPreview","… hops: %1 …").arg(path.size()-4)); i=path.size()-3; continue; } const auto label=path[i]; display.append((label.size()>24?label.left(23)+"…":label)+(label==group?QCoreApplication::translate("ChainPreview"," (proxy group)"):QString())); }
    return {true,{},{{"preview",QCoreApplication::translate("ChainPreview","App → ")+display.join(" → ")+QCoreApplication::translate("ChainPreview"," → Destination")},{"full",QCoreApplication::translate("ChainPreview","App → ")+path.join(" → ")+QCoreApplication::translate("ChainPreview"," → Destination")+(group.isEmpty()?QString():QCoreApplication::translate("ChainPreview","\nProxy groups select their members at runtime; no specific node is inferred."))}}};
}
}
