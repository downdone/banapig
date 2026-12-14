#pragma once
#include "UiTheme.h"
#include "UiIcons.h"
#include "SettingsIcon.h"
#include "ElidedLabel.h"
#include "UiHairline.h"
#include <QPushButton>
#include <QLabel>
#include <QFrame>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QEvent>
#include <QPainter>
#include <QPainterPath>

namespace banapig::PrototypeUi {
// Shared directory row: the complete row is one accessible action.
class ActionRow final : public QPushButton {
public:
    ActionRow(const QString& title, UiIcons::Glyph glyph, const QString& value={}, const QString& subtitle={}, QWidget* parent=nullptr)
        : QPushButton(parent) {
        setAttribute(Qt::WA_Hover);setProperty("prototypeRow",true);setProperty("settingsEntry","task");setProperty("settingSearchName",title); setCursor(Qt::PointingHandCursor); setAccessibleName(title); setAutoDefault(false);
        auto* layout=new QHBoxLayout(this); layout->setSpacing(design::ShadowrocketStyle::settingsIconGap);
        icon_=new SettingsIcon(glyph,this);
        icon_->setAlignment(Qt::AlignCenter);icon_->setAttribute(Qt::WA_TransparentForMouseEvents); layout->addWidget(icon_);
        auto* text=new QVBoxLayout; text->setSpacing(UiTheme::SpacingLineTight); title_=new ElidedLabel(title,this); title_->setObjectName("directoryTitle");
        title_->setAttribute(Qt::WA_TransparentForMouseEvents); text->addWidget(title_);
        subtitle_=new ElidedLabel(subtitle,this); subtitle_->setProperty("secondary",true); subtitle_->setProperty("caption",true);UiTheme::applyTextRole(subtitle_,UiTheme::TextRole::Caption);
        subtitle_->setAttribute(Qt::WA_TransparentForMouseEvents); subtitle_->setVisible(!subtitle.isEmpty()); text->addWidget(subtitle_); layout->addLayout(text,1);
        value_=new ElidedLabel(value,this); value_->setProperty("secondary",true); value_->setMaximumWidth(UiTheme::SettingFieldWidth*2); value_->setAttribute(Qt::WA_TransparentForMouseEvents); layout->addWidget(value_);
        chevron_=new QLabel(this); chevron_->setFixedSize(design::ShadowrocketStyle::icons.small,design::ShadowrocketStyle::icons.small); chevron_->setPixmap(UiIcons::icon(UiIcons::Glyph::ChevronRight,UiTheme::Secondary).pixmap(design::ShadowrocketStyle::icons.small,design::ShadowrocketStyle::icons.small));
        chevron_->setAttribute(Qt::WA_TransparentForMouseEvents); layout->addWidget(chevron_);
        const auto refresh=[this,layout] {
            const int padding=UiTheme::settingsDirectoryRowPadding();
            layout->setContentsMargins(0,padding,0,padding);
            setMinimumHeight(sizeHint().height());
            updateGeometry();
            setChevron(arrow_);
        };
        refresh();
        connect(UiTheme::notifier(),&UiTheme::AppearanceNotifier::changed,this,refresh);
    }
    QPoint trailingMenuAnchor() const { return mapToGlobal(QPoint(chevron_->geometry().right()+1,height())); }
    void setChevron(UiIcons::Glyph glyph) { arrow_=glyph;chevron_->setPixmap(UiIcons::icon(glyph,UiTheme::Secondary).pixmap(design::ShadowrocketStyle::icons.small,design::ShadowrocketStyle::icons.small)); }
    void setTitle(const QString& title) {
        title_->setText(title);setProperty("settingSearchName",title);setProperty("settingsDirectoryTitle",title);
        // Keep the directory context when state or locale refreshes the row's title.
        // Resolve the live group heading so a language change never joins the new
        // title with a section name captured at construction time.
        auto section=property("settingsDirectorySection").toString();
        if(property("prototypeRow").toBool())for(auto* owner=parentWidget();owner;owner=owner->parentWidget()){
            const auto live=owner->property("settingSection");
            if(!live.isValid())continue;
            section=live.toString();setProperty("settingsDirectorySection",section);break;
        }
        setAccessibleName(section.isEmpty()||section==title?title:section+" › "+title);
    }
    void setValue(const QString& value) { value_->setText(value); setAccessibleDescription(value); }
    void setSubtitle(const QString& text) { subtitle_->setText(text); subtitle_->setVisible(!text.isEmpty()); updateGeometry(); }
    void setTrailingControl(QWidget* control) { value_->hide(); chevron_->hide(); static_cast<QHBoxLayout*>(layout())->addWidget(control,0,Qt::AlignVCenter); }
    QSize sizeHint() const override { return {260,qMax(UiTheme::settingsDirectoryRowHeight(),layout()->minimumSize().height())}; }
    QSize minimumSizeHint() const override { return {100,sizeHint().height()}; }
protected:
    void paintEvent(QPaintEvent*) override {
        QPainter painter(this);painter.setRenderHint(QPainter::Antialiasing);
        // Hover and keyboard focus share one contour; child labels never own interaction state.
        const qreal inset=UiTheme::BorderStroke/2;
        const auto surface=QRectF(rect()).adjusted(inset,inset,-inset,-inset);
        if(isEnabled()&&(isDown()||underMouse())){
            painter.setPen(Qt::NoPen);painter.setBrush(QColor(isDown()?UiTheme::Pressed:UiTheme::Hover));
            painter.drawRoundedRect(surface,UiTheme::ControlRadius,UiTheme::ControlRadius);
        }
        if(!property("lastRow").toBool())UiHairline::bottom(&painter,rect(),title_->geometry().left(),QColor(UiTheme::Separator));
        if(isEnabled()&&hasFocus()&&property("keyboardFocus").toBool()){
            painter.setPen(QPen(QColor(UiTheme::Focus),UiTheme::BorderStroke));painter.setBrush(Qt::NoBrush);
            painter.drawRoundedRect(surface,UiTheme::ControlRadius,UiTheme::ControlRadius);
        }
    }
    bool event(QEvent* event) override {
        const auto result=QPushButton::event(event);
        if(event->type()==QEvent::HoverEnter||event->type()==QEvent::HoverLeave||event->type()==QEvent::EnabledChange||event->type()==QEvent::FocusIn||event->type()==QEvent::FocusOut)update();
        if ((event->type()==QEvent::LayoutRequest||event->type()==QEvent::FontChange||event->type()==QEvent::StyleChange)&&layout()) setMinimumHeight(sizeHint().height());
        return result;
    }
private:
    UiIcons::Glyph arrow_=UiIcons::Glyph::ChevronRight;
    QLabel *icon_,*chevron_;
    ElidedLabel *title_,*subtitle_,*value_;
};

}
