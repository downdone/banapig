#pragma once
#include <QFrame>
#include <QModelIndex>
#include "design/ShadowrocketStyle.h"
class QLineEdit; class QAbstractButton; class QLabel; class QStackedWidget;
namespace banapig {
class ElidedLabel;
class ProfileCardWidget final : public QFrame {
    Q_OBJECT
public:
    enum class Action { Refresh, Menu, ReviewUpdate, Open };
    explicit ProfileCardWidget(QWidget* parent=nullptr);
    void setProfile(const QModelIndex& index);
    void setSelected(bool selected);
    void setWritable(bool writable);
    void setBatchMode(bool enabled);
    void beginRename();
    QAbstractButton* button(Action action) const;
    static constexpr int CellInset=8, HorizontalInset=16, VerticalInset=16;
    static constexpr int CellHeight=design::ShadowrocketStyle::profileCard.surfaceHeight+2*CellInset;
    static int cellHeightForWidth(int width);
    int minimumWidthForMetadata() const;
    int extraTextHeight(int) const { return 0; }
    int fitText(int width);
    static QRect surfaceRect(const QRect& cell) { return cell.adjusted(CellInset,CellInset,-CellInset,-CellInset); }
signals:
    void actionRequested(Action action);
    void renameRequested(const QString& name);
protected:
    void resizeEvent(QResizeEvent* event) override;
    bool eventFilter(QObject* watched,QEvent* event) override;
private:
    void arrange();
    void updateAppearance();
    ElidedLabel *title_,*source_;
    QLabel *time_,*current_,*progress_,*typeIcon_;
    QAbstractButton *refresh_,*menu_,*review_,*open_;
    QStackedWidget* actionSlot_;
    QLineEdit* nameEditor_;
    QString metadata_, status_;
    bool currentProfile_=false, candidate_=false, failed_=false, tunnel_=false, canRefresh_=false, local_=false, running_=false, updating_=false;
    bool writable_=true, batch_=false, selected_=false;
};
}
