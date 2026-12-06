#pragma once
// CONTRACT owner=ui layer=ui
// invariant: a retaining inline host handles dismiss before destructive dialog guards
// forbidden: treating a fold as completion or bypassing a focused workspace's close guard
// lifecycle: UI-thread rejection; parent chain and editor draft remain owned by the window
// tests: flat_workspace_tests, backup_tests, appearance_tests
// spec: docs/design/settings-information-architecture.md
#include "DialogDraftGuard.h"
#include "TaskWorkspace.h"
#include "TaskEmbedding.h"
#include <QDialog>
#include <QLayout>
#include <QScreen>
#include <QTimer>
#include "TaskWindowSpec.h"
#include "UiTheme.h"
namespace banapig {
// A reusable form can run standalone in tests or inside the main workspace.
class TaskDialog : public QDialog {
public:
    using QDialog::QDialog;
    void setTaskWindowKind(TaskWindowKind kind) { windowKind_=kind; }
    TaskWindowKind taskWindowKind() const { return windowKind_; }
    void reject() override {
        if(property("embeddedTask").toBool()&&dismissInlineTask(this))return;
        if (!property("embeddedTask").toBool() && property("guardReject").toBool() && !DialogDraftGuard::allowLeave(this)) return;
        if (property("embeddedTask").toBool()) {
            for (auto* parent=parentWidget();parent;parent=parent->parentWidget()) if (auto* workspace=dynamic_cast<TaskWorkspace*>(parent)) { if (!workspace->canClose(this)) return; break; }
            if (!DialogDraftGuard::allowLeave(this)) return;
        }
        QDialog::reject();
    }
protected:
    bool event(QEvent* event) override {
        const bool handled=QDialog::event(event);
        if((event->type()==QEvent::LanguageChange||event->type()==QEvent::FontChange)&&geometryInitialized_&&!fitPending_&&isWindow()&&isVisible()&&
           !property("embeddedTask").toBool()&&windowKind_!=TaskWindowKind::ListEditor&&windowKind_!=TaskWindowKind::TextEditor){
            fitPending_=true;QTimer::singleShot(0,this,[this]{
                fitPending_=false;if(!isVisible()||isMaximized()||isFullScreen()||!isWindow())return;
                const auto available=screen()->availableGeometry();
                const auto maximumWidth=windowKind_==TaskWindowKind::Selection?design::ShadowrocketStyle::selectionWindow.maximumWidth:
                    windowKind_==TaskWindowKind::Message?design::ShadowrocketStyle::messageWindow.maximumWidth:design::ShadowrocketStyle::formWindow.maximumWidth;
                const int limit=qMin(maximumWidth,available.width()-UiTheme::Spacing6);
                int fittedWidth=width(),natural=taskContentHeight(this,fittedWidth);
                auto measured=taskWindowSize(windowKind_,available.size(),fontMetrics().lineSpacing(),natural);
                while(natural>measured.preferred.height()&&fittedWidth<limit){
                    fittedWidth=qMin(limit,fittedWidth+UiTheme::Spacing6);natural=taskContentHeight(this,fittedWidth);
                    measured=taskWindowSize(windowKind_,available.size(),fontMetrics().lineSpacing(),natural);
                }
                if(natural>height()||fittedWidth>width()){
                    resize(fittedWidth,qMax(height(),measured.preferred.height()));
                    move(taskWindowPosition(frameGeometry().size(),available,frameGeometry().topLeft()));
                }
            });
        }
        return handled;
    }
    void showEvent(QShowEvent* event) override {
        QDialog::showEvent(event);
        if(!isWindow()||geometryInitialized_)return;
        geometryInitialized_=true;
        // 嵌入内容不改宿主；独立任务也不能继承散落在编辑器里的旧resize。
        if(layout())layout()->activate();
        const auto initial=taskWindowSize(windowKind_,screen()->availableGeometry().size(),fontMetrics().lineSpacing());
        const auto size=taskWindowSize(windowKind_,screen()->availableGeometry().size(),fontMetrics().lineSpacing(),taskContentHeight(this,initial.preferred.width()));
        setMinimumSize(size.minimum);resize(size.preferred);
        const auto preferred=parentWidget()?parentWidget()->mapToGlobal(parentWidget()->rect().center())-rect().center():frameGeometry().topLeft();
        move(taskWindowPosition(frameGeometry().size(),screen()->availableGeometry(),preferred));
    }
private:
    TaskWindowKind windowKind_=TaskWindowKind::Form;
    bool geometryInitialized_=false;
    bool fitPending_=false;
};
}
