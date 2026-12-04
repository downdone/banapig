#pragma once
// CONTRACT owner=ui layer=ui
// invariant: a retaining inline host handles dismiss before destructive dialog guards
// forbidden: treating a fold as completion or bypassing a focused workspace's close guard
// lifecycle: UI-thread rejection; parent chain and editor draft remain owned by the window
// tests: flat_workspace_tests
// spec: docs/design/settings-information-architecture.md
#include "DialogDraftGuard.h"
#include "TaskWorkspace.h"
#include "TaskEmbedding.h"
#include <QDialog>
#include <QLayout>
#include <QScreen>
#include "TaskWindowSpec.h"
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
};
}
