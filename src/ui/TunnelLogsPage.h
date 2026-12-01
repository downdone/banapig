#pragma once
#include <QWidget>

namespace banapig {
class AppController;
class LogPanel;

// CONTRACT owner=ui layer=ui
// invariant: 本页只呈现 WireGuard（隧道）来源；日志组件与筛选项属于本页；日志动作只由 LogPanel 定义一次
// forbidden: 读取代理核心来源；与代理日志页共享过滤/暂停状态；在本页重建日志动作
// lifecycle: 随 MainWindow 构造/销毁；进入时打开隧道日志流、离开时停流
// tests: ui_components, log_pause_clear_ui
// spec: docs/design/workspace-pages-plan.md

// 隧道工作区 · 日志页（W3）：装配一个 area=Tunnel 的 LogPanel，不定义日志动作。
class TunnelLogsPage final : public QWidget {
    Q_OBJECT
public:
    explicit TunnelLogsPage(AppController* controller, QWidget* parent = nullptr);
    LogPanel* panel() const { return panel_; }

private:
    LogPanel* panel_;
};

} // namespace banapig