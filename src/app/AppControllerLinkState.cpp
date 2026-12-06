#include "AppController.h"
#include "ListenerObservation.h"

#include <optional>

#include "domain/LinkProjection.h"
#include "domain/TunnelMetrics.h"

namespace banapig {

// 唯一的链路投影入口：这里只收集事实，判断全部在 domain 的纯函数里。
QVector<LinkState> AppController::linkStates() const {
    LinkInputs inputs;
    inputs.core = state_.core;
    inputs.proxy = state_.proxy;
    inputs.ready = state_.ready;
    inputs.listener = listener_->state();
    inputs.listenerSampledAt = listener_->sampledAt();
    inputs.listenerPort = listener_->port();
    inputs.tunObserved = state_.tunObserved;
    inputs.mode = state_.mode;
    inputs.activeProfileId = state_.activeProfile;
    for (const auto& profile : profiles()) {
        if (profile.id == state_.activeProfile) {
            inputs.activeProfileName = profile.name;
            break;
        }
    }
    // 隧道状态统一取自合并观测（与面板、对话框同源），避免两套投影各算一遍。
    const auto observation = wireGuardObservation();
    inputs.tunnelActive = observation.value("active").toBool();
    inputs.tunnelConnecting = observation.value("phase").toString() == QStringLiteral("connecting");
    inputs.leaseHeld = observation.value("cleanup_pending").toBool();
    // 运行中的隧道由 runningWireGuardProfile_ 决定；WireGuardProfile::active 是版本哈希，不是运行态。
    // 运行态的 profile 同样取自观察，避免与 runningWireGuardProfile_ 各算一遍。
    inputs.tunnelPhase = observation.value("phase").toString();
    inputs.tunnelBlockedReason = observation.value("connect_block").toString();
    inputs.tunnelError = observation.value("error").toString();
    inputs.tunnelServiceIssue = observation.value("service_issue").toBool();
    inputs.tunnelProfileId = observation.value("profile_id").toString();
    if(!inputs.tunnelActive&&!inputs.leaseHeld&&inputs.tunnelPhase.isEmpty())inputs.tunnelProfileId=selectedWireGuardProfile();
    // 有配置但未运行也必须投影成 Configured；此前这一项从未赋值，永远算未配置。
    inputs.hasTunnelProfiles = !wireGuardProfiles_.isEmpty();
    for (const auto& profile : wireGuardProfiles_) {
        if (profile.id == inputs.tunnelProfileId) {
            inputs.tunnelProfileName = profile.name;
            break;
        }
    }
    // 代理链路的卡片级失败原因。state_.lastError 是全局单槽：隧道失败也会写它
    // （WireGuardSession::lost 与 finishWireGuard），所以它不能无条件借给代理卡。
    // 只在「代理链路没在运行」且「最近错误不属于隧道」时才记到代理名下：
    // 运行中的全局错误（备份、DNS、配置保存等）与代理链路无关；
    // 只读保护有独立告警，不在这里重复。归属判断集中在 app 层，UI 不再回退全局
    // lastError；更精确的按 OperationId 归属需新增状态字段，属后续收敛项。
    const QString tunnelError = observation.value("error").toString();
    const bool tunnelOwnsError = !tunnelError.isEmpty() &&
        (state_.lastError == tunnelError || state_.lastError == wireGuardError_ ||
         state_.lastError == diagnostics_.sanitize(tunnelError));
    if (!state_.readOnly && !state_.lastError.isEmpty() && !tunnelOwnsError &&
        state_.core != CoreState::Running && !state_.ready)
        inputs.proxyError = state_.lastError;
    return projectLinks(inputs);
}

std::optional<LinkState> AppController::tunnelLink() const {
    // 按值返回：若返回指向局部 QVector 元素的指针，调用方一引用就是悬垂指针。
    const auto links = linkStates();
    for (const auto& link : links) {
        if (link.kind == LinkKind::Tunnel) return link;
    }
    return std::nullopt;
}

TunnelMetrics AppController::tunnelMetrics() const {
    TunnelMetrics metrics;
    const auto observation = wireGuardObservation();
    metrics.sampledAt = observation.value("sampled_at").toString();
    for (const auto& value : observation.value("routes").toArray())
        metrics.routes.append(value.toString());
    const auto seen = observation.value("observation").toObject();
    for (const auto& entry : seen.value("peers").toArray()) {
        const auto peer = entry.toObject();
        metrics.peers.append(TunnelPeerMetrics{peer.value("peer_id").toInt(),
                                              peer.value("rx_bytes").toString(),
                                              peer.value("tx_bytes").toString(),
                                              peer.value("last_handshake").toString()});
    }
    return metrics;
}

TunnelDetail AppController::tunnelDetail() const {
    TunnelDetail detail;
    const auto observation = wireGuardObservation();
    detail.active = observation.value("active").toBool();
    detail.cleanupPending = observation.value("cleanup_pending").toBool();
    detail.phase = observation.value("phase").toString();
    detail.error = observation.value("error").toString();
    detail.serviceIssue = observation.value("service_issue").toBool();
    detail.blockedReason = observation.value("connect_block").toString();
    detail.profileId = observation.value("profile_id").toString();
    detail.sampledAt = observation.value("sampled_at").toString();
    for (const auto& profile:wireGuardProfiles_) if (profile.id==detail.profileId) {
        detail.version=profile.active;
        break;
    }
    detail.dnsConfigured = observation.value("dns_configured").toBool();
    detail.mtu = observation.value("mtu").toInt();
    for (const auto& value : observation.value("routes").toArray())
        detail.routes.append(value.toString());
    const auto seen = observation.value("observation").toObject();
    for (const auto& entry : seen.value("peers").toArray()) {
        const auto peer = entry.toObject();
        detail.peers.append(TunnelPeerMetrics{peer.value("peer_id").toInt(),
                             peer.value("rx_bytes").toString(),
                                                peer.value("tx_bytes").toString(),
                                                peer.value("last_handshake").toString()});
    }
    return detail;
}

} // namespace banapig
