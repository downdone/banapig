#pragma once
#include "Route.h"

#include <QStringList>
#include <QWidget>

class QAction;
class QComboBox;
class QEvent;
class QLabel;
class QLineEdit;
class QMenu;
class QPlainTextEdit;
class QPushButton;

namespace mlash {
class AppController;

// CONTRACT owner=ui layer=ui
// invariant: 一个实例只呈现一个固定工作区来源（代理核心日志 / WireGuard 日志）；级别下拉只过滤本实例
//            视图，不改 controller 的日志订阅或来源；导出/日志目录/清空/暂停/回到最新只在本类定义一次；
//            导出固定为控制器级全来源脱敏快照并在入口文案标注「全部来源」。
// forbidden: 用级别选择改变内核日志订阅或隐藏 WireGuard 行；在页面/设置重复定义日志动作；
//            在实例之间共享过滤/暂停/滚动状态；改读另一工作区的日志行；缓存跨页日志
// lifecycle: 随所属页面构造/销毁；激活时订阅本页来源，离开时停流但保留本页筛选项
// tests: ui_components, log_pause_clear_ui, log_commands_ui, appearance_tests
// spec: docs/design/workspace-pages-plan.md

// 日志组件（W3）：代理页与隧道页各持有一个实例，共享同一份有界日志模型（controller 的 Diagnostics），
// 来源由实例在构造时固定，搜索/级别/暂停/滚动互不影响。页面只负责装配与进入/离开。
class LogPanel final : public QWidget {
    Q_OBJECT
public:
    LogPanel(AppController* controller, WorkspaceArea area, QWidget* parent = nullptr);

    WorkspaceArea area() const { return area_; }
    bool paused() const { return paused_; }

    // 页面进入/离开：打开或关闭本页来源的日志流并重算可见行。
    void setActive(bool active);
    // 用当前过滤条件从模型重算全部行（进入页面、切换筛选、清空后）。
    void refresh();
    // 收到一行新日志：只有本页来源且实时可见时才增量追加，避免隐藏页维持第二份状态。
    void appendLine(const QString& line);

    QLineEdit* searchField() const { return search_; }
    QComboBox* levelFilter() const { return filter_; }
    QPushButton* pauseButton() const { return pause_; }
    QPushButton* followButton() const { return follow_; }
    QAction* exportAction() const { return export_; }
    QAction* clearAction() const { return clear_; }
    QAction* directoryAction() const { return directory_; }

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    bool matchesSource(const QString& line) const;
    bool matches(const QString& line) const;
    static QString levelOfLine(const QString& line);
    bool streamWanted() const;
    void applyStream();
    void updateEmptyState();
    void updateFollowVisibility();
    void positionFollow();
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
    QAction* export_ = nullptr;
    QAction* clear_ = nullptr;
    QAction* directory_ = nullptr;
    QMenu* menu_ = nullptr;
    bool paused_ = false;
    bool active_ = false;
    bool cleared_ = false;
    QStringList pausedLines_;
    QStringList displayed_;
};

} // namespace mlash