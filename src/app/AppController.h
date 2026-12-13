#pragma once
#include "domain/NodeDirectory.h"
#include "WebsiteTestRequest.h"
#include <atomic>
#include "domain/LinkState.h"
#include "domain/Types.h"
#include "domain/ErrorCategory.h"
#include "HomeMetrics.h"
#include "ConnectivityProbe.h"
#include "HomeNodeProbe.h"
#include "OutboundDiagnostics.h"
#include "ProfileMaintenance.h"
#include "ConnectionSession.h"
#include "WebsiteTests.h"
#include "GroupDelayTests.h"
#include "AppControllerTraffic.h"
#include <QElapsedTimer>
#include <QDateTime>
#include <QDeadlineTimer>
#include "core/CoreManager.h"
#include "core/MihomoClient.h"
#include "core/WireGuardSession.h"
#include "SessionGate.h"
#include "profile/CoreUpdate.h"
#include "profile/OfficialCoreSource.h"
#include "AppUpdateSource.h"
#include "profile/WireGuardStore.h"
#include "diagnostics/Diagnostics.h"
#include <QTimer>
#include <QJsonArray>
#include <QByteArray>
#include <optional>

namespace banapig {
class AppUpdateSchedule;
class NodeDirectorySession;
// 仅按指针持有的服务：前置声明即可，避免把它们的实现头传递给 38 个界面翻译单元。
class ProfileStore;
class SubscriptionDownloader;
class WebDavClient;
class GlobalHotkeys;
class ProxyCoordinator;
class ListenerObservation;
class CoreVersionProbe;
struct PreparedProfile;
struct TunnelDetail;
struct TunnelMetrics;

class AppController : public QObject {
    Q_OBJECT
public:
    explicit AppController(QString root, bool smoke = false, QObject* parent = nullptr, std::shared_ptr<PlatformServices> platform = {}, QList<WebsiteTarget> websiteTargets = WebsiteTests::defaults(), std::unique_ptr<GlobalHotkeys> hotkeys = {},std::unique_ptr<WebDavClient> remoteClient={},std::unique_ptr<TunSession> tun={},std::unique_ptr<SubscriptionDownloader> sourceDownloader={},std::unique_ptr<SubscriptionDownloader> officialDownloader={});
    void initialize(bool confirmManagedStart = true);
    // 析构在 .cpp 定义：成员含前置声明类型，需要完整定义才能销毁。
    ~AppController() override;
    void suppressAutomaticStartup() { startupSuppressed_=true; }
    const AppState& state() const { return state_; }
    const Settings& settings() const { return settings_; }
    const QVector<Profile>& profiles() const { return profiles_; }
    const QVector<WireGuardProfile>& wireGuardProfiles() const { return wireGuardProfiles_; }
  // 唯一的链路投影：UI 只读这里，不再自行推导接管状态。
  QVector<LinkState> linkStates() const;
  // 隧道链路的投影（无隧道时为 nullptr）。界面不再自行解析观测 JSON。
  std::optional<LinkState> tunnelLink() const;
  // 隧道的流量指标；与链路状态分开，避免把两类数据混进同一个值对象。
  TunnelMetrics tunnelMetrics() const;
  // 面板用的完整隧道详情（类型化，界面不再解析原始 JSON）。
  TunnelDetail tunnelDetail() const;
    const QString& wireGuardStoreError() const { return wireGuardStoreError_; }
    QString selectedWireGuardProfile() const;
    void selectWireGuardProfile(const QString& id);
    const QString& runningWireGuardProfile() const { return runningWireGuardProfile_; }
    QJsonObject wireGuardObservation() const;
    void compareWireGuardVersions(const QString& id, Completion done);
    void connectWireGuard(const QString& id, const QString& expected = {});
    void disconnectWireGuard(bool verifyIdle = false);
    const QJsonObject& proxies() const { return proxies_; }
    const NodeDirectory& nodeDirectory() const;
    qint64 coreProcessId() const { return core_.processId(); }
    Diagnostics* diagnostics() { return &diagnostics_; }
    QString dataRoot() const { return root_; }
    const QString& readOnlyReason() const { return readOnlyError_; }
    void startCore(bool allowProxyRestore = true);
    void stopCore();
    void setTunEnabled(bool enabled);
    void updateTunOptions(bool enabled,const QString& stack,bool strictRoute);
    // id 让「应用 TUN 选项」与首页 TUN 开关（TunToggle）区分开：默认是对话框提交，
    // updateTunOptions 复用本命令时显式传 TunToggle，避免套用内层标识。
    void updateTunSettings(const Settings& options,const QJsonValue& expected=QJsonValue(QJsonValue::Undefined),OperationId id=OperationId::TunSettings);
    void inspectTunService(Completion done);
    void manageTunService(bool install);
    void repairTunService();
    void retryTunCleanup();
    void inspectNetworkInterfaces(Completion done);
    QJsonObject tunObservation() const { return core_.tunObservation(); }
    void setSystemProxy(bool enabled, bool allowExternal = false);
    // 代理总开关（ADR 0048）：让「设置允许的接管方式」生效/失效，内核在关闭时继续运行。
    // 与 startCore/stopCore/setSystemProxy/setTunEnabled 的区别是它自己负责组合与失败回滚，
    // 因此 UI 只需一次调用，不必在 busy 互斥下编排多步命令。
    void setProxyEnabled(bool enabled, bool allowExternal = false);
    void setMode(const QString& mode);
    void selectMember(const QString& group, const QString& member);
    void clearAutomaticSelection(const QString& group);
    void importUrl(const QString& name, const QUrl& url, const DownloadPolicy& policy = {});
    void importFile(const QString& name, const QString& path, const QString& replaceId = {});
    void previewWireGuardText(const QByteArray& source, Completion done);
    void previewWireGuardFile(const QString& path, Completion done);
    void saveWireGuardPreview(const QString& name, const QString& token,
                              const QString& id = {}, const QString& expectedCandidate = {});
    void cancelWireGuardPreview();
    void importNodeLinks(const QString& name,const QString& text);
    void previewNodeLinks(const QString& text,const QStringList& reserved,Completion done);
    void updateProfile(const QString& id);
    QString profileUpdateId() const;
    void updateProfilesBatch(const QStringList& ids);
    void cancelProfileBatch();
    const QJsonObject& profileBatch() const { return profileBatch_; }
    QJsonObject profileMaintenance(const QString& id) const;
    void editProfileSource(const QString& id,const QString& name,const QString& source,bool automatic,int hours,const DownloadPolicy& policy,const QJsonObject& expected);
    void moveProfile(const QString& id,int direction);
    void reorderProfiles(const QStringList& ids, const QStringList& expected);
    void updateNodePreferences(const QString& id,const QJsonObject& preferences,const QJsonObject& expected);
    QJsonObject nodePreferences(const QString& id={}) const;
    QString groupTestUrl(const QString& group) const;
    void updateProfilePolicy(const QString& id, bool automatic, int intervalHours, std::optional<DownloadPolicy> policy = {});
    void selectProfile(const QString& id);
    void activateProfile(const QString& id, bool lastGood = false, const QString& expectedVersion = {});
    void renameProfile(const QString& id, const QString& name);
    void deleteProfile(const QString& id);
    void updateSettings(const Settings& settings);
    void importGeoData(const QString& sourceDirectory);
    void inspectGeoData(Completion done);
    void setHomeVisible(bool visible);
    void setHomeProbeGroup(const QString& group);
    void updateHomeProbe(int seconds);
    void updateProxyBypass(const QString& text,const std::optional<QString>& expected=std::nullopt);
    void inspectUrlProtocol(Completion done);
    void setUrlProtocol(bool enabled);
    void checkOfficialCore(Completion done);
    void checkAppUpdate(Completion done);
    void downloadAppUpdate(Completion done);
    void cancelAppUpdate();
    void restartAppUpdate(Completion done);
    bool managedInstallation() const;
    QString availableAppUpdateVersion() const { return appUpdate_.release().value("version").toString(); }
    const QJsonObject& appUpdateCandidate() const { return appUpdateCandidate_; }
    void downloadOfficialCore(Completion done);
    void previewCoreUpdate(const QString& file,Completion done,const QString& expectedVersion={},const QString& source={});
    void cancelCoreUpdatePreview();
    void applyCoreUpdate(const QString& token);
    void cleanCoreCopies();
    void updateLocalBackupConfig(const QJsonObject& config,const QJsonObject& expected);
    void startLocalBackup(bool scheduled=false);
    void inspectLocalBackups(Completion done);
    void updateRemoteBackupConfig(const QJsonObject& config,const QJsonObject& expected);
    void startRemoteBackup(bool scheduled=false);
    void inspectRemoteBackups(Completion done);
    void downloadRemoteBackup(const QString& file,const QString& destination);
    void cancelRemoteBackup();
    const QJsonObject& remoteBackupStatus() const { return remoteBackupStatus_; }
    const HomeNodeProbe* homeProbe() const { return &homeProbe_; }
    // 只读探测：空ID为节点，目标ID为网站，"*"为首页全测/取消；两个入口互不取消。
    const ConnectivityProbe* connectivity() const { return &connectivity_; }
    void runConnectivityProbe(const QString& targetId={});
    void cancelConnectivityProbe(const QString& targetId={});
    // 仅供测试注入被测 API 端点：连通性探测走与该 API 相同的只读延迟请求，
    // 生产路径由 CoreManager 在启动内核时配置同一端点。
    void configureApiForTests(int port, const QString& secret) { api_.configure(port, secret); }
    // 测试缝：注入一份"合并后"的隧道观测，用于覆盖"隧道运行中"的界面路径。
    // 生产路径永不清空它；只在测试里设置一次。
    void configureWireGuardObservationForTests(const QJsonObject& observation);
    const HomeMetrics* homeMetrics() const { return &homeMetrics_; }
    // 只读流量账本（代理/隧道 × 本次/今日）。不触发采样、不写盘；损坏时返回空账本。
    TrafficSnapshot trafficSnapshot() const;
    // 只读：最近一次采样推导的实时速率（字节/秒）；known=false 表示暂无可用样本。
    TrafficRates trafficRates() const;
    // 只读：最近一次成功采样的本地时间；尚未采样时无效。
    QDateTime trafficSampledAt() const;
    // 只读：账本加载/写入错误；空表示正常。损坏文件只在启动时上报一次。
    QString trafficLedgerError() const { return trafficLedgerError_; }
    // 只读：账本已加载且未损坏（总览用于区分“账本不可用”与“正常但无样本”）。
    bool trafficLedgerReady() const;
    // 测试缝：走与生产相同的差分/入账路径，时间由测试注入；不发网络请求。
    void applyTrafficSampleForTests(const TrafficRawSample& raw, const QDateTime& now);
    // 测试缝：同步落盘（生产只在节流或退出路径异步 flush）。
    Result flushTrafficLedgerForTests();
    const OutboundDiagnostics* outboundDiagnostics() const { return &outboundDiagnostics_; }
    void startIpProbe(bool coreRoute=true);
    void startServiceProbe(bool coreRoute=true,const QString& id={});
    void updateHotkeys(const QJsonObject& bindings,const QJsonValue& expected=QJsonValue(QJsonValue::Undefined));
    quint64 beginHotkeyCapture();
    void endHotkeyCapture(quint64 token);
    bool capturingHotkey() const { return hotkeyCaptureToken_!=0; }
    void reloadActive();
    void updateConnectionView(const QJsonObject& preferences);
    void updateAppearance(const QString& appearance,int scale,const QString& windowChrome={},std::optional<int> density={});
    QString hotkeyError() const { return hotkeyError_; }
    const QJsonObject& activeHotkeys() const { return activeHotkeys_; }
    void cancelOutboundDiagnostics() { outboundDiagnostics_.cancel(); }
    void updateGeoData(const QString& name);
    void previewActiveConfig(std::function<void(Result,QString)> done);
    void inspectProfileCompatibility(const QString& id, Completion done);
    void inspectProviders(const QString& id, Completion done, bool runningVersion=false);
    void inspectProfileChanges(const QString& id, Completion done);
    void refreshProviders(const QString& id, const QString& providerId = "*",bool background=false);
    void updateProviderPolicy(const QString& id,const QString& providerId,const QJsonObject& policy,const QJsonValue& expected=QJsonValue(QJsonValue::Undefined));
    void exportBackup(const QString& path, const QString& password, bool includeProfiles = true);
    void previewBackup(const QString& path, const QString& password, Completion done);
    void restoreBackup(const QString& path, const QString& password, const QString& expectedHash, bool restoreSettings, const QJsonValue& selectedProfiles = QJsonValue(QJsonValue::Undefined));
    void updateCustomRules(const QString& id, const QStringList& rules,const QJsonValue& expected=QJsonValue(QJsonValue::Undefined));
    void updateRuleDefinitions(const QString& id,const QStringList& prepend,const QStringList& append,const QStringList& disabled,const QJsonObject& providers,const QJsonValue& expected=QJsonValue(QJsonValue::Undefined));
    void updateRuleOverlay(const QString& id, const QStringList& prepend, const QStringList& append, const QStringList& disabled,const QJsonValue& expected=QJsonValue(QJsonValue::Undefined));
    void inspectRuleSource(const QString& id, Completion done);
    void updateDnsOverride(const QString& id, const QString& yaml, bool enabled,const QJsonValue& expected=QJsonValue(QJsonValue::Undefined));
    void inspectDns(const QString& id, Completion done);
    void inspectProxyEntries(const QString& id,Completion done);
    void inspectProxyImpact(const QString& id,const QJsonObject& draft,const QString& name,const QJsonObject& sourceExpected,Completion done);
    void updateProxyEdits(const QString& id,const QJsonObject& edits,const QJsonValue& expected=QJsonValue(QJsonValue::Undefined),const QJsonValue& sourceExpected=QJsonValue(QJsonValue::Undefined));
    void updateProxyDialers(const QString& id,const QJsonObject& dialers,const QJsonObject& expected);
    quint64 queryDns(const QString& name, const QString& type, Completion done);
    void cancelDnsQuery(quint64 token = 0);
    void setConnectionsVisible(bool visible);
    void setConnectionsPaused(bool paused);
    bool connectionsPaused() const { return connectionsPaused_; }
    QString connectionSampleTime() const { return connectionSession_.observedAt(); }
    // 「当前」指可见、未暂停且最近一次刷新成功；失败后保留的快照不算当前（见 connectionsStale）。
    bool connectionsCurrent() const { const auto& totals=connectionSession_.totals(); return connectionsVisible_&&!connectionsPaused_&&!connectionStale_&&totals.contains("_observed_at")&&!totals.value("_paused").toBool(); }
    const QJsonArray& connections() const { return connections_; }
    const QJsonArray& closedConnections() const { return connectionSession_.closed(); }
    const QJsonObject& connectionTotals() const { return connectionSession_.totals(); }
    QString connectionError() const { return connectionError_; }
    bool connectionsVisible() const { return connectionsVisible_; }
    void refreshRules();
    void setRulesVisible(bool visible);
    const QJsonArray& activeRules() const { return activeRules_; }
    // 最近一次连接刷新是否失败；失败时列表保留上一份快照，界面必须标注过期。
    bool connectionsStale() const { return connectionStale_; }
    // 最近一次读取内核实际规则的结果：失败时保留原因，页面据此显示「读取失败」而不是
    // 把空表说成「没有匹配」。
    const QString& rulesError() const { return rulesError_; }
    bool rulesLoaded() const { return rulesLoaded_; }
    void refresh(bool inspectProxy=false);
    void testNodes(const QStringList& names,const QString& group={});
    bool testingNodes() const { return nodeDelayTests_.running(); }
    void cancelTests();
    void startHomeGroupTests(const QString& group);
    void cancelHomeGroupTests();
    QJsonObject homeGroupTestStatus() const;
    void testTrayGroup(const QString& group, bool force = false);
    void cancelTrayTests();
    const WebsiteTests* websiteTests() const { return &websiteTests_; }
    QString websiteNode(const QString& groupOrNode) const;
    QString homeNode() const;
    void setWebsiteTestsVisible(bool visible);
    bool websiteTestPreparing() const { return websiteRequest_.has_value(); }
    void startWebsiteTests(const QString& node,const QString& targetId={});
    void selectWebsiteTestNode(const QString& node);
    void cancelWebsiteTests();
    void clearWebsiteTests();
    void updateWebsiteTargets(const QJsonArray& targets);
    QJsonObject trayNodeDelay(const QString& name,const QString& group={}) const;
    QString lastNodeTestUrl() const { return lastNodeTestUrl_; }
    void setDiagnosticsVisible(bool visible);
    void setDiagnosticsLevel(const QString& level);
    void clearLogView(const QString& sourceGroup = {});
    void exportDiagnostics(const QString& path);
    void closeConnection(const QString& id);
    void closeAllConnections();
    void requestExit();
signals:
    void applicationUpdateAvailable(const QString& version);
    void applicationUpdatePrepared();
    void wireGuardChanged();
    void profileBatchChanged();
    void remoteBackupChanged();
    void remoteBackupDownloaded(const QString& path);
    void hotkeyCaptureChanged(quint64 token);
    void hotkeyCaptured(quint64 token,const QString& sequence);
    void openPageRequested(int page);
    void initialized();
    void stateChanged();
    void profilesChanged();
    void proxiesChanged();
    void connectionsChanged();
    void rulesChanged();
    // id 标明结果归属（P4.1 反馈路由）：页面级结果进页面提示，跨页结果进状态栏「最近操作」。
    // 默认参数保证未标注的旧调用点继续编译。
    void operationFinished(bool ok, const QString& message, OperationId id = OperationId::Unspecified);
    void operationReceipt(const banapig::Result& receipt, OperationId id);
    // 仅在失败带有已登记的码值时发出；界面据此补充恢复提示，不改变可见文案。
    void operationClassified(banapig::ErrorCategory category, const QString& code);
    void operationStarted(const banapig::Result& message, OperationId id = OperationId::Unspecified);
    void nodeDelay(const QString& name, int delay, const QString& error);
    void delayProgress(int done, int total);
    void nodeTestsFinished(bool cancelled);
    // 账本或速率发生变化（每个采样 tick 至多一次）；总览只读消费，不驱动采样。
    void trafficChanged();
    void homeGroupTestsChanged();
    void trayDelaysChanged();
    void exitReady();
private:

