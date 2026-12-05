#include "SettingsBackupSection.h"
#include "BackupPlanEditor.h"
#include "SettingsTaskWindow.h"
#include "PrototypeUi.h"
#include "app/AppController.h"
#include "WindowUiFactories.h"
#include <QLabel>
#include <QVBoxLayout>
namespace banapig {
SettingsBackupSection::SettingsBackupSection(AppController* controller,QWidget* parent):SettingsGroup("备份与恢复",parent) {
    setObjectName("settingsBackupSection");
    for(const auto kind:{BackupPlanEditor::Kind::Local,BackupPlanEditor::Kind::Remote}) {
        const bool remote=kind==BackupPlanEditor::Kind::Remote;
        auto* plan=PrototypeUi::row(body(),remote?"settingsRemoteBackupPlan":"settingsLocalBackupPlan",remote?"WebDAV":"本地快照",UiIcons::Glyph::Folder);
        connect(plan,&QPushButton::clicked,this,[this,controller,kind,remote]{openSettingsEditor(window(),remote?"remote-plan":"local-plan",remote?"WebDAV备份计划":"本地备份计划",[this,controller,kind,remote]{
            auto* editor=new BackupPlanEditor(controller,kind,this);editor->useConfirmationWindow();
            connect(editor,&BackupPlanEditor::historyRequested,this,[this,remote]{emit taskRequested(remote?"remote-history":"local-history");});return editor;});});
        const auto refresh=[controller,plan,remote]{const auto config=remote?controller->settings().remoteBackup:controller->settings().localBackup;plan->setValue(config.value("enabled").toBool()?"已启用":"未启用");};
        connect(controller,&AppController::stateChanged,plan,refresh);refresh();
    }
    auto* tools=new QHBoxLayout;tools->setSpacing(UiTheme::Spacing2);
    auto* create=WindowParts::button("导出备份文件…");create->setObjectName("exportBackupFile");
    auto* restore=WindowParts::button("从文件恢复…");restore->setObjectName("restoreBackupFile");
    tools->addWidget(create);tools->addWidget(restore);tools->addStretch();body()->addLayout(tools);
    connect(create,&QPushButton::clicked,this,[this]{emit taskRequested("create");});
    connect(restore,&QPushButton::clicked,this,[this]{emit taskRequested("restore");});
}
}
