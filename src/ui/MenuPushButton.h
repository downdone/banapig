#pragma once
#include "UiTheme.h"
#include "UiIcons.h"
#include "WindowUiFactories.h"
#include <QtWidgets>

namespace banapig::WindowParts {
class MenuPushButton final : public QPushButton {
public:
    explicit MenuPushButton(const QString& text,QWidget* parent=nullptr):QPushButton(text,parent) {
        applyButtonTier(this,ButtonTier::Quiet);
        setAutoDefault(false);
    }
    QSize sizeHint() const override { auto size=QPushButton::sizeHint(); size.setWidth(qMax(size.width(),fontMetrics().horizontalAdvance(text())+38)); return size; }
protected:
    void paintEvent(QPaintEvent* event) override {
        Q_UNUSED(event);
        QStyleOptionButton option; initStyleOption(&option); option.text.clear(); option.features &= ~QStyleOptionButton::HasMenu; QPainter background(this); style()->drawControl(QStyle::CE_PushButton,&option,&background,this); background.end();
        if (!menu()) return;
        QPainter p(this); p.setRenderHint(QPainter::Antialiasing); p.setPen(QPen(isEnabled()?QColor(UiTheme::Secondary):QColor(UiTheme::Disabled),UiTheme::IconStroke,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
        const qreal x=width()-12,y=height()/2.0; UiIcons::paint(p,UiIcons::Glyph::ChevronDown,QRectF(x-6,y-6,12,12),QColor(isEnabled()?UiTheme::Secondary:UiTheme::Disabled),UiTheme::IconStroke);
        p.setFont(font()); p.setPen(QColor(isEnabled()?UiTheme::Ink:UiTheme::Disabled)); const auto textRect=rect().adjusted(10,0,-28,0); p.drawText(textRect,Qt::AlignCenter,fontMetrics().elidedText(text(),Qt::ElideRight,textRect.width()));
    }
};
}
