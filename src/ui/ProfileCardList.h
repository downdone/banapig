#pragma once
#include "ProfileRowModel.h"
#include <QPoint>
#include <QStringList>
#include <QWidget>

class QListView;
class QScrollArea;

namespace banapig {
// CONTRACT owner=ui layer=ui
// invariant: 一个实例只持有调用方传入的数据集；网格列宽、卡片事件、焦点与快捷键只在这里实现一次
// forbidden: 在此合并代理与隧道数据集；在此导航页面或弹菜单（必须经信号交给宿主）
// lifecycle: 随所属配置页构造/销毁；模型与卡片由本对象持有
// tests: ui_components, workspace_profiles_ui
// spec: docs/design/workspace-pages-plan.md

// 两个配置页共用的卡片网格：代理配置页与隧道配置页只装配它，不再各写一份列表逻辑。
class ProfileCardList final : public QWidget {
    Q_OBJECT
public:
    // 能力标志：页面声明自己这一侧能做什么，组件据此决定卡片按钮与快捷键是否可用。
    struct Capabilities {
        bool reorder = false;
        bool batchSelection = false;
        bool selectCurrent = false; // 主体切换当前；隧道不隐式连接
        bool refresh = true;       // F5 / 卡片刷新按钮
        bool reviewUpdate = true;  // Ctrl+Shift+V / Ctrl+Shift+A 与「查看更新」
        QString accessibleName;
        QString emptyText;
    };
    explicit ProfileCardList(QWidget* parent = nullptr);

    void setCapabilities(const Capabilities& capabilities);
    const Capabilities& capabilities() const { return capabilities_; }

    // 数据集是唯一入口：代理页传 {profiles, {}}，隧道页传 {{}, wireGuardProfiles}。
    void setProfiles(QVector<Profile> profiles, QVector<WireGuardProfile> tunnels);
    void setState(const QString& activeId, bool ready);
    void setWireGuardState(const QString& runningId);
    void setWritable(bool writable);
    void setBatchMode(bool enabled);
    bool batchMode() const { return batchMode_; }

    ProfileRowModel* model() const { return model_; }
    QListView* view() const { return list_; }

    QString currentId() const;
    QStringList selectedIds() const;
    void select(const QString& id);
    void beginRename(const QString& id);
    int scrollPosition() const;
    void restoreScroll(int position);
    void fitToPage(QScrollArea* page);
    // 视口或外观变化后重算列宽/行高；卡片文字变化也走这里。
    void refreshLayout();

signals:
    void currentRequested(const QString& id);
    void renameRequested(const QString& id,const QString& name);
    void openRequested(const QString& id);
    void menuRequested(const QString& id, const QPoint& globalPoint);
    void reviewUpdateRequested(const QString& id);
    void refreshRequested(const QString& id);
    void rowCountChanged(int count);
    void batchModeChanged(bool enabled);
    void reorderRequested(const QStringList& ids,const QStringList& expected);

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    void rebuildCards();
    void createCard(int row);
    void syncCard(const QModelIndex& index);
    void syncWritability();
    void syncRowCount();
    QModelIndex indexOfId(const QString& id) const;
    void restoreState(const QString& current,const QStringList& selected,int scroll);
    QString idAt(const QModelIndex& index) const;
    void emitMenuFor(const QModelIndex& index, const QPoint& globalPoint);
    void reveal(const QModelIndex& index);

    Capabilities capabilities_;
    ProfileRowModel* model_ = nullptr;
    QListView* list_ = nullptr;
    QScrollArea* pageScroll_ = nullptr;
    bool writable_ = true;
    bool batchMode_ = false;
    QPoint dragOrigin_;
    QString dragId_;
    QStringList dragExpected_;
    bool suppressDragRelease_ = false;
    QWidget* dropMarker_ = nullptr;
    bool layoutPending_ = false;
};

} // namespace banapig
