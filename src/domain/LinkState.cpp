#include "LinkState.h"

namespace banapig {

QString linkKindKey(LinkKind kind) {
    switch (kind) {
    case LinkKind::Proxy: return QStringLiteral("proxy");
    case LinkKind::Tunnel: return QStringLiteral("tunnel");
    }
    return QStringLiteral("unknown");
}

QString linkSessionKey(LinkSession session) {
    switch (session) {
    case LinkSession::Unconfigured: return QStringLiteral("unconfigured");
    case LinkSession::Configured: return QStringLiteral("configured");
    case LinkSession::Starting: return QStringLiteral("starting");
    case LinkSession::Running: return QStringLiteral("running");
    case LinkSession::Stopping: return QStringLiteral("stopping");
    case LinkSession::CleanupPending: return QStringLiteral("cleanup-pending");
    case LinkSession::Failed: return QStringLiteral("failed");
    case LinkSession::Stopped: return QStringLiteral("stopped");
    }
    return QStringLiteral("unknown");
}

QString linkOwnershipKey(LinkOwnerships ownership) {
    if (ownership == OwnsNothing) return QStringLiteral("none");
    QStringList parts;
    if (ownership.testFlag(OwnsLocalPort)) parts << QStringLiteral("local-port");
    if (ownership.testFlag(OwnsSystemProxy)) parts << QStringLiteral("system-proxy");
    if (ownership.testFlag(OwnsTun)) parts << QStringLiteral("tun");
    if (ownership.testFlag(OwnsRouteLease)) parts << QStringLiteral("route-lease");
    if (ownership.testFlag(ManagedExternally)) parts << QStringLiteral("external");
    return parts.join(QLatin1Char('+'));
}

bool ownershipsNeedDistinctDisplay(LinkOwnerships a, LinkOwnerships b) noexcept {
    // 本地端口不改变"谁在接管流量"，因此不参与区分；
    // 系统代理与 TUN 是两种不同的接管方式，必须能分辨。
    const auto mask = OwnsSystemProxy | OwnsTun | ManagedExternally;
    return (a & mask) != (b & mask);
}

} // namespace banapig