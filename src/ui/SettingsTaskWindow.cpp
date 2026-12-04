// CONTRACT owner=ui layer=ui
// invariant: one unfinished editor per settings key; finished empty hosts cannot swallow a new task
// forbidden: reusing an empty completed workspace or copying editor-owned draft state
// lifecycle: UI-thread parent ownership; mount precedes show; accepted completion closes the host
// tests: flat_workspace_tests, appearance_tests
// spec: docs/adr/0086-settings-immediate-or-confirmed.md
#include "SettingsTaskWindow.h"
#include "ProfileTaskWindow.h"
#include "TaskWorkspace.h"
#include "TaskDialog.h"
namespace banapig {
void openSettingsEditor(QWidget* owner,const QString& key,const QString& title,std::function<QDialog*()> create) {
    for(auto* window:owner->findChildren<ProfileTaskWindow*>("settingsTaskWindow"))
        if(window->property("settingsTask").toString()==key&&window->isVisible()&&window->workspace()->editor(key)) {window->raise();window->activateWindow();return;}
    auto* editor=create();
    // 内容先声明任务角色；设置外壳不能把历史列表降为短表单。
    const auto* task=dynamic_cast<TaskDialog*>(editor);
    auto* host=new ProfileTaskWindow(owner,task?task->taskWindowKind():TaskWindowKind::Form);host->setObjectName("settingsTaskWindow");host->setProperty("settingsTask",key);host->setWindowTitle(title);
    host->workspace()->configure(key,title,{},[host]{host->close();});
    editor->setWindowTitle(title);host->workspace()->mount(editor,key,title);
    QObject::connect(editor,&QDialog::accepted,host,&QDialog::accept);
    host->show();host->raise();host->activateWindow();
}
}
