#include <QCoreApplication>
#include "SettingsBackupSection.h"
#include "common/TranslationScope.h"
#include "BackupPlanEditor.h"
#include "SettingsTaskWindow.h"
#include "PrototypeUi.h"
#include "app/AppController.h"
#include "WindowUiFactories.h"
#include <QLabel>
#include <QVBoxLayout>
namespace banapig {
SettingsBackupSection::SettingsBackupSection(AppController* controller,QWidget* parent):SettingsGroup(QCoreApplication::translate("Settings","Backup and restore"),parent) {
    setObjectName("settingsBackupSection");
    auto* language=new TranslationScope(this);language->bind(this,[this]{setTitle(QCoreApplication::translate("Settings","Backup and restore"));});
    for(const auto kind:{BackupPlanEditor::Kind::Local,BackupPlanEditor::Kind::Remote}) {
        const bool remote=kind==BackupPlanEditor::Kind::Remote;
        auto* plan=PrototypeUi::row(body(),remote?"settingsRemoteBackupPlan":"settingsLocalBackupPlan",remote?"WebDAV":QCoreApplication::translate("Settings","Local snapshots"),UiIcons::Glyph::Folder);
        connect(plan,&QPushButton::clicked,this,[this,controller,kind,remote]{openSettingsEditor(window(),remote?"remote-plan":"local-plan",remote?QCoreApplication::translate("Settings","WebDAV backup plan"):QCoreApplication::translate("Settings","Local backup plan"),[this,controller,kind,remote]{
            auto* editor=new BackupPlanEditor(controller,kind,this);editor->useConfirmationWindow();
            connect(editor,&BackupPlanEditor::historyRequested,this,[this,remote]{emit taskRequested(remote?"remote-history":"local-history");});return editor;});});
        const auto refresh=[controller,plan,remote]{const auto config=remote?controller->settings().remoteBackup:controller->settings().localBackup;plan->setValue(config.value("enabled").toBool()?QCoreApplication::translate("Settings","Enabled"):QCoreApplication::translate("Settings","Disabled"));};
        connect(controller,&AppController::stateChanged,plan,refresh);refresh();
        language->bind(plan,[plan,remote,refresh]{plan->setTitle(remote?"WebDAV":QCoreApplication::translate("Settings","Local snapshots"));refresh();});
    }
    auto* tools=new QHBoxLayout;tools->setSpacing(UiTheme::Spacing2);
    auto* create=WindowParts::button(QCoreApplication::translate("Settings","Export backup file…"));create->setObjectName("exportBackupFile");
    auto* restore=WindowParts::button(QCoreApplication::translate("Settings","Restore from file…"));restore->setObjectName("restoreBackupFile");
    tools->addWidget(create);tools->addWidget(restore);tools->addStretch();body()->addLayout(tools);
    connect(create,&QPushButton::clicked,this,[this]{emit taskRequested("create");});
    connect(restore,&QPushButton::clicked,this,[this]{emit taskRequested("restore");});
    language->bind(this,[create,restore]{create->setText(QCoreApplication::translate("Settings","Export backup file…"));restore->setText(QCoreApplication::translate("Settings","Restore from file…"));});
}
}
