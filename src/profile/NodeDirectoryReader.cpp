// CONTRACT owner=profile layer=profile
// invariant: only bounded, saved node identities and memberships leave the reader
// forbidden: network access, OS mutation, credentials/raw YAML in results, provider path escape
// lifecycle: synchronous worker-only read of one immutable version; no snapshot is modified
// tests: node_directory_tests
// spec: docs/adr/0082-saved-node-directory.md
#include <QCoreApplication>
#include "NodeDirectoryReader.h"
#include "common/AtomicFile.h"
#include <QDir>
#include <QFileInfo>
#include <QSet>
#include <yaml-cpp/yaml.h>
namespace banapig {
namespace {
constexpr int fileLimit=32*1024*1024, totalLimit=128*1024*1024, entryLimit=20000, providerLimit=256;
QString field(const YAML::Node& node,const char* key) {
    const auto value=node[key];
    if (!value || !value.IsScalar() || value.Scalar().size()>4096) return {};
    return QString::fromStdString(value.Scalar());
}
QString displayType(const QString& type) {
    static const QMap<QString,QString> names{{"select","Selector"},{"url-test","URLTest"},{"fallback","Fallback"},
        {"load-balance","LoadBalance"},{"ss","Shadowsocks"},{"ssr","ShadowsocksR"},{"vmess","Vmess"},
        {"vless","Vless"},{"trojan","Trojan"},{"hysteria2","Hysteria2"},{"mieru","Mieru"}};
    return names.value(type,type);
}
QStringList strings(const YAML::Node& list,bool& complete) {
    QStringList result;
    if (list && list.IsSequence()) for (size_t i=0;i<list.size() && i<entryLimit;++i)
        if (list[i].IsScalar()) {
            const auto name=QString::fromStdString(list[i].Scalar());
            if(name.size()<=512) result.append(name); else complete=false;
        }
    if(list && list.IsSequence() && list.size()>entryLimit) complete=false;
    return result;
}
}
NodeDirectory readNodeDirectory(const QString& versionRoot,const QString& profileId,const QString& version) {
    NodeDirectory out; out.profileId=profileId; out.version=version;
    const auto work=QDir(versionRoot+"/work").canonicalPath();
    if (versionRoot.isEmpty() || work.isEmpty()) { out.error="The saved node directory is unavailable"; return out; }
    int consumed=0;
    const auto load=[&](const QString& relative,YAML::Node& node) {
        if (relative.isEmpty() || QDir::isAbsolutePath(relative) || relative.contains(':')
            || relative.contains('\\') || relative.split('/').contains("..")) return false;
        const QFileInfo file(work+'/'+relative); const auto actual=file.canonicalFilePath();
        if (file.isSymLink() || actual.isEmpty() || !actual.startsWith(work+'/',Qt::CaseInsensitive)) return false;
        if (file.size()<0 || file.size()>fileLimit || consumed+file.size()>totalLimit) return false;
        QByteArray bytes; if (!readFile(actual,bytes,fileLimit).ok) return false;
        consumed+=bytes.size(); node=YAML::Load(bytes.toStdString()); return node.IsMap();
    };
    try {
        YAML::Node config;
        if (!load("config.yaml",config)) { out.error="The saved node directory is unreadable"; return out; }
        out.available=true; out.complete=true;
        out.entries.insert("DIRECT",{"Direct",{},false}); out.entries.insert("REJECT",{"Reject",{},false});
        const auto collect=[&](const YAML::Node& list) {
            QStringList names;
            if (list && list.IsSequence()) for (size_t i=0;i<list.size() && out.entries.size()<entryLimit;++i) {
                const auto item=list[i]; if (!item.IsMap()) continue;
                const auto name=field(item,"name"), type=field(item,"type");
                if (name.isEmpty() || name.size()>512 || type.isEmpty() || type.size()>64) {out.complete=false;continue;}
                out.entries.insert(name,{displayType(type),{},false}); names.append(name);
            }
            return names;
        };
        const auto inlineNodes=collect(config["proxies"]);
        QMap<QString,QStringList> providers;
        const auto definitions=config["proxy-providers"];
        if (definitions && definitions.IsMap()) {
            int count=0;
            for (const auto& item:definitions) {
                if (++count>providerLimit) { out.complete=false; break; }
                if (!item.first.IsScalar() || !item.second.IsMap()) { out.complete=false; continue; }
                const auto name=QString::fromStdString(item.first.Scalar());
                if(name.isEmpty() || name.size()>512) {out.complete=false;continue;}
                YAML::Node saved;
                if (item.second["payload"]) providers[name]=collect(item.second["payload"]);
                else if (load(field(item.second,"path"),saved)) providers[name]=collect(saved["proxies"]);
                else out.complete=false;
            }
        }
        int membershipBudget=100000;
        const auto groups=config["proxy-groups"];
        if (groups && groups.IsSequence()) for (size_t i=0;i<groups.size() && i<512 && membershipBudget>0 && out.entries.size()<entryLimit;++i) {
            const auto group=groups[i]; if (!group.IsMap()) continue;
            const auto name=field(group,"name"); if (name.isEmpty() || name.size()>512) {out.complete=false;continue;}
            auto members=strings(group["proxies"],out.complete);
            if (members.size()>membershipBudget) { members=members.mid(0,membershipBudget); out.complete=false; }
            QSet<QString> known(members.cbegin(),members.cend());
            const auto appendUnique=[&](const QStringList& names) {
                for (const auto& member:names) {
                    if (members.size()>=qMin(entryLimit,membershipBudget)) { out.complete=false; break; }
                    if (!known.contains(member)) { known.insert(member); members.append(member); }
                }
            };
            for (const auto& provider:strings(group["use"],out.complete)) {
                if (!providers.contains(provider)) out.complete=false;
                appendUnique(providers.value(provider));
            }
            const auto yes=[&](const char* key) { return group[key] && group[key].IsScalar() && group[key].as<bool>(false); };
            if (yes("include-all") || yes("include-all-proxies")) appendUnique(inlineNodes);
            if (yes("include-all") || yes("include-all-providers")) for (const auto& names:providers) appendUnique(names);
            membershipBudget-=members.size();
            for (const auto& key:{"filter","exclude-filter"}) {
                const auto pattern=field(group,key); if (pattern.isEmpty()) continue;
                // Literal alternatives are bounded. Complex expressions stay unresolved instead of executing untrusted regex.
                if (pattern.contains('(') || pattern.contains(')') || pattern.contains('[') || pattern.contains(']')
                    || pattern.contains('*') || pattern.contains('+') || pattern.contains('?') || pattern.contains('{')
                    || pattern.contains('\\') || pattern.contains('^') || pattern.contains('$') || pattern.contains('.')) {
                    out.complete=false; members.clear(); break;
                }
                const auto alternatives=pattern.split('|');
                for (auto it=members.begin();it!=members.end();) {
                    bool match=false; for (const auto& word:alternatives) if (it->contains(word)) { match=true; break; }
                    if ((QString(key)=="filter" && !match) || (QString(key)=="exclude-filter" && match)) it=members.erase(it); else ++it;
                }
            }
            if (group["exclude-type"]) { out.complete=false; members.clear(); }
            out.entries.insert(name,{displayType(field(group,"type")),members,true});
        }
        if (out.entries.size()>=entryLimit || membershipBudget<=0 || (groups && groups.IsSequence() && groups.size()>512)) out.complete=false;
        if (!out.entries.contains("GLOBAL")) out.entries.insert("GLOBAL",{"Selector",out.entries.keys(),true});
        if (!out.complete) out.error=QCoreApplication::translate("NodeDirectoryReader","Some providers or filters have no complete local directory");
    } catch (const YAML::Exception&) { out.entries.clear(); out.available=false; out.complete=false; out.error="The saved node directory format is unreadable"; }
    return out;
}
}
