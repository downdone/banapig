#pragma once

#include <QColor>
#include <QPainter>
#include <QRect>
#include <QtMath>

namespace banapig::UiHairline {

// A one-device-pixel separator. Logical 1px QSS borders render as 1.0/1.25
// physical pixels at 125% scaling, so adjacent rows alternate in darkness there;
// at 150% the 1.5 physical pixels are uniform. QSS itself cannot express a
// device-pixel line, which is why this helper exists for self-drawn rows.
inline void bottom(QPainter* painter, const QRect& row, int leftInset, const QColor& color) {
    const qreal dpr = painter->device()->devicePixelRatioF();
    const qreal left = qRound((row.left() + leftInset) * dpr) / dpr;
    const qreal right = qRound((row.right() + 1) * dpr) / dpr;
    const qreal edge = qRound((row.bottom() + 1) * dpr) / dpr;
    if (right > left) painter->fillRect(QRectF(left, edge - 1.0 / dpr, right - left, 1.0 / dpr), color);
}

} // namespace banapig::UiHairline
