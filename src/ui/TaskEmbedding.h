#pragma once
// CONTRACT owner=ui layer=ui
// invariant: the nearest dismiss host owns the decision, including a pending veto
// forbidden: continuing to an outer host after an editor-owned boundary was found
// lifecycle: synchronous UI-thread contract; no host or callback is retained
// tests: flat_workspace_tests
// spec: docs/design/settings-information-architecture.md
class QWidget;class QDialog;
namespace banapig {
class TaskDismissHost {
public:
    virtual ~TaskDismissHost()=default;
    // False stops at this boundary and leaves rejection to the editor's guards.
    virtual bool handleTaskDismiss()=0;
};
// Adapts only the Qt host; commands, draft and completion stay in the editor.
void embedTaskEditor(QWidget* editor,QWidget* parent,int maximumWidth=0);
// True means the closest inline host handled dismissal, including a pending veto.
bool dismissInlineTask(QDialog* editor);
}
