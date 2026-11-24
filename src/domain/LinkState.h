#pragma once
// CONTRACT owner=domain layer=domain
// invariant: LinkState 是展示层读取"链路现在怎样"的唯一来源；所有权是位标志，允许多项并存
// forbidden: 在此文件引入 Qt Widgets/网络/进程依赖；在 UI 里自行推导会话或所有权
// lifecycle: 纯值对象，不持有句柄，无析构副作用
// tests: link_state_tests
// spec: docs/design/ui-improvement-program.md

#include <QString>
#include <QVector>
#include <QtGlobal>

namespace mlash {

enum class LinkKind : quint8 {
    Proxy = 0,   // mihomo 链路
    Tunnel = 1,  // WireGuard 链路
};

// 会话状态：只描述"这条链路自己的进展"，不描述归属。
enum class LinkSession : quint8 {
    Unconfigured = 0,     // 没有可用配置
    Configured = 1,       // 有配置，未选中/未启动
    Starting = 2,
    Running = 3,
    Stopping = 4,
    CleanupPending = 5,   // 已停，但系统资源尚未确认清理
    Failed = 6,
    Stopped = 7,
};

// 归属：同一条链路可以同时拥有多项（例如本地端口 + 系统代理）。
// 位数与顺序是稳定契约，序列化/日志用它，不随界面文案变化。
enum LinkOwnership : quint8 {
    OwnsNothing = 0,
    OwnsLocalPort = 1 << 0,
    OwnsSystemProxy = 1 << 1,
    OwnsTun = 1 << 2,
    OwnsRouteLease = 1 << 3,
    ManagedExternally = 1 << 4,
};
Q_DECLARE_FLAGS(LinkOwnerships, LinkOwnership)
Q_DECLARE_OPERATORS_FOR_FLAGS(LinkOwnerships)

struct LinkState {
    LinkKind kind = LinkKind::Proxy;
    LinkSession session = LinkSession::Unconfigured;
    LinkOwnerships ownership = OwnsNothing;
    QString profileId;
    QString profileName;
    QString detail;  // 诊断用的一句话，不参与状态词表

    bool active() const noexcept {
        return session == LinkSession::Starting || session == LinkSession::Running ||
               session == LinkSession::Stopping;
    }

    bool owns(LinkOwnership flag) const noexcept { return ownership.testFlag(flag); }
};

// 稳定标识：日志、诊断导出与测试断言使用；不随界面文案变化。
QString linkKindKey(LinkKind kind);
QString linkSessionKey(LinkSession session);
QString linkOwnershipKey(LinkOwnerships ownership);

// 托盘/状态需要区分的两类接管：系统代理与 TUN 不能显示成同一个样子。
bool ownershipsNeedDistinctDisplay(LinkOwnerships a, LinkOwnerships b) noexcept;

} // namespace mlash