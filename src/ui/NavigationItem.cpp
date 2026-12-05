#include "NavigationItem.h"
#include "UiTheme.h"
#include <QPainter>
namespace banapig {
void paintNavigationItem(QPainter& painter,const QRect& bounds,const QString& text,
                         const QIcon& icon,const NavigationItemState& state) {
    painter.save(); painter.setRenderHint(QPainter::Antialiasing);
    const auto shape=QRectF(bounds).adjusted(UiTheme::SpacingHairline,UiTheme::SpacingHairline,
                                           -UiTheme::SpacingHairline,-UiTheme::SpacingHairline);
    painter.setPen(state.focused?QPen(QColor(UiTheme::Focus),UiTheme::EmphasisStroke):QPen(Qt::NoPen));
    painter.setBrush(state.selected?QBrush(QColor(UiTheme::Selection)):
        state.hovered?QBrush(QColor(UiTheme::Hover)):QBrush(Qt::NoBrush));
    painter.drawRoundedRect(shape,UiTheme::ControlRadius,UiTheme::ControlRadius);
    const int size=design::ShadowrocketStyle::icons.large;
    const int x=state.collapsed?bounds.left()+(bounds.width()-size)/2:bounds.left()+UiTheme::Spacing3;
    icon.paint(&painter,QRect(x,bounds.top()+(bounds.height()-size)/2,size,size),Qt::AlignCenter,
               state.enabled?QIcon::Normal:QIcon::Disabled);
    if (!state.collapsed) {
        painter.setFont(UiTheme::navigationFont(state.selected));
        painter.setPen(QColor(state.enabled?(state.selected?UiTheme::Brand:UiTheme::Ink):UiTheme::Disabled));
        const auto textRect=QRect(x+size+UiTheme::Spacing2,bounds.top(),
            bounds.right()+1-x-size-UiTheme::Spacing4,bounds.height());
        painter.drawText(textRect,Qt::AlignLeft|Qt::AlignVCenter,
            QFontMetrics(painter.font()).elidedText(text,Qt::ElideRight,textRect.width()));
    }
    painter.restore();
}
}
