#include <QCoreApplication>
#include "ViewIds.h"

#include <QHash>

namespace banapig::ViewIds {
namespace {
// 旧入口（0–7，R3 之前的历史编号）→ 新视图。
struct Legacy { int view; DataTab tab; int category; };
Legacy legacy(int value) {
    switch (value) {
    case 0:  return {Home, DataTab::Traffic, kNoCategory};
    case 2:  return {Home, DataTab::Traffic, kNoCategory};       // 节点视图 → 运行页（节点区在运行页内）
    case 1:  return {ProxyProfiles, DataTab::Traffic, kNoCategory}; // P2.4：旧整数 1 → 代理配置页
    case 3:  return {Rules, DataTab::Traffic, kNoCategory};
    case 4:  return {ProxyConnections, DataTab::Connections, kNoCategory};
    case 5:  return {ProxyLogs, DataTab::Logs, kNoCategory};
    case 7:  return {ProxyTests, DataTab::Tests, kNoCategory};
    case 6:  return {Settings, DataTab::Traffic, kNoCategory};              // 设置固定落第 0 组「通用」
    default: return {Home, DataTab::Traffic, kNoCategory};
    }
}
} // namespace

LegacyTarget fromLegacy(int value) { const auto target = legacy(value); return {target.view, target.tab, target.category}; }

int toLegacy(int view, DataTab tab, int category) {
    switch (view) {
    case Home:     return 0;
    case Rules:    return 3;
    case Settings: return 6;
    // 新工作区页面回映到最接近的旧入口，供启动页/托盘整数入口兼容。
    case ProxyNodes: return 2;
    case ProxyProfiles: return 1;
    case ProxyConnections: return 4;
    case ProxyTests: return 7;
    case ProxyLogs: return 5;
    case TunnelPeers: return 6;
    // 两个配置页在旧的整数空间里都只是「配置」（1）；隧道上下文无法用整数表达。
    case TunnelProfiles: return 1;
    case TunnelLogs: return 5;
    case Data:
        switch (tab) {
        case DataTab::Traffic:     return 4;
        case DataTab::Connections: return 4;
        case DataTab::Tests:       return 7;
        case DataTab::Logs:        return 5;
        }
        return 4;
    default: return 0;
    }
}

QString toKey(int view) {
    switch (view) {
    case Home:     return QStringLiteral("home");
    case Overview: return QStringLiteral("overview");
    case Rules:    return QStringLiteral("rules");
    // W3：Data 视图退役，不再产出可路由的 "view:data" 键；旧键由 RouteKey 映射到新页。
    case Settings: return QStringLiteral("settings");
    case Tunnel:   return QStringLiteral("tunnel");
    // 2026-11-30：ProxyNodes 退役为旧键别名（节点信息回到运行页），不再产出可路由的
    // "view:proxynodes" 键；旧键由 RouteKey 归一化到 view:home。
    case ProxyProfiles: return QStringLiteral("proxyprofiles");
    case ProxyConnections: return QStringLiteral("proxyconnections");
    case ProxyTests: return QStringLiteral("proxytests");
    case ProxyLogs: return QStringLiteral("proxylogs");
    case TunnelPeers: return QStringLiteral("tunnelpeers");
    case TunnelProfiles: return QStringLiteral("tunnelprofiles");
    case TunnelLogs: return QStringLiteral("tunnellogs");
    }
    return {};
}

int fromKey(const QString& key) {
    static const QHash<QString,int> map{{QStringLiteral("home"),Home},{QStringLiteral("overview"),Overview},
                                        {QStringLiteral("profiles"),Profiles},{QStringLiteral("rules"),Rules},
                                        {QStringLiteral("data"),Data},{QStringLiteral("settings"),Settings},
                                        {QStringLiteral("tunnel"),Tunnel},
                                        {QStringLiteral("proxynodes"),ProxyNodes},
                                        {QStringLiteral("proxyprofiles"),ProxyProfiles},
                                        {QStringLiteral("proxyconnections"),ProxyConnections},
                                        {QStringLiteral("proxytests"),ProxyTests},
                                        {QStringLiteral("proxylogs"),ProxyLogs},
                                        {QStringLiteral("tunnelpeers"),TunnelPeers},
                                        {QStringLiteral("tunnelprofiles"),TunnelProfiles},
                                        {QStringLiteral("tunnellogs"),TunnelLogs}};
    return map.value(key, -1);
}

QString title(int view) {
    switch (view) {
    case Home:     return QCoreApplication::translate("Navigation","Home");
    case Data:     return QCoreApplication::translate("Navigation","Data");
    case Settings: return QCoreApplication::translate("Navigation","Settings");
    case Rules:    return QCoreApplication::translate("Navigation","Active rules");
    case Overview: return QCoreApplication::translate("Navigation","Overview");
    case Tunnel:   return QCoreApplication::translate("Navigation","Tunnel");
    case ProxyNodes: return QCoreApplication::translate("Navigation","Nodes");
    case ProxyProfiles: return QCoreApplication::translate("Navigation","Proxy profiles");
    case ProxyConnections: return QCoreApplication::translate("Navigation","Connections");
    case ProxyTests: return QCoreApplication::translate("Navigation","Website tests");
    case ProxyLogs: return QCoreApplication::translate("Navigation","Logs");
    case TunnelPeers: return QStringLiteral("Peer");
    case TunnelProfiles: return QCoreApplication::translate("Navigation","Tunnel profiles");
    case TunnelLogs: return QCoreApplication::translate("Navigation","Logs");
    default:       return QStringLiteral("Banapig");
    }
}

QString subtitle(int view) {
    switch (view) {
    case Home:     return QCoreApplication::translate("Navigation","Proxy controls and node selection");
    case ProxyNodes: return QCoreApplication::translate("Navigation","Node list and latency tests");
    case ProxyProfiles: return QCoreApplication::translate("Navigation","Subscriptions and local profiles");
    case ProxyConnections: return QCoreApplication::translate("Navigation","Active connections");
    case ProxyTests: return QCoreApplication::translate("Navigation","Website connectivity tests");
    case ProxyLogs: return QCoreApplication::translate("Navigation","Proxy logs");
    case TunnelPeers: return QCoreApplication::translate("Navigation","Tunnel peers and handshakes");
    case TunnelProfiles: return QCoreApplication::translate("Navigation","WireGuard profiles");
    case TunnelLogs: return QCoreApplication::translate("Navigation","Tunnel logs");
    case Data:     return QCoreApplication::translate("Navigation","Traffic, connections and diagnostics");
    case Settings: return QCoreApplication::translate("Navigation","Application preferences");
    case Rules:    return QCoreApplication::translate("Navigation","Routing rules and match order");
    default:       return QString();
    }
}

QString dataTabName(DataTab tab) {
    switch (tab) {
    case DataTab::Traffic:     return QCoreApplication::translate("Navigation","Traffic");
    case DataTab::Connections: return QCoreApplication::translate("Navigation","Connections");
    case DataTab::Tests:       return QCoreApplication::translate("Navigation","Tests");
    case DataTab::Logs:        return QCoreApplication::translate("Navigation","Logs");
    }
    return QString();
}

DataTab dataTabFromIndex(int index) {
    switch (index) {
    case 1: return DataTab::Connections;
    case 2: return DataTab::Tests;
    case 3: return DataTab::Logs;
    default: return DataTab::Traffic;
    }
}
} // namespace banapig::ViewIds
