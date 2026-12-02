#pragma once
#include "UiTheme.h"
#include "UiIcons.h"
#include <QtWidgets>

namespace banapig::WindowParts {
class ChevronToolButton final : public QToolButton {
public:
    using QToolButton::QToolButton;
protected:
    void paintEvent(QPaintEvent* event) override {
        QToolButton::paintEvent(event);
        if ((objectName()!="testGroupButton" || !menu()) && objectName()!="browseGroup") return;
        QPainter p(this); p.setRenderHint(QPainter::Antialiasing); p.setPen(QPen(isEnabled()?QColor(UiTheme::Secondary):QColor(UiTheme::Disabled),UiTheme::IconStroke,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
        const qreal x=width()-11,y=height()/2.0; UiIcons::paint(p,UiIcons::Glyph::ChevronDown,QRectF(x-6,y-6,12,12),QColor(isEnabled()?UiTheme::Secondary:UiTheme::Disabled),UiTheme::IconStroke);
    }
};
}
