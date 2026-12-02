#pragma once
#include "UiTheme.h"
#include "UiIcons.h"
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
        setProperty("prototypeRow",true); setCursor(Qt::PointingHandCursor); setAccessibleName(title); setAutoDefault(false);
        auto* layout=new QHBoxLayout(this); layout->setContentsMargins(UiTheme::Spacing3,UiTheme::Spacing1,UiTheme::Spacing3,UiTheme::Spacing1); layout->setSpacing(UiTheme::OpticalTrack);
        icon_=new QLabel(this); icon_->setFixedSize(design::ShadowrocketStyle::icons.large,design::ShadowrocketStyle::icons.large); icon_->setPixmap(UiIcons::tile(glyph).pixmap(design::ShadowrocketStyle::icons.large,design::ShadowrocketStyle::icons.large));
        icon_->setAttribute(Qt::WA_TransparentForMouseEvents); layout->addWidget(icon_);
        auto* text=new QVBoxLayout; text->setSpacing(UiTheme::SpacingLineTight); title_=new ElidedLabel(title,this); title_->setObjectName("directoryTitle");
        title_->setAttribute(Qt::WA_TransparentForMouseEvents); text->addWidget(title_);
        subtitle_=new ElidedLabel(subtitle,this); subtitle_->setProperty("secondary",true); subtitle_->setProperty("caption",true);
        subtitle_->setAttribute(Qt::WA_TransparentForMouseEvents); subtitle_->setVisible(!subtitle.isEmpty()); text->addWidget(subtitle_); layout->addLayout(text,1);
        value_=new ElidedLabel(value,this); value_->setProperty("secondary",true); value_->setMaximumWidth(240); value_->setAttribute(Qt::WA_TransparentForMouseEvents); layout->addWidget(value_);
        chevron_=new QLabel(this); chevron_->setFixedSize(design::ShadowrocketStyle::icons.small,design::ShadowrocketStyle::icons.small); chevron_->setPixmap(UiIcons::icon(UiIcons::Glyph::ChevronRight,UiTheme::Secondary).pixmap(design::ShadowrocketStyle::icons.small,design::ShadowrocketStyle::icons.small));
        chevron_->setAttribute(Qt::WA_TransparentForMouseEvents); layout->addWidget(chevron_);
        connect(UiTheme::notifier(),&UiTheme::AppearanceNotifier::changed,this,[this,glyph] {
            icon_->setPixmap(UiIcons::tile(glyph).pixmap(design::ShadowrocketStyle::icons.large,design::ShadowrocketStyle::icons.large));
            setChevron(arrow_);
        });
    }
    QPoint trailingMenuAnchor() const { return mapToGlobal(QPoint(chevron_->geometry().right()+1,height())); }
    void setChevron(UiIcons::Glyph glyph) { arrow_=glyph;chevron_->setPixmap(UiIcons::icon(glyph,UiTheme::Secondary).pixmap(design::ShadowrocketStyle::icons.small,design::ShadowrocketStyle::icons.small)); }
    void setTitle(const QString& title) { title_->setText(title); setAccessibleName(title); }
    void setValue(const QString& value) { value_->setText(value); setAccessibleDescription(value); }
    void setSubtitle(const QString& text) { subtitle_->setText(text); subtitle_->setVisible(!text.isEmpty()); updateGeometry(); }
    void setTrailingControl(QWidget* control) { value_->hide(); chevron_->hide(); static_cast<QHBoxLayout*>(layout())->addWidget(control,0,Qt::AlignVCenter); }
    QSize sizeHint() const override { return {260,qMax(UiTheme::RowHeight,layout()->minimumSize().height())}; }
    QSize minimumSizeHint() const override { return {100,sizeHint().height()}; }
protected:
    void paintEvent(QPaintEvent*) override {
        QPainter painter(this); painter.setRenderHint(QPainter::Antialiasing);
        if (isDown()||underMouse()) {
            QPainterPath shape; shape.setFillRule(Qt::WindingFill); shape.addRoundedRect(QRectF(rect()),UiTheme::CardRadius,UiTheme::CardRadius);
            if (!property("firstRow").toBool()) shape.addRect(QRectF(0,0,width(),UiTheme::CardRadius));
            if (!property("lastRow").toBool()) shape.addRect(QRectF(0,height()-UiTheme::CardRadius,width(),UiTheme::CardRadius));
            painter.fillPath(shape,QColor(isDown()?UiTheme::Pressed:UiTheme::Hover));
        }
        if (!property("lastRow").toBool()) UiHairline::bottom(&painter,rect(),46,QColor(UiTheme::Separator));
        if (hasFocus()&&property("keyboardFocus").toBool()) { painter.setPen(QPen(QColor(UiTheme::Focus),UiTheme::EmphasisStroke)); painter.setBrush(Qt::NoBrush); painter.drawRoundedRect(rect().adjusted(1,1,-2,-2),UiTheme::CardRadius,UiTheme::CardRadius); }
    }
    bool event(QEvent* event) override {
        const auto result=QPushButton::event(event);
        if ((event->type()==QEvent::LayoutRequest||event->type()==QEvent::FontChange||event->type()==QEvent::StyleChange)&&layout()) setMinimumHeight(qMax(UiTheme::RowHeight,layout()->minimumSize().height()));
        return result;
    }
private:
    UiIcons::Glyph arrow_=UiIcons::Glyph::ChevronRight;
    QLabel *icon_,*chevron_;
    ElidedLabel *title_,*subtitle_,*value_;
};

inline QVBoxLayout* group(QVBoxLayout* page,const QString& title={}) {
    if (!title.isEmpty()) { page->addSpacing(2); auto* label=new QLabel(title); label->setObjectName("prototypeSection"); label->setProperty("secondary",true); page->addWidget(label); }
    auto* frame=new QFrame; frame->setObjectName("prototypeGroup"); frame->setProperty("settingSection",title); auto* rows=new QVBoxLayout(frame);
    rows->setContentsMargins(0,0,0,0); rows->setSpacing(0); page->addWidget(frame); return rows;
}
inline ActionRow* row(QVBoxLayout* rows,const QString& name,const QString& title,UiIcons::Glyph glyph,const QString& value={},const QString& subtitle={}) {
    if (rows->count()) if (auto* previous=rows->itemAt(rows->count()-1)->widget()) previous->setProperty("lastRow",false);
    auto* result=new ActionRow(title,glyph,value,subtitle); result->setObjectName(name); result->setProperty("firstRow",rows->count()==0); result->setProperty("lastRow",true); rows->addWidget(result); return result;
}
inline QPushButton* back(QVBoxLayout* page,const QString& name,const QString& text) {
    auto* button=new QPushButton(text);button->setIcon(UiIcons::icon(UiIcons::Glyph::ChevronLeft)); button->setObjectName(name); button->setProperty("backLink",true);
    page->addWidget(button,0,Qt::AlignLeft); return button;
}
}
