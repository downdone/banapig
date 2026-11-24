#include "AppController.h"

#include "domain/LinkProjection.h"
#include "domain/TunnelMetrics.h"

namespace mlash {

// 唯一的链路投影入口：这里只收集事实，判断全部在 domain 的纯函数里。
QVector<LinkState> AppController::linkStates() const {
    LinkInputs inputs;
    inputs.core = state_.core;
    inputs.proxy = state_.proxy;
    inputs.ready = state_.ready;
    inputs.tunObserved = state_.tunObserved;
    inputs.mode = state_.mode;
    inputs.activeProfileId = state_.activeProfile;
    for (const auto& profile : profiles()) {
        if (profile.id == state_.activeProfile) {
            inputs.activeProfileName = profile.name;
            break;
        }
    }

    inputs.tunnelActive = wireGuard_.active();
    inputs.tunnelConnecting = wireGuardPhase_ == QStringLiteral("connecting");
    inputs.leaseHeld = sessionGate().leaseHeld;
    inputs.hasTunnelProfiles = !wireGuardProfiles_.isEmpty();
    // 运行中的隧道由 runningWireGuardProfile_ 决定；WireGuardProfile::active 是版本哈希，不是运行态。
    const auto observation = wireGuard_.observation();
    inputs.tunnelPhase = observation.value("phase").toString();
    inputs.tunnelBlockedReason = observation.value("connect_block").toString();
    inputs.tunnelError = observation.value("error").toString();
    inputs.tunnelProfileId = runningWireGuardProfile_;
    for (const auto& profile : wireGuardProfiles_) {
        if (profile.id == inputs.tunnelProfileId) {
            inputs.tunnelProfileName = profile.name;
            break;
        }
    }
    return projectLinks(inputs);
}

const LinkState* AppController::tunnelLink() const {
    const auto links = linkStates();
    for (const auto& link : links) {
        if (link.kind == LinkKind::Tunnel) return &link;
    }
    return nullptr;
}

TunnelMetrics AppController::tunnelMetrics() const {
    TunnelMetrics metrics;
    const auto observation = wireGuard_.observation();
    metrics.sampledAt = observation.value("sampled_at").toString();
    for (const auto& value : observation.value("routes").toArray())
        metrics.routes.append(value.toString());
    const auto seen = observation.value("observation").toObject();
    for (const auto& entry : seen.value("peers").toArray()) {
        const auto peer = entry.toObject();
        metrics.peers.append({peer.value("rx_bytes").toString(),
                              peer.value("tx_bytes").toString(),
                              peer.value("last_handshake").toString()});
    }
    return metrics;
}

} // namespace mlash
