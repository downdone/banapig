#include <QCoreApplication>
#include "Route.h"
#include "ViewIds.h"

namespace banapig {
namespace {
// 视图名只用于窗口标题，不参与布局。数据页的页签不改变窗口标题。
QString viewName(int view) {
    switch (view) {
    case ViewIds::Home: return QCoreApplication::translate("Navigation","Home");
    case ViewIds::Profiles: return QCoreApplication::translate("Navigation","Profiles");
    case ViewIds::Rules: return QCoreApplication::translate("Navigation","Rules");
    case ViewIds::Data: return QCoreApplication::translate("Navigation","Data");
    case ViewIds::Settings: return QCoreApplication::translate("Navigation","Settings");
    case ViewIds::Overview: return QCoreApplication::translate("Navigation","Overview");
    case ViewIds::Tunnel: return QCoreApplication::translate("Navigation","Tunnel");
    default: return "";
    }
}
} // namespace

Route workspaceRoute(WorkspaceArea area, WorkspacePage page) {
    if (area==WorkspaceArea::Global) return workspaceRoute(WorkspaceArea::Proxy,WorkspacePage::Run);
    // 2026-11-30：代理的节点列表/搜索/筛选/测速/选择回到运行页内，不再是独立成员页；
    // 成员页只剩隧道侧（Peer 有独立页，Peer 表在运行页与 Peer 页之间共用）。
    if (page==WorkspacePage::Members) {
        if (area==WorkspaceArea::Tunnel)
            return Route{ViewIds::TunnelPeers,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Tunnel};
        return Route{ViewIds::Home,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Proxy};
    }
    Route target{area==WorkspaceArea::Proxy?ViewIds::Home:ViewIds::Tunnel};
    target.area=area;
    if (page==WorkspacePage::Traffic) {
        // Legacy traffic bookmarks restore Home. Live traffic details belong to the sidebar.
        return workspaceRoute(WorkspaceArea::Proxy,WorkspacePage::Run);
    }
    if (page==WorkspacePage::Logs) {
        target.view=area==WorkspaceArea::Tunnel?ViewIds::TunnelLogs:ViewIds::ProxyLogs;
        target.anchor=HomeAnchor::Control;
    }
    return target;
}

WorkspacePage workspacePage(const Route& route) {
    // 代理节点视图退役后归一到运行页：Home 的任何锚点与旧视图号都按运行页处理。
    if (route.view==ViewIds::Home || route.view==ViewIds::ProxyNodes) return WorkspacePage::Run;
    if (route.view==ViewIds::TunnelPeers) return WorkspacePage::Members;
    if (route.view==ViewIds::ProxyLogs || route.view==ViewIds::TunnelLogs) return WorkspacePage::Logs;
    return route.anchor==HomeAnchor::Nodes?WorkspacePage::Members:WorkspacePage::Run;
}

QString workspaceTitle(const Route& route) {
    if (route.area==WorkspaceArea::Global) return {};
    const bool tunnel=route.area==WorkspaceArea::Tunnel;
    const QString name=tunnel?QCoreApplication::translate("Navigation","Tunnel"):QCoreApplication::translate("Navigation","Proxy");
    const auto label=[&] {
        switch (route.view) {
        case ViewIds::ProxyProfiles: return QCoreApplication::translate("Navigation","Profiles");
        case ViewIds::ProxyConnections: return QCoreApplication::translate("Navigation","Connections");
        case ViewIds::ProxyTests: return QCoreApplication::translate("Navigation","Website tests");
        case ViewIds::ProxyLogs: return QCoreApplication::translate("Navigation","Logs");
        case ViewIds::TunnelPeers: return QString("Peer");
        case ViewIds::TunnelProfiles: return QCoreApplication::translate("Navigation","Profiles");
        case ViewIds::TunnelLogs: return QCoreApplication::translate("Navigation","Logs");
        default: break;
        }
        // 代理运行页已包含节点区：Home 的任何锚点都显示为「运行」。
        if (route.anchor==HomeAnchor::Nodes) return tunnel?QString("Peer"):QCoreApplication::translate("Navigation","Run");
        return QCoreApplication::translate("Navigation","Run");
    }();
    return name+" / "+label;
}

Route fromLegacyPage(int page) {
    const auto target = ViewIds::fromLegacy(page);
    // 旧编号 2 曾是「首页节点列表」；节点区回到运行页后，旧整数入口统一落到运行页
    // （不再借 Home@Nodes 锚点表达一个不存在的独立屏幕）。
    Route route{target.view, target.category, HomeAnchor::Control, -1};
    // 旧入口的「首页」统一指代理工作区（首页视图 = 代理区的运行页）；数据视图保持退役。
    // 这样 0/2 与托盘、热键、启动页的「节点」入口落到同一区域，不再出现 Home@Global 的第三套落点。
    if (route.view==ViewIds::Home) route.area=WorkspaceArea::Proxy;
    if (route.view==ViewIds::ProxyProfiles) route.area=WorkspaceArea::Proxy;
    if (route.view==ViewIds::ProxyConnections||route.view==ViewIds::ProxyTests||route.view==ViewIds::ProxyLogs)
        route.area=WorkspaceArea::Proxy;
    if (route.view==ViewIds::TunnelLogs) route.area=WorkspaceArea::Tunnel;
    return route;
}

bool isRoutableView(const Route& route) {
    if (route.area!=WorkspaceArea::Global && route.area!=WorkspaceArea::Proxy && route.area!=WorkspaceArea::Tunnel) return false;
    // 工作区独立页（W1/W3）：代理页只在代理/全局，隧道页只在隧道/全局。
    // ProxyNodes 已退役：节点信息归运行页，视图号不再可路由（旧键由 RouteKey 归一化）。
    const bool proxyPage = route.view==ViewIds::Home ||
        route.view==ViewIds::ProxyProfiles || route.view==ViewIds::ProxyConnections || route.view==ViewIds::ProxyTests ||
        route.view==ViewIds::ProxyLogs;
    const bool tunnelPage = route.view==ViewIds::Tunnel || route.view==ViewIds::TunnelPeers ||
        route.view==ViewIds::TunnelProfiles || route.view==ViewIds::TunnelLogs;
    if (route.area==WorkspaceArea::Proxy && !proxyPage) return false;
    if (route.area==WorkspaceArea::Tunnel && !tunnelPage) return false;
    if (route.view==ViewIds::Tunnel && route.area!=WorkspaceArea::Tunnel) return false;
    if (route.view == ViewIds::Home || route.view==ViewIds::Tunnel)
        return route.anchor == HomeAnchor::Control || route.anchor == HomeAnchor::Nodes;
    // Data 已退役：不再可路由（旧键由 routeFromKey 映射到新页）。
    const bool known = route.view == ViewIds::Rules
        || route.view == ViewIds::Settings
        || route.view==ViewIds::ProxyProfiles || route.view==ViewIds::ProxyConnections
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
    if (!workspace.isEmpty()) return "Banapig · "+workspace;
    const QString name = viewName(route.view);
    if (name.isEmpty()) return "Banapig";
    if (route.view == ViewIds::Settings && !categoryName.isEmpty()) return QString("Banapig · %1 › %2").arg(name, categoryName);
    return QString("Banapig · %1").arg(name);
}

} // namespace banapig
