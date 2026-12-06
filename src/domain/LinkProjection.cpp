#include "LinkProjection.h"

namespace banapig {
namespace {

LinkSession proxySession(const LinkInputs& in) {
    switch (in.core) {
    case CoreState::Starting: return LinkSession::Starting;
    case CoreState::Stopping: return LinkSession::Stopping;
    case CoreState::Failed: return LinkSession::Failed;
    case CoreState::Running: return LinkSession::Running;
    case CoreState::Stopped: break;
    }
    // 内核未运行：没有配置就是"未配置"，否则只是"已配置未启动"。
    return in.activeProfileId.isEmpty() ? LinkSession::Unconfigured : LinkSession::Configured;
}

LinkSession tunnelSession(const LinkInputs& in) {
    if (in.tunnelConnecting) return LinkSession::Starting;
    if (in.tunnelActive) return LinkSession::Running;
    if (in.leaseHeld) return LinkSession::CleanupPending;
    return in.hasTunnelProfiles ? LinkSession::Configured : LinkSession::Unconfigured;
}

} // namespace

QVector<LinkState> projectLinks(const LinkInputs& in) {
    QVector<LinkState> links;

    LinkState proxy;
    proxy.kind = LinkKind::Proxy;
    proxy.session = proxySession(in);
    proxy.profileId = in.activeProfileId;
    proxy.profileName = in.activeProfileName;
    proxy.detail = in.mode;
    // 与隧道链路对称：各自的错误只从各自的输入来，投影层不做任何回退或串用。
    proxy.lastError = in.proxyError;
    proxy.listener = in.listener;
    proxy.listenerSampledAt = in.listenerSampledAt;
    proxy.listenerPort = in.listenerPort;
    if (in.listener == ListenerState::Owned) proxy.ownership |= OwnsLocalPort;
    if (in.proxy == ProxyState::Owned) proxy.ownership |= OwnsSystemProxy;
    if (in.tunObserved) proxy.ownership |= OwnsTun;
    if (in.proxy == ProxyState::External) proxy.ownership |= ManagedExternally;
    // 路由租约属于隧道，不因为共享的闸门对象而记到代理名下。
    links.append(proxy);

    LinkState tunnel;
    tunnel.kind = LinkKind::Tunnel;
    tunnel.session = tunnelSession(in);
    tunnel.profileId = in.tunnelProfileId;
    tunnel.profileName = in.tunnelProfileName;
    tunnel.detail = in.tunnelPhase;
    tunnel.blockedReason = in.tunnelBlockedReason;
    tunnel.lastError = in.tunnelError;
    tunnel.serviceIssue = in.tunnelServiceIssue;
    if (in.tunnelActive) {
        tunnel.ownership |= OwnsTun;
        tunnel.ownership |= OwnsRouteLease;
    } else if (in.leaseHeld) {
        tunnel.ownership |= OwnsRouteLease;
    }
    links.append(tunnel);

    return links;
}

} // namespace banapig
