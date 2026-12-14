#pragma once
#include "domain/Types.h"
#include <QStringList>
#include <QWidget>

class QLabel;
class QLineEdit;
class QMenu;
class QPushButton;
class QToolButton;

namespace banapig {
class AppController;
class ProfileCardList;
class ProfileCollectionTools;

// CONTRACT owner=ui layer=ui
// invariant: 本页只装配 mihomo 配置（订阅 / 本地 YAML）；WireGuard 配置不属于本页
// forbidden: 在此读取 wireGuardProfiles；提供 .conf 选择或粘贴入口；复制卡片列表逻辑
// lifecycle: 随 MainWindow 构造/销毁；数据订阅 controller 的 profilesChanged/stateChanged
// tests: workspace_profiles_ui, profile_navigation_ui, subscription_cards_ui
// spec: docs/design/workspace-pages-plan.md

// 代理配置页：只含 mihomo 订阅与本地 YAML，能力集为使用/编辑来源/替换/重命名/分享/删除/更新/规则；
// P2.4 起承接原影子配置页独有的排序、批量更新、高级新增与拖放落点（隧道能力留在隧道配置页）。
// 列表逻辑全部在 ProfileCardList，本页只负责导入入口、页内工具条与宿主动作接线。
class ProxyProfilesPage final : public QWidget {
    Q_OBJECT
public:
    // 批量更新的作用域：只统计 mihomo 配置；selection 为多选时的「更新所选」。
    struct BatchScope {
        QStringList ids;
        int skipped = 0;
        bool selected = false;
    };

    explicit ProxyProfilesPage(AppController* controller, QWidget* parent = nullptr);
    ProfileCardList* cards() const { return cards_; }
    ProfileCollectionTools* collectionTools() const { return collectionTools_; }

    // 宿主的落点入口：聚焦导入框 / 预填拖放内容 / 承接已判定为 mihomo 的文件导入。
    void focusImport();
    void prefillImport(const QString& text);
    void importFile(const QString& path);
    QString importText() const;
    // 本地输入错误交给宿主的统一底部反馈。
    void setFeedback(const QString& text, const QString& tone = QString(), const QString& details = QString());

    // 供宿主批量面板与测试读取的当前选择；排序也在本页直接调用 controller。
    BatchScope batchScope() const;
    QString currentId() const;
    QStringList selectedIds() const;
    void select(const QString& id);
    int scrollPosition() const;
    void restoreScroll(int position);
    void syncBatchActions();

signals:
    void feedbackRequested(const banapig::Result& receipt);
    void currentRequested(const QString& id);
    void openRequested(const QString& id);
    void menuRequested(const QString& id, const QPoint& globalPoint);
    void reviewUpdateRequested(const QString& id);
    void refreshRequested(const QString& id);
    void advancedImportRequested();
    void commonOptionsRequested();
    void batchRequested();

private:
    void submitImport();
    void refreshProfiles();
    void syncAvailability();

    AppController* controller_;
    ProfileCardList* cards_ = nullptr;
    ProfileCollectionTools* collectionTools_ = nullptr;
    QLineEdit* importInput_ = nullptr;
    QToolButton* browse_ = nullptr;
    QPushButton* submit_ = nullptr;
    QPushButton* advanced_ = nullptr;
    QPushButton* batch_ = nullptr;
    bool importPending_ = false;
};

} // namespace banapig
