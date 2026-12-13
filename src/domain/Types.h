// CONTRACT owner=domain layer=domain
// invariant: public persistent values preserve distinct version identities and explicit default policy
// forbidden: logging credential-bearing values or treating transient intent as observed state
// lifecycle: values cross documented boundaries; Controller and storage own effects
// tests: engine, domain_contract_tests, translation_tests
// spec: docs/architecture.md
#pragma once
#include <QJsonObject>
#include "LinkState.h"
#include <QJsonArray>
#include <QString>
#include <QVector>
#include <algorithm>
#include <iterator>
#include <memory>

namespace banapig {
class LocalizedText;
struct Result {
    struct Message;
    bool ok = true;
    QString error;
    QJsonObject data;
    std::shared_ptr<const Message> message=nullptr;
    static Result fail(const QString& message) { return {false, message, {}}; }
    static Result fail(LocalizedText source);
    static Result notice(const QString& text);
    static Result notice(LocalizedText source);
    LocalizedText errorMessage() const;
    LocalizedText messageText() const;
};
enum class CoreState { Stopped, Starting, Running, Stopping, Failed };
enum class ProxyState { Disabled, Owned, External, Unknown };
// 操作标识（界面分层设计 P4.1 / ADR 0046）：让 UI 知道一次结果属于哪个页面或对象。
// 只标注需要落到页面或对象上的操作；对话框内部自带 hint 的动作保持 Unspecified。
enum class OperationId : quint8 {
    Unspecified = 0,
    ProfileUpdate, ProfileActivate, ProfileBatch, ProfileImport,
    ConnectionClose, ConnectionCloseAll,
    ProxyToggle, TunToggle, ModeSwitch, MemberSelect,
    CoreStart, CoreStop, CoreUpdate, Backup, Restore, SettingsApply, RulesSave,
    // 对话框/页面的具名提交（P1 收口）。这些命令原先不带归属，对话框只能按
    // 「我是否在等待」认领广播，任何无关回执都会被误认成本次提交；逐命令声明后，
    // 提交方按同一 id 精确认领，Unspecified 回执不再触碰它们。
    TunSettings, TunServiceManage, TunServiceRepair, TunCleanupRetry,
    ProtocolSettings, GeoUpdate, GeoImport, DnsSave,
    ProviderPolicySave, WebsiteTargetsSave,
    LocalBackupConfig, RemoteBackupConfig, BackupExport,
    WireGuardDisconnect, SystemProxy, ConnectionViewSave, ProxyBypassSettings, HotkeysSettings, AppUpdatePreparation
};
struct DownloadPolicy {
    // route: auto（系统代理优先，无代理时直连）/ direct（直连）/ core（经应用内核）/ system（系统代理）/ custom（自定义代理端口）
    QString route = "direct", userAgent;
    QString proxyHost = "127.0.0.1";
    int proxyPort = 0;   // custom 时必填 1–65535
    int timeoutSeconds = 30;
    bool valid() const;
    QJsonObject toJson() const;
    static DownloadPolicy fromJson(const QJsonObject& object);
};
struct CoreHistoryEntry {
    QString sha256, version, path, source, recordedAt;
    qint64 bytes = 0;
    bool valid(const QStringList& allowedSources) const;
    static QStringList sources();
    QJsonObject toJson() const;
    static CoreHistoryEntry fromJson(const QJsonObject& object);
    bool operator==(const CoreHistoryEntry& other) const { return sha256==other.sha256&&version==other.version&&path==other.path&&source==other.source&&recordedAt==other.recordedAt&&bytes==other.bytes; }
};
// Bounded newest-first history; one entry per sha256, bundled core stays implicit.
inline QVector<CoreHistoryEntry> appendedCoreHistory(QVector<CoreHistoryEntry> history, const CoreHistoryEntry& entry) {
    history.erase(std::remove_if(history.begin(), history.end(), [&entry](const CoreHistoryEntry& existing) { return existing.sha256 == entry.sha256; }), history.end());
    history.prepend(entry);
    while (history.size() > 8) history.removeLast();
    return history;
}
struct Settings {
    bool autoStart = false;
    bool silentStart = true;
    bool startCore = true;
    bool restoreProxy = true;
    bool desiredProxy = false;
    bool lightweight = true;
    bool tunEnabled = false, tunStrictRoute = false;
    QString tunStack = "mixed";
    QStringList tunExcludeRoutes;
    int tunMtu = 1500;
    bool tunDnsHijack = true;
    int mixedPort = 17890;
    QString logLevel = "warning";
    QString testUrl = "https://www.gstatic.com/generate_204";
    int startupPage = 0;
    // 新写入用路由键；旧文件只有 startup_page 时按它回退。存储层只当不透明字符串。
    QString startupRoute;
    QString trayClick = "show", ipv6Mode = "source", unifiedDelayMode = "source";
    QString activeProfile;
    QString selectedWireGuardProfile;
    QString corePath;
    QString previousCorePath;
    QVector<CoreHistoryEntry> coreHistory;
    QJsonArray websiteTargets;
    QJsonObject hotkeys;
    QJsonObject connectionView;
    QString appearance="system";
    QString language="system";
    QString windowChrome="native"; // native or integrated; presentation only
    int textScale=100;
    int uiDensity=0;
    int homeProbeSeconds=0;
    QString proxyBypass="localhost;127.*;[::1];<local>";
    QJsonObject remoteBackup;
    QJsonObject localBackup;
    QJsonObject toJson() const;
    static Settings fromJson(const QJsonObject& object);
    bool operator==(const Settings& other) const = default;
};
struct Profile {
    QString id, name, sourceType, source, candidate, active, lastGood, updated;
    QJsonObject selections;
    bool rememberSelections = true;
    QStringList customRules;
    QStringList appendRules, disabledRules;
    QString dnsOverride;
    bool dnsOverrideEnabled = false;
    QJsonObject proxyEdits;
    bool autoUpdate = false;
    int updateIntervalHours = 12;
    QString sourceHash, lastUpdateAttempt, updateError;
    QJsonObject subscriptionInfo;
    QJsonArray recentSelections;
    QJsonObject nodePreferences;
    QJsonObject ruleProviderEdits;
    QJsonObject providerPolicies;
    DownloadPolicy download;
    QJsonObject toJson() const;
    static Profile fromJson(const QJsonObject& object);
};
struct AppState {
    CoreState core = CoreState::Stopped;
    ProxyState proxy = ProxyState::Unknown;
    QString mode = "rule", coreVersion, activeProfile, lastError;
    QString appUpdateWarning;
    bool appUpdateConfirmationFailed = false;
    bool ready = false, busy = true, exiting = false, readOnly = false;
    bool autoStartKnown = false, autoStartEnabled = false, autoStartConflict = false;
    bool tunObserved = false;
    quint64 generation = 0;
    QString lastObservedMode;
    QStringList unconfirmedGroups;
};
QString coreStateText(CoreState state);
QString proxyStateText(ProxyState state);
}
// 信号签名进入 moc 元对象，QSignalSpy 与跨 TU 取用都要求它是已注册类型。
Q_DECLARE_METATYPE(banapig::OperationId)

Q_DECLARE_METATYPE(banapig::Result)
