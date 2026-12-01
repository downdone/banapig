#include "Route.h"

#include "ViewIds.h"

namespace banapig {
namespace {

// routeKey 的语法：`<section>[:<sub>]`。
// 视图：view:home / view:profiles …；设置分类：settings:<category>；
// 数据页签：data:<tab>；首页锚点：view:home@nodes。
constexpr const char* kSeparator = ":";
constexpr const char* kAnchorMark = "@";

QString dataTabKey(int tab) {
    switch (tab) {
    case int(ViewIds::DataTab::Traffic): return QStringLiteral("data:traffic");
    case int(ViewIds::DataTab::Connections): return QStringLiteral("data:connections");
    case int(ViewIds::DataTab::Tests): return QStringLiteral("data:tests");
    case int(ViewIds::DataTab::Logs): return QStringLiteral("data:logs");
    default: return {};
    }
}

int dataTabFromKey(const QString& suffix) {
    if (suffix == QStringLiteral("traffic")) return int(ViewIds::DataTab::Traffic);
    if (suffix == QStringLiteral("connections")) return int(ViewIds::DataTab::Connections);
    if (suffix == QStringLiteral("tests")) return int(ViewIds::DataTab::Tests);
    if (suffix == QStringLiteral("logs")) return int(ViewIds::DataTab::Logs);
    return -1;
}

QString settingsKey(int category) {
    // 设置分类在界面里是"目录索引"，不是固定名称集合；用数字才能无损往返。
    return category < 0 ? QString() : QStringLiteral("settings:") + QString::number(category);
}

} // namespace

// 唯一可往返的表示：持久化、收藏、冒烟清单都用它；旧整数只作读取兼容。
QString routeKey(const Route& route) {
    // P2.4：旧键别名（Profiles == ProxyProfiles）带隧道上下文时，键必须指向隧道配置页，
    // 否则会生成一个自己解析不回来的键（view:profiles@tunnel）。
    Route canonical=route;
    if (canonical.view==ViewIds::Profiles) {
        if (canonical.area==WorkspaceArea::Tunnel) { canonical.view=ViewIds::TunnelProfiles; canonical.anchor=HomeAnchor::Control; }
        else if (canonical.area==WorkspaceArea::Proxy) { canonical.view=ViewIds::ProxyProfiles; canonical.anchor=HomeAnchor::Control; }
    }
    // 2026-11-30：ProxyNodes 退役为旧键别名——节点信息归运行页，键不再产出 view:proxynodes。
    if (canonical.view==ViewIds::ProxyNodes) {
        canonical.view=ViewIds::Home;
        canonical.anchor=HomeAnchor::Control;
        canonical.area=WorkspaceArea::Proxy;
    }
    // 代理运行页是单一屏幕：Home 不再用锚点编码（旧 view:home@nodes 读取时归一化到运行页）。
    if (canonical.view==ViewIds::Home) canonical.anchor=HomeAnchor::Control;
    if (!isRoutableView(canonical)) return {};
    if (canonical.view == ViewIds::Settings && canonical.category != kNoCategory) {
        const auto key = settingsKey(canonical.category);
        if (!key.isEmpty()) return key;
    }
    QString key = QStringLiteral("view:") + ViewIds::toKey(canonical.view);
    if (key.endsWith(QLatin1Char(':')) || ViewIds::toKey(canonical.view).isEmpty()) return {};
    // 锚点对所有视图都要编码：工作区的 Run/Members 就是靠它区分的，
    // 只编码首页会让 proxy/tunnel 的 Members 与 Run 得到同一个键。
    if (canonical.anchor == HomeAnchor::Nodes)
        key += QLatin1String(kAnchorMark) + QStringLiteral("nodes");
    return key;
}

std::optional<Route> routeFromKey(QStringView key) {
    Route route;
    QString text = key.toString();
    // 区域后缀：@tunnel / @proxy（与首页锚点 @nodes 不冲突）。
    if (text.endsWith(QLatin1String("@tunnel"))) {
        route.area = WorkspaceArea::Tunnel;
        text.chop(7);
    } else if (text.endsWith(QLatin1String("@proxy"))) {
        route.area = WorkspaceArea::Proxy;
        text.chop(6);
    }
    key = text;
    if (key.startsWith(u"view:")) {
        auto rest = key.mid(5).toString();
        HomeAnchor anchor = HomeAnchor::Control;
        const auto mark = rest.indexOf(QLatin1String(kAnchorMark));
        if (mark >= 0) {
            if (rest.mid(mark + 1) != QStringLiteral("nodes")) return std::nullopt;
            anchor = HomeAnchor::Nodes;
            rest.truncate(mark);
        }
        const int view = ViewIds::fromKey(rest);
        if (view < 0) return std::nullopt;
        // P2.4：view:profiles 只是旧键别名，解析后归一化到两个配置页；
        // 无区域后缀按代理配置页处理，带 @tunnel 的旧键落到隧道配置页。
        if (rest == QStringLiteral("profiles")) {
            if (route.area == WorkspaceArea::Tunnel)
                return Route{ViewIds::TunnelProfiles, kNoCategory, HomeAnchor::Control, -1, WorkspaceArea::Tunnel};
            return Route{ViewIds::ProxyProfiles, kNoCategory, HomeAnchor::Control, -1, WorkspaceArea::Proxy};
        }
        // 2026-11-30：view:proxynodes 退役为旧键别名——节点信息归运行页，不再有独立节点页。
        if (rest == QStringLiteral("proxynodes"))
            return Route{ViewIds::Home, kNoCategory, HomeAnchor::Control, -1, WorkspaceArea::Proxy};
        // W3：Data 退役，旧键 view:data 按区域映射到新页（traffic→Overview 由 W4 完成图表）：
        // 无后缀→总览；@proxy→代理日志；@tunnel→隧道日志；@nodes→运行页（节点区在运行页内）。
        if (view == ViewIds::Data) {
            if (route.area == WorkspaceArea::Tunnel) return Route{ViewIds::TunnelLogs, kNoCategory, HomeAnchor::Control, -1, WorkspaceArea::Tunnel};
            if (route.area == WorkspaceArea::Proxy) return Route{ViewIds::ProxyLogs, kNoCategory, HomeAnchor::Control, -1, WorkspaceArea::Proxy};
            if (anchor == HomeAnchor::Nodes) return Route{ViewIds::Home, kNoCategory, HomeAnchor::Control, -1, WorkspaceArea::Proxy};
            return Route{ViewIds::Overview};
        }
        route.view = view;
        route.anchor = anchor;
        // Home 始终属于代理工作区；旧键 "view:home" / "view:home@nodes" 兼容读取。
        // 代理运行页已包含节点区：Home 的锚点归一化为控制区（单一屏幕，不留可导航空页）。
        if (route.view == ViewIds::Home) { route.area = WorkspaceArea::Proxy; route.anchor = HomeAnchor::Control; }
        if (route.view == ViewIds::Tunnel && route.area == WorkspaceArea::Global) route.area = WorkspaceArea::Tunnel;
        // 工作区独立页：视图本身已隐含区域，无后缀时按视图恢复。
        const bool proxyView = route.view==ViewIds::ProxyProfiles ||
            route.view==ViewIds::ProxyConnections || route.view==ViewIds::ProxyTests || route.view==ViewIds::ProxyLogs;
        const bool tunnelView = route.view==ViewIds::TunnelPeers || route.view==ViewIds::TunnelProfiles || route.view==ViewIds::TunnelLogs;
        if (proxyView && route.area == WorkspaceArea::Global) route.area = WorkspaceArea::Proxy;
        if (tunnelView && route.area == WorkspaceArea::Global) route.area = WorkspaceArea::Tunnel;
        if (!isRoutableView(route)) return std::nullopt;
        return route;
    }
    if (key.startsWith(u"data:")) {
        auto rest = key.mid(5).toString();
        // 旧的 @nodes 锚点不属于新独立页；保留解析但落到对应视图本身。
        const auto mark = rest.indexOf(QLatin1String(kAnchorMark));
        if (mark >= 0) rest.truncate(mark);
        const int tab = dataTabFromKey(rest);
        if (tab < 0) return std::nullopt;
        // W3 旧键映射（§六）：traffic→Overview（W4 接入图表）；connections→ProxyConnections；
        // tests→ProxyTests；logs→ProxyLogs（无 area 或 @proxy）/ TunnelLogs（@tunnel）。
        switch (ViewIds::dataTabFromIndex(tab)) {
        case ViewIds::DataTab::Traffic: return Route{ViewIds::Overview};
        case ViewIds::DataTab::Connections:
            return Route{ViewIds::ProxyConnections, kNoCategory, HomeAnchor::Control, -1, WorkspaceArea::Proxy};
        case ViewIds::DataTab::Tests:
            return Route{ViewIds::ProxyTests, kNoCategory, HomeAnchor::Control, -1, WorkspaceArea::Proxy};
        case ViewIds::DataTab::Logs:
            return route.area == WorkspaceArea::Tunnel
                ? Route{ViewIds::TunnelLogs, kNoCategory, HomeAnchor::Control, -1, WorkspaceArea::Tunnel}
                : Route{ViewIds::ProxyLogs, kNoCategory, HomeAnchor::Control, -1, WorkspaceArea::Proxy};
        }
        return std::nullopt;
    }
    if (key.startsWith(u"settings:")) {
        bool ok = false;
        const int category = key.mid(9).toInt(&ok);
        if (!ok || category < 0) return std::nullopt;
        route.view = ViewIds::Settings;
        route.category = category;
        return route;
    }
    return std::nullopt;
}

} // namespace banapig