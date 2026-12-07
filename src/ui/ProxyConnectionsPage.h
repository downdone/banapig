#pragma once
#include "ActivityTableModel.h"

#include <QJsonObject>
#include <QSortFilterProxyModel>
#include <QWidget>

class QAction;
class QLabel;
class QLineEdit;
class QPushButton;
class QTabBar;
class QTableView;
class QToolButton;

namespace banapig {
class AppController;
class ConnectionOptions;
class ElidedLabel;

// CONTRACT owner=ui layer=ui
// invariant: 连接采样的启停只由宿主经 PageServices 的进入/离开契约驱动；本页只装配并呈现当前内核快照
// forbidden: 本页自行调用 setConnectionsVisible；持有 MainWindow/其他页面；复制日志或测试页逻辑
// lifecycle: 随 MainWindow 构造/销毁；订阅 controller 的 connectionsChanged/stateChanged 刷新呈现
// tests: ui_components, page_lifecycle_tests
// spec: docs/design/workspace-pages-plan.md

// 代理工作区 · 连接页（W3）：活动/已结束连接表、统计行、搜索与列偏好、详情与断开动作。
// 宿主只负责「进入时打开采样、离开时停采样并清快照」以及详情抽屉/页面跳转。
class ProxyConnectionsPage final : public QWidget {
    Q_OBJECT
public:
    explicit ProxyConnectionsPage(AppController* controller, QWidget* parent = nullptr);

    // 用 controller 的当前连接快照重建模型，并恢复离开前的滚动/选择书签。
    void refresh();
    // 按内核状态刷新统计/动作/空态；不触发模型重建。
    void syncState();
    // 页面级操作结论（与采样状态并存，不互相覆盖）。tone 取 ""（中性）/ "success" / "error"，
    // 着色沿用 QSS 既有 QLabel[cardState][tone] 规则；结论与 tone 一起缓存，refresh() 重放。
    void setFeedback(const QString& text, const QString& tone = QString(), const QString& details = QString());
    // 离开页面时记住滚动位置与选中连接；返回时由 refresh() 恢复。
    void rememberBookmark();
    void flushPreferences();

    QString selectedId() const;
    QJsonObject selectedRow() const;
    // 详情对话框/剪贴板共用同一份打开时快照文本。
    QString selectedEvidence() const;
    QTableView* table() const { return table_; }

signals:
    // 详情/复制详情交给宿主：证据抽屉与规则预填属于跨页动作。
    void detailsRequested(bool copy);
    // 空态里的「查看日志」：宿主负责导航到当前工作区的日志页。
    void logRequested();
    // 暂无配置时的导入入口。
    void profileSetupRequested();

private:
    void buildUi();
    void buildContextMenu(const QPoint& point);
    bool locateRow(const QString& id);
    void updateSummary();
    void refreshPresentation();

    AppController* controller_;
    ActivityTableModel model_{true, this};
    QSortFilterProxyModel filter_{this};
    QWidget* summary_ = nullptr;
    ElidedLabel* stats_ = nullptr;
    QPushButton* pause_ = nullptr;
    QTabBar* viewTabs_ = nullptr;
    QLineEdit* search_ = nullptr;
    QTableView* table_ = nullptr;
    ConnectionOptions* options_ = nullptr;
    QLabel* empty_ = nullptr;
    ElidedLabel* hint_ = nullptr;
    QAction* detailsAction_ = nullptr;
    QAction* closeAll_ = nullptr;
    QAction* orderAction_ = nullptr;
    // 底栏唯一可见的写动作：断开选中。详情/复制详情由右键菜单与 Enter 提供，
    // 不再构造"创建即 hide"的按钮（那样既不可发现，又会被状态矩阵误当可见状态）。
    QPushButton* closeButton_ = nullptr;
    int returnScroll_ = -1;
    QString returnSelection_;
    QString previousPausedAt_;
    QString searchError_;
    QString feedback_, feedbackDetails_;
    QString feedbackTone_;
};

} // namespace banapig