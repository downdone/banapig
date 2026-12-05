#pragma once
class QPainter;class QRectF;class QColor;
namespace banapig {
// Resource-only adapter for the approved outlined SVG, independent of installed fonts/QtSvg.
bool paintBrandWordmark(QPainter& painter,const QRectF& bounds,const QColor& ink);
}
