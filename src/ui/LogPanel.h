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
class QTimer;
class QHideEvent;

namespace banapig {
class AppController;

// CONTRACT owner=ui layer=ui
// invariant: 实例只呈现固定来源；级别下拉只过滤本视图、不改订阅；动作只在本类定义一次；导出为全来源脱敏快照
// forbidden: 用级别改订阅或来源；在页面或设置重复定义日志动作；共享过滤/暂停/滚动状态；改读或清除另一来源；跨页缓存日志
// lifecycle: 随所属页面构造/销毁；激活时订阅本页来源，离开停流但保留本页筛选项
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

signals:
    void runPageRequested();

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;
    void hideEvent(QHideEvent*) override;

private:
    bool matchesSource(const QString& line) const;
    bool matches(const QString& line) const;
    void refreshProxyTypes();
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
    QComboBox* proxyType_ = nullptr;
    QPlainTextEdit* view_ = nullptr;
    QLabel* empty_ = nullptr;
    QPushButton* pause_ = nullptr;
    QPushButton* follow_ = nullptr;
    QPushButton* emptyAction_ = nullptr;
    QAction* export_ = nullptr;
    QAction* clear_ = nullptr;
    QAction* directory_ = nullptr;
    QAction* debugCapture_ = nullptr;
    QTimer* debugTimer_ = nullptr;
    QTimer* renderTimer_ = nullptr;
    quint64 debugGeneration_=0;
    QMenu* menu_ = nullptr;
    bool paused_ = false;
    bool active_ = false;
    bool cleared_ = false;
    QStringList pausedLines_;
    QStringList displayed_;
};

} // namespace banapig
