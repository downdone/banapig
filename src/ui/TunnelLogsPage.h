#pragma once
#include <QWidget>

namespace mlash {
class AppController;
class LogPanel;

// CONTRACT owner=ui layer=ui
// invariant: 本页只呈现 WireGuard（隧道）来源的日志；日志组件实例与筛选项属于本页
// forbidden: 读取代理核心来源的日志行；与代理日志页共享过滤/暂停状态
// lifecycle: 随 MainWindow 构造/销毁；进入时打开隧道日志流、离开时停流
// tests: ui_components
// spec: docs/design/workspace-pages-plan.md

// 隧道工作区 · 日志页（W3）：装配一个 area=Tunnel 的 LogPanel。
class TunnelLogsPage final : public QWidget {
    Q_OBJECT
public:
    explicit TunnelLogsPage(AppController* controller, QWidget* parent = nullptr);
    LogPanel* panel() const { return panel_; }

private:
    LogPanel* panel_;
};

} // namespace mlash