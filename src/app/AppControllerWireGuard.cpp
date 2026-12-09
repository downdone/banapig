// CONTRACT owner=app layer=app
// invariant: WireGuard activation validates managed routes and DNS before acquiring the session
// forbidden: routing outside the managed policy or discarding cleanup evidence
// lifecycle: serialized lease owns activation, observation and pending recovery
// tests: wireguard_profile_tests, service_tests
// spec: docs/architecture.md
#include "domain/LocalizedText.h"
#include <QCoreApplication>
#include "AppController.h"
#include "profile/ProfileStore.h"
#include "common/Async.h"
#include <QHostInfo>
#include <QJsonArray>

namespace banapig {
namespace {
struct WireGuardInput {
    Result result;
    QByteArray source;
    QStringList hosts,endpoints;
    QList<int> lookups;
    int remaining=0;
    bool complete=false;
};
}

QString AppController::selectedWireGuardProfile() const {
    for(const auto& profile:wireGuardProfiles_)if(profile.id==settings_.selectedWireGuardProfile)return profile.id;
    return wireGuardProfiles_.isEmpty()?QString():wireGuardProfiles_.first().id;
}
void AppController::selectWireGuardProfile(const QString& id) {
    if(id==selectedWireGuardProfile())return;
    bool found=false;for(const auto& profile:wireGuardProfiles_)found|=profile.id==id;
    if(!found) {refuseOperation(Result::fail(localized("AppControllerWireGuard","The tunnel profile does not exist")));return;}
    if(!beginPreferences(localized("AppControllerWireGuard","Selecting the tunnel profile")))return;
    auto next=settings_;next.selectedWireGuardProfile=id;
    saveSnapshot(next,profiles_,[this](Result result){emit wireGuardChanged();finish(result);});
}

QString AppController::wireGuardConnectBlock() const {
    if (!wireGuardStoreError_.isEmpty()) return wireGuardStoreError_;
    if (state_.tunObserved||settings_.tunEnabled) return QCoreApplication::translate("AppControllerWireGuard","Disable proxy TUN first");
    return {};
}

SessionGate AppController::sessionGate() const {
    return {wireGuard_.leasePending(), wireGuard_.active(), wireGuardPhase_==QStringLiteral("connecting")};
}

void AppController::configureWireGuardObservationForTests(const QJsonObject& observation) {
    wireGuardObservationForTests_=observation;
    hasWireGuardObservationForTests_=true;
}

QJsonObject AppController::wireGuardObservation() const {
    auto seen=wireGuard_.observation();
    seen["active"]=wireGuard_.active();
    seen["cleanup_pending"]=sessionGate().cleanupPending();
    seen["profile_id"]=runningWireGuardProfile_;
    seen["phase"]=wireGuardPhase_;
    seen["error"]=wireGuardError_;
    seen["service_issue"]=wireGuardServiceIssue_;
    seen["sampled_at"]=wireGuardSample_;
    seen["connect_block"]=wireGuardConnectBlock();
    // 测试缝只覆盖指定键，不跳过上面的合并：否则这段主干在测试里永不执行（VP7）。
    if (hasWireGuardObservationForTests_) {
        for (auto it=wireGuardObservationForTests_.constBegin();it!=wireGuardObservationForTests_.constEnd();++it)
            seen[it.key()]=it.value();
    }
    return seen;
}

void AppController::compareWireGuardVersions(const QString& id, Completion done) {
    const auto entry=std::find_if(wireGuardProfiles_.cbegin(),wireGuardProfiles_.cend(),
        [&](const auto& profile) { return profile.id==id; });
    if (entry==wireGuardProfiles_.cend()) { done(Result::fail(localized("AppControllerWireGuard","The profile no longer exists"))); return; }
    const auto store=wireGuardStore_;
    runTask(this,[store,profile=*entry] {
        const auto baseline=profile.candidate==profile.active?profile.lastGood:profile.active;
        if (baseline.isEmpty()) return Result{};
        WireGuardConfig before, after;
        const auto oldResult=store->readVersion(profile.id,baseline,before);
        if (!oldResult.ok) return oldResult;
        const auto newResult=store->readVersion(profile.id,profile.candidate,after);
        if (!newResult.ok) return newResult;
        bool keysChanged=before.privateKey!=after.privateKey;
        bool peerSettingsChanged=before.peers.size()!=after.peers.size();
        for (qsizetype i=0; i<qMin(before.peers.size(),after.peers.size()); ++i) {
            const auto& old=before.peers[i];
            const auto& next=after.peers[i];
            keysChanged|=old.publicKey!=next.publicKey||old.presharedKey!=next.presharedKey;
            peerSettingsChanged|=old.endpointHost!=next.endpointHost||old.endpointPort!=next.endpointPort||old.keepalive!=next.keepalive;
        }
        return Result{true,{},{{"before",before.summary()},{"after",after.summary()},
            {"keys_changed",keysChanged},{"endpoints_changed",peerSettingsChanged},
            {"dns_changed",before.dns!=after.dns},{"interface_options_changed",before.mtu!=after.mtu||before.listenPort!=after.listenPort}}};
    },[done=std::move(done)](Result result) { done(std::move(result)); });
}

void AppController::finishWireGuard(Result result) {
    wireGuardPhase_.clear();
    wireGuardError_=result.ok?QString{}:result.error;
    wireGuardServiceIssue_=!result.ok&&result.data.value("recovery_target")=="service";
    const auto message=result.ok?result.data.value("notice").toString():result.error;
    if (!message.isEmpty()) diagnostics_.append("wireguard",message);
    emit wireGuardChanged();
    finish(result);
}

void AppController::connectWireGuard(const QString& id,const QString& expected) {
    auto entry=std::find_if(wireGuardProfiles_.cbegin(),wireGuardProfiles_.cend(),[&](const auto& profile) { return profile.id==id; });
    if (entry==wireGuardProfiles_.cend() ||
        (!expected.isEmpty() && entry->candidate!=expected && entry->active!=expected && entry->lastGood!=expected)) {
        reportOperation(Result::fail(localized("AppControllerWireGuard","The WireGuard profile changed; select it again")),OperationId::Unspecified);
        return;
    }
    const auto block=wireGuardConnectBlock();
    const auto gate=sessionGate();
    if (gate.blocks(SessionIntent::TunnelConnect)||!block.isEmpty()) {
        reportOperation(Result::fail(gate.blocks(SessionIntent::TunnelConnect)?gate.reason(SessionIntent::TunnelConnect):block),OperationId::Unspecified);
        return;
    }
    if (!begin(localized("AppControllerWireGuard","Connecting WireGuard"))) return;
    wireGuardPhase_="connecting";
    wireGuardError_.clear();wireGuardServiceIssue_=false;
    emit wireGuardChanged();
    const QString version=expected.isEmpty()?entry->candidate:expected;
    const auto store=wireGuardStore_;
    runTask(this,[store,id,version] {
        auto input=std::make_shared<WireGuardInput>();
        WireGuardConfig config;
        input->result=store->readVersion(id,version,config,&input->source);
        if (!input->result.ok) return input;
        if (input->result.data.value("full_v4").toBool()||input->result.data.value("full_v6").toBool()) {
            input->source.fill('\0');
            input->result=Result::fail(localized("AppControllerWireGuard","Only split-tunnel WireGuard profiles are currently supported"));
            return input;
        }
        const auto dns=checkWireGuardSplitDns(config);
        if(!dns.ok) {input->source.fill('\0');input->result=dns;return input;}
        for (const auto& peer:config.peers) input->hosts.append(peer.endpointHost);
        return input;
    },[this,store,id,version](std::shared_ptr<WireGuardInput> input) {
        if (!input->result.ok) { finishWireGuard(input->result); return; }
        const auto resolved=[this,store,id,version,input](Result result) {
            if (input->complete) return;
            input->complete=true;
            for (int lookup:input->lookups) QHostInfo::abortHostLookup(lookup);
            input->lookups.clear();
            if (!result.ok||exitPending_) {
                input->source.fill('\0');
                finishWireGuard(result.ok?Result::fail(localized("AppControllerWireGuard","WireGuard connection cancelled")):result);
                return;
            }
            wireGuard_.start(std::move(input->source),input->endpoints,[this,store,id,version](Result started) {
                if (!started.ok) { finishWireGuard(started); return; }
                runTask(this,[store,id,version] { return store->markStarted(id,version); },[this,id](WireGuardCatalog saved) {
                    if (!saved.result.ok) {
                        wireGuard_.stop([this,error=saved.result.error](Result stopped) {
                            finishWireGuard(stopped.ok?Result::fail(error):Result::fail(error+"; "+stopped.error));
                        });
                        return;
                    }
                    wireGuardProfiles_=std::move(saved.profiles);
                    runningWireGuardProfile_=wireGuard_.active()?id:QString{};
                    emit profilesChanged(); emit wireGuardChanged();
                    finishWireGuard(wireGuard_.active()?Result::notice(localized("AppControllerWireGuard","WireGuard split routes are active"))
                                              :Result::fail(localized("AppControllerWireGuard","The WireGuard session ended; confirm cleanup")));
                });
            });
        };
        for (qsizetype i=0;i<input->hosts.size();++i) {
            const auto& host=input->hosts[i];
            const QHostAddress literal(host);
            input->endpoints.append(literal.isNull()?QString{}:literal.toString());
            if (!literal.isNull()) continue;
            ++input->remaining;
            const auto lookup=QHostInfo::lookupHost(host,this,[input,i,resolved](const QHostInfo& entry) {
                if (input->complete) return;
                const auto list=entry.addresses();
                const auto found=std::find_if(list.begin(),list.end(),[](const auto& ip) {
                    return !ip.isNull()&&!ip.isLinkLocal()&&!ip.isMulticast()&&ip.scopeId().isEmpty();
                });
                if (entry.error()!=QHostInfo::NoError||found==list.end()) {
                    resolved(Result::fail(localized("AppControllerWireGuard","WireGuard endpoint resolution failed")));
                    return;
                }
                input->endpoints[i]=found->toString();
                if (--input->remaining==0) resolved({});
            });
            input->lookups.append(lookup);
        }
        if (!input->remaining) resolved({});
        else QTimer::singleShot(8000,this,[resolved] { resolved(Result::fail(localized("AppControllerWireGuard","WireGuard endpoint resolution timed out"))); });
    });
}

void AppController::disconnectWireGuard(bool verifyIdle) {
    const OperationScope operation(this, OperationId::WireGuardDisconnect);
    const auto gate=sessionGate();
    if (verifyIdle ? gate.tunnelActive||settings_.tunEnabled||state_.tunObserved : !gate.leaseHeld) {
        refuseOperation(Result::fail(localized("AppControllerWireGuard","There is no split tunnel to disconnect"))); return;
    }
    if (verifyIdle&&smoke_) { refuseOperation(Result::fail(localized("AppControllerWireGuard","Smoke mode does not disconnect tunnels"))); return; }
    if (!begin(localized("AppControllerWireGuard","Disconnecting WireGuard"),false,true)) return;
    wireGuardPhase_="disconnecting";
    wireGuardError_.clear();wireGuardServiceIssue_=false;
    emit wireGuardChanged();
    wireGuard_.stop([this](Result stopped) {
        if (!stopped.ok) { finishWireGuard(stopped); return; }
        finishWireGuard(Result::notice(localized("AppControllerWireGuard","WireGuard routes cleaned up")));
    },verifyIdle);
}
}
