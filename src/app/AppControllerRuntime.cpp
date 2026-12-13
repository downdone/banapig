// CONTRACT owner=app layer=app
// invariant: 写命令串行化；模式或成员写后回读失败只保留上次观测，不再发布为当前事实
// forbidden: 用请求值替代观测；回读失败保留当前勾选；写前拒绝修改既有观测
// lifecycle: Controller 主线程协调异步核心请求；成功回读或新组快照恢复确认状态
// tests: workflow_depth_tests, engine
// spec: docs/adr/0066-runtime-context-and-source-scoped-log-view.md
#include "domain/LocalizedText.h"
#include "profile/YamlFields.h"
#include "domain/Validation.h"
#include "profile/ProxyImpact.h"
#include "profile/VersionChanges.h"
#include "domain/RuleDraft.h"
#include "domain/ProviderEdits.h"
#include "profile/ProviderPolicy.h"
#include "AppController.h"
#include "RuntimeStop.h"
#include "ManagedAppUpdate.h"
#include "platform/ProxyCoordinator.h"
#include "common/Async.h"
#include "common/Translation.h"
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
void AppController::startCore(bool allowProxyRestore) {
    const OperationScope operation(this, OperationId::CoreStart);
    if (core_.state() == CoreState::Running) return;
    const int i = profileIndex(settings_.activeProfile);
    if (i < 0) { refuseOperation(Result::fail(localized("AppControllerRuntime","Import and activate a subscription first"))); return; }
    if (!begin(localized("AppControllerRuntime","Starting the core"))) return;
    restartAttempts_ = 0;
    proxyRestoreAllowed_ = allowProxyRestore;
    prepareActivation(profiles_[i], profiles_[i].active.isEmpty() ? profiles_[i].candidate : profiles_[i].active, settings_,true,ActivationRuntime::SavedIntent);
}
void AppController::resumeDesiredProxy(Completion done, bool allowExternalProxy) {
    if (!settings_.desiredProxy || !state_.ready || !proxyRestoreAllowed_ || sessionGate().skipsProxyRestore()) { done({}); return; }
    const auto proxy = proxy_; const int port = settings_.mixedPort; const auto bypass=settings_.proxyBypass;
    runTask(this, [proxy, port,bypass,allowExternalProxy] { return proxy->acquire(port,allowExternalProxy,bypass); }, [this, done = std::move(done)](Result r) mutable { applyProxyObservation(r); publish(); done(r); });
}
void AppController::verifyProfileOverrides(const Profile& profile,int expectedCount,Completion done) {
    verifyRuleOverlay(profile.customRules,profile.appendRules,expectedCount,[this,edits=profile.proxyEdits,done=std::move(done)](Result rules) mutable {
        if (!rules.ok||edits.isEmpty()) { done(rules); return; }
        api_.proxyGroups([edits,done=std::move(done)](CoreObservation<CoreProxyGroups> observed) mutable {
            if (!observed.ok()) { done(observed.result); return; } const auto proxies=observed.value.groups;
            for (const auto* key:{"remove_nodes","remove_groups"}) for (const auto& name:edits.value(key).toArray()) if (proxies.contains(name.toString())) { done(Result::fail(localized("AppControllerRuntime","The core still contains removed nodes or groups; restoring the previous profile"))); return; }
            for (const auto* key:{"nodes","groups"}) { const auto entries=edits.value(key).toObject(); for (auto entry=entries.begin();entry!=entries.end();++entry) if (!proxies.contains(entry.key())||(QString(key)=="groups"&&!proxies.value(entry.key()).toObject().value("all").isArray())) { done(Result::fail("Core node or proxy group readback is incomplete; restoring the previous profile")); return; } }
            done({});
        });
    });
}
void AppController::verifyRuleOverlay(const QStringList& prepend, const QStringList& append, int expectedCount, Completion done) {
    if (prepend.isEmpty() && append.isEmpty() && expectedCount < 0) { done({}); return; }
    api_.rules( [prepend, append, expectedCount, done = std::move(done)](Result r) mutable {
        if (!r.ok) { done(r); return; }
        const auto observed = r.data.value("rules").toArray();
        if (observed.size() < prepend.size() + append.size() || (expectedCount >= 0 && observed.size() != expectedCount)) { done(Result::fail("Core rule count readback does not match")); return; }
        const auto matches = [&](const QStringList& rules, int offset) {
            for (int i=0;i<rules.size();++i) { const auto parts=rules[i].split(','); auto expected=parts[0]; expected.remove('-'); const auto row=observed[i+offset].toObject(); auto type=row.value("type").toString(); type.remove('-'); if (expected.compare(type,Qt::CaseInsensitive)!=0 || row.value("proxy").toString()!=parts.value(parts[0]=="MATCH"?1:2).trimmed()) return false; }
            return true;
        };
        if (!matches(prepend,0) || !matches(append,observed.size()-append.size())) { done(Result::fail("Core prepend/append rule readback does not match")); return; }
        done({});
    });
}
void AppController::stopCore() {
    const OperationScope operation(this, OperationId::CoreStop);
    if (!begin(localized("AppControllerRuntime","Safely stopping the core"))) return;
    stopOwnedRuntime(this,proxy_,&core_,[this](const Result& result){applyProxyObservation(result);},[this](RuntimeStopResult stopped){
        if(!stopped.stopAttempted){finish(stopped.result);return;}
        proxies_={};emit proxiesChanged();auto next=settings_;next.desiredProxy=false;
        saveSnapshot(next,profiles_,[this,stopped](Result saved){finish(saved.ok?stopped.result:saved);});
    });
}
void AppController::setTunEnabled(bool enabled) { updateTunOptions(enabled,settings_.tunStack,settings_.tunStrictRoute); }
void AppController::inspectTunService(Completion done) {
    const auto platform=platform_; const auto path=settings_.corePath;
    runTask(this,[platform,path] { auto result=platform->tunServiceInfo(false); if (result.ok) { QByteArray bytes; result.data["client_core_matches"]=readFile(path,bytes,128*1024*1024).ok&&QCryptographicHash::hash(bytes,QCryptographicHash::Sha256).toHex()==TunCoreSha256; } return result; },[this,done=std::move(done)](Result r) mutable { if (r.ok) r.data["session"]=core_.tunObservation(); done(r); });
}
void AppController::inspectNetworkInterfaces(Completion done) { const auto platform=platform_; runTask(this,[platform] { return platform->networkInterfaces(); },[done=std::move(done)](Result result) mutable { done(result); }); }
void AppController::repairTunService() {
    const OperationScope operation(this, OperationId::TunServiceRepair);
    if (sessionGate().blocks(SessionIntent::TunServiceMaintenance)) { refuseOperation(Result::fail(sessionGate().reason(SessionIntent::TunServiceMaintenance)),"CLEANUP_REQUIRED"); return; }
    if (smoke_||state_.tunObserved||settings_.tunEnabled||state_.core==CoreState::Failed) { refuseOperation(Result::fail(localized("AppControllerRuntime","Disable TUN and confirm cleanup before repairing the service; smoke mode does not install services"))); return; }
    if (!begin(localized("AppControllerRuntime","Repairing the TUN service; confirm Windows administrator authorization"))) return;
    const auto platform=platform_; const auto helper=QCoreApplication::applicationDirPath()+"/BanapigTunService.exe";
    runTask(this,[platform,helper] { return platform->repairTunService(helper); },[this](Result result) { finish(result); });
}
void AppController::retryTunCleanup() {
    const OperationScope operation(this, OperationId::TunCleanupRetry);
    if (smoke_||state_.ready||state_.core==CoreState::Starting||state_.core==CoreState::Stopping) { refuseOperation(Result::fail(localized("AppControllerRuntime","Stop the core and confirm TUN cleanup first; smoke mode does not operate real services"))); return; }
    if (!begin(localized("AppControllerRuntime","Confirming the previous TUN session and route cleanup"))) return;
    core_.confirmTunCleanup([this](Result stopped) { if (!stopped.ok) { finish(stopped); return; } const auto proxy=proxy_; runTask(this,[proxy] { return proxy->release(); },[this](Result released) { applyProxyObservation(released); if (!released.ok) { finish(released); return; } auto next=settings_; next.tunEnabled=false; next.desiredProxy=false; saveSnapshot(next,profiles_,[this](Result saved) { finish(saved); }); }); });
}
void AppController::manageTunService(bool install) {
    const OperationScope operation(this, OperationId::TunServiceManage);
    if (sessionGate().blocks(SessionIntent::TunServiceMaintenance)) { refuseOperation(Result::fail(sessionGate().reason(SessionIntent::TunServiceMaintenance)),"CLEANUP_REQUIRED"); return; }
    if (smoke_||state_.tunObserved||settings_.tunEnabled||state_.core==CoreState::Failed) { refuseOperation(Result::fail(localized("AppControllerRuntime","Disable TUN and confirm the core is stopped before installing or removing the service; isolated smoke mode does not install system services"))); return; }
    if (!begin(install?localized("AppControllerRuntime","Installing the TUN service; confirm Windows administrator authorization"):localized("AppControllerRuntime","Removing the TUN service; confirm Windows administrator authorization"))) return;
    const auto platform=platform_; const auto helper=QCoreApplication::applicationDirPath()+"/BanapigTunService.exe";
    runTask(this,[platform,install,helper] { return platform->manageTunService(install,helper); },[this](Result r) { finish(r); });
}
void AppController::updateTunOptions(bool enabled,const QString& stack,bool strictRoute) {
    const OperationScope operation(this, OperationId::TunToggle);
    auto next=settings_; next.tunEnabled=enabled; next.tunStack=stack; next.tunStrictRoute=strictRoute; updateTunSettings(next,QJsonValue(QJsonValue::Undefined),OperationId::TunToggle);
}
void AppController::updateTunSettings(const Settings& options,const QJsonValue& expected,OperationId id) {
    const OperationScope operation(this, id);
    if (options.tunEnabled&&sessionGate().blocks(SessionIntent::TunEnable)) { refuseOperation(Result::fail(sessionGate().reason(SessionIntent::TunEnable)),"CLEANUP_REQUIRED"); return; }
    if (!expected.isUndefined()&&(!expected.isObject()||expected.toObject()!=tunOptionsJson(settings_))) { refuseOperation(Result::fail(localized("AppControllerRuntime","TUN settings changed in another window; reopen it. Your draft was kept"))); return; }
    auto next=settings_; next.tunEnabled=options.tunEnabled; next.tunStack=options.tunStack; next.tunStrictRoute=options.tunStrictRoute; next.tunExcludeRoutes=options.tunExcludeRoutes; next.tunMtu=options.tunMtu; next.tunDnsHijack=options.tunDnsHijack; const bool enabled=next.tunEnabled;
    if (!validTunOptions(next)) { refuseOperation(Result::fail(localized("AppControllerRuntime","Invalid TUN network stack option"))); return; }
    if (!enabled&&!settings_.tunEnabled&&!state_.tunObserved&&core_.state()!=CoreState::Failed) {
        if (!beginPreferences(localized("AppControllerRuntime","Saving TUN options"))) return;
        saveSnapshot(next,profiles_,[this](Result saved) { finish(saved); }); return;
    }
    const int i=profileIndex(settings_.activeProfile);
    if (enabled&&i<0) { refuseOperation(Result::fail(localized("AppControllerRuntime","Activate a subscription before enabling TUN"))); return; }
    if (!begin(enabled?localized("AppControllerRuntime","Validating and enabling TUN"):localized("AppControllerRuntime","Disabling TUN and restoring the ordinary proxy"))) return;
    const auto platform=platform_; const bool running=core_.state()==CoreState::Running;
    runTask(this,[platform,next] {
        if (!next.tunEnabled) return Result{};
        const auto info=platform->tunServiceInfo(false); if (!info.ok) return info; if (!info.data.value("installed").toBool()) return Result::fail(localized("AppControllerRuntime","Install the TUN service in settings first"));
        if (info.data.contains("core_matches")&&!info.data.value("core_matches").toBool()) return Result::fail(localized("AppControllerRuntime","The installed service core does not match; disable TUN and repair the service"));
        if ((!next.tunExcludeRoutes.isEmpty()||next.tunMtu!=1500||!next.tunDnsHijack)&&!info.data.value("advanced_options").toBool()) return Result::fail(localized("AppControllerRuntime","The installed service does not support advanced options; disable TUN and repair the service"));
        QByteArray bytes; if (!readFile(next.corePath,bytes,128*1024*1024).ok||QCryptographicHash::hash(bytes,QCryptographicHash::Sha256).toHex()!=TunCoreSha256) return Result::fail(localized("AppControllerRuntime","The TUN service supports only the pinned bundled Mihomo; restore the bundled core")); return Result{};
    },[this,next,i,running](Result r) {
        if (!r.ok) { finish(r); return; }
        if (exitPending_) { finish(Result::fail(localized("AppControllerRuntime","TUN change cancelled"))); return; }
        if (!running&&!next.tunEnabled) { core_.stop([this,next](Result stopped) { if (!stopped.ok) { finish(stopped); return; } saveSnapshot(next,profiles_,[this](Result saved) { finish(saved); }); }); return; }
        if (i<0||i>=profiles_.size()) { finish(Result::fail(localized("AppControllerRuntime","The active subscription does not exist"))); return; }
        prepareActivation(profiles_[i],profiles_[i].active.isEmpty()?profiles_[i].candidate:profiles_[i].active,next,true,ActivationRuntime::SavedIntent);
    });
}
void AppController::setSystemProxy(bool enabled, bool allowExternal) {
    const OperationScope operation(this, OperationId::SystemProxy);
    if (enabled&&sessionGate().blocks(SessionIntent::ProxyTakeover)) { refuseOperation(Result::fail(sessionGate().reason(SessionIntent::ProxyTakeover)),"CLEANUP_REQUIRED"); return; }
    if (enabled && (!state_.ready || core_.state() != CoreState::Running)) { refuseOperation(Result::fail(localized("AppControllerRuntime","The core is not ready; the system proxy is unchanged"))); return; }
    if (!begin(enabled ? localized("AppControllerRuntime","Taking over the system proxy") : localized("AppControllerRuntime","Restoring the system proxy"))) return;
    proxyRestoreAllowed_ = true;
    const auto proxy = proxy_; const int port = settings_.mixedPort; const auto bypass=settings_.proxyBypass;
    runTask(this, [proxy, port, enabled, allowExternal,bypass] { return enabled ? proxy->acquire(port, allowExternal,bypass) : proxy->release(); }, [this, enabled](Result r) {
        applyProxyObservation(r);
        if (!r.ok) { finish(r); return; }
        auto settings = settings_; settings.desiredProxy = enabled;
        saveSnapshot(settings, profiles_, [this, r](Result saved) { finish(saved.ok ? r : saved); });
    });
}
void AppController::setMode(const QString& mode) {
    const OperationScope operation(this, OperationId::ModeSwitch);
    // P3 遗留：早退拒绝也带当前操作归属，否则页面级结果会按 Unspecified 落进状态栏。
    if (!QStringList{"rule","global","direct"}.contains(mode) || !state_.ready) { refuseOperation(Result::fail(localized("AppControllerRuntime","The core is not ready or the mode is invalid"))); return; }
    if (!begin(localized("AppControllerRuntime","Switching proxy mode"))) return;
    api_.setMode(mode, [this, mode](Result written) {
        api_.configInfo([this, mode, written](CoreObservation<CoreConfigInfo> observed) {
            if (observed.ok()) { state_.mode = observed.value.mode; state_.lastObservedMode.clear(); }
            else { if (!state_.mode.isEmpty()) state_.lastObservedMode=state_.mode; state_.mode.clear(); }
            finish(observed.ok() && state_.mode == mode ? Result{} : !observed.ok() ? observed.result : !written.ok ? written : Result::fail("Proxy mode readback does not match"));
        });
    });
}
void AppController::selectMember(const QString& group, const QString& member) {
    const OperationScope operation(this, OperationId::MemberSelect);
    if (!state_.ready) { refuseOperation(Result::fail(localized("AppControllerRuntime","The core is not ready"))); return; }
    const auto selected = proxies_.value(group).toObject();
    if (!QStringList{"Selector","URLTest","Fallback"}.contains(selected.value("type").toString())) { refuseOperation(Result::fail(localized("AppControllerRuntime","This proxy group does not support manual selection"))); return; }
    if (!selected.value("all").toArray().contains(member)) { refuseOperation(Result::fail(localized("AppControllerRuntime","The group member is unavailable"))); return; }
    if (!begin(localized("AppControllerRuntime","Switching the proxy group member"))) return;
    const auto apply=[this,group,member](QStringList affected,int skipped) {
    const auto complete=[this,affected,skipped](Result stored) { if (!stored.ok) { finish(stored); return; } closeAffectedConnections(affected,skipped,[this](Result result) { finish(result); }); };
    api_.select(group, member, [this, group, member,complete](Result written) {
        api_.proxy(group, [this, group, member, written,complete](Result observed) {
            if (observed.ok) { state_.unconfirmedGroups.removeAll(group); proxies_[group] = observed.data; }
            else if (!state_.unconfirmedGroups.contains(group)) state_.unconfirmedGroups.append(group);
            emit proxiesChanged();
            if (!observed.ok || observed.data.value("now").toString() != member) { finish(!observed.ok ? observed : !written.ok ? written : Result::fail("Node selection readback does not match")); return; }
            const int i = profileIndex(settings_.activeProfile);
            if (i < 0 || !profiles_[i].rememberSelections) { complete({}); return; }
            auto next = profiles_; next[i].selections[group] = member;
            if (group.size() <= 512 && member.size() <= 512) {
                QJsonArray recent{QJsonObject{{"group",group},{"member",member}}};
                for (const auto& value : next[i].recentSelections) if (value.toObject().value("group").toString() != group || value.toObject().value("member").toString() != member) { if (recent.size() < 32) recent.append(value); }
                next[i].recentSelections = recent;
            }
            saveSnapshot(settings_, next, complete);
        });
    });
    };
    if (!nodePreferences().value("disconnect_affected").toBool() || selected.value("now").toString()==member) { apply({},0); return; }
    api_.connections([this,group,apply](Result result) {
        if (!result.ok||(!result.data.value("connections").isArray()&&!result.data.value("connections").isNull())) { finish(result.ok?Result::fail(localized("AppControllerRuntime","Connections before switching could not be confirmed; the node was not switched")):result); return; }
        QStringList ids; int skipped=0; QSet<QString> seen;
        for (const auto& value:result.data.value("connections").toArray()) { const auto row=value.toObject(); const auto chains=row.value("chains").toArray(); const auto id=row.value("id").toString(); if (!chains.contains(group)||!isId(id)||seen.contains(id)) continue; seen.insert(id); if (ids.size()<32) ids.append(id); else ++skipped; }
        apply(ids,skipped);
    },1500);
}
void AppController::reconcileSelections(Profile profile, std::function<void(Result, Profile)> done) {
    if (!profile.rememberSelections || profile.selections.isEmpty()) { done({}, profile); return; }
    api_.proxyGroups([this, profile, done = std::move(done)](CoreObservation<CoreProxyGroups> observed) mutable {
        if (!observed.ok()) { done(observed.result, profile); return; }
        restoreSelectionList(profile, observed.value.groups, profile.selections.keys(), std::move(done));
    });
}
void AppController::closeAffectedConnections(const QStringList& ids,int skipped,Completion done) {
    if (ids.isEmpty()) { done(skipped?Result::notice(localized("AppControllerRuntime","Node switched; connections kept: %1").arg(skipped)):Result{}); return; }
    struct Batch { QStringList queue; int inFlight=0; }; auto state=std::make_shared<Batch>(); state->queue=ids; auto pump=std::make_shared<std::function<void()>>();
    const std::weak_ptr<std::function<void()>> weak=pump;
    *pump=[this,state,weak,ids,skipped,done] {
        const auto continuation=weak.lock(); if (!continuation) return;
        if (state->queue.isEmpty()&&state->inFlight==0) {
            const auto finalize=[this,ids,skipped,done] {
            api_.connections([this,ids,skipped,done](Result result) {
                if (!result.ok || (!result.data.value("connections").isArray()&&!result.data.value("connections").isNull())) { done(Result::notice(localized("AppControllerRuntime","Node switched; affected connection closure could not be confirmed"))); return; }
                int remaining=0; for (const auto& value:result.data.value("connections").toArray()) if (ids.contains(value.toObject().value("id").toString())) ++remaining;
                if (connectionsVisible_) { acceptConnectionSnapshot(result.data); emit connectionsChanged(); }
                done(Result::notice(localized("AppControllerRuntime","Node switched; affected connections closed: %1, kept: %2").arg(ids.size()-remaining).arg(remaining+skipped)));
            },1500); };
            finalize(); return;
        }
        while (state->inFlight<3&&!state->queue.isEmpty()) { const auto id=state->queue.takeFirst(); ++state->inFlight; api_.closeConnection(id,[state,continuation](Result) { --state->inFlight; (*continuation)(); },1500); }
    }; (*pump)();
}
void AppController::restoreSelectionList(Profile profile, QJsonObject proxies, QStringList groups, std::function<void(Result, Profile)> done) {
    if (groups.isEmpty()) { done({}, profile); return; }
    const auto group = groups.takeFirst(); const auto member = profile.selections.value(group).toString(); const auto current = proxies.value(group).toObject();
    if (!current.value("all").toArray().contains(member) || !QStringList{"Selector","URLTest","Fallback"}.contains(current.value("type").toString())) {
        profile.selections.remove(group); diagnostics_.append("app", QStringLiteral("The previous member is unavailable in the new profile; using the core default"));
        restoreSelectionList(profile, proxies, groups, std::move(done)); return;
    }
    api_.select(group, member, [this, profile, proxies, groups, group, member, done = std::move(done)](Result written) mutable {
        api_.proxy(group, [this, profile, proxies, groups, member, written, done = std::move(done)](Result observed) mutable {
            if (!observed.ok || observed.data.value("now").toString() != member) { done(!observed.ok ? observed : !written.ok ? written : Result::fail("Saved node selection readback does not match"), profile); return; }
            restoreSelectionList(profile, proxies, groups, std::move(done));
        });
    });
}
void AppController::clearAutomaticSelection(const QString& group) {
    const auto type = proxies_.value(group).toObject().value("type").toString();
    if (!state_.ready || !QStringList{"URLTest","Fallback"}.contains(type)) { reportOperation(Result::fail(localized("AppControllerRuntime","Only automatic groups support removing a manual pin")),OperationId::Unspecified); return; }
    if (!begin(localized("AppControllerRuntime","Restoring automatic selection"))) return;
    api_.releaseAutomaticGroup(group, [this, group](Result written) {
        api_.proxy(group, [this, group, written](Result observed) {
            if (!observed.ok || !observed.data.value("fixed").toString().isEmpty()) { finish(!observed.ok ? observed : !written.ok ? written : Result::fail(localized("AppControllerRuntime","The automatic group is still pinned"))); return; }
            proxies_[group] = observed.data; emit proxiesChanged();
            const int i = profileIndex(settings_.activeProfile); if (i < 0) { finish({}); return; }
            auto next = profiles_; next[i].selections.remove(group); saveSnapshot(settings_, next, [this](Result r) { finish(r); });
        });
    });
}
void AppController::refresh(bool inspectProxy) {
    // 明确的重新检查只读OS快照；共用串行门，防止连续点击堆积worker。
    if(inspectProxy){
        if(!beginPreferences(localized("AppControllerRuntime","Checking the system proxy")))return;
        const auto proxy=proxy_;
        runTask(this,[proxy]{return proxy->inspect();},[this](Result result){applyProxyObservation(result);finish(result);});
        return;
    }
    if (!state_.ready || state_.exiting) return;
    const auto generation = state_.generation;
    api_.proxyGroups([this, generation](CoreObservation<CoreProxyGroups> observed) { if (generation == state_.generation && observed.ok()) { proxies_ = observed.value.groups; state_.unconfirmedGroups.clear(); publish(); emit proxiesChanged(); } });
}
void AppController::updateSettings(const Settings& desired) {
    const OperationScope operation(this, OperationId::SettingsApply);
    if (!Translation::validPreference(desired.language)) { refuseOperation(Result::fail(localized("Settings","Invalid language preference"))); return; }
    auto withoutLanguage=desired;withoutLanguage.language=settings_.language;
    if(desired.language!=settings_.language&&withoutLanguage.toJson()==settings_.toJson()){
        if(!beginPreferences(localized("Settings","Saving language")))return;
        saveSnapshot(desired,profiles_,[this](Result result){finish(result);});return;
    }
    if (desired.uiDensity < -1 || desired.uiDensity > 1 || !validAppearance(desired.appearance,desired.textScale) || !QStringList{"native","integrated"}.contains(desired.windowChrome)) { refuseOperation(Result::fail(localized("AppControllerRuntime","Invalid appearance, text scale or window bar option"))); return; }
    auto withoutAppearance=desired; withoutAppearance.appearance=settings_.appearance; withoutAppearance.textScale=settings_.textScale; withoutAppearance.windowChrome=settings_.windowChrome; withoutAppearance.uiDensity=settings_.uiDensity;
    if (withoutAppearance.toJson()==settings_.toJson()&&(desired.appearance!=settings_.appearance||desired.textScale!=settings_.textScale||desired.windowChrome!=settings_.windowChrome||desired.uiDensity!=settings_.uiDensity)) { updateAppearance(desired.appearance,desired.textScale,desired.windowChrome,desired.uiDensity); return; }
    if (desired.startupPage<0 || desired.startupPage>7 || !QStringList{"show","proxy-page","toggle-proxy"}.contains(desired.trayClick) ||
        !QStringList{"source","enabled","disabled"}.contains(desired.ipv6Mode) || !QStringList{"source","enabled","disabled"}.contains(desired.unifiedDelayMode)) { refuseOperation(Result::fail(localized("AppControllerRuntime","Invalid settings option"))); return; }
    if (!validTestUrl(desired.testUrl)) { refuseOperation(Result::fail(localized("AppControllerRuntime","The connectivity test URL must be HTTP/HTTPS without credentials or fragments"))); return; }
    if (desired.mixedPort < 1024 || desired.mixedPort > 65535 || !QStringList{"debug","info","warning","error","silent"}.contains(desired.logLevel)) {
        refuseOperation(Result::fail(localized("AppControllerRuntime","Invalid port or log level"))); return;
    }
    if (!begin(localized("AppControllerRuntime","Applying settings"))) return;
    protectMajorChange([this,desired] {
    const bool reconfigure = core_.state() == CoreState::Running &&
        (desired.mixedPort != settings_.mixedPort || desired.logLevel != settings_.logLevel || desired.corePath != settings_.corePath || desired.ipv6Mode!=settings_.ipv6Mode || desired.unifiedDelayMode!=settings_.unifiedDelayMode);
    auto preferences = settings_; preferences.autoStart = desired.autoStart; preferences.silentStart = desired.silentStart;
    preferences.startCore = desired.startCore; preferences.restoreProxy = desired.restoreProxy; preferences.lightweight = desired.lightweight;
    preferences.testUrl = desired.testUrl;
    preferences.appearance=desired.appearance; preferences.language=desired.language; preferences.textScale=desired.textScale; preferences.windowChrome=desired.windowChrome; preferences.uiDensity=desired.uiDensity;
    preferences.startupPage=desired.startupPage; preferences.trayClick=desired.trayClick;
    const auto platform = platform_; const auto executable = ManagedAppUpdate::entryExecutable();
    const bool autoChanged = preferences.autoStart != settings_.autoStart;
    runTask(this, [platform, executable, autoChanged, preferences] {
        auto written = autoChanged ? platform->autoStart(preferences.autoStart, executable) : Result{};
        const auto observed = platform->readAutoStart(executable);
        if (autoChanged && written.ok && (!observed.ok || observed.data.value("enabled").toBool() != preferences.autoStart)) written = Result::fail("Login startup readback failed or does not match");
        written.data["auto_start_known"] = observed.ok; written.data["auto_start_enabled"] = observed.data.value("enabled").toBool(); written.data["auto_start_conflict"] = observed.data.value("conflict").toBool();
        return written;
    }, [this, desired, preferences, reconfigure](Result r) mutable {
            state_.autoStartKnown = r.data.value("auto_start_known").toBool(); state_.autoStartEnabled = r.data.value("auto_start_enabled").toBool(); state_.autoStartConflict = r.data.value("auto_start_conflict").toBool();
            if (state_.autoStartKnown) { settings_.autoStart = state_.autoStartEnabled; preferences.autoStart = state_.autoStartEnabled; }
            emit profilesChanged(); publish();
            if (!r.ok) { finish(r); return; }
            if (!reconfigure) { preferences.mixedPort = desired.mixedPort; preferences.logLevel = desired.logLevel; preferences.corePath = desired.corePath; preferences.ipv6Mode=desired.ipv6Mode; preferences.unifiedDelayMode=desired.unifiedDelayMode; }
            saveSnapshot(preferences, profiles_, [this, desired, reconfigure](Result saved) {
                if (!saved.ok || !reconfigure) { finish(saved); return; }
                auto runtime = settings_; runtime.mixedPort = desired.mixedPort; runtime.logLevel = desired.logLevel; runtime.corePath = desired.corePath; runtime.ipv6Mode=desired.ipv6Mode; runtime.unifiedDelayMode=desired.unifiedDelayMode;
                const int i = profileIndex(settings_.activeProfile);
                if (i < 0) { finish(Result::fail(localized("AppControllerRuntime","The active subscription does not exist"))); return; }
                prepareActivation(profiles_[i], profiles_[i].active, runtime);
            });
        });
    });
}
}
