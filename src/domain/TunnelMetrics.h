#pragma once
// CONTRACT owner=domain layer=domain
// invariant: 隧道观测的字段解析只发生在 app 层；界面拿到的是这里的类型化数据
// forbidden: UI 直接读 wireGuardObservation() 的原始 JSON；在此做 I/O
// lifecycle: 纯值对象，按快照传递
// tests: link_state_tests
// spec: docs/design/ui-improvement-program.md

#include <QString>
#include <QStringList>
#include <QVector>

namespace banapig {

// Peer 的流量指标（不是链路状态）。
struct TunnelPeerMetrics {
    int peerId = 0;
    QString rxBytes;
    QString txBytes;
    QString lastHandshake;
};

// 隧道的"指标"视图：peer 流量、采样时刻、路由前缀。
// 链路状态（会话/归属）在 LinkState 里，两者刻意分开。
struct TunnelMetrics {
    QString sampledAt;
    QStringList routes;
    QVector<TunnelPeerMetrics> peers;

    bool hasPeers() const { return !peers.isEmpty(); }
};

// 隧道详情：面板需要的全部字段（配置摘要 + 实时状态 + 流量）。
// 它存在的唯一理由是让界面不必解析原始观测 JSON——不是又一个状态来源。
struct TunnelDetail {
    bool active = false;
    bool cleanupPending = false;
    QString phase;
    QString error;
    bool serviceIssue = false;
    QString blockedReason;
    QString profileId;
    QStringList routes;
    QVector<TunnelPeerMetrics> peers;
    bool dnsConfigured = false;
    int mtu = 0;
    QString sampledAt;
    QString version;
};

} // namespace banapig
