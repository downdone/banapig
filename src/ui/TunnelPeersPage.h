#pragma once
// CONTRACT owner=ui layer=ui
// invariant: 旧对端深链显示诊断上下文，与连接页共享同一张对端表。
// forbidden: 在该页内直接发控制命令或复制运行页的会话状态。
// lifecycle: 由 MainWindow 创建；表随路由挂载，内容由 WireGuard 信号驱动刷新。
// tests: container_binding, workspace_pages_ui
// spec: docs/design/workspace-pages-plan.md

#include <QWidget>

namespace banapig {
class AppController;

// 独立页面类型：让容器绑定门禁能区分"真实页面"与占位 QWidget。
class TunnelPeersPage final : public QWidget {
    Q_OBJECT
public:
    explicit TunnelPeersPage(AppController* controller, QWidget* parent = nullptr);
signals:
    void runPageRequested();
};

} // namespace banapig