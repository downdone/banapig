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
namespace banapig {
// A reusable form can run standalone in tests or inside the main workspace.
class TaskDialog : public QDialog {
public:
    using QDialog::QDialog;
    void reject() override {
        if(property("embeddedTask").toBool()&&dismissInlineTask(this))return;
        if (!property("embeddedTask").toBool() && property("guardReject").toBool() && !DialogDraftGuard::allowLeave(this)) return;
        if (property("embeddedTask").toBool()) {
            for (auto* parent=parentWidget();parent;parent=parent->parentWidget()) if (auto* workspace=dynamic_cast<TaskWorkspace*>(parent)) { if (!workspace->canClose(this)) return; break; }
            if (!DialogDraftGuard::allowLeave(this)) return;
        }
        QDialog::reject();
    }
};
}
