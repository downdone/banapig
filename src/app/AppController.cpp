#include "domain/LocalizedText.h"
#include "app/OperationReceipts.h"
#include <QPointer>
// CONTRACT owner=app layer=app
// invariant: Controller serializes mutation and publishes observed application snapshots
// forbidden: concurrent mutation or treating requested state as readiness
// lifecycle: QObject owns services; operation completion releases only its own transaction
// tests: engine, session_gate_tests, workflow_depth_tests
// spec: docs/architecture.md
#include "StartupHealth.h"
#include "core/CoreVersionProbe.h"
#include "profile/YamlFields.h"
#include "profile/ProxyImpact.h"
#include "profile/VersionChanges.h"
#include "domain/RuleDraft.h"
#include "domain/ProviderEdits.h"
#include "profile/ProviderPolicy.h"
#include "AppController.h"
#include "AppUpdateSchedule.h"
#include "NodeDirectorySession.h"
#include "profile/NodeDirectoryReader.h"
#include "ManagedAppUpdate.h"
#include "ListenerObservation.h"
#include "common/Async.h"
#include "platform/GlobalHotkeys.h"
#include "platform/ProxyCoordinator.h"
#include "profile/ProfileStore.h"
#include "profile/SubscriptionDownloader.h"
#include "profile/WebDavClient.h"
#include "profile/WireGuardStore.h"
#include "common/AtomicFile.h"
#include "profile/BackupArchive.h"
#include "profile/GeoData.h"
#include "domain/TunPolicy.h"
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDateTime>
#include <QJsonDocument>
#include <QUrlQuery>
#include <utility>
#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QRandomGenerator>
#include <QTcpServer>
#include <QNetworkProxy>
#include <QSet>
#include <yaml-cpp/yaml.h>
#include <QRegularExpression>
#include <QNetworkReply>
#include <tuple>

