#include "ConnectionSearchPopup.h"
#include <QToolButton>
namespace banapig {
ConnectionSearchPopup::ConnectionSearchPopup(QWidget* anchor):PopupShell(anchor) {
    setObjectName("connectionSearchPopup");
    setWidthCap(UiTheme::ColumnsPopupWidth);
}
QToolButton* ConnectionSearchPopup::addOption(const QString& title,const QString& name,const QString& tooltip) {
    auto* option=new QToolButton;
    option->setText(title); option->setObjectName(name); option->setCheckable(true);
    option->setProperty("quiet",true); option->setToolTip(tooltip); option->setAccessibleName(title);
    body()->addWidget(option);
    if (!focusTarget()) setFocusTarget(option);
    return option;
}
QSize ConnectionSearchPopup::measurePopup(const QRect&) {
    body()->activate();
    return QSize(UiTheme::ColumnsPopupWidth,body()->sizeHint().height());
}
}
