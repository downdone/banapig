#include "WorkspaceSwitcher.h"
#include "UiTheme.h"
#include "UiIcons.h"
#include "StatusShape.h"
#include <QBoxLayout>
#include <QKeyEvent>
#include <QPainter>
#include <QToolButton>
#include <QCoreApplication>
#include <QEvent>
namespace banapig {
namespace {
using Tone=WorkspaceTone;
using Activity=WorkspaceActivity;
using Glyph=UiIcons::Glyph;
class WorkspaceChoice final : public QToolButton {
public:
    WorkspaceChoice(const char* source,Glyph glyph,UiIcons::NavigationTone tone,QWidget* parent)
        : QToolButton(parent), source_(source), glyph_(glyph), navigationTone_(tone) {
        name_=QCoreApplication::translate("Navigation",source_);setText(name_);
        setCheckable(true);
        setFocusPolicy(Qt::StrongFocus);
        setCursor(Qt::PointingHandCursor);
        setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Fixed);
        setFixedHeight(design::ShadowrocketStyle::workspaceSegmentHeight);
        // Same neutral contour family as navigation/settings; status belongs to its own marker.
        setIconSize(QSize(design::ShadowrocketStyle::icons.body,design::ShadowrocketStyle::icons.body));
    }

    void setPresentation(bool collapsed,const Activity& activity) {
        name_=QCoreApplication::translate("Navigation",source_);setText(name_);
        collapsed_=collapsed;
        tone_=activity.tone;
        const auto description=name_+" · "+activity.text;
        if (accessibleName()!=description) {
            setAccessibleName(description);
            setToolTip(description);
            setAccessibleDescription(QCoreApplication::translate("Navigation","Switch workspace without changing connections"));
            setProperty("observedStatus",activity.text);
        }
        update();
    }
    void setPeer(WorkspaceChoice* peer,bool left) { peer_=peer; left_=left; }

protected:
    void keyPressEvent(QKeyEvent* event) override {
        const int towardPeer=collapsed_?(left_?Qt::Key_Down:Qt::Key_Up):(left_?Qt::Key_Right:Qt::Key_Left);
        if (peer_&&event->key()==towardPeer) {
            peer_->click();
            peer_->setFocus(Qt::TabFocusReason);
            event->accept();
            return;
        }
        QToolButton::keyPressEvent(event);
    }
    void paintEvent(QPaintEvent*) override {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        const qreal stroke=design::ShadowrocketStyle::opticalSpacing.hairline;
        const auto inset=QRectF(rect()).adjusted(stroke/2,stroke/2,-stroke/2,-stroke/2);
        if (!isChecked() && (isDown() || underMouse())) {
            painter.setPen(Qt::NoPen);
            painter.setBrush(QColor(isDown()?UiTheme::Pressed:UiTheme::Hover));
            painter.drawRoundedRect(inset,UiTheme::ControlRadius,UiTheme::ControlRadius);
        }
        if (hasFocus()&&property("keyboardFocus").toBool()) {
            painter.setBrush(Qt::NoBrush);
            painter.setPen(QPen(QColor(UiTheme::Focus),UiTheme::BorderStroke));
            painter.drawRoundedRect(inset,UiTheme::ControlRadius,UiTheme::ControlRadius);
        }
        auto font=UiTheme::bodyFont();
        font.setWeight(isChecked()?UiTheme::EmphasisWeight:QFont::Normal);
        painter.setFont(font);
        const QColor ink(isChecked()?UiTheme::Ink:UiTheme::Secondary);
        const int labelWidth=QFontMetrics(font).horizontalAdvance(name_);
        const bool drawLabel=!collapsed_;
        const bool drawIcon=collapsed_||labelWidth+UiTheme::Spacing6+UiTheme::Spacing4<=width();
        const int iconSize=design::ShadowrocketStyle::icons.body;
        const int iconLeft=drawLabel?UiTheme::Spacing2:(width()-iconSize)/2;
        if (drawIcon)
            UiIcons::navigation(glyph_,navigationTone_).paint(&painter,QRect(iconLeft,(height()-iconSize)/2,iconSize,iconSize),Qt::AlignCenter,QIcon::Normal,isChecked()?QIcon::On:QIcon::Off);
        if (drawLabel) {
            painter.setPen(ink);
            const int labelLeft=drawIcon?iconLeft+iconSize+UiTheme::Spacing1:(width()-labelWidth-UiTheme::Spacing2)/2;
            painter.drawText(QRect(labelLeft,0,labelWidth+design::ShadowrocketStyle::opticalSpacing.hairline,height()),Qt::AlignVCenter,name_);
        }
        const QPointF dot(width()-UiTheme::Spacing2,drawLabel?height()/2.0:UiTheme::Spacing2);
        const auto state=tone_==Tone::Error?QStringLiteral("error"):tone_==Tone::Ready?QStringLiteral("success"):tone_==Tone::Busy?QStringLiteral("active"):QStringLiteral("idle");
        const auto mark=StatusShape::pixmap(state,devicePixelRatioF());
        const qreal side=design::ShadowrocketStyle::navigationStatusSize;
        // A quiet inset status light stays independent of the selected workspace surface.
        QColor halo(tone_==Tone::Ready?UiTheme::Success:tone_==Tone::Error?UiTheme::Error:tone_==Tone::Busy?UiTheme::Brand:UiTheme::Secondary);
        halo.setAlphaF(design::ShadowrocketStyle::navigationStatusHaloOpacity);
        painter.setPen(Qt::NoPen);painter.setBrush(halo);painter.drawEllipse(dot,side/2,side/2);
        painter.setRenderHint(QPainter::SmoothPixmapTransform);
        painter.drawPixmap(QRectF(dot-QPointF(side/2,side/2),QSizeF(side,side)),mark,QRectF(mark.rect()));

    }
private:
    QString name_;
    const char* source_;
    Glyph glyph_;
    UiIcons::NavigationTone navigationTone_;
    Tone tone_ = Tone::Idle;
    bool collapsed_ = false;
    WorkspaceChoice* peer_ = nullptr;
    bool left_ = true;
};

}
WorkspaceSwitcher::WorkspaceSwitcher(QWidget* parent):QWidget(parent) {
    setObjectName("workspaceSelector"); setAccessibleName(QCoreApplication::translate("Navigation","Switch workspace"));
    segments_=new QBoxLayout(QBoxLayout::LeftToRight,this);
    segments_->setContentsMargins(design::ShadowrocketStyle::workspaceInset,design::ShadowrocketStyle::workspaceInset,design::ShadowrocketStyle::workspaceInset,design::ShadowrocketStyle::workspaceInset); segments_->setSpacing(design::ShadowrocketStyle::workspaceInset);
    for (int i=0;i<2;++i) {
        auto* button=new WorkspaceChoice(i?QT_TRANSLATE_NOOP("Navigation","Tunnel"):QT_TRANSLATE_NOOP("Navigation","Proxy"),i?Glyph::Link:Glyph::Globe,i?UiIcons::NavigationTone::Violet:UiIcons::NavigationTone::Blue,this);
        button->setObjectName(i?"tunnelWorkspaceChoice":"proxyWorkspaceChoice");
        choices_[i]=button; segments_->addWidget(button,1);
    }
    static_cast<WorkspaceChoice*>(choices_[0])->setPeer(static_cast<WorkspaceChoice*>(choices_[1]),true);
    static_cast<WorkspaceChoice*>(choices_[1])->setPeer(static_cast<WorkspaceChoice*>(choices_[0]),false);
}
QToolButton* WorkspaceSwitcher::choice(int index) const { return index>=0&&index<2?choices_[index]:nullptr; }
void WorkspaceSwitcher::setCollapsed(bool collapsed) {
    collapsed_=collapsed;
    segments_->setDirection(collapsed?QBoxLayout::TopToBottom:QBoxLayout::LeftToRight);
    setFixedHeight((collapsed?2:1)*design::ShadowrocketStyle::workspaceSegmentHeight+(collapsed?3:2)*design::ShadowrocketStyle::workspaceInset);
    update();
}
void WorkspaceSwitcher::setState(int index,bool active,const std::array<WorkspaceActivity,2>& activity) {
    setAccessibleName(QCoreApplication::translate("Navigation","Switch workspace"));
    selected_=index; active_=active; activity_=activity;
    for (int i=0;i<2;++i) {
        choices_[i]->setChecked(active&&index==i);
        static_cast<WorkspaceChoice*>(choices_[i])->setPresentation(collapsed_,activity[i]);
    }
    update();
}
void WorkspaceSwitcher::changeEvent(QEvent* event) {
    // Language switches must repaint the same observed activity, not stale translated text.
    if (event->type()==QEvent::LanguageChange) setState(selected_,active_,activity_);
    QWidget::changeEvent(event);
}
void WorkspaceSwitcher::paintEvent(QPaintEvent*) {
    QPainter painter(this); painter.setRenderHint(QPainter::Antialiasing); painter.setPen(Qt::NoPen);
    const QRectF track(rect()); painter.setBrush(QColor(UiTheme::Control));
    painter.drawRoundedRect(track,UiTheme::PopupRadius,UiTheme::PopupRadius);
    if (!active_) return;
    // Use the actual segment geometry: outer padding and collapsed layout must share one contour.
    QRectF selection=choices_[selected_]->geometry();
    const auto colors=UiTheme::isDark()?design::ShadowrocketStyle::navigationDark:design::ShadowrocketStyle::navigationLight;
    painter.setBrush(QColor(UiTheme::highContrast()?UiTheme::Surface:colors.selection));
    painter.setPen(QPen(QColor(UiTheme::Border),UiTheme::BorderStroke));
    painter.drawRoundedRect(selection,UiTheme::nestedRadius(UiTheme::PopupRadius,design::ShadowrocketStyle::workspaceInset),UiTheme::nestedRadius(UiTheme::PopupRadius,design::ShadowrocketStyle::workspaceInset));
}
}
