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

QuickControlView proxyControlView(const AppState& state,bool hasProfile,bool tunnelResources){
    const bool checked=state.proxy==ProxyState::Owned||state.tunObserved;
    return {checked,!tunnelResources&&!state.busy&&!state.exiting&&!state.readOnly&&(hasProfile||checked),true,
        tunnelResources?QString("隧道运行期间使用本地代理"):QString("接管系统代理；必要时由软件准备运行。外部代理/PAC须确认接管。")};
}
bool tunnelNeedsReview(const WireGuardProfile& profile){
    return profile.summary.value("full_v4").toBool()||profile.summary.value("full_v6").toBool()||
        (!profile.active.isEmpty()&&profile.candidate!=profile.active);
}
QuickControlView tunnelControlView(const AppState& state,const TunnelDetail& detail,bool hasProfile,bool review){
    const bool canUse=!state.busy&&!state.exiting&&detail.phase.isEmpty();
    const bool standard=!detail.cleanupPending&&!detail.error.contains("服务")&&
        (detail.active||(hasProfile&&!review&&detail.blockedReason.isEmpty()));
    return {detail.active,detail.active?canUse:canUse&&!state.readOnly&&detail.blockedReason.isEmpty(),standard,
        detail.active?QString("断开当前实际运行隧道"):QString("连接选中的隧道配置")};
}

} // namespace banapig
