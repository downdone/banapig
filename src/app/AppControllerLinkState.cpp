#include "AppController.h"

#include "domain/LinkState.h"

namespace mlash {
namespace {

// 代理链路的会话：只由内核状态与就绪位决定，不掺入归属。
LinkSession proxySession(const AppState& state) {
    switch (state.core) {
    case CoreState::Starting: return LinkSession::Starting;
    case CoreState::Stopping: return LinkSession::Stopping;
    case CoreState::Failed: return LinkSession::Failed;
    case CoreState::Running: return state.ready ? LinkSession::Running : LinkSession::Configured;
    case CoreState::Stopped: break;
    }
    return LinkSession::Configured;
}

LinkSession tunnelSession(bool active, bool connecting, bool leasePending) {
    if (connecting) return LinkSession::Starting;
    if (active) return LinkSession::Running;
    if (leasePending) return LinkSession::CleanupPending;
    return LinkSession::Stopped;
}

} // namespace

// 唯一的链路投影：UI 只读这里，不再自行推导"是否在接管"。
QVector<LinkState> AppController::linkStates() const {
    QVector<LinkState> links;

    LinkState proxy;
    proxy.kind = LinkKind::Proxy;
    proxy.session = proxySession(state_);
    proxy.profileId = state_.activeProfile;
    for (const auto& profile : profiles()) {
        if (profile.id == state_.activeProfile) { proxy.profileName = profile.name; break; }
    }
    if (proxy.active()) proxy.ownership |= OwnsLocalPort;
    if (state_.proxy == ProxyState::Owned) proxy.ownership |= OwnsSystemProxy;
    if (state_.tunObserved) proxy.ownership |= OwnsTun;
    if (state_.proxy == ProxyState::External) proxy.ownership |= ManagedExternally;
    if (sessionGate().leaseHeld) proxy.ownership |= OwnsRouteLease;
    proxy.detail = state_.mode;
    links.append(proxy);

    LinkState tunnel;
    tunnel.kind = LinkKind::Tunnel;
    const bool tunnelActive = wireGuard_.active();
    tunnel.session = tunnelSession(tunnelActive, wireGuardPhase_ == QStringLiteral("connecting"),
                                   sessionGate().leaseHeld);
    if (tunnelActive) {
        tunnel.ownership |= OwnsTun;
        tunnel.ownership |= OwnsRouteLease;
    } else if (sessionGate().leaseHeld) {
        tunnel.ownership |= OwnsRouteLease;
    }
    const auto& catalog = wireGuardProfiles_;
    if (catalog.isEmpty()) {
        tunnel.session = LinkSession::Unconfigured;
    } else {
        for (const auto& profile : catalog) {
            if (profile.active.isEmpty()) continue;
            tunnel.profileId = profile.id;
            tunnel.profileName = profile.name;
            break;
        }
    }
    links.append(tunnel);

    return links;
}

} // namespace mlash