    void dispatchHotkey(const QString& action);
    bool begin(const LocalizedText& operation, bool background = false, bool allowReadOnly = false);
    void finish(Result result);
    // 事务级操作标识（P4.1）。命令在函数开头用 OperationScope 声明归属，begin() 把它
    // 捕获进事务，finish() 随结果发出；被拒绝的调用也带上同一个标识。作用域结束时复位，
    // 因此一次命令不会把标识泄漏给下一次。
    struct OperationScope {
        AppController* owner; OperationId previous;
        OperationScope(AppController* owner, OperationId id) : owner(owner), previous(std::exchange(owner->operationId_, id)) {}
        ~OperationScope() { owner->operationId_ = previous; }
        OperationScope(const OperationScope&) = delete;
        OperationScope& operator=(const OperationScope&) = delete;
    };
    // 拒绝时的结果也标明归属，UI 才能把它落到对应页面而不是全局状态栏。
    void refuseOperation(Result receipt, const QString& code = {}) { if (!code.isEmpty()) {emit operationClassified(categorizeError(code), code);receipt.data.insert("code",code);} reportOperation(std::move(receipt)); }
    // 无写入的成功（例如重复关闭已是关闭态）同样要标明归属，不能因为「没做事」就变成失败。
    void reportOperation(Result receipt, std::optional<OperationId> id = {}) {
        const auto publisher=receiptPublisher_; // A receipt observer may destroy the Controller.
        publisher(std::move(receipt),id.value_or(operationId_));
    }
    std::function<void(Result,OperationId)> receiptPublisher_;
    void publish();
    int profileIndex(const QString& id) const;
    int chooseApiPort() const;
    QString createSecret() const;
    void applyProxyObservation(const Result& result);
    void saveSnapshot(Settings settings, QVector<Profile> profiles, Completion done);
    void checkPrepared(PreparedProfile prepared, std::function<void(PreparedProfile)> done, const QString& executable = {});
    void stageSource(Profile profile, QByteArray source);
    void previewWireGuardSource(QString path, QByteArray source, Completion done);
    void storeWireGuardCandidate(const QString& name, QByteArray source, const QString& id = {},
                                 const QString& expectedCandidate = {});
    void ensureLocalRuntime(bool requested = false);
    enum class ActivationRuntime { PreserveObserved, SavedIntent, LocalTools };
    Settings activationSettings(const Settings& settings, ActivationRuntime mode) const;
    void prepareActivation(Profile profile, const QString& version, Settings settings, bool start = true, ActivationRuntime mode = ActivationRuntime::PreserveObserved, bool allowExternalProxy = false);
    void transact(PreparedProfile prepared, Settings settings, ActivationRuntime mode = ActivationRuntime::PreserveObserved, bool allowExternalProxy = false);
    void verifyRuleOverlay(const QStringList& prepend, const QStringList& append, int expectedCount, Completion done);
    void restorePrevious(Settings settings, QVector<Profile> profiles, bool wasRunning, const Result& failure, Settings runtime);
    struct ActivationTransaction;
    enum class ActivationStage { Release, Stop, Start, Verify, Select, Save, Resume, Completed };
    using Stage = ActivationStage;
    using Activation = std::shared_ptr<ActivationTransaction>;
    void releaseForActivation(Activation transaction);
    void stopForActivation(Activation transaction);
    void startForActivation(Activation transaction);
    void verifyActivation(Activation transaction, Result started);
    void reconcileActivation(Activation transaction);
    void commitActivation(Activation transaction, Profile profile);
    void failActivation(Activation transaction, const Result& error);
    struct RollbackTransaction;
    using Rollback = std::shared_ptr<RollbackTransaction>;
    void prepareRollback(Rollback transaction);
    void startRollback(Rollback transaction, PreparedProfile prepared);
    void commitRollback(Rollback transaction, Profile profile, const QString& version);

