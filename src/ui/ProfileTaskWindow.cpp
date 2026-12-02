// CONTRACT owner=ui layer=ui
// invariant: close and Escape check every retained child draft before disposing the window
// forbidden: accepting a pending close or changing Controller state from window chrome
// lifecycle: main-window parent owns deletion; QPointers guard focus restoration
// tests: ui_components, subscription_cards_ui
// spec: docs/adr/0085-independent-profile-task-windows.md
#include "ProfileTaskWindow.h"
#include "TaskWorkspace.h"
#include "DialogDraftGuard.h"
#include "UiTheme.h"
#include "WindowOutline.h"
#include <QApplication>
#include <QLabel>
#include <QMouseEvent>
#include <QScreen>
#include <QStackedWidget>
#include <QTimer>
#include <QVBoxLayout>
#include <QWindow>
namespace banapig {
ProfileTaskWindow::ProfileTaskWindow(QWidget* parent):QDialog(parent),returnFocus_(QApplication::focusWidget()) {
    setObjectName("profileTaskWindow");setAttribute(Qt::WA_DeleteOnClose);setWindowFlag(Qt::FramelessWindowHint);
    setWindowModality(Qt::WindowModal);setSizeGripEnabled(true);
    auto* layout=new QVBoxLayout(this);layout->setContentsMargins(UiTheme::Spacing1,UiTheme::Spacing1,UiTheme::Spacing1,UiTheme::Spacing1);
    workspace_=new TaskWorkspace(this);workspace_->setDedicatedWindow(this);layout->addWidget(workspace_);
    workspace_->findChild<QLabel*>("taskTitle")->installEventFilter(this);
    const auto bounds=[this,parent]{const auto available=parent?parent->size():screen()->availableGeometry().size();return QSize(qMin(UiTheme::TaskContentMaxWidth,available.width()-UiTheme::Spacing6),available.height()-UiTheme::Spacing6);};
    resize(bounds());
    if(parent)move(parent->mapToGlobal(parent->rect().center())-rect().center());
    connect(workspace_,&TaskWorkspace::rootEditorMounted,this,[this,parent,bounds](const QSize& preferred){
        resize((preferred+QSize(UiTheme::Spacing2,UiTheme::TopbarHeight+UiTheme::Spacing2)).boundedTo(bounds()));
        if(parent)move(parent->mapToGlobal(parent->rect().center())-rect().center());
    });
    new WindowOutline(this);
    connect(this,&QDialog::finished,this,[this]{setProperty("finishedTask",true);});
    connect(this,&QObject::destroyed,qApp,[focus=returnFocus_]{if(focus&&focus->isVisible())focus->setFocus(Qt::OtherFocusReason);});
}
void ProfileTaskWindow::reject(){if(DialogDraftGuard::allowLeave(workspace_))QDialog::reject();}
void ProfileTaskWindow::showEvent(QShowEvent* event){
    QDialog::showEvent(event);if(focusPlaced_)return;focusPlaced_=true;
    QTimer::singleShot(0,this,[this]{
        auto* panels=workspace_->findChild<QStackedWidget*>("taskPanels");auto* surface=panels?panels->currentWidget():nullptr;if(!surface)return;
        for(auto* target=surface->nextInFocusChain();target&&target!=surface;target=target->nextInFocusChain())
            if(surface->isAncestorOf(target)&&target->isVisible()&&target->isEnabled()&&(target->focusPolicy()&Qt::TabFocus)){target->setFocus(Qt::OtherFocusReason);return;}
    });
}
void ProfileTaskWindow::mousePressEvent(QMouseEvent* event){
    const auto point=event->position();Qt::Edges edges;
    if(point.x()<UiTheme::Spacing1)edges|=Qt::LeftEdge;
    if(point.x()>=width()-UiTheme::Spacing1)edges|=Qt::RightEdge;
    if(point.y()<UiTheme::Spacing1)edges|=Qt::TopEdge;
    if(point.y()>=height()-UiTheme::Spacing1)edges|=Qt::BottomEdge;
    if(event->button()==Qt::LeftButton&&edges&&windowHandle()&&windowHandle()->startSystemResize(edges)){event->accept();return;}
    QDialog::mousePressEvent(event);
}
bool ProfileTaskWindow::eventFilter(QObject* watched,QEvent* event){
    if(watched==workspace_->findChild<QLabel*>("taskTitle")&&event->type()==QEvent::MouseButtonPress){
        if(static_cast<QMouseEvent*>(event)->button()==Qt::LeftButton&&windowHandle()){windowHandle()->startSystemMove();return true;}
    }
    return QDialog::eventFilter(watched,event);
}
}
