#include "Route.h"

#include "ViewIds.h"

namespace mlash {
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
    if (!isRoutableView(route)) return {};
    if (route.view == ViewIds::Data && route.tab >= 0) {
        auto key = dataTabKey(route.tab);
        if (!key.isEmpty()) {
            if (route.anchor == HomeAnchor::Nodes)
                key += QLatin1String(kAnchorMark) + QStringLiteral("nodes");
            if (route.area != WorkspaceArea::Global)
                key += QLatin1String(kAnchorMark) + (route.area == WorkspaceArea::Tunnel ? QStringLiteral("tunnel")
                                                                                         : QStringLiteral("proxy"));
            return key;
        }
    }
    if (route.view == ViewIds::Settings && route.category != kNoCategory) {
        const auto key = settingsKey(route.category);
        if (!key.isEmpty()) return key;
    }
    QString key = QStringLiteral("view:") + ViewIds::toKey(route.view);
    // 锚点对所有视图都要编码：工作区的 Run/Members 就是靠它区分的，
    // 只编码首页会让 proxy/tunnel 的 Members 与 Run 得到同一个键。
    if (route.anchor == HomeAnchor::Nodes)
        key += QLatin1String(kAnchorMark) + QStringLiteral("nodes");
    // 只有 Data 需要区域后缀来消歧（Global/Proxy/Tunnel 都合法）；Home 恒属 Proxy、
    // Tunnel 恒属 Tunnel，后缀是冗余的，省略可保持旧键 "view:home" / "view:tunnel" 稳定。
    if ((route.view == ViewIds::Data || route.view == ViewIds::Profiles) && route.area != WorkspaceArea::Global)
        key += QLatin1String(kAnchorMark) + (route.area == WorkspaceArea::Tunnel ? QStringLiteral("tunnel")
                                                                                 : QStringLiteral("proxy"));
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
        route.view = view;
        route.anchor = anchor;
        // Home 始终属于代理工作区；旧键 "view:home" / "view:home@nodes" 兼容读取。
        if (route.view == ViewIds::Home && route.area == WorkspaceArea::Global) route.area = WorkspaceArea::Proxy;
        if (route.view == ViewIds::Tunnel && route.area == WorkspaceArea::Global) route.area = WorkspaceArea::Tunnel;
        // 工作区独立页：视图本身已隐含区域，无后缀时按视图恢复。
        const bool proxyView = route.view==ViewIds::ProxyNodes || route.view==ViewIds::ProxyProfiles ||
            route.view==ViewIds::ProxyConnections || route.view==ViewIds::ProxyTests || route.view==ViewIds::ProxyLogs;
        const bool tunnelView = route.view==ViewIds::TunnelPeers || route.view==ViewIds::TunnelProfiles || route.view==ViewIds::TunnelLogs;
        if (proxyView && route.area == WorkspaceArea::Global) route.area = WorkspaceArea::Proxy;
        if (tunnelView && route.area == WorkspaceArea::Global) route.area = WorkspaceArea::Tunnel;
        if (!isRoutableView(route)) return std::nullopt;
        return route;
    }
    if (key.startsWith(u"data:")) {
        auto rest = key.mid(5).toString();
        HomeAnchor anchor = HomeAnchor::Control;
        const auto mark = rest.indexOf(QLatin1String(kAnchorMark));
        if (mark >= 0) {
            if (rest.mid(mark + 1) != QStringLiteral("nodes")) return std::nullopt;
            anchor = HomeAnchor::Nodes;
            rest.truncate(mark);
        }
        const int tab = dataTabFromKey(rest);
        if (tab < 0) return std::nullopt;
        route.view = ViewIds::Data;
        route.tab = tab;
        route.anchor = anchor;
        return route;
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

} // namespace mlash