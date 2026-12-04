#include "ConnectionSearchPopup.h"
#include "MenuToggleItem.h"
namespace banapig {
ConnectionSearchPopup::ConnectionSearchPopup(QWidget* anchor):PopupShell(anchor) {
    setObjectName("connectionSearchPopup");
    setWidthCap(UiTheme::PopupMaxWidth);
}
QToolButton* ConnectionSearchPopup::addOption(const QString& title,const QString& name,const QString& tooltip) {
    auto* option=new MenuToggleItem;
    option->setText(title); option->setObjectName(name); option->setCheckable(true);
     option->setToolTip(tooltip); option->setAccessibleName(title);
    body()->addWidget(option);
    if (!focusTarget()) setFocusTarget(option);
    return option;
}
QSize ConnectionSearchPopup::measurePopup(const QRect&) {
    body()->activate();
    return body()->sizeHint();
}
}
