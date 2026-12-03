#include "ValueWheelPolicy.h"
#include <QAbstractSlider>
#include <QAbstractSpinBox>
#include <QAbstractItemView>
#include <QAbstractScrollArea>
#include <QApplication>
#include <QComboBox>
#include <QScrollBar>
#include <QTabBar>
#include <QWheelEvent>
namespace banapig {
bool filterValueWheel(QWidget* target,QWheelEvent* event) {
    auto* combo=qobject_cast<QComboBox*>(target);
    const bool value=combo||qobject_cast<QAbstractSpinBox*>(target)||qobject_cast<QTabBar*>(target)||
        (qobject_cast<QAbstractSlider*>(target)&&!qobject_cast<QScrollBar*>(target));
    if(!value)return false;
    QWidget* viewport=nullptr;
    if(combo&&combo->view()->isVisible())viewport=combo->view()->viewport();
    else for(auto* parent=target->parentWidget();parent;parent=parent->parentWidget())
        if(auto* scroll=qobject_cast<QAbstractScrollArea*>(parent)){viewport=scroll->viewport();break;}
    if(viewport){
        QWheelEvent scroll(viewport->mapFromGlobal(event->globalPosition().toPoint()),event->globalPosition(),
            event->pixelDelta(),event->angleDelta(),event->buttons(),event->modifiers(),event->phase(),
            event->inverted(),event->source(),event->pointingDevice());
        QApplication::sendEvent(viewport,&scroll);
        event->setAccepted(scroll.isAccepted());
    }else event->ignore();
    return true;
}
}
