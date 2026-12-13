#include <QCoreApplication>
// CONTRACT owner=domain layer=domain
// invariant: settings and profile formats preserve source, candidate, active and last-good identities
// forbidden: persisting plaintext serialized secrets outside protected storage or inventing missing readiness
// lifecycle: pure versioned conversion; storage owns encryption and atomic publication
// tests: engine, backup_tests, translation_tests
// spec: docs/architecture.md
#include <QHostAddress>
#include "Types.h"
#include "LocalizedText.h"
#include "domain/ConnectionColumns.h"
#include "domain/ConnectionViewPrefs.h"
#include <QFileInfo>
#include <QRegularExpression>
#include <QUuid>
#include <QJsonArray>
#include <QJsonDocument>
#include <QUrl>
#include <QSet>

namespace banapig {
struct Result::Message { LocalizedText source;QString snapshot;bool isNotice=false; };
Result Result::fail(LocalizedText source) {
    Result result;result.ok=false;result.error=source.render();
    result.message=std::make_shared<const Message>(Message{std::move(source),result.error});return result;
}
LocalizedText Result::errorMessage() const {
    // Replacing the rendered error (including sanitization) invalidates its original source.
    return message&&!message->isNotice&&message->snapshot==error?message->source:LocalizedText::literal(error);
}
Result Result::notice(const QString& text) {
    Result result;result.data.insert("notice",text);return result;
}
Result Result::notice(LocalizedText source) {
    auto result=notice(source.render());
    result.message=std::make_shared<const Message>(Message{std::move(source),result.data.value("notice").toString(),true});return result;
}
LocalizedText Result::messageText() const {
    if(!ok)return errorMessage();
    const auto text=data.value("notice").toString();
    return message&&message->isNotice&&message->snapshot==text?message->source:LocalizedText::literal(text);
}

bool DownloadPolicy::valid() const {
    if (!QStringList{"auto", "direct", "core", "system", "custom"}.contains(route) || timeoutSeconds < 5 || timeoutSeconds > 120 || userAgent.size() > 256) return false;
    for (const auto ch : userAgent) if (ch.unicode() < 32 || ch.unicode() > 126) return false;
    if (route == "custom") {
        QHostAddress address;
        if (!address.setAddress(proxyHost) || proxyPort < 1 || proxyPort > 65535) return false;
    }
    return true;
}
QJsonObject DownloadPolicy::toJson() const {
    QJsonObject object{{"route", route}, {"user_agent", userAgent}, {"timeout_seconds", timeoutSeconds}};
    if (route == "custom") { object["proxy_host"] = proxyHost; object["proxy_port"] = proxyPort; }
    return object;
}
DownloadPolicy DownloadPolicy::fromJson(const QJsonObject& object) {
    DownloadPolicy policy; policy.route = object.value("route").toString("direct"); policy.userAgent = object.value("user_agent").toString();
    policy.proxyHost = object.value("proxy_host").toString("127.0.0.1");
    policy.proxyPort = object.value("proxy_port").toInt(0);
    policy.timeoutSeconds = object.value("timeout_seconds").toInt(30); return policy;
}
QJsonObject CoreHistoryEntry::toJson() const {
    return {{"sha256",sha256},{"version",version},{"path",path},{"source",source},{"recorded_at",recordedAt},{"bytes",double(bytes)}};
}
CoreHistoryEntry CoreHistoryEntry::fromJson(const QJsonObject& o) {
    CoreHistoryEntry e; e.sha256=o.value("sha256").toString(); e.version=o.value("version").toString(); e.path=o.value("path").toString();
    e.source=o.value("source").toString(); e.recordedAt=o.value("recorded_at").toString(); e.bytes=o.value("bytes").toInteger(0); return e;
}
QStringList CoreHistoryEntry::sources() { return {"local","official","rollback","bundled"}; }
bool CoreHistoryEntry::valid(const QStringList& allowedSources) const {
    static const QRegularExpression digest("^[a-f0-9]{64}$");
    const auto ordinary=[](const QString& text, int limit) { return !text.isEmpty()&&text.size()<=limit&&!text.contains(QChar::Null)&&!text.contains('\n')&&!text.contains('\r'); };
    return digest.match(sha256).hasMatch() && ordinary(version,128) && ordinary(path,4096) && allowedSources.contains(source) && ordinary(recordedAt,32) && bytes>0;
}
QJsonObject Settings::toJson() const {
    QJsonArray history; for (const auto& entry:coreHistory) history.append(entry.toJson());
    return {{"schema_version", 2}, {"auto_start", autoStart}, {"silent_start", silentStart},
        {"start_core_on_launch", startCore}, {"restore_proxy_on_launch", restoreProxy},
        {"desired_proxy_enabled", desiredProxy}, {"lightweight_mode", lightweight}, {"tun_enabled",tunEnabled},{"tun_stack",tunStack},{"tun_strict_route",tunStrictRoute},{"tun_mtu",tunMtu},{"tun_dns_hijack",tunDnsHijack},{"tun_exclude_routes",QJsonArray::fromStringList(tunExcludeRoutes)}, {"mixed_port", mixedPort}, {"log_level", logLevel},
        {"startup_route", startupRoute},
        {"selected_wireguard_profile_id",selectedWireGuardProfile}, {"active_profile_id", activeProfile}, {"core_path", corePath}, {"previous_core_path",previousCorePath}, {"core_history",history}, {"test_url", testUrl}, {"startup_page",startupPage},
        {"tray_click",trayClick},{"ipv6_mode",ipv6Mode},{"unified_delay_mode",unifiedDelayMode},{"website_targets",websiteTargets},{"hotkeys",hotkeys},{"connection_view",connectionView},{"appearance",appearance},{"language",language},{"window_chrome",windowChrome},{"text_scale",textScale},{"ui_density",uiDensity},{"home_probe_seconds",homeProbeSeconds},{"proxy_bypass",proxyBypass},{"remote_backup",remoteBackup},{"local_backup",localBackup}};
}
Settings Settings::fromJson(const QJsonObject& o) {
    Settings s;
    s.autoStart = o.value("auto_start").toBool(); s.silentStart = o.value("silent_start").toBool(true);
    s.startCore = o.value("start_core_on_launch").toBool(true); s.restoreProxy = o.value("restore_proxy_on_launch").toBool(true);
    s.desiredProxy = o.value("desired_proxy_enabled").toBool(); s.mixedPort = o.value("mixed_port").toInt(17890);
    s.lightweight = o.value("lightweight_mode").toBool(true);
    s.tunEnabled=o.value("tun_enabled").toBool(false); s.tunStack=o.value("tun_stack").toString("mixed"); s.tunStrictRoute=o.value("tun_strict_route").toBool(false); s.tunMtu=o.value("tun_mtu").toInt(1500); s.tunDnsHijack=o.value("tun_dns_hijack").toBool(true); for (const auto& route:o.value("tun_exclude_routes").toArray()) s.tunExcludeRoutes.append(route.toString());
    if (s.mixedPort < 1024 || s.mixedPort > 65535) s.mixedPort = 17890;
    s.logLevel = o.value("log_level").toString("warning");
    if (!QStringList{"debug","info","warning","error","silent"}.contains(s.logLevel)) s.logLevel = "warning";
    s.selectedWireGuardProfile=o.value("selected_wireguard_profile_id").toString();
    s.activeProfile = o.value("active_profile_id").toString(); s.corePath = o.value("core_path").toString();
    s.previousCorePath=o.value("previous_core_path").toString();
    for (const auto& entry:o.value("core_history").toArray()) s.coreHistory.append(CoreHistoryEntry::fromJson(entry.toObject()));
    s.testUrl = o.value("test_url").toString(s.testUrl);
    s.startupPage=o.value("startup_page").toInt(0); s.startupRoute=o.value("startup_route").toString(); s.trayClick=o.value("tray_click").toString("show");
    s.ipv6Mode=o.value("ipv6_mode").toString("source"); s.unifiedDelayMode=o.value("unified_delay_mode").toString("source");
    s.websiteTargets = o.value("website_targets").toArray();
    s.hotkeys = o.value("hotkeys").toObject();
    s.connectionView=o.value("connection_view").toObject();
    s.appearance=o.value("appearance").toString("system"); s.textScale=o.value("text_scale").toInt(100);
    const auto density=o.value("ui_density").toInt();
    s.uiDensity=density>=-1&&density<=1?density:0;
    s.language=o.value("language").toString("system");if(!QStringList{"system","en","zh_CN"}.contains(s.language))s.language="system";
    s.windowChrome=o.value("window_chrome").toString("native");
    if (!QStringList{"native","integrated"}.contains(s.windowChrome)) s.windowChrome="native";
    // home_summary_mask 已随首页六卡一起删除（U08 H2）：旧状态文件里的这个键读入时忽略，
    // 新版本不再写出，也不做迁移。
    s.homeProbeSeconds=o.value("home_probe_seconds").toInt(0);
    s.proxyBypass=o.value("proxy_bypass").toString(s.proxyBypass);
    s.remoteBackup=o.value("remote_backup").toObject();
    s.localBackup=o.value("local_backup").toObject();
    return s;
}
QJsonObject Profile::toJson() const {
    return {{"id",id},{"name",name},{"source_type",sourceType},{"source",source},{"candidate",candidate},
        {"active",active},{"last_good",lastGood},{"updated",updated},{"selections",selections},{"remember_selections",rememberSelections},{"custom_rules",QJsonArray::fromStringList(customRules)},{"append_rules",QJsonArray::fromStringList(appendRules)},{"disabled_rules",QJsonArray::fromStringList(disabledRules)},
        {"auto_update",autoUpdate},{"update_interval_hours",updateIntervalHours},{"source_hash",sourceHash},{"dns_override",dnsOverride},{"dns_override_enabled",dnsOverrideEnabled},{"proxy_edits",proxyEdits},
        {"last_update_attempt",lastUpdateAttempt},{"update_error",updateError},{"subscription_info",subscriptionInfo},{"recent_selections",recentSelections},{"node_preferences",nodePreferences},{"rule_provider_edits",ruleProviderEdits},{"provider_policies",providerPolicies},{"download_policy",download.toJson()}};
}
Profile Profile::fromJson(const QJsonObject& o) {
    Profile p; p.id = o.value("id").toString(); p.name = o.value("name").toString(); p.sourceType = o.value("source_type").toString(); p.source = o.value("source").toString();
    p.candidate = o.value("candidate").toString(); p.active = o.value("active").toString(); p.lastGood = o.value("last_good").toString(); p.updated = o.value("updated").toString();
    p.selections = o.value("selections").toObject(); p.rememberSelections = o.value("remember_selections").toBool(true);
    for (const auto& value : o.value("custom_rules").toArray()) p.customRules.append(value.toString());
    for (const auto& value : o.value("append_rules").toArray()) p.appendRules.append(value.toString());
    for (const auto& value : o.value("disabled_rules").toArray()) p.disabledRules.append(value.toString());
    p.dnsOverride = o.value("dns_override").toString(); p.dnsOverrideEnabled = o.value("dns_override_enabled").toBool();
    p.proxyEdits=o.value("proxy_edits").toObject();
    p.autoUpdate = o.value("auto_update").toBool(); p.updateIntervalHours = o.value("update_interval_hours").toInt(12);
    p.sourceHash = o.value("source_hash").toString(); p.lastUpdateAttempt = o.value("last_update_attempt").toString();
    p.updateError = o.value("update_error").toString(); p.subscriptionInfo = o.value("subscription_info").toObject();
    p.recentSelections = o.value("recent_selections").toArray();
    p.nodePreferences=o.value("node_preferences").toObject(); p.ruleProviderEdits=o.value("rule_provider_edits").toObject(); p.providerPolicies=o.value("provider_policies").toObject();
    p.download = DownloadPolicy::fromJson(o.value("download_policy").toObject());
    return p;
}
QString coreStateText(CoreState s) {
    switch(s) { case CoreState::Stopped: return QCoreApplication::translate("RuntimeState","Stopped"); case CoreState::Starting:return QCoreApplication::translate("RuntimeState","Starting");
    case CoreState::Running:return QCoreApplication::translate("RuntimeState","Running");case CoreState::Stopping:return QCoreApplication::translate("RuntimeState","Stopping");case CoreState::Failed:return QCoreApplication::translate("RuntimeState","Failed"); }
    return QCoreApplication::translate("RuntimeState","Unknown");
}
QString proxyStateText(ProxyState s) {
    switch(s) {case ProxyState::Disabled:return QCoreApplication::translate("RuntimeState","Off");case ProxyState::Owned:return QCoreApplication::translate("RuntimeState","Managed by Banapig");
    case ProxyState::External:return QCoreApplication::translate("RuntimeState","External proxy");case ProxyState::Unknown:return QCoreApplication::translate("RuntimeState","Unknown status");} return QCoreApplication::translate("RuntimeState","Unknown");
}
}
