#include "SelectionAccent.h"
#include "UiTheme.h"
#include <QPainter>
namespace banapig {
void paintSelectionAccent(QPainter& painter,const QRectF& bounds,bool selected) {
    if(!selected)return;
    painter.save();painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(QPen(QColor(UiTheme::Primary),UiTheme::EmphasisStroke,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
    painter.drawLine(QPointF(bounds.left()+UiTheme::Spacing2,bounds.top()+UiTheme::Spacing3),QPointF(bounds.left()+UiTheme::Spacing2,bounds.bottom()-UiTheme::Spacing3));
    painter.restore();
}
}