namespace banapig {
// 前置声明的成员在此处销毁；析构必须定义在能看到完整类型的翻译单元。
AppController::~AppController() = default;

AppController::AppController(QString root, bool smoke, QObject* parent, std::shared_ptr<PlatformServices> platform, QList<WebsiteTarget> websiteTargets, std::unique_ptr<GlobalHotkeys> hotkeys,std::unique_ptr<WebDavClient> remoteClient,std::unique_ptr<TunSession> tun,std::unique_ptr<SubscriptionDownloader> sourceDownloader,std::unique_ptr<SubscriptionDownloader> officialDownloader)
    : QObject(parent), root_(std::move(root)), smoke_(smoke), platform_(platform ? std::move(platform) : createPlatformServices()), hotkeys_(hotkeys?std::move(hotkeys):createGlobalHotkeys()),remoteClient_(remoteClient?std::move(remoteClient):std::make_unique<WebDavClient>()),
      store_(std::make_shared<ProfileStore>(root_, platform_)),
      wireGuardStore_(std::make_shared<WireGuardStore>(root_, platform_)),
      wireGuard_(platform_, this),
      proxy_(std::make_shared<ProxyCoordinator>(root_, platform_)),
      diagnostics_(root_, this), api_(this), websiteTests_(&api_,this,std::move(websiteTargets)), core_(&api_, platform_, this,std::move(tun)), officialCore_(this,std::move(officialDownloader)), downloader_(sourceDownloader?std::move(sourceDownloader):std::make_unique<SubscriptionDownloader>(this)) {
    auto* receipts=new OperationReceipts([this](const QString& text){return diagnostics_.sanitize(text);},
        [this](const Result& receipt,OperationId id){emit operationReceipt(receipt,id);},
        [this](bool ok,const QString& text,OperationId id){emit operationFinished(ok,text,id);},this);
    receiptPublisher_=[receipts](Result receipt,OperationId id){receipts->publish(std::move(receipt),id);};
    nodeDirectory_=std::make_unique<NodeDirectorySession>(readNodeDirectory,this);
    connect(nodeDirectory_.get(),&NodeDirectorySession::changed,this,&AppController::proxiesChanged);
    const auto drainWebsiteRequest=[this] {
        if (!websiteRequest_ || !state_.ready || state_.busy || proxies_.isEmpty()) return;
        const auto request=*websiteRequest_; websiteRequest_.reset();
        if (websiteTestsVisible_ && !state_.exiting && request.profileId==state_.activeProfile && websiteNode(request.node)==request.node)
            websiteTests_.start(request.node,request.targetId);
        else reportOperation(Result::fail(localized("AppController","The test node changed; select it again")));
        publish();
    };
    connect(this,&AppController::proxiesChanged,this,drainWebsiteRequest);
    connect(this,&AppController::stateChanged,this,drainWebsiteRequest);
    connect(this,&AppController::operationReceipt,this,[this](const Result& receipt,OperationId id) {
        if (websiteRequest_ && id==OperationId::CoreStart && !receipt.ok) { websiteRequest_.reset(); publish(); }
    });
    coreVersionProbe_ = std::make_unique<CoreVersionProbe>(this);
    downloader_->setParent(this);
    trafficFlushClock_.start();
    listener_ = std::make_unique<ListenerObservation>(
        [platform=platform_](qint64 pid, int port) { return platform->ownsTcpPort(pid, port); }, this);
    connect(listener_.get(), &ListenerObservation::changed, this, &AppController::publish);
    connect(&homeMetrics_,&HomeMetrics::changed,this,&AppController::sampleTrafficFromHomeMetrics);
    connect(&wireGuard_,&WireGuardSession::changed,this,[this] {
        if (!wireGuard_.active()) runningWireGuardProfile_.clear();
        wireGuardSample_=wireGuard_.active()?QDateTime::currentDateTimeUtc().toString(Qt::ISODate):QString{};
        // 隧道采样跟现有观测心跳走（1.2s），不新增定时器；停止时清掉速率基准。
        sampleTunnelTraffic();
        emit wireGuardChanged();
    });
    connect(&wireGuard_,&WireGuardSession::lost,this,[this](const QString& reason) {
        diagnostics_.append("wireguard",reason);
        wireGuardError_=reason;
        wireGuardServiceIssue_=wireGuard_.serviceIssue();
        emit wireGuardChanged();
        state_.lastError=reason;
        publish();
    });
    trayClock_.start();
    localBackupTimer_.setParent(this); localBackupTimer_.setObjectName("localBackupTimer"); localBackupTimer_.setInterval(60000); connect(&localBackupTimer_,&QTimer::timeout,this,&AppController::runLocalMaintenance);
    remoteTimer_.setInterval(60000); connect(&remoteTimer_,&QTimer::timeout,this,&AppController::runRemoteMaintenance);
    connect(this,&AppController::proxiesChanged,this,&AppController::updateHomeProbeContext);
    connectivity_.configureAccessTargets(websiteTests_.targets());
    connect(&websiteTests_,&WebsiteTests::targetsChanged,this,[this]{connectivity_.configureAccessTargets(websiteTests_.targets());});
    connect(&homeProbe_,&HomeNodeProbe::measured,this,[this](const QString& node,int delay,const QString& error) { recordTrayDelay(node,delay,error); emit nodeDelay(node,delay,error); });
    connect(&groupDelayTests_,&GroupDelayTests::result,this,[this](const QString& node,int delay,const QString& error,const QString& url) { recordTrayDelay(node,delay,error,url); emit nodeDelay(node,delay,error); });
    connect(&groupDelayTests_,&GroupDelayTests::changed,this,&AppController::homeGroupTestsChanged);
    connect(&nodeDelayTests_,&GroupDelayTests::result,this,[this](const QString& node,int delay,const QString& error,const QString& url) { recordTrayDelay(node,delay,error,url); emit nodeDelay(node,delay,error); });
    connect(&nodeDelayTests_,&GroupDelayTests::changed,this,[this] {
        emit delayProgress(nodeDelayTests_.completed(),nodeDelayTests_.total());
        if(nodeDelayActive_&&!nodeDelayTests_.running()){nodeDelayActive_=false;emit nodeTestsFinished(nodeDelayTests_.cancelled());}
    });
    connect(hotkeys_.get(),&GlobalHotkeys::activated,this,&AppController::dispatchHotkey);
    connect(&maintenance_, &ProfileMaintenance::workAvailable, this, &AppController::runMaintenance);
    providerTimer_.setInterval(60000); providerTimer_.setTimerType(Qt::VeryCoarseTimer); connect(&providerTimer_,&QTimer::timeout,this,[this]{runProviderMaintenance();if(appUpdateSchedule_)appUpdateSchedule_->poll();});
    connect(&core_, &CoreManager::stateChanged, this, [this](CoreState s) {
        state_.core = s;
        if (s == CoreState::Starting) { listener_->reset(); proxies_={}; emit proxiesChanged(); }
        const auto pid = core_.processId();
        if (pid > 0) listener_->follow(pid, core_.mixedPort());
        else if (s == CoreState::Stopped) listener_->ownerExited();
        else listener_->refresh();
        if (s != CoreState::Running) { state_.ready = false; state_.tunObserved=false; }
        if (s != CoreState::Running) {
            // 内核停止/重启后 mihomo 计数会清零：只清速率，保留差分基准，
            // 重启后的首次采样走计数器回退分支，按新会话当前累计记入。
            if (traffic_) { traffic_->markProxyStopped(); emit trafficChanged(); }
        }
        if (s != CoreState::Running) { outboundDiagnostics_.cancel(); websiteTests_.clear(); cancelTests(); groupDelayTests_.cancel(); cancelTrayTests(); trayDelays_.clear(); cancelConnectionRead(); connectionSession_.reset(); connections_ = {}; connectionError_.clear(); activeRules_ = {}; emit rulesChanged(); emit connectionsChanged(); }
        if (s == CoreState::Running && !smoke_) health_.start(15000); else health_.stop(); publish();
    });
    connect(&core_, &CoreManager::output, this, [this](const QString& output) { for (const auto& line : output.split('\n', Qt::SkipEmptyParts)) diagnostics_.append("core", line); });
    connect(&core_, &CoreManager::crashed, this, &AppController::handleCrash);
    connect(&api_, &MihomoClient::logReceived, this, [this](const QString& line) { diagnostics_.append("core-log", line); });
    connectionsTimer_.setInterval(2000); connect(&connectionsTimer_, &QTimer::timeout, this, &AppController::refreshConnections);
    connect(&health_, &QTimer::timeout, this, [this] {
        if (state_.busy || state_.exiting || core_.state() != CoreState::Running) return;
        const auto generation = state_.generation;
        api_.configInfo([this, generation](CoreObservation<CoreConfigInfo> observed) {
            if (generation != state_.generation || state_.busy || state_.exiting) return;
            if (!observed.ok()) { handleCrash("Core control health check failed"); return; }
            if (state_.tunObserved!=observed.value.tunEnabled) { handleCrash("The TUN runtime configuration changed; stopping and restoring managed state"); return; }
            state_.mode = observed.value.mode; state_.lastObservedMode.clear(); state_.ready = true; listener_->refresh(); publish();
            updateDiagnosticStream();
            // 首页指标不可见时也要累计账本：借用既有的 15s 健康检查 tick，不新增定时器。
            if (!homeMetrics_.sampling()) refreshProxyTrafficSample();
        });
        const auto proxy = proxy_;
        runTask(this, [proxy] { return proxy->inspect(); }, [this, generation](Result r) {
            if (generation == state_.generation && !state_.busy) { applyProxyObservation(r); publish(); }
        });
    });
}
const NodeDirectory& AppController::nodeDirectory() const { return nodeDirectory_->snapshot(); }
void AppController::publish() {
    if (websiteRequest_ && (state_.exiting || !websiteTestsVisible_ || websiteRequest_->profileId!=state_.activeProfile)) websiteRequest_.reset();
    const int current=profileIndex(state_.activeProfile);
    if (current>=0 && !state_.exiting) {
        const auto& profile=profiles_[current]; const auto version=profile.active.isEmpty()?profile.candidate:profile.active;
        nodeDirectory_->configure(store_->versionRoot(profile.id,version),profile.id,version);
    } else nodeDirectory_->configure({},{},{});
 if (hotkeyCaptureToken_&&(state_.busy||state_.exiting||state_.readOnly)) endHotkeyCapture(hotkeyCaptureToken_); if ((state_.busy&&!preferencesOnly_)||state_.exiting||(!state_.ready&&outboundDiagnostics_.result().value("route").toString()=="core")) outboundDiagnostics_.cancel(); homeMetrics_.setContext(state_.ready&&(!state_.busy||preferencesOnly_)&&!state_.exiting,core_.processId(),state_.generation); updateHomeProbeContext(); emit stateChanged(); }
void AppController::setHomeVisible(bool visible) { homeMetrics_.setVisible(visible); homeProbe_.setVisible(visible); }
void AppController::setHomeProbeGroup(const QString& group) { if (homeProbeGroup_==group) return; homeProbeGroup_=group; updateHomeProbeContext(); }
void AppController::runConnectivityProbe(const QString& targetId) {
    if(!targetId.isEmpty()){
        if(state_.exiting||state_.readOnly)return;
        updateHomeProbeContext();connectivity_.checkAccess(targetId);
        return;
    }
    // R3b：首页连通性行。与 startWebsiteTests 不同，这里不受页面可见性限制——
    // 它是首页自己的只读探测，也不写入任何节点选择（WebsiteTests 的跨页复用另立切片）。
    const auto node=websiteNode(homeNode());
    if (!state_.ready || state_.busy || state_.exiting || state_.readOnly || node.isEmpty()) {
        reportOperation(Result::fail(node.isEmpty() ? QString(QCoreApplication::translate("AppController","No testable node is available; select a node on the overview first")) : QString(QCoreApplication::translate("AppController","The core is not ready for a connectivity test"))),OperationId::Unspecified);
        return;
    }
    connectivity_.setUrl(settings_.testUrl);
    connectivity_.run(node);
}
void AppController::cancelConnectivityProbe(const QString& targetId) { if(targetId=="*")connectivity_.cancelAccess();else if(targetId.isEmpty())connectivity_.cancel(); }
QString AppController::homeNode() const {
    if (!state_.ready || state_.mode.isEmpty()) return {}; QString node=state_.mode=="global"?QString("GLOBAL"):state_.mode=="direct"?QString("DIRECT"):homeProbeGroup_; QSet<QString> visited;
    for (int hop=0;hop<16&&!visited.contains(node);++hop) { if (state_.unconfirmedGroups.contains(node)) return {}; visited.insert(node); const auto object=proxies_.value(node).toObject(); if (object.isEmpty()) return {}; if (!object.value("all").isArray()) return node; if (!QStringList{"Selector","URLTest","Fallback"}.contains(object.value("type").toString())) return {}; const auto next=object.value("now").toString(); if (next.isEmpty()||!object.value("all").toArray().contains(next)) return {}; node=next; }
    return {};
}
void AppController::updateHomeProbeContext() { connectivity_.setAccessContext(settings_.activeProfile,websiteNode(homeNode()),state_.generation,state_.proxy==ProxyState::Owned||state_.proxy==ProxyState::External||state_.tunObserved,state_.proxy!=ProxyState::Unknown);
    if(state_.exiting){connectivity_.cancel();connectivity_.cancelAccess();} homeProbe_.setContext(state_.ready&&(!state_.busy||preferencesOnly_)&&!state_.exiting&&!state_.readOnly,websiteNode(homeNode()),state_.generation,settings_.testUrl,settings_.homeProbeSeconds); }
void AppController::updateHomeProbe(int seconds) { if (!QList<int>{0,60,300}.contains(seconds)) { reportOperation(Result::fail("Invalid overview probe interval"),OperationId::Unspecified); return; } if (settings_.homeProbeSeconds==seconds) return; if (!beginPreferences(localized("AppController","Saving overview probe preferences"))) return; auto next=settings_; next.homeProbeSeconds=seconds; saveSnapshot(next,profiles_,[this](Result result) { finish(result); }); }
void AppController::inspectUrlProtocol(Completion done) { if (protocolPreviewPending_||state_.exiting) { done(Result::fail(localized("AppController","The association is being read, or the application is exiting"))); return; } protocolPreviewPending_=true; const auto platform=platform_; const auto exe=ManagedAppUpdate::entryExecutable(); runTask(this,[platform,exe] { return platform->readUrlProtocol(exe); },[this,done=std::move(done)](Result result) mutable { protocolPreviewPending_=false; done(result); }); }
void AppController::setUrlProtocol(bool enabled) { const OperationScope operation(this, OperationId::ProtocolSettings); if (!begin(localized("AppController","Updating Banapig link registration"))) return; const auto platform=platform_; const auto exe=ManagedAppUpdate::entryExecutable(); runTask(this,[platform,exe,enabled] { const auto written=platform->setUrlProtocol(enabled,exe); if (!written.ok) return written; const auto observed=platform->readUrlProtocol(exe); if (!observed.ok||observed.data.value("enabled").toBool()!=enabled||observed.data.value("conflict").toBool()) return Result::fail("Link registration readback does not match"); return observed; },[this](Result result) { finish(result); }); }
void AppController::applyProxyObservation(const Result& r) {
    const auto text = r.data.value("state").toString();
    state_.proxy = text == "owned" ? ProxyState::Owned : text == "disabled" ? ProxyState::Disabled : text == "external" ? ProxyState::External : ProxyState::Unknown;
}
void AppController::initialize(bool confirmManagedStart) {
    const auto store = store_; const auto proxy = proxy_; const auto platform = platform_;
    const auto wireGuardStore = wireGuardStore_;
    const auto executable = ManagedAppUpdate::entryExecutable();
    const auto root = root_;
    runTask(this, [store, proxy, platform, wireGuardStore, executable, root] {
        auto snapshot = store->load();
        auto recovery = proxy->hasJournal() ? proxy->release() : proxy->inspect();
        snapshot.result.data["proxy_result"] = recovery.data;
        if (!recovery.ok) snapshot.result.data["recovery_error"] = recovery.error;
        const auto startup = platform->readAutoStart(executable);
        snapshot.result.data["auto_start_known"] = startup.ok;
        snapshot.result.data["auto_start_enabled"] = startup.data.value("enabled").toBool();
        snapshot.result.data["auto_start_conflict"] = startup.data.value("conflict").toBool();
        snapshot.settings.autoStart = startup.ok && startup.data.value("enabled").toBool();
        // 账本文件在工作线程读取，之后只由控制器线程采样、由 worker 节流落盘。
        auto traffic = std::make_shared<TrafficAccounting>(root);
        const auto trafficResult = traffic->load(QDateTime::currentDateTime());
        return std::tuple{std::move(snapshot), wireGuardStore->load(), std::move(traffic), trafficResult};
    }, [this,confirmManagedStart](auto loaded) {
        auto& [snapshot, wireGuardCatalog, traffic, trafficResult] = loaded;
        traffic_ = std::move(traffic);
        wireGuardProfiles_ = std::move(wireGuardCatalog.profiles);
        wireGuardStoreError_ = wireGuardCatalog.result.error;
        readOnly_ = !snapshot.result.ok; state_.readOnly = readOnly_;
        readOnlyError_ = readOnly_ ? diagnostics_.sanitize(snapshot.result.error) : QString();
        settings_ = snapshot.settings; profiles_ = snapshot.profiles;
        rememberRemoteSecrets();
        websiteTests_.configureTargets(settings_.websiteTargets);
        for (const auto& profile : profiles_) rememberPrivateSource(profile);
        if (settings_.corePath.isEmpty()) {
            const auto directory = QCoreApplication::applicationDirPath();
            const auto packaged = directory + "/cores/mihomo.exe";
            const auto development = QDir(directory).absoluteFilePath("../../../cores/mihomo.exe");
            settings_.corePath = QFileInfo(packaged).exists() ? packaged : QDir::cleanPath(development);
        }
        applyProxyObservation({true, {}, snapshot.result.data.value("proxy_result").toObject()});
        state_.activeProfile = settings_.activeProfile; state_.busy = false;
        state_.autoStartKnown = snapshot.result.data.value("auto_start_known").toBool(); state_.autoStartEnabled = snapshot.result.data.value("auto_start_enabled").toBool(); state_.autoStartConflict = snapshot.result.data.value("auto_start_conflict").toBool();
        state_.lastError = snapshot.result.ok ? snapshot.result.data.value("recovery_error").toString() : snapshot.result.error;
        // 损坏的账本保持空账本并保留原文件；只在这里上报一次，走既有状态栏/操作反馈通道。
        if (!trafficResult.ok) {
            reportTrafficErrorOnce(trafficResult.error);
            state_.lastError = state_.lastError.isEmpty() ? trafficLedgerError_ : state_.lastError + "; " + trafficLedgerError_;
        }
        maintenance_.setProfiles(profiles_); maintenance_.setEnabled(!smoke_ && !readOnly_&&!startupSuppressed_); configureProviderMaintenance();
        diagnostics_.append("app", "Banapig " BANAPIG_VERSION " initialization completed");
        if (!state_.lastError.isEmpty()) diagnostics_.append("error", state_.lastError);
        if (!smoke_&&!readOnly_&&!settings_.hotkeys.isEmpty()) { hotkeysLoading_=true; hotkeys_->configure(settings_.hotkeys,[this](Result result) { hotkeysLoading_=false; activeHotkeys_=result.data.value("bindings").toObject(); hotkeyError_=result.ok?QString():result.error; if (!result.ok) diagnostics_.append("error",result.errorMessage().renderEnglish()); publish(); }); }
        remoteInitialized_=true; diagnostics_.setSecrets({settings_.localBackup.value("password").toString()}); if (!smoke_&&!readOnly_&&!startupSuppressed_&&!settings_.localBackup.isEmpty()) localBackupTimer_.start(); if (!smoke_&&!readOnly_&&!startupSuppressed_&&settings_.remoteBackup.value("enabled").toBool()) remoteTimer_.start(); emit profilesChanged(); publish(); emit initialized();
        if (confirmManagedStart && !smoke_ && managedInstallation()) {
            auto* health = new StartupHealth(this);
            health->schedule([this,health](Result result) {
                state_.appUpdateConfirmationFailed = !result.ok;
                state_.appUpdateWarning = diagnostics_.sanitize(result.ok ? result.data.value("cleanup_warning").toString()
                    : QString(QCoreApplication::translate("AppController","Update startup confirmation failed: %1. Exit and reopen the app; if it still fails, reinstall the latest installer.")).arg(result.error)).left(1024);
                if (!state_.appUpdateWarning.isEmpty()) diagnostics_.append("app",state_.appUpdateWarning);
                health->deleteLater(); publish();
                if (result.ok && !state_.exiting) {
                    auto cancelled=std::make_shared<std::atomic_bool>(false);
                    auto connection=std::make_shared<QMetaObject::Connection>();
                    *connection=connect(this,&AppController::exitReady,this,[cancelled]{cancelled->store(true);});
                    runTask(this,[cancelled]{return ManagedAppUpdate::collectVersions(cancelled);},[this,connection](Result cleanup) {
                        QObject::disconnect(*connection);
                        if (!cleanup.ok && !state_.exiting) { state_.appUpdateWarning=diagnostics_.sanitize(cleanup.error).left(1024);state_.appUpdateConfirmationFailed=false;diagnostics_.append("app",state_.appUpdateWarning);publish(); }
                    });
                }
            });
        }
        if(!smoke_&&!startupSuppressed_&&!readOnly_){
            appUpdateSchedule_=new AppUpdateSchedule(root_,[this]{return !state_.busy&&!state_.exiting&&!state_.readOnly&&!appUpdate_.busy()&&appUpdateCandidate_.isEmpty();},
                [this](Completion done){checkAppUpdate(std::move(done));},[](Result){},this);
            appUpdateSchedule_->start();providerTimer_.start();
        }
        QTimer::singleShot(0,this,&AppController::runRemoteMaintenance);
        QTimer::singleShot(0,this,&AppController::drainConnectionView);
        if (!smoke_ && !startupSuppressed_ && !readOnly_ && !settings_.activeProfile.isEmpty()) QTimer::singleShot(0, this, [this] {
            if (settings_.restoreProxy && settings_.desiredProxy) startCore(true);
            else ensureLocalRuntime();
        });
    });
}
bool AppController::begin(const LocalizedText& operation, bool background, bool allowReadOnly) {
    if ((state_.busy && !profileBatchDispatch_) || state_.exiting || (readOnly_ && !allowReadOnly)) {
        refuseOperation(Result::fail(readOnly_?localized("AppController","The state file is unavailable; read-only protection is enabled. Check the data directory"):localized("AppController","The current operation has not finished")),readOnly_ ? "READ_ONLY" : "BUSY"); return false;
    }
    cancelTrayTests();
    if (operationId_ != OperationId::MemberSelect) { cancelTests(); groupDelayTests_.cancel(); }
    cancelDnsQuery();
    websiteTests_.clear();
    changeBackupDone_=false;
    backgroundOperation_ = background;
    // 事务把当前操作标识带进 finish()：调用点只需在 begin 之后表态，不必在每条异步
    // 回调里重复传 id（P4.1 反馈路由）。
    transactionOperation_ = operationId_;
    state_.busy = true; ++state_.generation;
    // A member switch changes selection, not the tested node definitions.
    // Keep completed delay evidence from the independent home group test.
    if (operationId_ == OperationId::MemberSelect && (groupDelayTests_.running()||testingNodes())) trayCacheGeneration_=state_.generation;
    state_.lastError.clear(); publish(); if (!background) emit operationStarted(Result::notice(operation), transactionOperation_); return true;
}
void AppController::finish(Result r) {
    if (!sourceUpdateId_.isEmpty()) {
        const auto id = std::exchange(sourceUpdateId_, {}); maintenance_.completed(id, r.ok);
        const int i = profileIndex(id);
        if (!r.ok && i >= 0) {
            // 持久字段只存英文技术原文，避免把当前语言的渲染结果写进 state.json 后无法随语言切换重绘。
            auto next = profiles_; next[i].updateError = diagnostics_.sanitize(r.errorMessage().renderEnglish()).left(1024);
            next[i].lastUpdateAttempt = QDateTime::currentDateTimeUtc().toString(Qt::ISODate);
            saveSnapshot(settings_, next, [this, r](Result saved) { finish(saved.ok ? r : Result::fail(r.error + "; could not save the update result")); }); return;
        }
    }
    if (profileBatchActive_ && !profileBatchCurrent_.isEmpty()) {
        auto rows=profileBatch_.value("results").toArray(); const auto i=profileIndex(profileBatchCurrent_);
        rows.append(QJsonObject{{"id",profileBatchCurrent_},{"name",i>=0?profiles_[i].name:QString(QCoreApplication::translate("AppController","Deleted subscription"))},{"ok",r.ok},{"message",r.ok?QString(QCoreApplication::translate("AppController","Candidate checked; the running version is unchanged")):diagnostics_.sanitize(r.error).left(1024)}});
        profileBatch_["results"]=rows; profileBatchCurrent_.clear(); emit profileBatchChanged();
        QTimer::singleShot(0,this,&AppController::runProfileBatch); return;
    }
    state_.busy = false; preferencesOnly_=false;
    state_.lastError = r.ok ? readOnlyError_ : diagnostics_.sanitize(r.error);
    if (!r.ok) diagnostics_.append("error", r.errorMessage().renderEnglish());
    const auto operation = std::exchange(transactionOperation_, OperationId::Unspecified);
    const bool background=std::exchange(backgroundOperation_,false);const QPointer<AppController> alive(this);
    // 失败若带有结构化码值，分类后单独发出，界面据此补充恢复提示；
    // 不改 operationFinished 的签名，避免打碎既有调用点与信号断言。
    if (!r.ok && !background) {
        const auto code = r.data.value("code").toString();
        const auto category = categorizeError(code);
        if (category != ErrorCategory::Unspecified) emit operationClassified(category, code);
    }
    if(!alive)return;
    publish();
    if(!alive)return;
    if(!background){
        auto receipt=r;
        if(r.ok&&!r.data.value("notice").isString()){
            receipt=Result::notice(r.data.value("cancelled").toBool()?localized("Operations","Testing cancelled"):localized("Operations","Operation completed"));
            if(r.data.value("cancelled").isBool())receipt.data.insert("cancelled",r.data.value("cancelled"));
        }
        reportOperation(std::move(receipt),operation);
    }
    if(!alive)return;
    if (exitPending_) { exitPending_ = false; QTimer::singleShot(0, this, &AppController::requestExit); }
    else if (crashPending_) { crashPending_ = false; const auto error = crashError_; QTimer::singleShot(0, this, [this, error] { handleCrash(error); }); }
    else if (pendingConnectionView_) QTimer::singleShot(0,this,&AppController::drainConnectionView);
    else QTimer::singleShot(0, this, &AppController::runMaintenance);
}
int AppController::profileIndex(const QString& id) const { for (int i = 0; i < profiles_.size(); ++i) if (profiles_[i].id == id) return i; return -1; }
// 管理端口固定取自 20000-39999：系统动态端口段（Windows 默认 49152 起）在回环连接
// 大量堆积时会被耗尽，绑 0 端口可能直接失败。失败时重试多个候选；全部失败才返回 0，
// 由调用点用「本机临时端口耗尽」明确报错，而不是把 0 交给通用校验产生含糊提示。
int AppController::chooseApiPort() const {
    for (int attempt=0;attempt<32;++attempt) {
        QTcpServer reservation; reservation.setProxy(QNetworkProxy::NoProxy);
        const int candidate=QRandomGenerator::global()->bounded(20000,40000);
        if (candidate==settings_.mixedPort) continue;
        if (reservation.listen(QHostAddress::LocalHost,candidate)) return candidate;
    }
    return 0;
}
QString AppController::createSecret() const {
    QByteArray secret; for (int i = 0; i < 8; ++i) secret += QByteArray::number(QRandomGenerator::system()->generate(), 16).rightJustified(8, '0');
    return QString::fromLatin1(secret);
}
void AppController::saveSnapshot(Settings settings, QVector<Profile> profiles, Completion done) {
    const auto store = store_;
    runTask(this, [store, settings, profiles] { return store->save(settings, profiles); },
        [this, settings, profiles, done = std::move(done)](Result r) mutable {
            if (r.ok) { settings_ = settings; profiles_ = profiles; websiteTests_.configureTargets(settings_.websiteTargets); maintenance_.setProfiles(profiles_); configureProviderMaintenance(); state_.activeProfile = settings_.activeProfile; emit profilesChanged(); publish(); }
            done(r);
        });
}
}
