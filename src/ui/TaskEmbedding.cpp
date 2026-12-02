// CONTRACT owner=ui layer=ui
// invariant: inline dismiss retains the draft; a focused task workspace keeps its own close policy
// forbidden: treating a fold as dialog completion, saving or discarding in the host adapter
// lifecycle: UI thread; dismiss is handled before destructive dialog rejection
// tests: flat_workspace_tests
// spec: docs/design/settings-information-architecture.md
#include "TaskEmbedding.h"
#include <QDialog>
#include <QDialogButtonBox>
#include <QPushButton>
#include <QLayout>
namespace banapig {
void embedTaskEditor(QWidget* editor,QWidget* parent,int maximumWidth) {
    editor->setProperty("embeddedTask",true);editor->setParent(parent,Qt::Widget);
    if(auto* dialog=qobject_cast<QDialog*>(editor))dialog->setModal(false);
    for(auto* box:editor->findChildren<QDialogButtonBox*>()) {
        QWidget* owner=box->parentWidget();while(owner&&!qobject_cast<QDialog*>(owner))owner=owner->parentWidget();
        if(owner!=editor)continue;
        if(auto* close=box->button(QDialogButtonBox::Close)) {
            close->hide();
            if(box->buttons().size()==1)box->hide();
        }
    }

    editor->setMinimumSize(0,0);
    if(maximumWidth>0)editor->setMaximumWidth(qMin(editor->maximumWidth(),maximumWidth));
    editor->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);
    if(editor->layout())editor->layout()->setSizeConstraint(QLayout::SetNoConstraint);
}
bool dismissInlineTask(QDialog* editor){for(auto* parent=editor->parentWidget();parent;parent=parent->parentWidget())if(auto* host=dynamic_cast<TaskDismissHost*>(parent))return host->handleTaskDismiss();return false;}
}
