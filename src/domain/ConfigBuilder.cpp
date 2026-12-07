#include "domain/LocalizedText.h"
// CONTRACT owner=domain layer=domain
// invariant: one bounded source transformation owns reference validation and local listener policy
// forbidden: performing I/O or exposing raw configuration and credentials in errors
// lifecycle: worker-owned pure transformation leaves original source unchanged
// tests: engine, tun_tests
// spec: docs/architecture.md
#include "domain/ConfigBuilder.h"
#include "domain/RuleDraft.h"
#include "domain/ProviderEdits.h"
#include "domain/MrsSnapshot.h"
#include "domain/ProxyEdits.h"
#include "domain/TunOptions.h"
#include <yaml-cpp/yaml.h>
#include <QSet>
#include <QUrl>
#include <QCryptographicHash>
#include <QJsonArray>
#include <QStringDecoder>
#include <QRegularExpression>

namespace banapig {
namespace {
struct CompatibilityError {Result result;};
struct FormatError {LocalizedText reason;};
[[noreturn]] void invalid(LocalizedText reason){throw FormatError{std::move(reason)};}
[[noreturn]] void reject(const QString& code,const QString& path,LocalizedText reason,LocalizedText suggestion) {
    auto result=Result::fail(localized("ConfigBuilder","%1: %2. %3").arg(path).arg(reason).arg(suggestion));
    result.data={{"code",code},{"path",path},{"reason",reason.render()},{"suggestion",suggestion.render()}};
    throw CompatibilityError{std::move(result)};
}
QString fieldKey(const std::string& key) {
    const auto text = QString::fromStdString(key);
    static const QRegularExpression safe("^[a-z][a-z0-9-]{0,47}$");
    return safe.match(text).hasMatch() ? text : QString("<unrecognized-field>");
}
void checkProxy(const YAML::Node& proxy, const QString& path = "proxies[]") {
    if (!proxy.IsMap()) reject("PROXY_SHAPE", path, localized("ConfigBuilder","A node must be a mapping"), localized("ConfigBuilder","Use a complete mihomo YAML node definition"));
    const auto type = QString::fromStdString(proxy["type"].as<std::string>(""));
    static const QSet<QString> protocols{"ss","ssr","vmess","vless","trojan","http","socks5","snell","hysteria","hysteria2","tuic","wireguard","ssh","mieru","anytls","direct","reject","dns"};
    if (!protocols.contains(type)) reject("PROXY_PROTOCOL", path + ".type", localized("ConfigBuilder","The node protocol is outside the verified set"), localized("ConfigBuilder","Use a supported protocol, or remove this node and import again"));
    for (const auto& field : proxy) {
        const auto key = QString::fromStdString(field.first.as<std::string>());
        if (key.endsWith("-file") || key == "listeners" || key == "mapped-listeners") reject("PROXY_EXTERNAL_FILE", path + '.' + fieldKey(key.toStdString()), localized("ConfigBuilder","The node references an external file or listener"), localized("ConfigBuilder","Use a node configuration without external file dependencies"));
        if ((key == "private-key" || key == "certificate" || key == "ca") && field.second.IsScalar()) {
            const auto value = QString::fromStdString(field.second.Scalar());
            if (value.startsWith('/') || value.startsWith("./") || value.startsWith("../") || (value.size() > 2 && value[1] == ':'))
                reject("PROXY_CERTIFICATE_PATH", path + '.' + key, localized("ConfigBuilder","A certificate or key uses an external path"), localized("ConfigBuilder","Use a supported inline certificate or key"));
        }
    }
}
void visit(const YAML::Node& node, int depth, int& count, QStringList& secrets) {
    if (depth > 48 || ++count > 30000) invalid(localized("ConfigBuilder","YAML depth/alias/size limit exceeded"));
    const auto tag = node.Tag();
    if (!tag.empty() && tag != "?" && tag != "!" && !tag.starts_with("tag:yaml.org,2002:")) invalid(localized("ConfigBuilder","Custom YAML tags unsupported"));
    if (node.IsMap()) {
        QSet<QString> keys;
        for (const auto& item : node) {
            if (!item.first.IsScalar()) invalid(localized("ConfigBuilder","YAML keys must be strings"));
            const auto key = QString::fromStdString(item.first.Scalar());
            if (key == "<<") invalid(localized("ConfigBuilder","YAML merge keys unsupported; expand before import"));
            if (keys.contains(key)) invalid(localized("ConfigBuilder","Duplicate YAML key"));
            keys.insert(key);
            if (QStringList{"password","passwd","secret","token","uuid","private-key","api-key","authorization","private-key-passphrase","psk","pre-shared-key","auth-str"}.contains(key.toLower()) && item.second.IsScalar())
                secrets.append(QString::fromStdString(item.second.Scalar()));
            if (item.second.IsScalar() && (item.second.Scalar().starts_with("https://") || item.second.Scalar().starts_with("http://"))) secrets.append(QString::fromStdString(item.second.Scalar()));
            visit(item.second, depth + 1, count, secrets);
        }
    } else if (node.IsSequence()) for (const auto& item : node) visit(item, depth + 1, count, secrets);
}
}
BuiltConfig ConfigBuilder::build(const QByteArray& source, const Settings& settings, int apiPort, const QString& secret, const QStringList& customRules, const QStringList& appendRules, const QStringList& disabledRules) {
    Profile profile; profile.customRules=customRules; profile.appendRules=appendRules; profile.disabledRules=disabledRules;
    return buildProfile(source,settings,apiPort,secret,profile);
}
BuiltConfig ConfigBuilder::buildProfile(const QByteArray& source, const Settings& settings, int apiPort, const QString& secret, const Profile& profile) {
    const auto& customRules=profile.customRules; const auto& appendRules=profile.appendRules; const auto& disabledRules=profile.disabledRules;
    BuiltConfig result;
    if (source.isEmpty() || source.size() > 8 * 1024 * 1024 || source.contains('\0')) { result.result = Result::fail(localized("ConfigBuilder","YAML is empty, exceeds 8 MiB or contains NUL")); return result; }
    QStringDecoder sourceDecoder(QStringDecoder::Utf8); (void)sourceDecoder(source);
    if (sourceDecoder.hasError()) { result.result = Result::fail(localized("ConfigBuilder","YAML must be UTF-8 text")); return result; }
    if (settings.mixedPort < 1024 || settings.mixedPort > 65535 || apiPort < 1024 || apiPort > 65535 || apiPort == settings.mixedPort || secret.size() < 32) {
        result.result = Result::fail(localized("ConfigBuilder","Invalid managed ports or secret")); return result;
    }
    try {
        auto documents = YAML::LoadAll(std::string(source.constData(), source.size()));
        if (documents.size() != 1 || !documents.front().IsMap()) invalid(localized("ConfigBuilder","Exactly one YAML mapping required"));
        auto config = documents.front(); int count = 0; visit(config, 0, count, result.secrets);
        if (profile.dnsOverrideEnabled) {
            if (profile.dnsOverride.isEmpty() || profile.dnsOverride.toUtf8().size()>64*1024 || profile.dnsOverride.contains(QChar::Null)) reject("DNS_OVERRIDE_SIZE","dns_override",localized("ConfigBuilder","The DNS override is empty or exceeds 64 KiB"),localized("ConfigBuilder","Enter DNS fields to override, or disable the override"));
            const auto documents=YAML::LoadAll(profile.dnsOverride.toStdString()); if (documents.size()!=1 || !documents[0].IsMap()) reject("DNS_OVERRIDE_SHAPE","dns_override",localized("ConfigBuilder","The DNS override must be a field mapping"),localized("ConfigBuilder","Enter fields such as nameserver directly, without a surrounding dns mapping"));
            const auto overlay=documents[0]; visit(overlay,0,count,result.secrets);
            static const QSet<QString> keys{"enable","prefer-h3","ipv6","ipv6-timeout","use-hosts","use-system-hosts","respect-rules","nameserver","fallback","fallback-filter","fallback-lazy-query","enhanced-mode","fake-ip-range","fake-ip-range6","fake-ip-filter","fake-ip-filter-mode","fake-ip-ttl","default-nameserver","cache-algorithm","cache-max-size","nameserver-policy","proxy-server-nameserver","proxy-server-nameserver-policy","direct-nameserver","direct-nameserver-follow-policy"};
            if (config["dns"] && !config["dns"].IsMap()) reject("DNS_SHAPE","dns",localized("ConfigBuilder","Source DNS must be a field mapping"),localized("ConfigBuilder","Check the dns field in the source configuration"));
            if (!config["dns"]) config["dns"]=YAML::Node(YAML::NodeType::Map);
            auto dns=config["dns"]; QJsonArray replaced;
            for (const auto& entry : overlay) {
                const auto key=QString::fromStdString(entry.first.as<std::string>());
                if (!keys.contains(key)) reject("DNS_OVERRIDE_FIELD","dns_override."+fieldKey(key.toStdString()),localized("ConfigBuilder","The DNS override field is not supported"),localized("ConfigBuilder","Override only supported DNS behavior, upstreams or policies; do not add listeners or change system DNS"));
                const auto name=key.toStdString();
                if ((key=="nameserver-policy" || key=="proxy-server-nameserver-policy") && entry.second.IsMap() && dns[name] && dns[name].IsMap()) { for (const auto& policy : entry.second) dns[name][policy.first.as<std::string>()]=YAML::Clone(policy.second); }
                else dns[name]=YAML::Clone(entry.second);
                replaced.append(key);
            }
            result.result.data["dns_override_fields"]=replaced;
        }
        const auto edited=applyProxyEdits(config,profile.proxyEdits); if (!edited.ok) { result.result=edited; return result; }
        const auto providerEdits=applyRuleProviderEdits(config,profile.ruleProviderEdits); if (!providerEdits.ok) { result.result=providerEdits; return result; }
        if (!profile.proxyEdits.isEmpty()||!profile.ruleProviderEdits.isEmpty()) { count=0; visit(config,0,count,result.secrets); }
        const auto nodes = config["proxies"];
        if (nodes && !nodes.IsSequence()) invalid(localized("ConfigBuilder","Proxies must be a sequence"));
        if (nodes) { int index = 0; for (const auto& proxy : nodes) checkProxy(proxy, QString("proxies[%1]").arg(index++)); }
        if (customRules.size() + appendRules.size() > 256 || disabledRules.size() > 256) reject("RULE_LIMIT", "rules", localized("ConfigBuilder","Custom or disabled rules exceed the limit"), localized("ConfigBuilder","Use at most 256 prepend and append rules in total, and 256 disabled rules"));
        if (config["rules"] && !config["rules"].IsSequence()) reject("RULE_SHAPE", "rules", localized("ConfigBuilder","Source rules must be a list"), localized("ConfigBuilder","Use a YAML list with one rule per item"));
        if (!customRules.isEmpty() || !appendRules.isEmpty() || !disabledRules.isEmpty()) {
            QSet<QString> targets{"DIRECT", "REJECT", "REJECT-DROP", "PASS", "COMPATIBLE", "GLOBAL"};
            for (const auto* key : {"proxies", "proxy-groups"}) if (config[key] && config[key].IsSequence()) for (const auto& entry : config[key]) if (entry["name"]) targets.insert(QString::fromStdString(entry["name"].as<std::string>()));
            QSet<QString> providers; if (config["rule-providers"]&&config["rule-providers"].IsMap()) for (const auto& entry:config["rule-providers"]) providers.insert(QString::fromStdString(entry.first.as<std::string>()));
            YAML::Node merged(YAML::NodeType::Sequence);
            const auto addRules=[&](const QStringList& rules,const QString& location) { const auto checked=RuleDraft::check(rules,targets,providers,true,location); if (!checked.ok) {auto failure=checked;failure.data.remove("row");failure.data.remove("column");throw CompatibilityError{std::move(failure)};} for (const auto& rule:rules) merged.push_back(rule.trimmed().toStdString()); };
            addRules(customRules,"custom_rules");
            for (const auto& rule : disabledRules) if (rule.isEmpty() || rule.size() > 1024 || rule.contains('\n') || rule.contains('\r')) reject("DISABLED_RULE", "disabled_rules", localized("ConfigBuilder","Invalid disabled rule format"), localized("ConfigBuilder","Use a complete rule from the source list, up to 1024 characters"));
            if (config["rules"]) for (const auto& rule : config["rules"]) {
                if (!rule.IsScalar()) reject("RULE_SHAPE", "rules", localized("ConfigBuilder","Source rules must be strings"), localized("ConfigBuilder","Enter one rule per item"));
                if (!disabledRules.contains(QString::fromStdString(rule.as<std::string>()))) merged.push_back(rule);
            }
            addRules(appendRules,"append_rules");
            config["rules"] = merged;
        }
        const auto preferences = config["profile"];
        result.result.data["remember_selections"] = !preferences || !preferences["store-selected"] || preferences["store-selected"].as<bool>();
        static const QSet<QString> supported{
            "port","socks-port","redir-port","tproxy-port","mixed-port","allow-lan","bind-address","lan-allowed-ips","lan-disallowed-ips",
            "authentication","skip-auth-prefixes","mode","log-level","ipv6","external-controller","external-controller-tls",
            "external-controller-unix","external-controller-pipe","external-controller-cors","external-controller-routing-mark",
            "external-ui","external-ui-url","external-ui-name","external-doh-server","secret","tun","listeners","tunnels",
            "ss-config","vmess-config","tuic-server","iptables","dns","hosts","proxies","proxy-groups","proxy-providers","rule-providers",
            "rules","sub-rules","sniffer","profile","unified-delay","tcp-concurrent","find-process-mode","keep-alive-idle","keep-alive-interval",
            "disable-keep-alive","tcp-half-close-timeout","geodata-mode","geodata-loader","geo-auto-update","geo-update-interval","geox-url","geosite-matcher",
            "global-client-fingerprint","global-ua","etag-support","experimental","routing-mark","interface-name","ntp"};
        for (const auto& item : config) {
            if (!supported.contains(QString::fromStdString(item.first.Scalar()))) reject("UNSUPPORTED_FIELD", fieldKey(item.first.Scalar()), localized("ConfigBuilder","The top-level field has not been verified for compatibility"), localized("ConfigBuilder","Check the field spelling; remove it or use a configuration without this capability"));
        }
        auto halfClose = config["tcp-half-close-timeout"];
        if (!halfClose) { config["tcp-half-close-timeout"] = YAML::Node(YAML::NodeType::Map); halfClose = config["tcp-half-close-timeout"]; }
        if (!halfClose.IsMap()) reject("HALFCLOSE_SHAPE", "tcp-half-close-timeout", localized("ConfigBuilder","Half-close cleanup settings must be a mapping"), localized("ConfigBuilder","Use whole seconds for client/server; 0 disables that direction"));
        static const QRegularExpression seconds("^(0|[1-9][0-9]{0,9})$");
        for (const auto& entry : halfClose) {
            const auto key=entry.first.Scalar();
            if (key!="client"&&key!="server") reject("HALFCLOSE_FIELD", "tcp-half-close-timeout", localized("ConfigBuilder","Unsupported half-close cleanup field"), localized("ConfigBuilder","Only client and server are supported"));
            if (!entry.second.IsScalar() || !seconds.match(QString::fromStdString(entry.second.Scalar())).hasMatch() || entry.second.as<qulonglong>()>9223372036ULL)
                reject("HALFCLOSE_VALUE", "tcp-half-close-timeout."+QString::fromStdString(key), localized("ConfigBuilder","Invalid half-close cleanup seconds"), localized("ConfigBuilder","Use a decimal integer from 0 to 9223372036; 0 disables that direction"));
        }
        if (!halfClose["client"]) halfClose["client"] = 300;
        if (!halfClose["server"]) halfClose["server"] = 30;
        const char* blocked[] = {"listeners","tunnels","ss-config","vmess-config","tuic-server","iptables","external-ui","external-ui-url","external-doh-server"};
        for (const char* key : blocked) {
            const auto node = config[key];
            if (node && !node.IsNull() && ((node.IsScalar() && !node.Scalar().empty()) || (node.IsMap() && node.size()) || (node.IsSequence() && node.size())))
                reject("ADDITIONAL_LISTENER", key, localized("ConfigBuilder","The configuration requests an additional listener or service"), localized("ConfigBuilder","Remove this field; Banapig manages only the local mixed proxy and private control API"));
            config.remove(key);
        }
        QJsonArray managed;
        for (const auto* key : {"mixed-port", "port", "socks-port", "redir-port", "tproxy-port", "allow-lan", "bind-address", "external-controller", "secret", "tun", "log-level", "external-controller-tls", "external-controller-unix", "external-controller-pipe", "external-controller-cors", "external-controller-routing-mark", "external-ui-name", "authentication", "skip-auth-prefixes", "lan-allowed-ips", "lan-disallowed-ips"}) if (config[key]) managed.append(QString::fromLatin1(key));
        if (settings.ipv6Mode != "source" && config["ipv6"]) managed.append("ipv6");
        if (settings.unifiedDelayMode != "source" && config["unified-delay"]) managed.append("unified-delay");
        if (settings.tunEnabled&&config["geo-auto-update"]) managed.append("geo-auto-update");
        result.result.data["managed_fields"] = managed;
        for (const char* key : {"external-controller-tls","external-controller-unix","external-controller-pipe","external-controller-cors",
            "external-controller-routing-mark","external-ui-name","authentication","skip-auth-prefixes","lan-allowed-ips","lan-disallowed-ips"}) config.remove(key);
        for (const char* key : {"port","socks-port","redir-port","tproxy-port"}) config[key] = 0;
        config["mixed-port"] = settings.mixedPort; config["allow-lan"] = false; config["bind-address"] = "127.0.0.1";
        config["external-controller"] = QString("127.0.0.1:%1").arg(apiPort).toStdString();
        config["secret"] = secret.toStdString(); config["tun"] = YAML::Node(YAML::NodeType::Map); config["tun"]["enable"] = false;
        if (!validTunOptions(settings)) invalid(localized("ConfigBuilder","Invalid TUN stack"));
        if (settings.tunEnabled) {
            config["geo-auto-update"]=false;
            auto tun=config["tun"]; tun["enable"]=true; tun["device"]="Banapig"; tun["stack"]=settings.tunStack.toStdString();
            tun["auto-route"]=true; tun["auto-detect-interface"]=true; tun["strict-route"]=settings.tunStrictRoute;
            tun["mtu"]=settings.tunMtu; tun["dns-hijack"]=YAML::Node(YAML::NodeType::Sequence); if (settings.tunDnsHijack) tun["dns-hijack"].push_back("any:53");
            if (!settings.tunExcludeRoutes.isEmpty()) { tun["route-exclude-address"]=YAML::Node(YAML::NodeType::Sequence); for (const auto& route:settings.tunExcludeRoutes) tun["route-exclude-address"].push_back(route.toStdString()); }
            if (!config["dns"]) config["dns"]=YAML::Node(YAML::NodeType::Map);
            config["dns"]["enable"]=true;
            if (!config["dns"]["enhanced-mode"]) config["dns"]["enhanced-mode"]="fake-ip";
            if (!config["dns"]["nameserver"]) { config["dns"]["nameserver"].push_back("https://1.1.1.1/dns-query"); config["dns"]["nameserver"].push_back("https://8.8.8.8/dns-query"); }
        }
        // strict only resolves processes for process rules; the connections view needs every local flow.
        if (config["find-process-mode"]) managed.append("find-process-mode");
        config["find-process-mode"] = "always";
        result.result.data["managed_fields"] = managed;
        config["log-level"] = settings.logLevel.toStdString();
        if (settings.ipv6Mode!="source") config["ipv6"]=settings.ipv6Mode=="enabled";
        if (settings.tunEnabled&&config["ipv6"]&&config["ipv6"].as<bool>(false)) config["tun"]["inet6-address"].push_back("fdfe:dcba:9876::1/126");
        if (settings.unifiedDelayMode!="source") config["unified-delay"]=settings.unifiedDelayMode=="enabled";
        auto dns = config["dns"];
        // 应用自己管理 DNS 监听：移除订阅里的 dns.listen，保留上游与策略，并在兼容性报告里注明。
    if (dns && dns.IsMap() && dns["listen"] && !dns["listen"].as<std::string>("").empty()) {
        dns.remove("listen");
        managed.append("dns.listen");
        result.result.data["managed_fields"] = managed;
    }
        QJsonArray downloads, summaries;
        for (const char* kind : {"proxy-providers","rule-providers"}) {
            auto providers = config[kind];
            if (providers && !providers.IsMap()) reject("PROVIDER_SHAPE", kind, localized("ConfigBuilder","A provider must be a mapping"), localized("ConfigBuilder","Map provider names to objects"));
            if (!providers) continue;
            int providerIndex = 0;
            for (const auto& item : providers) {
                if (summaries.size() >= 256) reject("PROVIDER_LIMIT", "providers", localized("ConfigBuilder","More than 256 providers"), localized("ConfigBuilder","Split the subscription and import again"));
                const auto path = QString("%1[%2]").arg(kind).arg(providerIndex++);
                auto provider = item.second;
                if (!provider.IsMap()) reject("PROVIDER_SHAPE", path, localized("ConfigBuilder","A provider must be a mapping"), localized("ConfigBuilder","Check the provider YAML format"));
                const auto type = provider["type"].as<std::string>("");
                QJsonObject summary{{"kind", kind}, {"name", QString::fromStdString(item.first.as<std::string>())}, {"type", QString::fromStdString(type)}};
                if (QString::fromLatin1(kind)=="rule-providers") summary["behavior"]=QString::fromStdString(provider["behavior"].as<std::string>(""));
                if (type == "file") reject("PROVIDER_LOCAL_FILE", path + ".type", localized("ConfigBuilder","External provider files specified by the configuration are not read"), localized("ConfigBuilder","Use inline payload or HTTPS providers to create rollback snapshots"));
                if (type == "http") {
                    const QUrl url(QString::fromStdString(provider["url"].as<std::string>("")));
                    if (!url.isValid() || url.scheme() != "https" || url.host().isEmpty() || !url.userInfo().isEmpty() || url.hasFragment()) reject("PROVIDER_URL", path + ".url", localized("ConfigBuilder","A provider requires an HTTPS URL without user credentials or fragments"), localized("ConfigBuilder","Use a valid HTTPS download URL; authentication parameters are omitted from reports"));
                    result.remoteUrls.append(url.toString());
                    summary["id"]=providerSnapshotId(QString::fromLatin1(kind),summary.value("name").toString()); summary["source_host"]=url.host();
                    provider["path"]=summary.value("id").toString().toStdString();
                    if (provider["proxy"] && !provider["proxy"].as<std::string>("").empty()) reject("PROVIDER_PROXY", path + ".proxy", localized("ConfigBuilder","Provider-specific proxy downloads are not supported"), localized("ConfigBuilder","Remove proxy and choose direct or local proxy in provider Downloads and updates; arbitrary individual nodes are not supported"));
                    if (provider["header"] && !provider["header"].IsNull()) reject("PROVIDER_HEADER",path+".header",localized("ConfigBuilder","Custom provider request headers are not supported"),localized("ConfigBuilder","Remove this field; set the user agent in provider download settings and use a supplier-signed HTTPS URL for other authentication"));
                    const auto format = QString::fromStdString(provider["format"].as<std::string>("yaml"));
                    if (!QStringList{"yaml","text","mrs"}.contains(format)) reject("PROVIDER_FORMAT", path + ".format", localized("ConfigBuilder","Unsupported provider format"), localized("ConfigBuilder","Use yaml/text/mrs for rules, and yaml for proxy providers"));
                    if (format=="mrs" && !QStringList{"domain","ipcidr"}.contains(summary.value("behavior").toString())) reject("MRS_BEHAVIOR",path+".behavior",localized("ConfigBuilder","MRS supports only domain/ipcidr behavior"),localized("ConfigBuilder","Use yaml or text for classical rules"));
                    if (QString::fromLatin1(kind) == "proxy-providers" && format != "yaml") reject("PROXY_PROVIDER_FORMAT", path + ".format", localized("ConfigBuilder","Proxy providers require YAML format"), localized("ConfigBuilder","Use a YAML source containing a proxies list"));
                    summary["format"] = format;
                    downloads.append(QJsonObject{{"kind", kind}, {"name", summary.value("name")}, {"url", url.toString(QUrl::FullyEncoded)}, {"format", format}, {"behavior",summary.value("behavior")}, {"path", summary.value("id")}});
                    provider["type"] = "file"; provider.remove("url"); provider.remove("interval"); provider.remove("proxy");
                } else if (type == "inline") {
                    summary["id"] = QString::fromLatin1(kind) + ":inline:" + QString::number(providerIndex - 1);
                    summary["count"] = int(provider["payload"] ? provider["payload"].size() : 0);
                    if (QString::fromLatin1(kind) == "proxy-providers") {
                        auto payload = provider["payload"];
                        if (!payload || !payload.IsSequence()) invalid(localized("ConfigBuilder","Inline proxy provider requires payload sequence"));
                        for (const auto& proxy : payload) checkProxy(proxy);
                    }
                } else invalid(localized("ConfigBuilder","Unsupported provider type"));
                summaries.append(summary);
            }
        }
        YAML::Emitter emitter; emitter << config;
        if (!emitter.good()) invalid(localized("ConfigBuilder","YAML serialization failed"));
        result.yaml = QByteArray(emitter.c_str(), static_cast<int>(emitter.size())); result.secrets.append(secret);
        result.result.data["providers"] = downloads;
        result.result.data["provider_summary"] = summaries;
        result.result.data["rule_count"] = config["rules"] && config["rules"].IsSequence() ? int(config["rules"].size()) : -1;
        result.secrets.removeDuplicates();
    } catch (const CompatibilityError& error) {
        result.result=error.result;result.yaml.clear();
    } catch (const YAML::Exception& error) {
        const int line = error.mark.line >= 0 ? error.mark.line + 1 : 0;
        const int column = error.mark.column >= 0 ? error.mark.column + 1 : 0;
        result.result = Result::fail(localized("ConfigBuilder","YAML syntax or field type error%1; check indentation and types. Raw content was not logged").arg(line ? localized("ConfigBuilder"," (line %1, column %2)").arg(line).arg(column) : LocalizedText{}));
        result.result.data = {{"code", "YAML_SYNTAX"}, {"line", line}, {"column", column}}; result.yaml.clear();
    } catch (const FormatError& error) {
        result.result=Result::fail(localized("ConfigBuilder","Incompatible configuration or format error: %1").arg(error.reason));result.yaml.clear();
    } catch (const std::exception& error) {
        // Parser diagnostics can contain an entire secret-bearing input line.
        result.result = Result::fail(localized("ConfigBuilder","Incompatible configuration or format error: %1").arg(QString::fromUtf8(error.what()).section('\n', 0, 0).left(180)));
        result.yaml.clear();
    }
    return result;
}
BuiltConfig ConfigBuilder::checkProvider(const QByteArray& payload, const QString& kind, const QString& format, const QString& behavior) {
    BuiltConfig result;
    if (format=="mrs") { result.result=kind=="rule-providers"?inspectMrs(payload,behavior):Result::fail(localized("ConfigBuilder","Proxy providers cannot use MRS")); if (result.result.ok) result.yaml=payload; return result; }
    if (payload.isEmpty() || payload.size() > 8 * 1024 * 1024 || payload.contains('\0')) { result.result = Result::fail(localized("ConfigBuilder","Unsupported provider size or encoding")); return result; }
    QStringDecoder decoder(QStringDecoder::Utf8); decoder(payload);
    if (decoder.hasError()) { result.result = Result::fail(localized("ConfigBuilder","Providers must be UTF-8 text")); return result; }
    try {
        if (kind == "proxy-providers" || format == "yaml") {
            auto docs = YAML::LoadAll(payload.toStdString()); if (docs.size() != 1 || !docs[0].IsMap()) invalid(localized("ConfigBuilder","Provider requires one mapping"));
            int count = 0; visit(docs[0], 0, count, result.secrets);
            const auto entries = docs[0][kind == "proxy-providers" ? "proxies" : "payload"];
            if (!entries || !entries.IsSequence()) invalid(localized("ConfigBuilder","Provider payload sequence missing"));
            for (const auto& entry : entries) {
                if (kind == "proxy-providers") checkProxy(entry);
                else if (!entry.IsScalar()) invalid(localized("ConfigBuilder","Rule provider entries must be strings"));
            }
        }
        result.yaml = payload;
    } catch (const YAML::Exception&) { result.result = Result::fail(localized("ConfigBuilder","Provider YAML syntax or field error")); }
      catch (const CompatibilityError& error) {result.result=error.result;result.result.data.remove("reason");result.result.data.remove("suggestion");}
      catch (const FormatError& error) {result.result=Result::fail(error.reason);}
      catch (const std::exception& error) { result.result = Result::fail(QString::fromUtf8(error.what())); }
    return result;
}
}
