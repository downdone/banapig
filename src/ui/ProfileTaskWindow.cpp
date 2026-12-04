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
#include <QResizeEvent>
#include <QScreen>
#include <QStackedWidget>
#include <QTimer>
#include <QVBoxLayout>
#include <QWindow>
namespace banapig {
ProfileTaskWindow::ProfileTaskWindow(QWidget* parent,TaskWindowKind kind):QDialog(parent),windowKind_(kind),returnFocus_(QApplication::focusWidget()) {
    setObjectName("profileTaskWindow");setAttribute(Qt::WA_DeleteOnClose);setWindowFlag(Qt::FramelessWindowHint);
    setWindowModality(Qt::WindowModal);setSizeGripEnabled(true);
    auto* layout=new QVBoxLayout(this);layout->setContentsMargins(UiTheme::Spacing1,UiTheme::Spacing1,UiTheme::Spacing1,UiTheme::Spacing1);
    workspace_=new TaskWorkspace(this);workspace_->setDedicatedWindow(this,(kind==TaskWindowKind::Message||kind==TaskWindowKind::Form||kind==TaskWindowKind::Selection));layout->addWidget(workspace_);
    workspace_->findChild<QLabel*>("taskTitle")->installEventFilter(this);
    // 屏幕限制和任务规格决定几何，编辑器旧resize不再参与窗口协议。
    const auto available=screen()->availableGeometry().size();
    const auto size=taskWindowSize(kind,available,fontMetrics().lineSpacing());
    setMinimumSize(size.minimum);resize(size.preferred);automaticSize_=size.preferred;
    if(parent)move(taskWindowPosition(frameGeometry().size(),parent->screen()->availableGeometry(),parent->mapToGlobal(parent->rect().center())-rect().center()));
    connect(workspace_,&TaskWorkspace::rootContentMounted,this,[this,parent,kind](QWidget* editor){
        // 只读取当前内容布局；旧窗口resize和父窗口比例不能决定短表单高度。
        if(kind==TaskWindowKind::Message||kind==TaskWindowKind::Form||kind==TaskWindowKind::Selection){rootContent_=editor;editor->installEventFilter(this);for(auto* child:editor->findChildren<QWidget*>())child->installEventFilter(this);}
        if(editor->layout())editor->layout()->activate();
        const int natural=taskContentHeight(editor,width()-UiTheme::Spacing6);
        const auto measured=taskWindowSize(kind,screen()->availableGeometry().size(),fontMetrics().lineSpacing(),natural);
        if(!userSized_){sizingContent_=true;resize(measured.preferred);automaticSize_=this->size();sizingContent_=false;}
        if(parent)move(taskWindowPosition(frameGeometry().size(),parent->screen()->availableGeometry(),parent->mapToGlobal(parent->rect().center())-rect().center()));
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
    if((windowKind_==TaskWindowKind::Message||((windowKind_==TaskWindowKind::Form||windowKind_==TaskWindowKind::Selection)&&!userSized_))&&event->type()==QEvent::LayoutRequest) {
        if(!contentSizingScheduled_){
            contentSizingScheduled_=true;
            // Coalesce child-layout changes; measure only the settled root, never a transient field.
            QTimer::singleShot(0,this,[this]{
                contentSizingScheduled_=false;auto* editor=rootContent_.data();if(!editor||!editor->layout()||userSized_)return;
                const auto measured=taskWindowSize(windowKind_,screen()->availableGeometry().size(),fontMetrics().lineSpacing(),taskContentHeight(editor,width()-UiTheme::Spacing6));
                const int desired=(windowKind_==TaskWindowKind::Form||windowKind_==TaskWindowKind::Selection)?measured.preferred.height():qMax(height(),measured.preferred.height());
                if(desired!=height()){sizingContent_=true;resize(width(),desired);move(taskWindowPosition(frameGeometry().size(),screen()->availableGeometry(),frameGeometry().topLeft()));automaticSize_=size();sizingContent_=false;}
            });
        }
    }
    if(watched==workspace_->findChild<QLabel*>("taskTitle")&&event->type()==QEvent::MouseButtonPress){
        if(static_cast<QMouseEvent*>(event)->button()==Qt::LeftButton&&windowHandle()){windowHandle()->startSystemMove();return true;}
    }
    return QDialog::eventFilter(watched,event);
}
void ProfileTaskWindow::resizeEvent(QResizeEvent* event){
    QDialog::resizeEvent(event);
    // QSizeGrip and native edge resizing both retain user ownership, including non-spontaneous Qt events.
    if(isVisible()&&focusPlaced_&&!sizingContent_&&size()!=automaticSize_)userSized_=true;
}
}
