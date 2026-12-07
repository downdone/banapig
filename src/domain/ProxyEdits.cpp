#include "domain/LocalizedText.h"
// CONTRACT owner=domain layer=domain
// invariant: node edits maintain reference integrity and preserve source credentials privately
// forbidden: logging node YAML or silently rewriting unrelated references
// lifecycle: pure draft conversion returns impact and validation before application
// tests: proxy_edits_tests
// spec: docs/architecture.md
#include "domain/ProxyEdits.h"
#include <QJsonDocument>
#include <QSet>
#include <functional>
namespace banapig {
namespace {
bool validName(const QString& name) { if (name.trimmed()!=name||name.isEmpty()||name.size()>256) return false; for (const auto ch:name) if (ch.isNull()||ch.category()==QChar::Other_Control) return false; return true; }
const QSet<QString> builtin{"DIRECT","REJECT","REJECT-DROP","PASS","COMPATIBLE","GLOBAL"};
QString nameOf(const YAML::Node& node) { return QString::fromStdString(node["name"].as<std::string>("")); }
}
Result validateProxyEdits(const QJsonObject& edits) {
    if (QJsonDocument(edits).toJson(QJsonDocument::Compact).size()>256*1024) return Result::fail(localized("ProxyEdits","Node and policy group overrides are limited to 256 KiB in total"));
    for (auto it=edits.begin();it!=edits.end();++it) {
        const bool remove=it.key()=="remove_nodes"||it.key()=="remove_groups";
        if (it.key()=="dialers") { if (!it.value().isObject()||it.value().toObject().size()>512) return Result::fail(localized("ProxyEdits","Dialer overrides are limited to 512 entries")); const auto dialers=it.value().toObject(); for (auto item=dialers.begin();item!=dialers.end();++item) if (!validName(item.key())||builtin.contains(item.key())||!item.value().isString()||(!item.value().toString().isEmpty()&&!validName(item.value().toString()))) return Result::fail(localized("ProxyEdits","Invalid dialer name or target")); continue; }
        if (!remove&&it.key()!="nodes"&&it.key()!="groups") return Result::fail(localized("ProxyEdits","Node overrides contain unsupported fields"));
        if (remove) { if (!it.value().isArray()||it.value().toArray().size()>512) return Result::fail(localized("ProxyEdits","Invalid removal list type or count")); QSet<QString> names; for (const auto& value:it.value().toArray()) { const auto name=value.toString(); if (!value.isString()||!validName(name)||builtin.contains(name)||names.contains(name)) return Result::fail(localized("ProxyEdits","Removal list names are invalid or duplicated")); names.insert(name); } }
        else { if (!it.value().isObject()||it.value().toObject().size()>(it.key()=="nodes"?512:256)) return Result::fail(localized("ProxyEdits","Invalid node or policy group override count")); const auto values=it.value().toObject(); const auto removed=edits.value(it.key()=="nodes"?"remove_nodes":"remove_groups").toArray(); for (auto entry=values.begin();entry!=values.end();++entry) if (!validName(entry.key())||builtin.contains(entry.key())||!entry.value().isString()||entry.value().toString().isEmpty()||entry.value().toString().toUtf8().size()>64*1024||entry.value().toString().contains(QChar::Null)||removed.contains(entry.key())) return Result::fail(localized("ProxyEdits","Invalid override name, definition or removal state")); }
    }
    return {};
}
Result applyProxyEdits(YAML::Node& config,const QJsonObject& edits) {
    auto result=validateProxyEdits(edits); if (!result.ok||edits.isEmpty()) return result;
    try {
        for (const bool groups:{false,true}) {
            const auto field=groups?"proxy-groups":"proxies"; const auto key=groups?"groups":"nodes";
            const auto original=config[field]; if (original&&!original.IsSequence()) return Result::fail(localized("ProxyEdits","Source nodes or policy groups must be lists"));
            const auto replacements=edits.value(key).toObject(); const auto removed=edits.value(groups?"remove_groups":"remove_nodes").toArray(); QSet<QString> seen;
            YAML::Node merged(YAML::NodeType::Sequence);
            const auto append=[&](const QString& name,const YAML::Node& source) { if (replacements.contains(name)) { const auto docs=YAML::LoadAll(replacements.value(name).toString().toStdString()); if (docs.size()!=1||!docs[0].IsMap()||nameOf(docs[0])!=name) throw std::runtime_error("invalid entry"); merged.push_back(YAML::Clone(docs[0])); } else merged.push_back(YAML::Clone(source)); };
            if (original) for (const auto& entry:original) { if (!entry.IsMap()) return Result::fail(localized("ProxyEdits","Node or policy group entries must be mappings")); const auto name=nameOf(entry); if (!validName(name)||builtin.contains(name)||seen.contains(name)) return Result::fail(localized("ProxyEdits","Source node or policy group names are invalid or duplicated")); seen.insert(name); if (!removed.contains(name)) append(name,entry); }
            for (auto entry=replacements.begin();entry!=replacements.end();++entry) if (!seen.contains(entry.key())) append(entry.key(),{});
            if (merged.size()>4096) return Result::fail(localized("ProxyEdits","Edited nodes or groups exceed 4096 entries")); config[field]=merged;
        }
        QSet<QString> names=builtin; QHash<QString,QStringList> edges;
        for (const auto* field:{"proxies","proxy-groups"}) if (config[field]) for (const auto& entry:config[field]) { const auto name=nameOf(entry); if (names.contains(name)) return Result::fail(localized("ProxyEdits","Node and policy group names conflict")); names.insert(name); }
        const auto dialers=edits.value("dialers").toObject(); QSet<QString> applied;
        if (config["proxies"]) for (auto proxy:config["proxies"]) {
            const auto name=nameOf(proxy);
            if (dialers.contains(name)) { applied.insert(name); const auto target=dialers.value(name).toString(); if (target.isEmpty()) proxy.remove("dialer-proxy"); else proxy["dialer-proxy"]=target.toStdString(); }
            if (proxy["dialer-proxy"]) { const auto target=QString::fromStdString(proxy["dialer-proxy"].as<std::string>()); if (!target.isEmpty()) { if (!names.contains(target)||QStringList{"GLOBAL","REJECT","REJECT-DROP","PASS","COMPATIBLE"}.contains(target)) return Result::fail(localized("ProxyEdits","The dialer target is missing or cannot be dialed")); edges[name].append(target); } }
        }
        if (applied.size()!=dialers.size()) return Result::fail(localized("ProxyEdits","Dialers support current static nodes only; removed or dynamic provider nodes cannot be referenced"));
        const auto groups=config["proxy-groups"];
        if (groups) for (const auto& group:groups) {
            const auto name=nameOf(group); const auto type=QString::fromStdString(group["type"].as<std::string>(""));
            if (!QStringList{"select","url-test","fallback","load-balance"}.contains(type)) return Result::fail(localized("ProxyEdits","Editing supports select, automatic, fallback and load-balancing groups only"));
            if (group["proxies"]) { if (!group["proxies"].IsSequence()) return Result::fail(localized("ProxyEdits","Policy group members must be a list")); for (const auto& member:group["proxies"]) { const auto target=QString::fromStdString(member.as<std::string>()); if (!names.contains(target)||target=="GLOBAL") return Result::fail(localized("ProxyEdits","A policy group references a missing member or GLOBAL")); edges[name].append(target); } }
            if (group["use"]) { if (!group["use"].IsSequence()) return Result::fail(localized("ProxyEdits","Policy group providers must be a list")); for (const auto& provider:group["use"]) { if (!config["proxy-providers"]||!config["proxy-providers"][provider.as<std::string>()]) return Result::fail(localized("ProxyEdits","A policy group references a missing node provider")); } }
        }
        QHash<QString,int> marks; std::function<bool(const QString&,int)> visit=[&](const QString& node,int depth) { if (depth>64||marks.value(node)==1) return false; if (marks.value(node)==2) return true; marks[node]=1; for (const auto& target:edges.value(node)) if (!visit(target,depth+1)) return false; marks[node]=2; return true; };
        for (auto edge=edges.begin();edge!=edges.end();++edge) if (!visit(edge.key(),0)) return Result::fail(localized("ProxyEdits","Policy groups or dialers contain a cycle or exceed 64 levels"));
        return {};
    } catch (const YAML::Exception& error) { return Result::fail(localized("ProxyEdits","Node override YAML type or syntax error at line %1; check the definition").arg(qMax(1,error.mark.line+1))); }
    catch (const std::exception&) { return Result::fail(localized("ProxyEdits","A node definition must be one mapping with name matching the edited name")); }
}
}
