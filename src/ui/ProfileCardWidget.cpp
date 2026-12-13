// CONTRACT owner=ui layer=ui
// invariant: identity and time share fixed slots; selection never impersonates current or live health
// forbidden: raw subscription URLs, runtime versions or explanatory receipts on a card
// lifecycle: model identity updates repaint one card; tools emit only their own object action
// tests: subscription_cards_ui, workspace_profiles_ui
// spec: docs/design/banapig-ui-ux-program.md
#include "UiText.h"
#include <QCoreApplication>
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
    title_=new ElidedLabel(this);title_->setObjectName("profileCardTitle");title_->setProperty("summaryTitle",true);UiTheme::applyTextRole(title_,UiTheme::TextRole::Section);
    typeIcon_=new QLabel(this);
    typeIcon_->setAttribute(Qt::WA_TransparentForMouseEvents);
    source_=new ElidedLabel(this);source_->setObjectName("profileCardSource");source_->setProperty("secondary",true);UiTheme::applyTextRole(source_,UiTheme::TextRole::Caption);
    time_=new QLabel(this);time_->setObjectName("profileCardTime");time_->setTextFormat(Qt::PlainText);UiTheme::applyTextRole(time_,UiTheme::TextRole::Caption);
    current_=new QLabel(this);current_->setObjectName("profileCardCurrent");UiText::set(current_,"accessibleName",localized("ProfileCardWidget","Current profile"));
    actionSlot_=new QStackedWidget(this);actionSlot_->setObjectName("profileCardActionSlot");
    const auto tool=[this](Action action,const LocalizedText& name,QWidget* parent) {
        auto* button=new QToolButton(parent);button->setProperty("profileCardIcon",true);button->setProperty("quiet",true);
        button->setFixedSize(design::ShadowrocketStyle::profileCard.actionSize,design::ShadowrocketStyle::profileCard.actionSize);
        button->setIconSize(QSize(design::ShadowrocketStyle::icons.body,design::ShadowrocketStyle::icons.body));
        button->setFocusPolicy(Qt::StrongFocus);UiText::set(button,"accessibleName",name);UiText::set(button,"toolTip",name);
        connect(button,&QToolButton::clicked,this,[this,action] { emit actionRequested(action); });return button;
    };
    menu_=tool(Action::Menu,localized("ProfileCardWidget","Profile actions"),this);menu_->setObjectName("profileCardGrip");
    refresh_=tool(Action::Refresh,localized("ProfileCardWidget","Check for updates"),actionSlot_);review_=tool(Action::ReviewUpdate,localized("ProfileCardWidget","Review pending update"),actionSlot_);
    open_=tool(Action::Open,localized("ProfileCardWidget","Profile details"),actionSlot_);open_->setObjectName("openProfileCardDetails");
    for(auto* button:{refresh_,review_,open_})actionSlot_->addWidget(button);
    progress_=new QLabel;progress_->setObjectName("profileCardProgress");progress_->setAlignment(Qt::AlignCenter);UiText::set(progress_,"accessibleName",localized("ProfileCardWidget","Updating"));UiText::set(progress_,"toolTip",localized("ProfileCardWidget","Updating; the previous version is kept"));actionSlot_->addWidget(progress_);
    connect(UiTheme::notifier(),&UiTheme::AppearanceNotifier::changed,this,[this] { updateAppearance();arrange(); });
    nameEditor_=new QLineEdit(this);nameEditor_->setObjectName("profileInlineName");nameEditor_->setMaxLength(120);
    UiText::set(nameEditor_,"accessibleName",localized("ProfileCardWidget","Profile name"));UiTheme::applyTextRole(nameEditor_,UiTheme::TextRole::Section);nameEditor_->hide();nameEditor_->installEventFilter(this);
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
int ProfileCardWidget::cellHeightForWidth(int) {
    return CellHeight+textGrowth()+2*(UiTheme::densitySpacing().cardPadding-UiTheme::InlineGap1);
}
int ProfileCardWidget::minimumWidthForMetadata() const { return design::ShadowrocketStyle::profileCard.minimumWidth; }
int ProfileCardWidget::fitText(int) { arrange();return cellHeightForWidth(width()); }
void ProfileCardWidget::resizeEvent(QResizeEvent* event) { QFrame::resizeEvent(event);arrange(); }
void ProfileCardWidget::arrange() {
    const auto box=surfaceRect(rect());const auto g=design::ShadowrocketStyle::profileCard;const int growth=textGrowth();
    const int size=g.actionSize, icon=design::ShadowrocketStyle::icons.large;
    const int densityOffset=UiTheme::densitySpacing().cardPadding-UiTheme::InlineGap1;
    const int center=box.top()+g.rowCenter+densityOffset;
    const int trailing=box.right()+1-g.rightInset;
    menu_->setGeometry(trailing-size,center-size/2,size,size);
    actionSlot_->setGeometry(trailing-2*size,center-size/2,size,size);
    current_->setGeometry(trailing-2*size-design::ShadowrocketStyle::icons.nav-UiTheme::Spacing1,
        center-design::ShadowrocketStyle::icons.nav/2,design::ShadowrocketStyle::icons.nav,design::ShadowrocketStyle::icons.nav);
    typeIcon_->setGeometry(box.left()+g.rightInset,center-icon/2,icon,icon);
    title_->ensurePolished();source_->ensurePolished();time_->ensurePolished();
    const int left=typeIcon_->geometry().right()+1+UiTheme::Spacing2, titleHeight=title_->fontMetrics().height();
    const int reserved=g.rightInset+2*size+UiTheme::Spacing2+(currentProfile_?design::ShadowrocketStyle::icons.nav+UiTheme::Spacing2:0);
    title_->setGeometry(left,center-titleHeight/2,qMax(1,box.right()+1-left-reserved),titleHeight);
    nameEditor_->setGeometry(title_->geometry().adjusted(-UiTheme::Spacing1,-UiTheme::Spacing1,UiTheme::Spacing1,UiTheme::Spacing1));
    const int baseline=box.top()+g.metadataBaseline+growth+densityOffset, height=source_->fontMetrics().height();
    const int timeWidth=time_->fontMetrics().horizontalAdvance(time_->text())+UiTheme::SpacingHairline;
    time_->setGeometry(box.right()+1-g.rightInset-timeWidth,baseline-time_->fontMetrics().ascent(),timeWidth,time_->fontMetrics().height());
    const int metadataWidth=qMax(1,time_->x()-UiTheme::Spacing4-left);
    source_->setGeometry(left,baseline-source_->fontMetrics().ascent(),metadataWidth,height);
    // The type icon still identifies the card when the status needs the full line.
    const bool fits=source_->fontMetrics().horizontalAdvance(metadata_)<=metadataWidth;
    source_->setText(!fits&&!status_.isEmpty()?status_:metadata_);
}
void ProfileCardWidget::setProfile(const QModelIndex& index) {
    const bool wasCurrent=currentProfile_;
    const auto kind=index.data(ProfileRowModel::Kind).toString();tunnel_=kind=="wireguard";local_=kind=="local";
    currentProfile_=index.data(ProfileRowModel::IsCurrent).toBool();candidate_=index.data(ProfileRowModel::HasCandidate).toBool();
    failed_=!index.data(ProfileRowModel::UpdateError).toString().isEmpty();canRefresh_=index.data(ProfileRowModel::CanRefresh).toBool();
    running_=index.data(ProfileRowModel::IsRunning).toBool();updating_=index.data(ProfileRowModel::Updating).toBool();
    title_->setText(index.data(Qt::DisplayRole).toString());title_->setToolTip(title_->text());
    const auto source=index.data(ProfileRowModel::SourceLabel).toString();
    const auto type=tunnel_?QString("WireGuard"):local_?QString(QCoreApplication::translate("ProfileCardWidget","Local file")):QString(QCoreApplication::translate("ProfileCardWidget","Subscription"));
    auto caption=tunnel_?type:kind=="remote"?QUrl(source).host():source;
    if(caption.isEmpty()||caption==title_->text())caption=type;
    const auto status=updating_?QString(QCoreApplication::translate("ProfileCardWidget","Updating")):failed_?QString(QCoreApplication::translate("ProfileCardWidget","Update failed")):candidate_?QString(QCoreApplication::translate("ProfileCardWidget","Review update")):running_?QString(QCoreApplication::translate("ProfileCardWidget","Running")):QString();
    const auto detail=status.isEmpty()?caption:status;
    metadata_=detail==type?type:type+QStringLiteral(" · ")+detail;
    status_=status;
    source_->setAccessibleDescription(type);
    source_->setToolTip(source);time_->setText(index.data(ProfileRowModel::UpdatedLabel).toString());
    const auto stamp=QDateTime::fromString(index.data(ProfileRowModel::UpdatedAt).toString(),Qt::ISODate).toLocalTime();
    time_->setToolTip(stamp.isValid()?QString(QCoreApplication::translate("ProfileCardWidget","Last successful update: %1")).arg(stamp.toString("yyyy-MM-dd HH:mm:ss")):QString(QCoreApplication::translate("ProfileCardWidget","Not updated yet")));
    title_->setProperty("currentSubscription",currentProfile_);setProperty("currentSubscription",currentProfile_);
    setProperty("wireGuardCard",tunnel_);if(wasCurrent!=currentProfile_){style()->unpolish(this);style()->polish(this);}
    refresh_->setEnabled(writable_&&canRefresh_&&!updating_);
    actionSlot_->setCurrentWidget(updating_?static_cast<QWidget*>(progress_):candidate_?review_:canRefresh_&&!tunnel_?refresh_:open_);
    UiText::set(refresh_,"toolTip",failed_?localized("ProfileCardWidget","The last update failed; click to retry. The previous version is kept"):localized("ProfileCardWidget","Check for updates"));
    setAccessibleName(title_->text());setAccessibleDescription(index.data(ProfileRowModel::Detail).toString());
    updateAppearance();arrange();
}
void ProfileCardWidget::setSelected(bool selected) {
    if(selected_==selected&&property("selected").isValid())return;
    selected_=selected;setProperty("selected",selected);style()->unpolish(this);style()->polish(this);if(batch_)updateAppearance();
}
void ProfileCardWidget::setBatchMode(bool enabled) { batch_=enabled;updateAppearance(); }
void ProfileCardWidget::setWritable(bool writable) { if(writable_==writable)return;writable_=writable;refresh_->setEnabled(writable_&&canRefresh_&&!updating_);updateAppearance(); }
void ProfileCardWidget::updateAppearance() {
    using G=UiIcons::Glyph;
    UiText::set(menu_,"accessibleName",batch_?localized("ProfileCardWidget","Select profile"):localized("ProfileCardWidget","Profile actions"));UiText::set(menu_,"toolTip",batch_?localized("ProfileCardWidget","Select profile"):localized("ProfileCardWidget","Profile actions; drag to reorder"));
    const int iconSize=design::ShadowrocketStyle::icons.body;
    menu_->setIconSize(QSize(iconSize,iconSize));
    menu_->setIcon(batch_?UiIcons::icon(selected_?G::Check:G::Square,selected_?UiTheme::Brand:UiTheme::Secondary):UiIcons::icon(G::More,UiTheme::Secondary));
    const int typeSize=design::ShadowrocketStyle::icons.large;
    typeIcon_->setPixmap(UiIcons::tile(tunnel_?G::Link:local_?G::Folder:G::Globe,typeSize).pixmap(typeSize,typeSize));
    menu_->setCursor(batch_||!writable_?Qt::PointingHandCursor:Qt::OpenHandCursor);
    refresh_->setIcon(UiIcons::icon(G::Refresh,failed_?UiTheme::Error:UiTheme::Secondary));
    review_->setIcon(UiIcons::icon(G::Import,UiTheme::Brand));open_->setIcon(UiIcons::icon(G::Info,UiTheme::Secondary));
    current_->setPixmap(UiIcons::icon(G::Check,UiTheme::Brand).pixmap(design::ShadowrocketStyle::icons.nav,design::ShadowrocketStyle::icons.nav));
    progress_->setPixmap(UiIcons::icon(G::Clock,UiTheme::Secondary).pixmap(design::ShadowrocketStyle::icons.body,design::ShadowrocketStyle::icons.body));
    UiText::set(current_,"accessibleName",tunnel_?(running_?localized("ProfileCardWidget","Connected profile"):localized("ProfileCardWidget","Selected profile, not connected")):localized("ProfileCardWidget","Current subscription"));current_->setToolTip(current_->accessibleName());
    current_->setVisible(currentProfile_);
}
QAbstractButton* ProfileCardWidget::button(Action action) const {
    switch(action) {case Action::Refresh:return refresh_;case Action::Menu:return menu_;case Action::ReviewUpdate:return review_;case Action::Open:return open_;}return nullptr;
}
}
