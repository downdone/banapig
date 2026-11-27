#pragma once
#include "Route.h"

#include <QStringList>
#include <QWidget>

class QComboBox;
class QLabel;
class QLineEdit;
class QMenu;
class QPlainTextEdit;
class QPushButton;

namespace mlash {
class AppController;

// CONTRACT owner=ui layer=ui
// invariant: 一个实例只呈现一个工作区来源（代理核心日志 / WireGuard 日志），过滤与暂停状态属于实例自身
// forbidden: 在实例之间共享过滤/暂停/滚动状态；改读另一工作区的日志行；缓存跨页日志
// lifecycle: 随所属页面构造/销毁；激活时订阅 Diagnostics，离开时停流但保留本页筛选项
// tests: ui_components
// spec: docs/design/workspace-pages-plan.md

// 日志组件（W3）：代理页与隧道页各持有一个实例，共享同一份日志模型（controller 的 Diagnostics），
// 只按 area 过滤来源；搜索/级别/暂停/滚动互不影响。页面只负责装配与进入/离开。
class LogPanel final : public QWidget {
    Q_OBJECT
public:
    LogPanel(AppController* controller, WorkspaceArea area, QWidget* parent = nullptr);

    WorkspaceArea area() const { return area_; }
    bool paused() const { return paused_; }
    // controller 侧应订阅的级别：隧道页只要 WireGuard 来源，关闭核心日志流。
    QString streamLevel() const;

    // 页面进入/离开：打开或关闭日志流并重算可见行。
    void setActive(bool active);
    // 用当前过滤条件从模型重算全部行（进入页面、切换筛选、清空后）。
    void refresh();
    // 收到一行新日志：只有本页可见且匹配时才增量追加，避免隐藏页维持第二份状态。
    void appendLine(const QString& line);

    QLineEdit* searchField() const { return search_; }
    QComboBox* levelFilter() const { return filter_; }

private:
    bool matches(const QString& line) const;
    void applyFilterLevel();
    void updateEmptyState();
    void followLatest();
    void appendToView(const QString& line);
    void rebuildView(const QStringList& lines);

    AppController* controller_;
    WorkspaceArea area_;
    QLineEdit* search_ = nullptr;
    QComboBox* filter_ = nullptr;
    QPlainTextEdit* view_ = nullptr;
    QLabel* empty_ = nullptr;
    QPushButton* pause_ = nullptr;
    QPushButton* follow_ = nullptr;
    bool paused_ = false;
    bool active_ = false;
    QStringList pausedLines_;
    QStringList displayed_;
};

} // namespace mlash