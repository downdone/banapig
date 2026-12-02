// CONTRACT owner=ui layer=ui
// invariant: identity and time share fixed slots; selection never impersonates current or live health
// forbidden: raw subscription URLs, runtime versions or explanatory receipts on a card
// lifecycle: model identity updates repaint one card; tools emit only their own object action
// tests: subscription_cards_ui, workspace_profiles_ui
// spec: docs/design/banapig-ui-ux-program.md
#include "ProfileCardWidget.h"
#include "ProfileRowModel.h"
#include "ElidedLabel.h"
#include "UiIcons.h"
#include "UiTheme.h"
#include <QLabel>
#include <QLineEdit>
#include <QKeyEvent>
#include <QToolButton>
#include <QStackedWidget>
#include <QResizeEvent>
#include <QStyle>
#include <QUrl>
namespace banapig {
namespace {
int textGrowth() { return qMax(0,UiTheme::textScale()-100)*UiTheme::Spacing4/20; }
}
ProfileCardWidget::ProfileCardWidget(QWidget* parent):QFrame(parent) {
    setObjectName("profileCard"); UiTheme::applySurface(this,UiTheme::SurfaceRole::Card);
    setProperty("summaryCard",true);setAttribute(Qt::WA_StyledBackground);
    title_=new ElidedLabel(this);title_->setObjectName("profileCardTitle");title_->setProperty("summaryTitle",true);
    UiTheme::applyTextRole(title_,UiTheme::TextRole::Section);
    source_=new ElidedLabel(this);source_->setObjectName("profileCardSource");source_->setProperty("secondary",true);UiTheme::applyTextRole(source_,UiTheme::TextRole::Caption);
    time_=new QLabel(this);time_->setObjectName("profileCardTime");time_->setTextFormat(Qt::PlainText);UiTheme::applyTextRole(time_,UiTheme::TextRole::Caption);
    current_=new QLabel(this);current_->setObjectName("profileCardCurrent");current_->setAccessibleName("当前配置");
    actionSlot_=new QStackedWidget(this);actionSlot_->setObjectName("profileCardActionSlot");
    const auto tool=[this](Action action,const QString& name,QWidget* parent) {
        auto* button=new QToolButton(parent);button->setProperty("profileCardIcon",true);button->setProperty("quiet",true);
        button->setFixedSize(design::ShadowrocketStyle::profileCard.actionSize,design::ShadowrocketStyle::profileCard.actionSize);
        button->setIconSize(QSize(design::ShadowrocketStyle::icons.body,design::ShadowrocketStyle::icons.body));
        button->setFocusPolicy(Qt::StrongFocus);button->setAccessibleName(name);button->setToolTip(name);
        connect(button,&QToolButton::clicked,this,[this,action] { emit actionRequested(action); });return button;
    };
    menu_=tool(Action::Menu,"配置操作",this);menu_->setObjectName("profileCardGrip");
    refresh_=tool(Action::Refresh,"检查更新",actionSlot_);review_=tool(Action::ReviewUpdate,"查看待应用更新",actionSlot_);
    open_=tool(Action::Open,"配置详情",actionSlot_);open_->setObjectName("openProfileCardDetails");
    for(auto* button:{refresh_,review_,open_})actionSlot_->addWidget(button);
    connect(UiTheme::notifier(),&UiTheme::AppearanceNotifier::changed,this,[this] { updateAppearance();arrange(); });
    nameEditor_=new QLineEdit(this);nameEditor_->setObjectName("profileInlineName");nameEditor_->setMaxLength(120);
    nameEditor_->setAccessibleName("配置名称");UiTheme::applyTextRole(nameEditor_,UiTheme::TextRole::Section);nameEditor_->hide();nameEditor_->installEventFilter(this);
    connect(nameEditor_,&QLineEdit::returnPressed,this,[this] {
        const auto next=nameEditor_->text().trimmed();if(next.isEmpty())return;
        nameEditor_->hide();title_->show();if(next!=title_->text())emit renameRequested(next);
    });
    connect(nameEditor_,&QLineEdit::editingFinished,this,[this] {nameEditor_->hide();title_->show();});
    updateAppearance();
}
void ProfileCardWidget::beginRename() {
    if(!writable_||batch_)return;
    title_->hide();nameEditor_->setText(title_->text());nameEditor_->show();nameEditor_->setFocus(Qt::ShortcutFocusReason);nameEditor_->selectAll();
}
bool ProfileCardWidget::eventFilter(QObject* watched,QEvent* event) {
    if(watched==nameEditor_&&event->type()==QEvent::KeyPress&&static_cast<QKeyEvent*>(event)->key()==Qt::Key_Escape) {
        nameEditor_->hide();title_->show();return true;
    }
    return QFrame::eventFilter(watched,event);
}
int ProfileCardWidget::cellHeightForWidth(int) { return CellHeight+textGrowth(); }
int ProfileCardWidget::minimumWidthForMetadata() const { return design::ShadowrocketStyle::profileCard.minimumWidth; }
int ProfileCardWidget::fitText(int) { arrange();return cellHeightForWidth(width()); }
void ProfileCardWidget::resizeEvent(QResizeEvent* event) { QFrame::resizeEvent(event);arrange(); }
void ProfileCardWidget::arrange() {
    const auto box=surfaceRect(rect());const auto g=design::ShadowrocketStyle::profileCard;const int growth=textGrowth();
    const int center=box.top()+g.rowCenter, size=g.actionSize;
    menu_->setGeometry(box.left()+UiTheme::Spacing1,center-size/2,size,size);
    actionSlot_->setGeometry(box.right()+1-g.rightInset-size,center-size/2,size,size);
    current_->setGeometry(box.right()+1-2*size-UiTheme::Spacing2,center-design::ShadowrocketStyle::icons.nav/2,
        design::ShadowrocketStyle::icons.nav,design::ShadowrocketStyle::icons.nav);
    title_->ensurePolished();source_->ensurePolished();time_->ensurePolished();
    const int left=box.left()+g.textLeft, titleHeight=title_->fontMetrics().height();
    title_->setGeometry(left,center-titleHeight/2,qMax(1,box.width()-g.textLeft-3*size),titleHeight);
    nameEditor_->setGeometry(title_->geometry().adjusted(-UiTheme::Spacing1,-UiTheme::Spacing1,UiTheme::Spacing1,UiTheme::Spacing1));
    const int baseline=box.top()+g.metadataBaseline+growth, height=source_->fontMetrics().height();
    const int timeWidth=time_->fontMetrics().horizontalAdvance(time_->text())+UiTheme::SpacingHairline;
    time_->setGeometry(box.right()+1-g.rightInset-timeWidth,baseline-time_->fontMetrics().ascent(),timeWidth,time_->fontMetrics().height());
    source_->setGeometry(left,baseline-source_->fontMetrics().ascent(),qMax(1,time_->x()-UiTheme::Spacing4-left),height);
}
void ProfileCardWidget::setProfile(const QModelIndex& index) {
    const auto kind=index.data(ProfileRowModel::Kind).toString();tunnel_=kind=="wireguard";
    currentProfile_=index.data(ProfileRowModel::IsCurrent).toBool();candidate_=index.data(ProfileRowModel::HasCandidate).toBool();
    failed_=!index.data(ProfileRowModel::UpdateError).toString().isEmpty();canRefresh_=index.data(ProfileRowModel::CanRefresh).toBool();
    title_->setText(index.data(Qt::DisplayRole).toString());title_->setToolTip(title_->text());
    const auto source=index.data(ProfileRowModel::SourceLabel).toString();
    source_->setText(tunnel_?QString("WireGuard"):kind=="remote"?QUrl(source).host():source);
    source_->setToolTip(source);time_->setText(index.data(ProfileRowModel::UpdatedLabel).toString());
    const auto stamp=QDateTime::fromString(index.data(ProfileRowModel::UpdatedAt).toString(),Qt::ISODate).toLocalTime();
    time_->setToolTip(stamp.isValid()?QString("上次成功更新：%1").arg(stamp.toString("yyyy-MM-dd HH:mm:ss")):QString("尚未更新"));
    title_->setProperty("currentSubscription",currentProfile_);setProperty("currentSubscription",currentProfile_);
    setProperty("wireGuardCard",tunnel_);title_->style()->unpolish(title_);title_->style()->polish(title_);
    actionSlot_->setCurrentWidget(candidate_?review_:canRefresh_&&!tunnel_?refresh_:open_);
    refresh_->setToolTip(failed_?"上次更新失败；点击重试，原版本保留":"检查更新");
    setAccessibleName(title_->text());setAccessibleDescription(index.data(ProfileRowModel::Detail).toString());
    updateAppearance();arrange();
}
void ProfileCardWidget::setSelected(bool selected) {
    selected_=selected;setProperty("selected",selected);style()->unpolish(this);style()->polish(this);updateAppearance();
}
void ProfileCardWidget::setBatchMode(bool enabled) { batch_=enabled;updateAppearance(); }
void ProfileCardWidget::setWritable(bool writable) { writable_=writable;refresh_->setEnabled(writable_&&canRefresh_); }
void ProfileCardWidget::updateAppearance() {
    using G=UiIcons::Glyph;
    menu_->setAccessibleName(batch_?"选择配置":"配置操作");menu_->setToolTip(menu_->accessibleName());
    menu_->setIcon(UiIcons::icon(batch_?(selected_?G::Check:G::Square):G::Grip,selected_&&batch_?UiTheme::Brand:UiTheme::Secondary));
    refresh_->setIcon(UiIcons::icon(G::Refresh,failed_?UiTheme::Error:UiTheme::Secondary));
    review_->setIcon(UiIcons::icon(G::Import,UiTheme::Brand));open_->setIcon(UiIcons::icon(G::Info,UiTheme::Secondary));
    current_->setPixmap(UiIcons::icon(G::Check,UiTheme::Brand).pixmap(design::ShadowrocketStyle::icons.nav,design::ShadowrocketStyle::icons.nav));
    current_->setAccessibleName(tunnel_?"待连接配置":"当前订阅");
    current_->setVisible(currentProfile_);
}
QAbstractButton* ProfileCardWidget::button(Action action) const {
    switch(action) {case Action::Refresh:return refresh_;case Action::Menu:return menu_;case Action::ReviewUpdate:return review_;case Action::Open:return open_;}return nullptr;
}
}
