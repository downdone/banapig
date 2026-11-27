#include "ViewIds.h"

#include <QHash>

namespace mlash::ViewIds {
namespace {
// 旧入口（0–7，R3 之前的历史编号）→ 新视图。
struct Legacy { int view; DataTab tab; int category; };
Legacy legacy(int value) {
    switch (value) {
    case 0:  return {Home, DataTab::Traffic, kNoCategory};
    case 2:  return {Home, DataTab::Traffic, kNoCategory};       // 节点视图 → 首页节点区
    case 1:  return {Profiles, DataTab::Traffic, kNoCategory};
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
    case Profiles: return 1;
    case Rules:    return 3;
    case Settings: return 6;
    // 新工作区页面回映到最接近的旧入口，供启动页/托盘整数入口兼容。
    case ProxyNodes: return 2;
    case ProxyProfiles: return 1;
    case ProxyConnections: return 4;
    case ProxyTests: return 7;
    case ProxyLogs: return 5;
    case TunnelPeers: return 6;
    case TunnelProfiles: return 6;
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
    case Profiles: return QStringLiteral("profiles");
    case Rules:    return QStringLiteral("rules");
    // W3：Data 视图退役，不再产出可路由的 "view:data" 键；旧键由 RouteKey 映射到新页。
    case Settings: return QStringLiteral("settings");
    case Tunnel:   return QStringLiteral("tunnel");
    case ProxyNodes: return QStringLiteral("proxynodes");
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
    case Home:     return QStringLiteral("首页");
    case Profiles: return QStringLiteral("配置");
    case Data:     return QStringLiteral("数据");
    case Settings: return QStringLiteral("设置");
    case Rules:    return QStringLiteral("规则");
    case Overview: return QStringLiteral("总览");
    case Tunnel:   return QStringLiteral("隧道");
    case ProxyNodes: return QStringLiteral("节点");
    case ProxyProfiles: return QStringLiteral("代理配置");
    case ProxyConnections: return QStringLiteral("连接");
    case ProxyTests: return QStringLiteral("网站测试");
    case ProxyLogs: return QStringLiteral("日志");
    case TunnelPeers: return QStringLiteral("Peer");
    case TunnelProfiles: return QStringLiteral("隧道配置");
    case TunnelLogs: return QStringLiteral("日志");
    default:       return QStringLiteral("Mlash");
    }
}

QString subtitle(int view) {
    switch (view) {
    case Home:     return QStringLiteral("代理控制与节点选择");
    case ProxyNodes: return QStringLiteral("节点列表与测速");
    case ProxyProfiles: return QStringLiteral("订阅与本地配置");
    case ProxyConnections: return QStringLiteral("活动连接");
    case ProxyTests: return QStringLiteral("网站连通性测试");
    case ProxyLogs: return QStringLiteral("代理日志");
    case TunnelPeers: return QStringLiteral("隧道 Peer 与握手");
    case TunnelProfiles: return QStringLiteral("WireGuard 配置");
    case TunnelLogs: return QStringLiteral("隧道日志");
    case Profiles: return QStringLiteral("配置与订阅管理");
    case Data:     return QStringLiteral("流量、连接与诊断");
    case Settings: return QStringLiteral("客户端偏好设置");
    case Rules:    return QStringLiteral("分流规则与匹配顺序");
    default:       return QString();
    }
}

QString dataTabName(DataTab tab) {
    switch (tab) {
    case DataTab::Traffic:     return QStringLiteral("流量");
    case DataTab::Connections: return QStringLiteral("连接");
    case DataTab::Tests:       return QStringLiteral("测试");
    case DataTab::Logs:        return QStringLiteral("日志");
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
} // namespace mlash::ViewIds
