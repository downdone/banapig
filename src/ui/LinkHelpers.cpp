#include <QCoreApplication>
#include <algorithm>
#include "LinkHelpers.h"

#include "app/AppController.h"
#include "domain/LinkState.h"
#include "domain/LocalizedText.h"
#include "domain/TunnelMetrics.h"

namespace banapig {

bool tunnelHoldsResources(const AppController& controller) {
    const auto link = controller.tunnelLink();
    if (!link) return false;
    return link->owns(OwnsTun) || link->owns(OwnsRouteLease) ||
           link->session == LinkSession::Starting;
}

bool tunnelBlocksProxyTakeover(const AppController& controller){
    const auto link=controller.tunnelLink();
    return tunnelHoldsResources(controller)&&link&&link->session!=LinkSession::Running;
}

LocalizedText proxyTakeoverHint(bool tunnelBlocks){
    return tunnelBlocks?localized("Status","Wait for the tunnel to connect or finish cleanup")
        :localized("Status","Use the system proxy. The core starts when needed; replacing an external proxy or PAC requires confirmation.");
}
QuickControlView proxyControlView(const AppController& controller){
    const auto& state=controller.state();
    const auto& profiles=controller.profiles();
    const bool selected=std::any_of(profiles.cbegin(),profiles.cend(),
        [&state](const Profile& profile){return profile.id==state.activeProfile;});
    return proxyControlView(state,selected,tunnelBlocksProxyTakeover(controller));
}
QuickControlView systemProxyControlView(const AppController& controller) {
    const auto& state=controller.state();
    const bool owned=state.proxy==ProxyState::Owned;
    const bool blocked=tunnelBlocksProxyTakeover(controller);
    // Releasing our OS proxy does not need another route lease or a ready core.
    return {owned,!state.busy&&!state.exiting&&!state.readOnly&&(owned||(!blocked&&state.ready)),true,
        proxyTakeoverHint(blocked&&!owned).render()};
}
QuickControlView proxyControlView(const AppState& state,bool hasProfile,bool tunnelBlocksProxy){
    const bool checked=state.proxy==ProxyState::Owned||state.tunObserved;
    return {checked,!tunnelBlocksProxy&&!state.busy&&!state.exiting&&!state.readOnly&&(hasProfile||checked),true,
        proxyTakeoverHint(tunnelBlocksProxy).render()};
}
bool tunnelNeedsReview(const WireGuardProfile& profile){
    return profile.summary.value("full_v4").toBool()||profile.summary.value("full_v6").toBool()||
        (!profile.active.isEmpty()&&profile.candidate!=profile.active);
}
QuickControlView tunnelControlView(const AppState& state,const TunnelDetail& detail,bool hasProfile,bool review){
    const bool canUse=!state.busy&&!state.exiting&&detail.phase.isEmpty();
    const bool standard=!detail.cleanupPending&&!detail.serviceIssue&&
        (detail.active||(hasProfile&&!review));
    return {detail.active,detail.active?canUse:canUse&&!state.readOnly&&detail.blockedReason.isEmpty(),standard,
        detail.active?QCoreApplication::translate("Status","Disconnect the active tunnel"):QCoreApplication::translate("Status","Connect the selected tunnel profile")};
}

} // namespace banapig
