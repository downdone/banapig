#include "Route.h"
#include "ViewIds.h"

namespace mlash {
namespace {
// 视图名只用于窗口标题，不参与布局。数据页的页签不改变窗口标题。
const char* viewName(int view) {
    switch (view) {
    case ViewIds::Home: return "首页";
    case ViewIds::Profiles: return "配置";
    case ViewIds::Rules: return "规则";
    case ViewIds::Data: return "数据";
    case ViewIds::Settings: return "设置";
    case ViewIds::Overview: return "总览";
    case ViewIds::Tunnel: return "隧道";
    default: return "";
    }
}
} // namespace

Route workspaceRoute(WorkspaceArea area, WorkspacePage page) {
    if (area==WorkspaceArea::Global) return Route{ViewIds::Overview};
    // 复核③：成员页（节点 / Peer）是独立视图，不再借 Home / Tunnel 的锚点表达。
    if (page==WorkspacePage::Members)
        return area==WorkspaceArea::Tunnel
            ? Route{ViewIds::TunnelPeers,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Tunnel}
            : Route{ViewIds::ProxyNodes,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Proxy};
    Route target{area==WorkspaceArea::Proxy?ViewIds::Home:ViewIds::Tunnel};
    target.area=area;
    if (page==WorkspacePage::Traffic) {
        // W3：数据页退役，流量并入总览（W4 实现图表）；旧入口先落到总览，键本体不丢。
        return Route{ViewIds::Overview};
    }
    if (page==WorkspacePage::Logs) {
        target.view=area==WorkspaceArea::Tunnel?ViewIds::TunnelLogs:ViewIds::ProxyLogs;
        target.anchor=HomeAnchor::Control;
    }
    return target;
}

WorkspacePage workspacePage(const Route& route) {
    if (route.view==ViewIds::ProxyNodes || route.view==ViewIds::TunnelPeers) return WorkspacePage::Members;
    if (route.view==ViewIds::ProxyLogs || route.view==ViewIds::TunnelLogs) return WorkspacePage::Logs;
    return route.anchor==HomeAnchor::Nodes?WorkspacePage::Members:WorkspacePage::Run;
}

QString workspaceTitle(const Route& route) {
    if (route.area==WorkspaceArea::Global) return {};
    const bool tunnel=route.area==WorkspaceArea::Tunnel;
    const QString name=tunnel?"隧道":"代理";
    const auto label=[&] {
        switch (route.view) {
        case ViewIds::ProxyNodes: return QString("节点");
        case ViewIds::ProxyProfiles: return QString("代理配置");
        case ViewIds::ProxyConnections: return QString("连接");
        case ViewIds::ProxyTests: return QString("网站测试");
        case ViewIds::ProxyLogs: return QString("日志");
        case ViewIds::TunnelPeers: return QString("Peer");
        case ViewIds::TunnelProfiles: return QString("隧道配置");
        case ViewIds::TunnelLogs: return QString("日志");
        default: break;
        }
        if (route.anchor==HomeAnchor::Nodes) return tunnel?QString("Peer"):QString("节点");
        return QString("运行");
    }();
    return name+" / "+label;
}

Route fromLegacyPage(int page) {
    const auto target = ViewIds::fromLegacy(page);
    // 旧编号 2 是「首页节点列表」，落到节点锚点而不是控制区。
    const auto anchor = page == 2 ? HomeAnchor::Nodes : HomeAnchor::Control;
    // W3：旧编号 4/5/7 分别落到连接/日志/网站测试三个独立页；页签字段不再使用（-1）。
    Route route{target.view, target.category, anchor, -1};
    // 旧入口的「首页」统一指代理工作区（首页视图 = 代理区的运行页）；数据视图保持退役。
    // 这样 0/2 与托盘、热键、启动页的「节点」入口落到同一区域，不再出现 Home@Global 的第三套落点。
    if (route.view==ViewIds::Home) route.area=WorkspaceArea::Proxy;
    if (route.view==ViewIds::ProxyConnections||route.view==ViewIds::ProxyTests||route.view==ViewIds::ProxyLogs)
        route.area=WorkspaceArea::Proxy;
    if (route.view==ViewIds::TunnelLogs) route.area=WorkspaceArea::Tunnel;
    return route;
}

bool isRoutableView(const Route& route) {
    if (route.area!=WorkspaceArea::Global && route.area!=WorkspaceArea::Proxy && route.area!=WorkspaceArea::Tunnel) return false;
    // 工作区独立页（W1/W3）：代理页只在代理/全局，隧道页只在隧道/全局。
    const bool proxyPage = route.view==ViewIds::Home || route.view==ViewIds::Profiles || route.view==ViewIds::ProxyNodes ||
        route.view==ViewIds::ProxyProfiles || route.view==ViewIds::ProxyConnections || route.view==ViewIds::ProxyTests ||
        route.view==ViewIds::ProxyLogs;
    const bool tunnelPage = route.view==ViewIds::Tunnel || route.view==ViewIds::Profiles || route.view==ViewIds::TunnelPeers ||
        route.view==ViewIds::TunnelProfiles || route.view==ViewIds::TunnelLogs;
    if (route.area==WorkspaceArea::Proxy && !proxyPage) return false;
    if (route.area==WorkspaceArea::Tunnel && !tunnelPage) return false;
    if (route.view==ViewIds::Tunnel && route.area!=WorkspaceArea::Tunnel) return false;
    if (route.view == ViewIds::Home || route.view==ViewIds::Tunnel)
        return route.anchor == HomeAnchor::Control || route.anchor == HomeAnchor::Nodes;
    // Profiles 在两个工作区都有影子/独立页，允许带区域后缀的旧键。
    if (route.view == ViewIds::Profiles) return route.area == WorkspaceArea::Global || route.area == WorkspaceArea::Proxy || route.area == WorkspaceArea::Tunnel;
    // Data 已退役：不再可路由（旧键由 routeFromKey 映射到新页）。
    const bool known = route.view == ViewIds::Rules
        || route.view == ViewIds::Settings || route.view==ViewIds::Overview
        || route.view==ViewIds::ProxyNodes || route.view==ViewIds::ProxyProfiles || route.view==ViewIds::ProxyConnections
        || route.view==ViewIds::ProxyTests || route.view==ViewIds::ProxyLogs || route.view==ViewIds::TunnelPeers
        || route.view==ViewIds::TunnelProfiles || route.view==ViewIds::TunnelLogs;
    if (!known) return false;
    if (route.tab >= 0) return false;
    return true;
}

int toLegacyPage(const Route& route) {
    const auto tab = route.tab < 0 ? ViewIds::DataTab::Traffic : ViewIds::dataTabFromIndex(route.tab);
    return ViewIds::toLegacy(route.view, tab, route.category);
}

QString routeTitle(const Route& route, const QString& categoryName) {
    const auto workspace=workspaceTitle(route);
    if (!workspace.isEmpty()) return "Mlash · "+workspace;
    const QString name = QString::fromUtf8(viewName(route.view));
    if (name.isEmpty()) return "Mlash";
    if (route.view == ViewIds::Settings && !categoryName.isEmpty()) return QString("Mlash · %1 › %2").arg(name, categoryName);
    return QString("Mlash · %1").arg(name);
}

} // namespace mlash
