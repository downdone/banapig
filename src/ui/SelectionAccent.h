#pragma once
#include <QRectF>
class QPainter;
namespace banapig {
// Shared lightweight selection cue; selection never implies engine activation.
void paintSelectionAccent(QPainter& painter,const QRectF& bounds,bool selected);
}
