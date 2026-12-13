// CONTRACT owner=app layer=app
// invariant: preference writes preserve prior state when validation or persistence fails
// forbidden: committing OS intent without recovery ownership or logging secrets
// lifecycle: serialized preference operation owns validation and final receipt
// tests: hotkey_tests, proxy_bypass_tests
// spec: docs/architecture.md
#include "domain/LocalizedText.h"
#include "profile/YamlFields.h"
#include "domain/Validation.h"
#include "profile/ProxyImpact.h"
#include "profile/VersionChanges.h"
#include "domain/RuleDraft.h"
#include "domain/ProviderEdits.h"
#include "profile/ProviderPolicy.h"
#include "AppController.h"
#include "platform/ProxyCoordinator.h"
#include "profile/ProfileStore.h"
#include "platform/GlobalHotkeys.h"
#include "profile/SubscriptionDownloader.h"
#include "common/Async.h"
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

namespace banapig {
void AppController::importGeoData(const QString& sourceDirectory) {
    const OperationScope operation(this, OperationId::GeoImport);
    if (!begin(localized("AppControllerPreferences","Importing local Geo data; the running core version is unchanged"))) return;
    const auto store=store_; runTask(this,[store,sourceDirectory] { return store->importGeoData(sourceDirectory); },[this](Result r) { finish(r); });
}
quint64 AppController::beginHotkeyCapture() {
    if (state_.busy||state_.exiting||state_.readOnly||hotkeysLoading_) return 0;
    hotkeyCaptureToken_=++hotkeyCaptureSerial_; emit hotkeyCaptureChanged(hotkeyCaptureToken_); return hotkeyCaptureToken_;
}
void AppController::endHotkeyCapture(quint64 token) { if (!token||token!=hotkeyCaptureToken_) return; hotkeyCaptureToken_=0; hotkeyQuietUntil_=QDeadlineTimer(300); emit hotkeyCaptureChanged(0); }
void AppController::dispatchHotkey(const QString& action) {
    if (state_.exiting) return;
    if (hotkeyCaptureToken_) { const auto sequence=activeHotkeys_.value(action).toString(); if (!sequence.isEmpty()) emit hotkeyCaptured(hotkeyCaptureToken_,sequence); return; }
    if (!hotkeyQuietUntil_.hasExpired()) return;
    if (action=="show-window"||action=="show-proxy"||action=="show-connections") { emit openPageRequested(action=="show-proxy"?2:action=="show-connections"?4:-1); return; }
    // Background key events must not complete another window's in-flight task.
    if (!activeHotkeys_.contains(action)||state_.busy||hotkeysLoading_) return;
    if (state_.readOnly) { reportOperation(Result::fail(localized("AppControllerPreferences","Read-only protection is enabled; the hotkey did not change the network.")),OperationId::Unspecified); return; }
    if (action=="toggle-system-proxy") {
        if (state_.proxy==ProxyState::Owned) { setSystemProxy(false); return; }
        if (state_.proxy!=ProxyState::Disabled) { emit openPageRequested(0); reportOperation(Result::fail(localized("AppControllerPreferences","The system proxy is not managed by Banapig; confirm takeover on the overview. The hotkey did not overwrite the existing proxy.")),OperationId::Unspecified); return; }
        if (!state_.ready) { reportOperation(Result::fail(localized("AppControllerPreferences","The core is not ready; the hotkey did not change the system proxy.")),OperationId::Unspecified); return; } setSystemProxy(true,false); return;
    }
    if (action=="toggle-tun") { if (!state_.ready||settings_.tunEnabled!=state_.tunObserved||state_.activeProfile.isEmpty()) { emit openPageRequested(6); reportOperation(Result::fail(localized("AppControllerPreferences","Start the active subscription and confirm TUN status in settings first; hotkeys do not install or repair services.")),OperationId::Unspecified); return; } setTunEnabled(!state_.tunObserved); return; }
    if (!state_.ready) { reportOperation(Result::fail(localized("AppControllerPreferences","The core is not ready; the network hotkey was not executed.")),OperationId::Unspecified); return; }
    if (action=="cycle-mode") { const QStringList modes{"rule","global","direct"}; const int index=modes.indexOf(state_.mode); if (index<0) { reportOperation(Result::fail(localized("AppControllerPreferences","The current proxy mode is unknown; refresh runtime status first.")),OperationId::Unspecified); return; } setMode(modes[(index+1)%modes.size()]); }
    else if (action=="reload-active") reloadActive();
}
void AppController::reloadActive() {
    const OperationScope operation(this,OperationId::ProfileActivate);
    const int i=profileIndex(settings_.activeProfile);
    if(i<0) {refuseOperation(Result::fail(localized("AppControllerPreferences","Select the current subscription first")));return;}
    const auto version=profiles_[i].active.isEmpty()?profiles_[i].candidate:profiles_[i].active;
    if(!isId(version)) {refuseOperation(Result::fail(localized("AppControllerPreferences","The current profile has no usable version")));return;}
    if(!begin(localized("AppControllerPreferences","Reapplying the current subscription")))return;
    prepareActivation(profiles_[i],version,settings_);
}

void AppController::updateHotkeys(const QJsonObject& bindings,const QJsonValue& expected) {
    const OperationScope operation(this, OperationId::HotkeysSettings);
    if (!expected.isUndefined()&&(!expected.isObject()||expected.toObject()!=settings_.hotkeys)) { reportOperation(Result::fail(localized("AppControllerPreferences","Hotkeys changed in another window; reopen it. Your draft was kept.")),OperationId::Unspecified); return; }

    QList<HotkeyBinding> parsed; const auto valid=parseHotkeys(bindings,parsed); if (!valid.ok) { reportOperation(valid,OperationId::Unspecified); return; }
    if (hotkeysLoading_) { reportOperation(Result::fail(localized("AppControllerPreferences","Startup hotkey registration has not finished")),OperationId::Unspecified); return; }
    if (!beginPreferences(localized("AppControllerPreferences","Registering global hotkeys"))) return;
    const auto previous=activeHotkeys_; const auto next=valid.data.value("bindings").toObject();
    hotkeys_->configure(next,[this,previous,next](Result registered) {
        activeHotkeys_=registered.data.value("bindings").toObject(); hotkeyError_=registered.ok?QString():registered.error;
        if (!registered.ok) { finish(registered); return; }
        auto settings=settings_; settings.hotkeys=next;
        saveSnapshot(settings,profiles_,[this,previous](Result saved) { if (saved.ok) { finish(saved); return; } hotkeys_->configure(previous,[this,saved](Result restored) { activeHotkeys_=restored.data.value("bindings").toObject(); hotkeyError_=restored.ok?QString():restored.error; finish(restored.ok?saved:Result::fail(saved.error+"; "+restored.error)); }); });
    });
}
void AppController::updateConnectionView(const QJsonObject& preferences) {
    const OperationScope operation(this, OperationId::ConnectionViewSave);
    const auto valid=validateConnectionView(preferences); if (!valid.ok) { refuseOperation(valid); return; }
    if (state_.exiting||state_.readOnly) { refuseOperation(Result::fail(localized("AppControllerPreferences","Exiting or read-only protection is enabled; the connection view draft was kept"))); return; }
    if (state_.busy) { pendingConnectionView_=preferences; return; }
    pendingConnectionView_.reset();
    if (preferences==settings_.connectionView) return;
    if (!beginPreferences(localized("AppControllerPreferences","Saving the connection view"))) return;
    auto next=settings_; next.connectionView=preferences; saveSnapshot(next,profiles_,[this](Result result) { finish(result); });
}
void AppController::updateProxyBypass(const QString& text,const std::optional<QString>& expected) {
    const OperationScope operation(this, OperationId::ProxyBypassSettings);
    if (expected&&*expected!=settings_.proxyBypass) { refuseOperation(Result::fail(localized("AppControllerPreferences","The exclusion list changed in another window; reopen it. Your draft was kept"))); return; }
    const auto checked=normalizeProxyBypass(text); if (!checked.ok) { refuseOperation(checked); return; } const auto bypass=checked.data.value("bypass").toString(); if (bypass==settings_.proxyBypass) { reportOperation(Result::notice(localized("AppControllerPreferences","The exclusion list is unchanged"))); return; } if (!begin(localized("AppControllerPreferences","Updating the system proxy exclusion list"))) return;
    const auto proxy=proxy_; const auto previous=settings_.proxyBypass; const int port=settings_.mixedPort;
    runTask(this,[proxy,port,bypass,previous] { auto observed=proxy->inspect(); if (!observed.ok) return observed; const bool owned=observed.data.value("state").toString()=="owned"; if (owned) { observed=proxy->acquire(port,false,bypass); if (!observed.ok) { const auto rollback=proxy->acquire(port,false,previous); observed.error+=rollback.ok?"; the previous exclusion target was restored":"; recovery journal kept: "+rollback.error; observed.data=rollback.data; return observed; } } observed.data["updated_os"]=owned&&observed.ok; return observed; },[this,proxy,previous,port,bypass](Result applied) {
        applyProxyObservation(applied); if (!applied.ok) { finish(applied); return; } auto next=settings_; next.proxyBypass=bypass;
        saveSnapshot(next,profiles_,[this,proxy,previous,port,applied](Result saved) { if (saved.ok||!applied.data.value("updated_os").toBool()) { finish(saved); return; } runTask(this,[proxy,previous,port] { return proxy->acquire(port,false,previous); },[this,saved](Result rollback) { applyProxyObservation(rollback); finish(Result::fail(saved.error+(rollback.ok?"; the previous proxy exclusions were restored":"; recovery failed; journal kept: "+rollback.error))); }); });
    });
}
void AppController::updateAppearance(const QString& appearance,int scale,const QString& windowChrome,std::optional<int> density) {
    const OperationScope operation(this, OperationId::SettingsApply);
    const auto chrome=windowChrome.isEmpty()?settings_.windowChrome:windowChrome;
    const int uiDensity=density.value_or(settings_.uiDensity);
    if (uiDensity < -1 || uiDensity > 1 || !validAppearance(appearance,scale) || !QStringList{"native","integrated"}.contains(chrome)) { refuseOperation(Result::fail(localized("AppControllerPreferences","Invalid appearance, text scale or window bar option"))); return; }
    if (!beginPreferences(localized("AppControllerPreferences","Saving appearance settings"))) return;
    auto next=settings_; next.appearance=appearance; next.textScale=scale; next.windowChrome=chrome; next.uiDensity=uiDensity;
    saveSnapshot(next,profiles_,[this](Result result) { finish(result); });
}
void AppController::drainConnectionView() { if (state_.busy||state_.exiting||state_.readOnly||!pendingConnectionView_) return; const auto preferences=*pendingConnectionView_; pendingConnectionView_.reset(); updateConnectionView(preferences); if (!state_.busy) runMaintenance(); }
bool AppController::beginPreferences(const LocalizedText& operation, bool background) {
    if (state_.busy||state_.exiting||state_.readOnly) {
        if (!background) refuseOperation(Result::fail(state_.readOnly?QCoreApplication::translate("AppControllerPreferences","The state file is unavailable; read-only protection is enabled. Check the data directory"):QCoreApplication::translate("AppControllerPreferences","The current operation has not finished")),state_.readOnly?"READ_ONLY":"BUSY");
        return false;
    }
    preferencesOnly_=true; backgroundOperation_=background; transactionOperation_=operationId_;
    state_.busy=true; state_.lastError.clear(); publish();
    if (!background) emit operationStarted(Result::notice(operation), transactionOperation_);
    return true;
}

void AppController::startIpProbe(bool coreRoute) {
    startOutboundProbe(coreRoute,false,{});
}
void AppController::startServiceProbe(bool coreRoute,const QString& id) {
    startOutboundProbe(coreRoute,true,id);
}
void AppController::startOutboundProbe(bool coreRoute,bool services,const QString& id) {
    if (state_.busy||state_.exiting||outboundDiagnostics_.busy()||(coreRoute&&!state_.ready)) return;
    const auto token=outboundDiagnostics_.prepare({{"kind",services?"services":"ip"},{"route",coreRoute?"core":"direct"},{"mode",coreRoute?state_.mode:QString()},{"mixed_port",coreRoute?settings_.mixedPort:0},{"core_pid",coreRoute?double(core_.processId()):0.0},{"chain","Not observed; cannot infer from the currently selected node"}});
    if (!coreRoute) { if (services) outboundDiagnostics_.runServices(token,0,id); else outboundDiagnostics_.runIp(token,0); return; }
    const auto platform=platform_; const auto pid=core_.processId(); const auto port=settings_.mixedPort; const auto generation=state_.generation;
    runTask(this,[platform,pid,port] { return platform->ownsTcpPort(pid,port); },[this,token,port,generation,services,id](Result result) {
        if (generation!=state_.generation||state_.busy||state_.exiting||!state_.ready) { outboundDiagnostics_.fail(token,QCoreApplication::translate("AppControllerPreferences","Runtime state changed; retry")); return; }
        if (!result.ok||!result.data.value("owned").toBool()) { outboundDiagnostics_.fail(token,"The local proxy port does not belong to the managed core; no request was sent"); return; }
        if (services) outboundDiagnostics_.runServices(token,port,id); else outboundDiagnostics_.runIp(token,port);
    });
}
void AppController::inspectGeoData(Completion done) {
    if (geoPreviewPending_||state_.exiting) { done(Result::fail(localized("AppControllerPreferences","Geo data is being read"))); return; }
    geoPreviewPending_=true; QString work; const int index=profileIndex(state_.activeProfile);
    if (state_.ready&&index>=0) work=store_->versionRoot(state_.activeProfile,profiles_[index].active)+"/work";
    const auto generation=state_.generation;
    runTask(this,[root=root_,work] { return GeoData::inspect(root,work); },[this,generation,done=std::move(done)](Result result) mutable { geoPreviewPending_=false; done(generation==state_.generation&&!state_.exiting?result:Result::fail(localized("AppControllerPreferences","The running version changed; refresh the Geo list"))); });
}
void AppController::updateGeoData(const QString& name) {
    const OperationScope operation(this, OperationId::GeoUpdate);
    const auto url=GeoData::source(name); if (url.isEmpty()) { refuseOperation(Result::fail(localized("AppControllerPreferences","Unsupported online Geo data type"))); return; }
    if (!begin(localized("AppControllerPreferences","Downloading the default Geo snapshot; the running version is unchanged"))) return;
    DownloadPolicy policy; policy.timeoutSeconds=120;
    downloader_->download(url,[this,name](Result downloaded,QByteArray bytes) {
        if (!downloaded.ok) { finish(downloaded); return; }
        const auto store=store_; runTask(this,[store,name,bytes=std::move(bytes)] { return GeoData::stage(*store,name,bytes); },[this,store](Result staged) {
            if (!staged.ok) { finish(staged); return; }
            const auto path=staged.data.value("stage").toString();
            if (state_.exiting) { runTask(this,[store,path] { GeoData::discard(store->root(),path); return Result::fail(localized("AppControllerPreferences","Geo update cancelled")); },[this](Result result) { finish(result); }); return; }
            core_.validate(settings_.corePath,path+"/config.yaml",path,[this,store,staged,path](Result validation) {
                if (!validation.ok || state_.exiting) { runTask(this,[store,path,validation] { GeoData::discard(store->root(),path); return validation.ok?Result::fail(localized("AppControllerPreferences","Geo update cancelled")):validation; },[this](Result result) { finish(result); }); return; }
                runTask(this,[store,staged] { return GeoData::commit(*store,staged); },[this](Result result) { finish(result); });
            },15000);
        });
    },policy,0,128*1024*1024);
}
void AppController::previewActiveConfig(std::function<void(Result,QString)> done) {
    if (previewPending_ || state_.busy || state_.exiting) { done(Result::fail(localized("AppControllerPreferences","The current operation has not finished")),{}); return; }
    const int i=profileIndex(settings_.activeProfile); if(i<0) {done(Result::fail(localized("AppControllerPreferences","There is no current profile")),{});return;}
    const auto version=profiles_[i].active.isEmpty()?profiles_[i].candidate:profiles_[i].active;
    if(!isId(version)) {done(Result::fail(localized("AppControllerPreferences","The current profile has no usable version")),{});return;}
    const auto path=store_->versionRoot(profiles_[i].id,version)+"/work/config.yaml"; const auto secrets=diagnostics_.snapshot().secrets; const auto generation=state_.generation;
    previewPending_=true;
    runTask(this,[path,secrets] { QByteArray bytes; auto result=readFile(path,bytes); if (!result.ok) return Result::fail(localized("AppControllerPreferences","The current profile is unreadable"));
        try { auto yaml=YAML::Load(bytes.toStdString()); int visited=0; const QRegularExpression sensitive("password|passwd|passphrase|secret|token|uuid|username|private[-_]?key|preshared[-_]?key|authorization|authentication|cookie|headers|^psk$|^key$",QRegularExpression::CaseInsensitiveOption);
            std::function<void(YAML::Node,int)> redact=[&](YAML::Node node,int depth) { if (depth>32 || ++visited>200000) throw std::runtime_error("preview limit"); if (node.IsMap()) for (const auto& entry:node) { const auto key=QString::fromStdString(entry.first.as<std::string>()); if (sensitive.match(key).hasMatch()) node[entry.first]=std::string("[redacted]"); else redact(entry.second,depth+1); } else if (node.IsSequence()) for (const auto& child:node) redact(child,depth+1); };
            redact(yaml,0); const auto text=Diagnostics::sanitize(QString::fromStdString(YAML::Dump(yaml)),secrets); result.data["text"]=text.left(524288)+(text.size()>524288?"\n# Preview size limit reached; remaining content omitted":""); return result;
        } catch (const std::exception&) { return Result::fail(localized("AppControllerPreferences","The profile format cannot be previewed safely")); }
    },[this,generation,done=std::move(done)](Result result) mutable { previewPending_=false; if (generation!=state_.generation) { done(Result::fail("The runtime profile changed; open it again"),{}); return; } done(result,result.data.value("text").toString()); });
}
}
