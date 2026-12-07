#include "domain/LocalizedText.h"
// CONTRACT owner=domain layer=domain
// invariant: managed route and DNS policy is checked before privileged activation
// forbidden: allowing interface DNS outside managed prefixes or overlapping forbidden takeover
// lifecycle: pure policy result does not acquire routes or change OS state
// tests: tun_tests, wireguard_profile_tests
// spec: docs/architecture.md
#include "domain/TunPolicy.h"
#include "domain/ConfigBuilder.h"
#include <yaml-cpp/yaml.h>
#include <QRegularExpression>
#include <QSet>
#include <QHostAddress>
#include <functional>

namespace banapig {
bool validTunFile(const QString& path) {
    static const QRegularExpression provider("^providers/[a-f0-9]{24}\\.cache$");
    return QStringList{"config.yaml","country.mmdb","geoip.db","geoip.metadb","geoip.dat","geosite.dat","ASN.mmdb"}.contains(path)||provider.match(path).hasMatch();
}
Result checkTunProvider(const QByteArray& config,const QString& relative,const QByteArray& bytes) {
    if (!relative.startsWith("providers/")||!validTunFile(relative)) return Result::fail(localized("TunPolicy","Invalid TUN provider filename"));
    try {
        const auto node=YAML::Load(config.toStdString()); bool found=false;
        for (const auto* kind:{"proxy-providers","rule-providers"}) if (node[kind]) for (const auto& entry:node[kind]) {
            const auto p=entry.second; if (p["type"].as<std::string>("")!="file"||QString::fromStdString(p["path"].as<std::string>(""))!=relative) continue; found=true;
            const auto checked=ConfigBuilder::checkProvider(bytes,kind,QString::fromStdString(p["format"].as<std::string>("yaml")),QString::fromStdString(p["behavior"].as<std::string>("")));
            if (!checked.result.ok) return Result::fail(localized("TunPolicy","The TUN provider failed managed snapshot validation"));
        }
        return found?Result{}:Result::fail(localized("TunPolicy","The TUN provider is not a frozen snapshot of this configuration"));
    } catch (...) { return Result::fail(localized("TunPolicy","Invalid TUN provider configuration")); }
}
Result prepareTunRuntime(const QByteArray& input, QByteArray& output, QStringList& files) {
    output.clear(); files.clear();
    if (input.isEmpty()||input.size()>8*1024*1024||input.contains('\0')) return Result::fail(localized("TunPolicy","Invalid TUN configuration size or format"));
    try {
        // Build once first so malformed aliases/tags/duplicates hit the usual budgets.
        // Frozen file providers need a type adapter before the second normalisation.
        auto docs=YAML::LoadAll(input.toStdString());
        if (docs.size()!=1||!docs[0].IsMap()) return Result::fail(localized("TunPolicy","The TUN configuration must be one mapping"));
        auto node=docs[0];
        // Bound aliases before traversing provider collections (including cyclic ones).
        int count=0; QSet<QString> keys;
        std::function<bool(const YAML::Node&,int)> bounded=[&](const YAML::Node& n,int depth) {
            if (++count>30000||depth>48) return false;
            if (n.IsMap()) { QSet<QString> seen; for (auto v:n) { if (!v.first.IsScalar()) return false; const auto key=QString::fromStdString(v.first.Scalar()); if (seen.contains(key)) return false; seen.insert(key); if (!bounded(v.second,depth+1)) return false; } }
            else if (n.IsSequence()) for (auto v:n) if (!bounded(v,depth+1)) return false;
            return true;
        };
        if (!bounded(node,0)) return Result::fail(localized("TunPolicy","The TUN configuration exceeds structural limits or contains duplicate fields"));
        const auto tun=node["tun"];
        if (!tun.IsMap()||!tun["enable"].as<bool>(false)) return Result::fail(localized("TunPolicy","The service accepts explicitly enabled TUN configurations only"));
        Settings settings; settings.tunEnabled=true; settings.tunStack=QString::fromStdString(tun["stack"].as<std::string>("mixed")); settings.tunStrictRoute=tun["strict-route"].as<bool>(false);
        settings.tunMtu=tun["mtu"].as<int>(1500);
        const auto routes=tun["route-exclude-address"]; if (routes) { if (!routes.IsSequence()||routes.size()>64) return Result::fail(localized("TunPolicy","Invalid TUN exclusion list structure")); for (const auto& route:routes) settings.tunExcludeRoutes.append(QString::fromStdString(route.as<std::string>())); }
        const auto dns=tun["dns-hijack"]; if (dns) { if (!dns.IsSequence()||dns.size()>1||(dns.size()==1&&dns[0].as<std::string>()!="any:53")) return Result::fail(localized("TunPolicy","TUN DNS interception supports any:53 or disabled only")); settings.tunDnsHijack=dns.size()==1; }
        if (!validTunOptions(settings)) return Result::fail(localized("TunPolicy","Invalid TUN network stack"));
        settings.mixedPort=node["mixed-port"].as<int>(0); settings.logLevel=QString::fromStdString(node["log-level"].as<std::string>("warning"));
        const auto endpoint=QString::fromStdString(node["external-controller"].as<std::string>(""));
        static const QRegularExpression loopback("^127\\.0\\.0\\.1:([0-9]{4,5})$"); const auto match=loopback.match(endpoint);
        if (!match.hasMatch()) return Result::fail(localized("TunPolicy","The TUN control API must listen on loopback only"));
        const auto secret=QString::fromStdString(node["secret"].as<std::string>(""));
        if (secret.size()!=64||!QRegularExpression("^[a-f0-9]{64}$").match(secret).hasMatch()) return Result::fail(localized("TunPolicy","Invalid TUN control credential format"));
        YAML::Node saved(YAML::NodeType::Map);
        for (auto kind:{"proxy-providers","rule-providers"}) if (node[kind]) {
            if (!node[kind].IsMap()||node[kind].size()>256) return Result::fail(localized("TunPolicy","Invalid TUN provider structure"));
            saved[kind]=YAML::Clone(node[kind]);
            for (auto entry:node[kind]) {
                auto p=entry.second; const auto type=p["type"].as<std::string>("");
                if (type=="file") {
                    const auto path=QString::fromStdString(p["path"].as<std::string>(""));
                    if (!path.startsWith("providers/")||!validTunFile(path)||p["url"]) return Result::fail(localized("TunPolicy","The TUN provider path is not a frozen snapshot"));
                    files.append(path); p["type"]="inline"; p.remove("path"); p["payload"]=YAML::Node(YAML::NodeType::Sequence);
                } else if (type!="inline") return Result::fail(localized("TunPolicy","TUN providers require an offline snapshot first"));
            }
        }
        const auto built=ConfigBuilder::build(QByteArray::fromStdString(YAML::Dump(node)),settings,match.captured(1).toInt(),secret);
        if (!built.result.ok) return Result::fail(localized("TunPolicy","The TUN snapshot does not meet the managed configuration contract"));
        auto safe=YAML::Load(built.yaml.toStdString());
        // Retain only whitelisted provider fields, never arbitrary file URLs/paths.
        for (auto kind:{"proxy-providers","rule-providers"}) if (saved[kind]) for (auto entry:saved[kind]) {
            auto p=entry.second; const auto name=entry.first.as<std::string>();
            if (p["type"].as<std::string>("")!="file") continue;
            auto target=safe[kind][name]; target["type"]="file"; target["path"]=p["path"].as<std::string>(); target.remove("payload");
        }
        safe["geo-auto-update"]=false;
        output=QByteArray::fromStdString(YAML::Dump(safe)); files.removeDuplicates(); return {};
    } catch (...) { return Result::fail(localized("TunPolicy","Could not parse the TUN configuration; raw content was not logged")); }
}
}
