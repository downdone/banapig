// CONTRACT owner=app layer=app
// invariant: activation按阶段单向推进；只有恢复成功的旧状态保留原失败恢复类别
// forbidden: 失败时提交候选；用exit或请求值代替观测；将恢复失败标成可原样重试
// lifecycle: Controller串行拥有事务，worker结果经阶段与身份检查后进入下一阶段
// tests: engine, tun_tests
// spec: docs/api-contracts.md
#include "domain/RuntimeFailure.h"
#include "AppController.h"
#include "platform/ProxyCoordinator.h"
#include "profile/ProfileStore.h"
#include "common/Async.h"

namespace banapig {
struct AppController::ActivationTransaction {
    Stage stage=Stage::Release;
    PreparedProfile prepared;
    Settings nextSettings, previousSettings, runtimeSettings, previousRuntimeSettings;
    QVector<Profile> previousProfiles;
    bool wasRunning=false, allowExternalProxy=false;
    bool advance(Stage expected,Stage next) {
        if (stage!=expected) return false;
        stage=next; return true;
    }
};

void AppController::transact(PreparedProfile prepared, Settings nextSettings, ActivationRuntime mode, bool allowExternalProxy) {
    const auto runtime=activationSettings(nextSettings,mode);
    if (runtime.tunEnabled&&sessionGate().blocks(SessionIntent::ProfileActivation,true)) { finish(runtimeFailure("CLEANUP_REQUIRED",sessionGate().reason(SessionIntent::ProfileActivation,true))); return; }
    if (!changeBackupDone_ && settings_.localBackup.value("before_changes").toBool()) {
        protectMajorChange([this,prepared,nextSettings,mode,allowExternalProxy] { transact(prepared,nextSettings,mode,allowExternalProxy); });
        return;
    }
    auto transaction=std::make_shared<ActivationTransaction>();
    transaction->prepared=std::move(prepared);
    transaction->allowExternalProxy=allowExternalProxy;
    transaction->nextSettings=std::move(nextSettings);
    transaction->runtimeSettings=runtime;
    if(mode!=ActivationRuntime::SavedIntent) proxyRestoreAllowed_=runtime.desiredProxy;
    transaction->previousSettings=settings_;
    transaction->previousProfiles=profiles_;
    transaction->wasRunning=core_.state()==CoreState::Running;
    transaction->previousRuntimeSettings=activationSettings(settings_,ActivationRuntime::PreserveObserved);
    releaseForActivation(transaction);
}
void AppController::releaseForActivation(Activation transaction) {
    const auto proxy=proxy_;
    runTask(this,[proxy] { return proxy->release(); },[this,transaction](Result released) {
        if (!transaction->advance(Stage::Release,Stage::Stop)) return;
        applyProxyObservation(released);
        if (!released.ok&&!released.data.value("conflict").toBool()) {
            transaction->stage=Stage::Completed; finish(released); return;
        }
        stopForActivation(transaction);
    });
}
void AppController::stopForActivation(Activation transaction) {
    core_.stop([this,transaction](Result stopped) {
        if (!transaction->advance(Stage::Stop,Stage::Start)) return;
        if (!stopped.ok) { transaction->stage=Stage::Completed; finish(stopped); return; }
        startForActivation(transaction);
    });
}
void AppController::startForActivation(Activation transaction) {
    const auto& settings=transaction->runtimeSettings;
    const auto& prepared=transaction->prepared;
    core_.start(settings.corePath,prepared.configPath,prepared.workPath,settings.mixedPort,
        prepared.apiPort,prepared.secret,[this,transaction](Result started) {
            if (!transaction->advance(Stage::Start,Stage::Verify)) return;
            if (!started.ok) { failActivation(transaction,started); return; }
            verifyActivation(transaction,started);
        },settings.tunEnabled);
}
void AppController::verifyActivation(Activation transaction, Result started) {
    const auto& prepared=transaction->prepared;
    const auto& settings=transaction->runtimeSettings;
    const auto reject=[this,transaction](const QString& error) { failActivation(transaction,Result::fail(error)); };
    if (!prepared.expectedCoreVersion.isEmpty()&&started.data.value("version").toString()!=prepared.expectedCoreVersion) {
        reject("The new runtime core version differs from preflight"); return;
    }
    for (const auto& pair:QList<QPair<QString,QString>>{{"ipv6",settings.ipv6Mode},{"unified-delay",settings.unifiedDelayMode}}) {
        if (pair.second!="source"&&(!started.data.value(pair.first).isBool()||started.data.value(pair.first).toBool()!=(pair.second=="enabled"))) {
            reject("Core option readback does not match"); return;
        }
    }
    if (settings.tunEnabled) {
        const auto tun=started.data.value("tun").toObject();
        if (tun.value("stack").toString().toLower()!=settings.tunStack||tun.value("device")!="Banapig"
            ||!tun.value("auto-route").toBool()||!tun.value("auto-detect-interface").toBool()
            ||tun.value("strict-route").toBool()!=settings.tunStrictRoute||tun.value("mtu").toInt()!=settings.tunMtu
            ||tun.value("route-exclude-address").toArray()!=QJsonArray::fromStringList(settings.tunExcludeRoutes)
            ||tun.value("dns-hijack").toArray()!=(settings.tunDnsHijack?QJsonArray{"any:53"}:QJsonArray{})) {
            reject("TUN option readback does not match"); return;
        }
        const auto adapter=core_.tunObservation();
        if (adapter.contains("mtu")&&adapter.value("mtu").toInt()!=settings.tunMtu) {
            reject("TUN interface MTU readback does not match"); return;
        }
    }
    state_.ready=true; state_.tunObserved=settings.tunEnabled;
    state_.mode=started.data.value("mode").toString("rule").toLower();
    state_.coreVersion=started.data.value("version").toString();
    verifyProfileOverrides(prepared.profile,prepared.expectedRuleCount,[this,transaction](Result verified) {
        if (!transaction->advance(Stage::Verify,Stage::Select)) return;
        if (!verified.ok) { failActivation(transaction,verified); return; }
        reconcileActivation(transaction);
    });
}
void AppController::reconcileActivation(Activation transaction) {
    reconcileSelections(transaction->prepared.profile,[this,transaction](Result selected,Profile profile) {
        if (!transaction->advance(Stage::Select,Stage::Save)) return;
        if (!selected.ok) { failActivation(transaction,selected); return; }
        commitActivation(transaction,std::move(profile));
    });
}
void AppController::commitActivation(Activation transaction, Profile profile) {
    auto next=profiles_;
    const int i=profileIndex(profile.id);
    if (i<0) { failActivation(transaction,Result::fail("The subscription index disappeared during activation")); return; }
    profile.lastGood=next[i].active; profile.active=transaction->prepared.version; next[i]=profile;
    transaction->nextSettings.activeProfile=profile.id;
    saveSnapshot(transaction->nextSettings,next,[this,transaction](Result saved) {
        if (!transaction->advance(Stage::Save,Stage::Resume)) return;
        if (!saved.ok) { failActivation(transaction,saved); return; }
        updateDiagnosticStream(); refresh();
        resumeDesiredProxy([this,transaction](Result result) {
            if (transaction->advance(Stage::Resume,Stage::Completed)) finish(result);
        },transaction->allowExternalProxy);
    });
}
void AppController::failActivation(Activation transaction,const Result& error) {
    if (transaction->stage==Stage::Completed) return;
    transaction->stage=Stage::Completed;
    restorePrevious(transaction->previousSettings,transaction->previousProfiles,transaction->wasRunning,error,transaction->previousRuntimeSettings);
}

struct AppController::RollbackTransaction {
    Settings settings, runtimeSettings;
    QVector<Profile> profiles;
    Result failure;
    Result outcome(const QString& context,bool recovered=false) const {
        return recovered ? runtimeFailure(failure.data.value("code").toString(),failure.error+context) : Result::fail(failure.error+context);
    }
    int index=-1;
};
void AppController::restorePrevious(Settings settings,QVector<Profile> profiles,bool wasRunning,const Result& failure,Settings runtime) {
    auto transaction=std::make_shared<RollbackTransaction>();
    transaction->settings=std::move(settings); transaction->profiles=std::move(profiles); transaction->failure=failure;
    transaction->runtimeSettings=std::move(runtime);
    proxyRestoreAllowed_=transaction->runtimeSettings.desiredProxy;
    core_.stop([this,transaction,wasRunning](Result stopped) {
        if (!stopped.ok||!wasRunning) { finish(transaction->outcome("; the candidate was not committed and the system proxy was not taken over",stopped.ok)); return; }
        prepareRollback(transaction);
    });
}
void AppController::prepareRollback(Rollback transaction) {
    for (int i=0;i<transaction->profiles.size();++i)
        if (transaction->profiles[i].id==transaction->settings.activeProfile) transaction->index=i;
    if (transaction->index<0) { finish(transaction->outcome("; the previous subscription is missing; the core stopped safely")); return; }
    const auto profile=transaction->profiles[transaction->index];
    const auto settings=transaction->runtimeSettings;
    const auto store=store_; const int port=chooseApiPort(); const auto secret=createSecret();
    if (port<=0) { finish(transaction->outcome("; local ephemeral ports are exhausted; could not recreate the API port")); return; }
    runTask(this,[store,profile,settings,port,secret] { return store->prepareExisting(profile,profile.active,settings,port,secret,false); },
        [this,transaction](PreparedProfile rollback) {
            if (!rollback.result.ok) { finish(transaction->outcome("; rollback preparation failed: "+rollback.result.error)); return; }
            startRollback(transaction,std::move(rollback));
        });
}
void AppController::startRollback(Rollback transaction,PreparedProfile prepared) {
    diagnostics_.setSecrets(prepared.secrets);
    const auto& settings=transaction->runtimeSettings;
    core_.start(settings.corePath,prepared.configPath,prepared.workPath,settings.mixedPort,prepared.apiPort,prepared.secret,
        [this,transaction,version=prepared.version](Result started) {
            if (!started.ok) { finish(transaction->outcome("; previous core recovery failed: "+started.error)); return; }
            state_.ready=true; state_.tunObserved=transaction->runtimeSettings.tunEnabled;
            state_.mode=started.data.value("mode").toString("rule").toLower(); state_.coreVersion=started.data.value("version").toString();
            reconcileSelections(transaction->profiles[transaction->index],[this,transaction,version](Result selected,Profile profile) {
                if (!selected.ok) { finish(transaction->outcome("; the previous core was restored, but node selection recovery failed: "+selected.error)); return; }
                commitRollback(transaction,std::move(profile),version);
            });
        },settings.tunEnabled);
}
void AppController::commitRollback(Rollback transaction,Profile profile,const QString& version) {
    profile.active=version; transaction->profiles[transaction->index]=std::move(profile);
    saveSnapshot(transaction->settings,transaction->profiles,[this,transaction](Result saved) {
        // A failed index rewrite does not erase the running rollback's observed state.
        updateDiagnosticStream(); refresh();
        if (!saved.ok) { finish(transaction->outcome("; the previous core was restored, but its index could not be saved")); return; }
        resumeDesiredProxy([this,transaction](Result result) {
            finish(transaction->outcome(result.ok?"; the previous runtime version was restored":"; the previous core was restored, but the proxy was not taken over: "+result.error,result.ok));
        });
    });
}
}
