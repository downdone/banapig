#include "OverviewProjection.h"

namespace banapig {

OverviewStatus overviewProxyStatus(const AppState& state) {
    if (state.core == CoreState::Starting)
        return {QStringLiteral("正在启动"), QStringLiteral("warning"), false};
    if (state.core == CoreState::Running && !state.ready)
        return {QStringLiteral("正在连接"), QStringLiteral("warning"), false};
    if (state.core == CoreState::Stopping) return {QStringLiteral("正在停止"), QStringLiteral("warning"), false};
    if (state.core == CoreState::Failed) return {QStringLiteral("启动或运行失败"), QStringLiteral("error"), false};
    if(state.tunObserved)return {QStringLiteral("已开启"),QStringLiteral("success"),true};
    if(state.proxy==ProxyState::Owned)return {QStringLiteral("已开启"),QStringLiteral("success"),true};
    if(state.proxy==ProxyState::External)return {QStringLiteral("其他代理已开启"),QString(),false};
    if(state.proxy==ProxyState::Unknown)return {state.busy?QStringLiteral("正在检查"):QStringLiteral("无法读取系统代理"),state.busy?QString():QStringLiteral("warning"),false};
    return {QStringLiteral("未开启"), QString(), false};
}

OverviewStatus overviewTunnelStatus(const TunnelDetail& detail) {
    if (detail.phase == QStringLiteral("connecting")) return {QStringLiteral("正在连接"), QStringLiteral("warning"), false};
    if (detail.phase == QStringLiteral("disconnecting")) return {QStringLiteral("正在清理"), QStringLiteral("warning"), false};
    if (detail.cleanupPending) return {QStringLiteral("待清理"), QStringLiteral("error"), false};
    if (detail.active && detail.phase.isEmpty()) return {QStringLiteral("分流已启用"), QStringLiteral("success"), true};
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

OverviewAlert overviewProxyAlert(const LinkState* proxy) {
    // 代理卡只认代理链路自己的事实：LinkState::lastError。
    // 刻意不接收 AppState——全局 lastError 可能属于隧道，回退到它正是"串卡"的来源；
    // 全局运行告警由状态栏「运行告警」段承载，总览卡不重复也不借用。
    // 该字段由 AppControllerLinkState 只从代理来源填入，隧道错误不会出现在这里。
    const QString reason = proxy ? proxy->lastError : QString();
    if (reason.isEmpty()) return {};
    // 只给导航入口：真正的启动/停止在运行页里执行，总览自己不发命令。
    return {reason, QStringLiteral("前往运行页")};
}

OverviewAlert overviewTunnelAlert(const LinkState* tunnel, const TunnelDetail& detail) {
    // 隧道卡只读隧道来源（链路投影 + 隧道观测）；不读全局 lastError，
    // 也不借用代理的失败原因：两卡的错误由此彼此独立。
    QString reason = tunnel ? tunnel->lastError : QString();
    if (reason.isEmpty()) reason = detail.error;
    if (reason.isEmpty() && detail.cleanupPending) reason = QStringLiteral("上次清理未确认");
    if (reason.isEmpty() && detail.phase == QStringLiteral("disconnecting")) reason = QStringLiteral("正在确认清理");
    if (reason.isEmpty()) return {};
    // 清理的确认/重试只在运行页（TunDialog/隧道运行页）执行，总览只导航。
    return {reason, QStringLiteral("前往运行页")};
}

} // namespace banapig
