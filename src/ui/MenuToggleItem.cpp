#include <QEvent>
#include "MenuToggleItem.h"
#include "UiTheme.h"
#include <QPainter>
#include <QStyleOptionMenuItem>
namespace banapig {
MenuToggleItem::MenuToggleItem(QWidget* parent):QToolButton(parent) {
    setProperty("menuItem",true);setCheckable(true);setMouseTracking(true);
    setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Fixed);
}
QSize MenuToggleItem::sizeHint()const {
    return {fontMetrics().horizontalAdvance(text())+UiTheme::Spacing3*2+design::ShadowrocketStyle::icons.nav*2,
        qMax(UiTheme::MenuRowHeight,fontMetrics().height()+UiTheme::Spacing1)};
}
void MenuToggleItem::paintEvent(QPaintEvent*) {
    QStyleOptionMenuItem item;item.initFrom(this);item.rect=rect();item.text=text();item.font=font();
    item.menuItemType=QStyleOptionMenuItem::Normal;item.checkType=QStyleOptionMenuItem::NonExclusive;
    item.menuHasCheckableItems=true;item.checked=isChecked();
    // QMenu用selected表示定位项；鼠标离开不能留下按钮式边框。
    if(underMouse()||(hasFocus()&&property("keyboardFocus").toBool()))item.state|=QStyle::State_Selected;
    else item.state&=~QStyle::State_Selected;
    QPainter painter(this);style()->drawControl(QStyle::CE_MenuItem,&item,&painter,this);
}
bool MenuToggleItem::event(QEvent* event) {
    const bool result=QToolButton::event(event);
    if(event->type()==QEvent::Polish||event->type()==QEvent::FontChange||event->type()==QEvent::StyleChange) {
        setFixedHeight(sizeHint().height());updateGeometry();
    }
    return result;
}
}
