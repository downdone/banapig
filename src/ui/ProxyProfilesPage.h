#pragma once
#include <QWidget>

class QLabel;
class QLineEdit;
class QPushButton;
class QToolButton;

namespace mlash {
class AppController;
class ProfileCardList;

// CONTRACT owner=ui layer=ui
// invariant: 本页只装配 mihomo 配置（订阅 / 本地 YAML）；WireGuard 配置不属于本页
// forbidden: 在此读取 wireGuardProfiles；提供 .conf 选择或粘贴入口；复制卡片列表逻辑
// lifecycle: 随 MainWindow 构造/销毁；数据订阅 controller 的 profilesChanged/stateChanged
// tests: workspace_profiles_ui
// spec: docs/design/workspace-pages-plan.md

// 代理配置页：只含 mihomo 订阅与本地 YAML，能力集为使用/编辑来源/替换/重命名/分享/删除/更新/规则。
// 列表逻辑全部在 ProfileCardList，本页只负责导入入口与宿主动作接线。
class ProxyProfilesPage final : public QWidget {
    Q_OBJECT
public:
    explicit ProxyProfilesPage(AppController* controller, QWidget* parent = nullptr);
    ProfileCardList* cards() const { return cards_; }

signals:
    void openRequested(const QString& id);
    void menuRequested(const QString& id, const QPoint& globalPoint);
    void reviewUpdateRequested(const QString& id);
    void refreshRequested(const QString& id);

private:
    void submitImport();
    void refreshProfiles();
    void syncAvailability();
    void setHint(const QString& text);

    AppController* controller_;
    ProfileCardList* cards_ = nullptr;
    QLineEdit* importInput_ = nullptr;
    QToolButton* browse_ = nullptr;
    QPushButton* submit_ = nullptr;
    QLabel* hint_ = nullptr;
    bool importPending_ = false;
};

} // namespace mlash