    void resumeDesiredProxy(Completion done, bool allowExternalProxy = false);
    void reconcileSelections(Profile profile, std::function<void(Result, Profile)> done);
    void restoreSelectionList(Profile profile, QJsonObject proxies, QStringList groups, std::function<void(Result, Profile)> done);
    void closeAffectedConnections(const QStringList& ids,int skipped,Completion done);
    void handleCrash(const QString& error);
    void runTrayDelayBatch();
    void recordTrayDelay(const QString& name, int delay, const QString& error,const QString& url={});
    void refreshConnections();
    void cancelConnectionRead();
    void acceptConnectionSnapshot(const QJsonObject& snapshot);
    void runMaintenance();
    void configureProviderMaintenance();
    void runProviderMaintenance();
    void completeProviderRefresh(const QString& id,const QString& providerId,const Result& result);
    void refreshSource(const QString& id, bool background);
    void runProfileBatch();
    bool profileBatchActive_=false,profileBatchDispatch_=false,profileBatchCancelled_=false;
    QStringList profileBatchQueue_;
    QString profileBatchCurrent_;
    QJsonObject profileBatch_;
    void downloadProfileSource(const Profile& profile, const QUrl& url, std::function<void(Result, QByteArray)> done, qint64 maximumBytes = 8*1024*1024);
    void updateProfileOverrides(Profile profile, const LocalizedText& operation,const QStringList& refreshProviders={});
    void verifyProfileOverrides(const Profile& profile,int expectedCount,Completion done);
    void updateHomeProbeContext();
    // 流量账本接线：采样入口、差分入账、节流落盘与损坏上报都收在这里。
    void sampleTrafficFromHomeMetrics();
    void sampleTunnelTraffic();
    void refreshProxyTrafficSample();
    void captureFinalTrafficSample();
    void commitTrafficSample(const TrafficRawSample& raw, const QDateTime& now);
    void flushTrafficLedgerThrottled(bool force);
    void flushTrafficLedgerBeforeExit();
    void finishExitAfterLedgerFlush();
    void reportTrafficErrorOnce(const QString& reason);
    void startOutboundProbe(bool coreRoute,bool services,const QString& id);
    void drainConnectionView();
    bool beginPreferences(const LocalizedText& operation, bool background = false);
    bool preferencesOnly_=false;
    std::optional<QJsonObject> pendingConnectionView_;
    void updateDiagnosticStream();
    void rememberPrivateSource(const Profile& profile);
    void runRemoteMaintenance();
    void runLocalMaintenance();
    void protectMajorChange(std::function<void()> action);
    void remoteRoute(const QJsonObject& config,std::function<void(Result,int)> done);
    void completeRemoteUpload(Result result,const QString& localPath={});
    void finishRemoteOperation(Result result);
    void rememberRemoteSecrets();
    QString root_;
    bool smoke_, readOnly_ = false, diagnosticsVisible_ = false, exitPending_ = false, crashPending_ = false;
    QString readOnlyError_;
    bool proxyRestoreAllowed_ = true;
    QString crashError_;
    int restartAttempts_ = 0;
    bool nodeDelayActive_=false;
    struct TrayDelay { int delay; QString error; qint64 measured; QDateTime time; };
    QString trayTestUrl_,lastNodeTestUrl_;
    QHash<QString, TrayDelay> trayDelays_;
    QHash<QString, QPointer<QNetworkReply>> trayRequests_;
    QStringList trayQueue_;
    QElapsedTimer trayClock_;
    quint64 trayGeneration_ = 0, trayCacheGeneration_ = 0, trayRunGeneration_ = 0;
    AppState state_;
    Settings settings_;
    QVector<Profile> profiles_;
    QVector<WireGuardProfile> wireGuardProfiles_;
    QString wireGuardStoreError_;
    bool wireGuardPreviewPending_ = false;
    quint64 wireGuardPreviewEpoch_ = 0;
    QString wireGuardPreviewToken_;
    QByteArray wireGuardPreviewBytes_;
    QDeadlineTimer wireGuardPreviewDeadline_;
    QJsonObject proxies_;
    std::unique_ptr<NodeDirectorySession> nodeDirectory_;
    std::shared_ptr<PlatformServices> platform_;
    std::unique_ptr<GlobalHotkeys> hotkeys_;
    std::unique_ptr<WebDavClient> remoteClient_;
    QTimer localBackupTimer_;
    QDateTime localBackupRetryAfter_;
    bool changeBackupDone_=false,localBackupInspectPending_=false;
    QTimer remoteTimer_; QDateTime remoteRetryAfter_;
    bool remoteInitialized_=false,remoteActive_=false,remoteCancelled_=false,remoteMetadata_=false;
    QJsonObject remoteBackupStatus_;
    bool hotkeysLoading_=false;
    QString hotkeyError_;
    QJsonObject activeHotkeys_;
    quint64 hotkeyCaptureSerial_=0,hotkeyCaptureToken_=0;
    QDeadlineTimer hotkeyQuietUntil_;
    std::shared_ptr<ProfileStore> store_;
    std::shared_ptr<WireGuardStore> wireGuardStore_;
    WireGuardSession wireGuard_;
    QString runningWireGuardProfile_;
    QJsonObject wireGuardObservationForTests_;
    bool hasWireGuardObservationForTests_ = false;
    QString wireGuardPhase_, wireGuardError_, wireGuardSample_;
    bool wireGuardServiceIssue_=false;
    QString wireGuardConnectBlock() const;
    // 租约闸门的唯一构造点：所有「是否被 WireGuard 租约拒绝」都经此判定。
    SessionGate sessionGate() const;
    void finishWireGuard(Result result);
    std::shared_ptr<ProxyCoordinator> proxy_;
    Diagnostics diagnostics_;
    MihomoClient api_;
    HomeMetrics homeMetrics_{&api_,this};
    HomeNodeProbe homeProbe_{&api_,this};
    ConnectivityProbe connectivity_{&api_,this};
    QString homeProbeGroup_;
    OutboundDiagnostics outboundDiagnostics_{this};
    WebsiteTests websiteTests_;
    std::optional<WebsiteTestRequest> websiteRequest_;
    GroupDelayTests groupDelayTests_{&api_,this};
    GroupDelayTests nodeDelayTests_{&api_,this};
    // 账本只在控制器线程采样；flush 在 worker 上执行，TrafficAccounting 内部互斥。
    std::shared_ptr<TrafficAccounting> traffic_;
    QString trafficLedgerError_;
    QByteArray trafficLastFlushed_;
    QElapsedTimer trafficFlushClock_;
    bool trafficFlushPending_ = false, trafficExitPending_ = false,
         trafficSamplingStopped_ = false, trafficErrorReported_ = false;
    bool websiteTestsVisible_=false;
    CoreManager core_;
    std::unique_ptr<ListenerObservation> listener_;
    OfficialCoreSource officialCore_{this};
    AppUpdateSchedule* appUpdateSchedule_=nullptr;
    AppUpdateSource appUpdate_{this};
    QJsonObject appUpdateCandidate_;
    quint64 appUpdateGeneration_=0;
    std::shared_ptr<std::atomic_bool> appUpdateCancel_;
    std::unique_ptr<CoreVersionProbe> coreVersionProbe_;
    QJsonObject corePreview_;
    quint64 corePreviewGeneration_=0;
    std::unique_ptr<SubscriptionDownloader> downloader_;
    QTimer health_;
    ProfileMaintenance maintenance_{this};
    QTimer providerTimer_;
    bool providerSchedulePending_=false;
    int providerScheduleCursor_=0;
    QHash<QString,QJsonObject> providerAttempts_;
    QString sourceUpdateId_;
    bool backgroundOperation_ = false;
    bool previewPending_ = false;
    bool compatibilityPending_ = false;
    bool profileChangesPending_ = false;
    bool providersPending_ = false;
    bool backupPreviewPending_ = false;
    int ruleSourcePending_ = 0;
    bool dnsPreviewPending_ = false;
    bool startupSuppressed_=false,protocolPreviewPending_=false;
    bool proxyPreviewPending_ = false;
    bool nodeLinksPreviewPending_ = false;
    bool geoPreviewPending_ = false;
    QPointer<QNetworkReply> dnsQuery_;
    quint64 dnsQueryGeneration_ = 0;
    QHash<QString, QString> providerErrors_;
    QString diagnosticsLevel_ = "info";
    QTimer connectionsTimer_;
    QJsonArray connections_;
    ConnectionSession connectionSession_;
    QElapsedTimer connectionClock_;
    QString connectionError_;
    bool connectionsVisible_ = false, connectionsPending_ = false, connectionsPaused_ = false;
    quint64 connectionsGeneration_ = 0;
    QPointer<QNetworkReply> connectionRead_;
    bool connectionStale_ = false;
    QString rulesError_;
    bool rulesLoaded_ = false;
    OperationId operationId_ = OperationId::Unspecified;      // 当前调用的声明归属
    OperationId transactionOperation_ = OperationId::Unspecified; // begin 捕获、finish 发出
    QJsonArray activeRules_;
    bool rulesVisible_ = false;
    quint64 rulesGeneration_ = 0;
};
}
