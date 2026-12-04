#pragma once
#include "UiTheme.h"
#include <QtWidgets>

namespace banapig::WindowParts {
class ProxySwitch final : public QCheckBox {
public:
    using QCheckBox::QCheckBox;
    // K 版（U08 §7.3）：轨道 46×26、旋钮 20px，与原型 .switch 一致。
    static constexpr int TrackWidth=design::ShadowrocketStyle::switchTrackWidth, TrackHeight=design::ShadowrocketStyle::switchTrackHeight, Knob=design::ShadowrocketStyle::switchKnobSize, Inset=(TrackHeight-Knob)/2;
    QSize sizeHint() const override { return {fontMetrics().horizontalAdvance(text())+TrackWidth+UiTheme::Spacing4,UiTheme::controlHeight()}; }
protected:
    void focusInEvent(QFocusEvent* event) override { keyboardFocus_=event->reason()==Qt::TabFocusReason || event->reason()==Qt::BacktabFocusReason || event->reason()==Qt::ShortcutFocusReason; QCheckBox::focusInEvent(event); update(); }
    void focusOutEvent(QFocusEvent* event) override { keyboardFocus_=false; QCheckBox::focusOutEvent(event); update(); }
    void mousePressEvent(QMouseEvent* event) override { keyboardFocus_=false; QCheckBox::mousePressEvent(event); update(); }
    bool hitButton(const QPoint& point) const override { return rect().contains(point); }
    void paintEvent(QPaintEvent*) override {
        QPainter p(this); p.setRenderHint(QPainter::Antialiasing);
        p.setPen(isEnabled() ? QColor(UiTheme::Ink) : QColor(UiTheme::Disabled)); p.drawText(QRect(0, 0, width()-TrackWidth-UiTheme::InlineGap2, height()), Qt::AlignVCenter | Qt::AlignLeft, text());
        const QRectF track(width() - TrackWidth, (height() - TrackHeight) / 2.0, TrackWidth, TrackHeight);
        p.setPen(Qt::NoPen); p.setBrush(isChecked() ? QColor(isEnabled() ? UiTheme::SwitchOn : UiTheme::Disabled) : QColor(UiTheme::Track)); p.drawRoundedRect(track, TrackHeight / 2.0, TrackHeight / 2.0);
        p.setBrush(QColor(design::ShadowrocketStyle::switchKnob)); p.drawEllipse(QPointF(track.left() + (isChecked() ? TrackWidth - Inset - Knob / 2.0 : Inset + Knob / 2.0), track.center().y()), Knob / 2.0, Knob / 2.0);
        if (hasFocus() && (keyboardFocus_ || property("keyboardFocus").toBool())) { p.setBrush(Qt::NoBrush); p.setPen(QPen(QColor(UiTheme::Focus), UiTheme::EmphasisStroke)); p.drawRoundedRect(rect().adjusted(1, 1, -1, -1), UiTheme::SmallRadius, UiTheme::SmallRadius); }
    }
private:
    bool keyboardFocus_=false;
};
}
