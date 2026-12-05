#include "NavigationItem.h"
#include "UiTheme.h"
#include <QPainter>
namespace banapig {
void paintNavigationItem(QPainter& painter,const QRect& bounds,const QString& text,
                         const QIcon& icon,const NavigationItemState& state) {
    painter.save(); painter.setRenderHint(QPainter::Antialiasing);
    const auto shape=QRectF(bounds).adjusted(UiTheme::SpacingHairline,UiTheme::SpacingLineTight,
                                           -UiTheme::SpacingHairline,-UiTheme::SpacingLineTight);
    const auto colors=UiTheme::isDark()?design::ShadowrocketStyle::navigationDark:design::ShadowrocketStyle::navigationLight;
    painter.setPen(state.focused?QPen(QColor(UiTheme::Focus),UiTheme::EmphasisStroke):state.selected?QPen(QColor(UiTheme::highContrast()?UiTheme::Border:colors.edge),UiTheme::PopupStroke):QPen(Qt::NoPen));
    painter.setBrush(state.pressed?QBrush(QColor(UiTheme::Pressed)):state.selected?QBrush(QColor(UiTheme::highContrast()?UiTheme::Selection:colors.selection)):
        state.hovered?QBrush(QColor(UiTheme::Hover)):QBrush(Qt::NoBrush));
    painter.drawRoundedRect(shape,UiTheme::ControlRadius,UiTheme::ControlRadius);
    const int size=design::ShadowrocketStyle::navigationIconSize;
    const int x=state.collapsed?bounds.left()+(bounds.width()-size)/2:bounds.left()+design::ShadowrocketStyle::navigationInset+(design::ShadowrocketStyle::navigationIconSlot-size)/2;
    icon.paint(&painter,QRect(x,bounds.top()+(bounds.height()-size)/2,size,size),Qt::AlignCenter,
               state.enabled?QIcon::Normal:QIcon::Disabled,state.selected?QIcon::On:QIcon::Off);
    if (!state.collapsed) {
        painter.setFont(UiTheme::navigationFont(state.selected));
        painter.setPen(QColor(state.enabled?UiTheme::Ink:UiTheme::Disabled));
        const int start=bounds.left()+design::ShadowrocketStyle::navigationInset+design::ShadowrocketStyle::navigationIconSlot+design::ShadowrocketStyle::navigationIconGap;
        const auto textRect=QRect(start,bounds.top(),bounds.right()+1-start-UiTheme::Spacing3,bounds.height());
        painter.drawText(textRect,Qt::AlignLeft|Qt::AlignVCenter,
            QFontMetrics(painter.font()).elidedText(text,Qt::ElideRight,textRect.width()));
    }
    painter.restore();
}
}
