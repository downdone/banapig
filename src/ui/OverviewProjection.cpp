#include <QCoreApplication>
#include "OverviewProjection.h"

namespace banapig {

OverviewStatus overviewProxyStatus(const AppState& state) {
    if (state.core == CoreState::Starting)
        return {QCoreApplication::translate("Navigation","Connecting"), QStringLiteral("warning"), false};
    if (state.core == CoreState::Running && !state.ready)
        return {QCoreApplication::translate("Navigation","Connecting"), QStringLiteral("warning"), false};
    if (state.core == CoreState::Stopping) return {QCoreApplication::translate("Navigation","Turning off"), QStringLiteral("warning"), false};
    if (state.core == CoreState::Failed) return {QCoreApplication::translate("Navigation","Connection failed"), QStringLiteral("error"), false};
    if(state.tunObserved)return {QCoreApplication::translate("Navigation","On"),QStringLiteral("success"),true};
    if(state.proxy==ProxyState::Owned)return {QCoreApplication::translate("Navigation","On"),QStringLiteral("success"),true};
    if(state.proxy==ProxyState::External)return {QCoreApplication::translate("Navigation","Another proxy is on"),QString(),false};
    if(state.proxy==ProxyState::Unknown)return {QString(),QString(),false};
    return {QCoreApplication::translate("Navigation","Off"), QString(), false};
}

OverviewStatus overviewTunnelStatus(const TunnelDetail& detail) {
    if (detail.phase == QStringLiteral("connecting")) return {QCoreApplication::translate("Navigation","Connecting"), QStringLiteral("warning"), false};
    if (detail.phase == QStringLiteral("disconnecting")) return {QCoreApplication::translate("Navigation","Disconnecting"), QStringLiteral("warning"), false};
    if (detail.cleanupPending) return {QCoreApplication::translate("Navigation","Disconnection incomplete"), QStringLiteral("error"), false};
    if (detail.active && detail.phase.isEmpty()) return {QCoreApplication::translate("Navigation","Connected"), QStringLiteral("success"), true};
    if (!detail.error.isEmpty()) return {QCoreApplication::translate("Navigation","Connection failed"), QStringLiteral("error"), false};
    return {QCoreApplication::translate("Navigation","Disconnected"), QString(), false};
}

OverviewAction overviewProxyAction(bool hasProfiles, const AppState& state) {
    if (!hasProfiles) return {QCoreApplication::translate("Navigation","Import profile"), true};
    if (state.ready) return {QCoreApplication::translate("Navigation","View run page"), false};
    return {QCoreApplication::translate("Navigation","Open run page"), false};
}

OverviewAction overviewTunnelAction(bool hasTunnelProfiles, const TunnelDetail& detail) {
    if (detail.active && detail.phase.isEmpty()) return {QCoreApplication::translate("Navigation","View run page"), false};
    if (!hasTunnelProfiles&&!detail.active&&!detail.cleanupPending&&detail.phase.isEmpty()) return {QCoreApplication::translate("Navigation","Import profile"), true};
    return {QCoreApplication::translate("Navigation","Open run page"), false};
}

OverviewAlert overviewProxyAlert(const LinkState* proxy) {
    // 代理卡只认代理链路自己的事实：LinkState::lastError。
    // 刻意不接收 AppState——全局 lastError 可能属于隧道，回退到它正是"串卡"的来源；
    // 全局运行告警由状态栏「运行告警」段承载，总览卡不重复也不借用。
    // 该字段由 AppControllerLinkState 只从代理来源填入，隧道错误不会出现在这里。
    const QString reason = proxy ? proxy->lastError : QString();
    if (reason.isEmpty()) return {};
    // 只给导航入口：真正的启动/停止在运行页里执行，总览自己不发命令。
    return {reason, QCoreApplication::translate("Navigation","Go to run page")};
}

OverviewAlert overviewTunnelAlert(const LinkState* tunnel, const TunnelDetail& detail) {
    // 隧道卡只读隧道来源（链路投影 + 隧道观测）；不读全局 lastError，
    // 也不借用代理的失败原因：两卡的错误由此彼此独立。
    QString reason = tunnel ? tunnel->lastError : QString();
    if (reason.isEmpty()) reason = detail.error;
    if (reason.isEmpty() && detail.cleanupPending) reason = QCoreApplication::translate("Navigation","Previous cleanup is unconfirmed");
    if (reason.isEmpty() && detail.phase == QStringLiteral("disconnecting")) reason = QCoreApplication::translate("Navigation","Confirming cleanup");
    if (reason.isEmpty()) return {};
    // 清理的确认/重试只在运行页（TunDialog/隧道运行页）执行，总览只导航。
    return {reason, QCoreApplication::translate("Navigation","Go to run page")};
}

} // namespace banapig
