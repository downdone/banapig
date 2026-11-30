#pragma once
// CONTRACT owner=ui layer=ui
// invariant: 隧道 Peer 页是独立页面容器，只承载 Peer 表与空态，不复制控制区逻辑。
// forbidden: 在该页内直接发控制命令或复制运行页的会话状态。
// lifecycle: 由 MainWindow 构造期创建，随应用存续；内容由 WireGuard 信号驱动刷新。
// tests: container_binding, workspace_pages_ui
// spec: docs/design/workspace-pages-plan.md

#include <QWidget>

namespace mlash {

// 独立页面类型：让容器绑定门禁能区分"真实页面"与占位 QWidget。
class TunnelPeersPage final : public QWidget {
public:
    explicit TunnelPeersPage(QWidget* parent = nullptr) : QWidget(parent) {
        setObjectName(QStringLiteral("tunnelPeersPage"));
    }
};

} // namespace mlash