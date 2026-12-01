#pragma once
#include <QWidget>

class QLabel;
class QPushButton;
class QToolButton;

namespace banapig {
class AppController;
class ProfileCardList;

// CONTRACT owner=ui layer=ui
// invariant: 本页只装配 WireGuard 配置；订阅 URL/YAML 不属于本页
// forbidden: 在此读取 profiles()；提供 URL 输入框；复制卡片列表逻辑
// lifecycle: 随 MainWindow 构造/销毁；数据订阅 controller 的 wireGuardChanged/stateChanged
// tests: workspace_profiles_ui
// spec: docs/design/workspace-pages-plan.md

// 隧道配置页：只含 WireGuard 配置，导入入口只收 .conf 或粘贴；
// 能力集为使用/替换/重命名/删除/详情，规则入口只在代理配置卡出现。
class TunnelProfilesPage final : public QWidget {
    Q_OBJECT
public:
    explicit TunnelProfilesPage(AppController* controller, QWidget* parent = nullptr);
    ProfileCardList* cards() const { return cards_; }

    // 宿主的落点入口：隧道上下文（首页 +/拖放 .conf/WireGuard 详情返回）落在本页。
    void focusImport();
    void select(const QString& id);
    // 页内结果行：WireGuard 导入/保存回执写这一处（与代理配置页同一职责，P2 复核②）。
    // tone 取 ""（中性）/ "success" / "error"；着色沿用 QSS 既有 QLabel[cardState][tone] 规则。
    void setFeedback(const QString& text, const QString& tone = QString());
    QString currentId() const;
    int scrollPosition() const;
    void restoreScroll(int position);

signals:
    void openRequested(const QString& id);
    void menuRequested(const QString& id, const QPoint& globalPoint);
    void reviewUpdateRequested(const QString& id);
    void importFileRequested(const QString& path);
    void pasteRequested();

private:
    void refreshProfiles();
    void syncAvailability();
    void syncRunningState();

    AppController* controller_;
    ProfileCardList* cards_ = nullptr;
    QLabel* hint_ = nullptr;
    QToolButton* browse_ = nullptr;
    QPushButton* paste_ = nullptr;
};

} // namespace banapig