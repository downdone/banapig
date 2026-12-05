#include "NavigationButton.h"
#include "NavigationItem.h"
#include <QPainter>
namespace banapig {
NavigationButton::NavigationButton(QWidget* parent):QToolButton(parent) { setAttribute(Qt::WA_Hover); setProperty("navigationItem",true); }
void NavigationButton::paintEvent(QPaintEvent*) {
    QPainter painter(this);
    paintNavigationItem(painter,rect(),text(),icon(),NavigationItemState{
        isChecked(),underMouse(),hasFocus()&&property("keyboardFocus").toBool(),
        toolButtonStyle()==Qt::ToolButtonIconOnly,isEnabled(),isDown()});
}
}
