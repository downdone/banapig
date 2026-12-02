#include "SettingsBackupSection.h"
#include "BackupPlanEditor.h"
#include "InlineTaskSection.h"
#include "WindowUiFactories.h"
#include <QLabel>
#include <QVBoxLayout>
namespace banapig {
SettingsBackupSection::SettingsBackupSection(AppController* controller,QWidget* parent):TaskSection("备份与恢复",parent) {
    setObjectName("settingsBackupSection");
    for(const auto kind:{BackupPlanEditor::Kind::Local,BackupPlanEditor::Kind::Remote}) {
        const bool remote=kind==BackupPlanEditor::Kind::Remote;
        auto* plan=new InlineTaskSection(remote?"WebDAV":"本地快照",remote?"remote-backup-plan":"local-backup-plan",[this,controller,kind,remote]{
            auto* editor=new BackupPlanEditor(controller,kind,this);
            connect(editor,&BackupPlanEditor::historyRequested,this,[this,remote]{emit taskRequested(remote?"remote-history":"local-history");});return editor;
        },false,this);
        plan->setObjectName(remote?"settingsRemoteBackupPlan":"settingsLocalBackupPlan");body()->addWidget(plan);
    }
    auto* tools=new QHBoxLayout;tools->setSpacing(UiTheme::Spacing2);
    auto* create=WindowParts::button("导出备份文件…");create->setObjectName("exportBackupFile");
    auto* restore=WindowParts::button("从文件恢复…");restore->setObjectName("restoreBackupFile");
    tools->addWidget(create);tools->addWidget(restore);tools->addStretch();body()->addLayout(tools);
    connect(create,&QPushButton::clicked,this,[this]{emit taskRequested("create");});
    connect(restore,&QPushButton::clicked,this,[this]{emit taskRequested("restore");});
}
}
