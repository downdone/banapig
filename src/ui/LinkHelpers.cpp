#include "LinkHelpers.h"

#include "app/AppController.h"
#include "domain/LinkState.h"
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

QuickControlView proxyControlView(const AppState& state,bool hasProfile,bool tunnelBlocksProxy){
    const bool checked=state.proxy==ProxyState::Owned||state.tunObserved;
    return {checked,!tunnelBlocksProxy&&!state.busy&&!state.exiting&&!state.readOnly&&(hasProfile||checked),true,
        tunnelBlocksProxy?QString("等待隧道连接或清理完成"):QString("接管系统代理；必要时由软件准备运行。外部代理/PAC须确认接管。")};
}
bool tunnelNeedsReview(const WireGuardProfile& profile){
    return profile.summary.value("full_v4").toBool()||profile.summary.value("full_v6").toBool()||
        (!profile.active.isEmpty()&&profile.candidate!=profile.active);
}
QuickControlView tunnelControlView(const AppState& state,const TunnelDetail& detail,bool hasProfile,bool review){
    const bool canUse=!state.busy&&!state.exiting&&detail.phase.isEmpty();
    const bool standard=!detail.cleanupPending&&!detail.error.contains("服务")&&
        (detail.active||(hasProfile&&!review));
    return {detail.active,detail.active?canUse:canUse&&!state.readOnly&&detail.blockedReason.isEmpty(),standard,
        detail.active?QString("断开当前实际运行隧道"):QString("连接选中的隧道配置")};
}

} // namespace banapig
