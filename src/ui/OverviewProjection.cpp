#include "OverviewProjection.h"

namespace mlash {

OverviewStatus overviewProxyStatus(const AppState& state) {
    if (state.core == CoreState::Starting || (state.core == CoreState::Running && !state.ready))
        return {QStringLiteral("正在启动"), QStringLiteral("warning"), false};
    if (state.core == CoreState::Stopping) return {QStringLiteral("正在停止"), QStringLiteral("warning"), false};
    if (state.core == CoreState::Failed) return {QStringLiteral("启动或运行失败"), QStringLiteral("error"), false};
    if (state.ready) return {QStringLiteral("运行中"), QStringLiteral("success"), true};
    return {QStringLiteral("未启动"), QString(), false};
}

OverviewStatus overviewTunnelStatus(const TunnelDetail& detail) {
    if (detail.phase == QStringLiteral("connecting")) return {QStringLiteral("正在连接"), QStringLiteral("warning"), false};
    if (detail.phase == QStringLiteral("disconnecting")) return {QStringLiteral("正在清理"), QStringLiteral("warning"), false};
    if (detail.cleanupPending) return {QStringLiteral("待清理"), QStringLiteral("error"), false};
    if (detail.active && detail.phase.isEmpty()) return {QStringLiteral("已连接"), QStringLiteral("success"), true};
    if (!detail.error.isEmpty()) return {QStringLiteral("连接失败"), QStringLiteral("error"), false};
    return {QStringLiteral("未连接"), QString(), false};
}

OverviewAction overviewProxyAction(bool hasProfiles, const AppState& state) {
    if (!hasProfiles) return {QStringLiteral("导入配置"), true};
    if (state.ready) return {QStringLiteral("查看运行页"), false};
    return {QStringLiteral("打开运行页"), false};
}

OverviewAction overviewTunnelAction(bool hasTunnelProfiles, const TunnelDetail& detail) {
    if (!hasTunnelProfiles) return {QStringLiteral("导入配置"), true};
    if (detail.active && detail.phase.isEmpty()) return {QStringLiteral("查看运行页"), false};
    return {QStringLiteral("打开运行页"), false};
}

OverviewAlert overviewProxyAlert(const LinkState* proxy, const AppState& state) {
    QString reason = proxy ? proxy->lastError : QString();
    // 链路投影目前只转发隧道 lastError；代理失败时以运行错误作为本卡的当前告警，
    // 不去读别的来源，也不在页面层自行拼装。只读保护另有全局告警段，不在这里重复。
    if (reason.isEmpty() && !state.readOnly) reason = state.lastError;
    if (reason.isEmpty()) return {};
    return {reason, QStringLiteral("重试启动")};
}

OverviewAlert overviewTunnelAlert(const LinkState* tunnel, const TunnelDetail& detail) {
    QString reason = tunnel ? tunnel->lastError : QString();
    if (reason.isEmpty()) reason = detail.error;
    if (reason.isEmpty() && detail.cleanupPending) reason = QStringLiteral("上次清理未确认");
    if (reason.isEmpty() && detail.phase == QStringLiteral("disconnecting")) reason = QStringLiteral("正在确认清理");
    if (reason.isEmpty()) return {};
    return {reason, QStringLiteral("重试清理")};
}

} // namespace mlash