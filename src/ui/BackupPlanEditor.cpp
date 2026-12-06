#include "UiText.h"
#include "common/TranslationScope.h"
// CONTRACT owner=ui layer=ui
// invariant: one expected snapshot per plan; credentials only enter Controller commands
// forbidden: starting unsaved plans, accepting unrelated receipts, overwriting dirty drafts on observation
// lifecycle: parent-bound signals; bounded saved receipt; discard reloads current values without destroying the editor
// tests: backup_tests, remote_backup_tests, flat_workspace_tests
// spec: docs/design/settings-information-architecture.md
#include "BackupPlanEditor.h"
#include "app/AppController.h"
#include "profile/LocalBackup.h"
#include "profile/RemoteBackup.h"
#include "FormLayout.h"
#include "WindowUiFactories.h"
#include "TaskFooter.h"
#include "TaskSection.h"
#include "TaskColumns.h"
#include "SettingsDisclosure.h"
#include "CompactSpinBox.h"
#include "CompactComboBox.h"
#include "ProxySwitch.h"
#include <QDialogButtonBox>
#include <QDateTime>
#include <QScrollArea>
#include "TaskWorkspace.h"
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
namespace banapig {
BackupPlanEditor::BackupPlanEditor(AppController* controller,Kind kind,QWidget* parent)
    :TaskDialog(parent),controller_(controller),kind_(kind) {
    setAttribute(Qt::WA_DeleteOnClose);
    const bool remote=kind_==Kind::Remote;
    UiText::set(this,"windowTitle",remote?localized("BackupPlan","WebDAV backup plan"):localized("BackupPlan","Local backup plan"));
    setObjectName(remote?"remoteBackupPlan":"localBackupPlan");setProperty("inlineOptions",true);
    auto* layout=new QVBoxLayout(this);WindowParts::dialogInsets(layout);layout->setSpacing(UiTheme::Spacing2);
    auto* title=UiText::label(remote?LocalizedText::literal("WebDAV"):localized("BackupPlan","Local snapshots"));title->setObjectName("backupPlanCaption");UiTheme::applyTextRole(title,UiTheme::TextRole::Caption);title->setProperty("secondary",true);layout->addWidget(title);
    auto* general=new FormLayout;layout->addLayout(general);
    enabled_=new WindowParts::ProxySwitch;enabled_->setObjectName(remote?"remoteBackupEnabled":"localBackupEnabled");
    general->addRow(localized("BackupPlan","Scheduled backups"),enabled_);
    hours_=new CompactSpinBox;hours_->setRange(1,168);hours_->setButtonSymbols(QAbstractSpinBox::NoButtons);UiText::set(hours_,"suffix",localized("BackupPlan"," hours"));hours_->setObjectName(remote?"remoteBackupHours":"localBackupHours");hours_->setFixedWidth(UiTheme::SettingFieldWidth);
    general->addField(localized("BackupPlan","Backup interval"),hours_,FieldWidth::Short);
    last_=new QLabel;last_->setTextFormat(Qt::PlainText);last_->setWordWrap(true);last_->setProperty("secondary",true);UiTheme::applyTextRole(last_,UiTheme::TextRole::Caption);layout->addWidget(last_);
    details_=new SettingsDisclosure(remote?localized("BackupPlan","Connection and protection"):localized("BackupPlan","Protection"),UiIcons::Glyph::Settings);layout->addWidget(details_);
    auto* options=new FormLayout;details_->body()->addLayout(options);
    const auto field=[this,options](const QString& key,LocalizedText title,const QString& object,bool password=false) {
        auto* edit=new QLineEdit;edit->setObjectName(object);UiText::set(edit,"accessibleName",title);edit->setMaxLength(1024);if(password)edit->setEchoMode(QLineEdit::Password);
        text_.insert(key,edit);options->addField(title,edit);
        connect(edit,&QLineEdit::textChanged,this,[this]{if(!loading_)UiText::set(hint_,"text",LocalizedText{});refresh();});return edit;
    };
    option_=new WindowParts::ProxySwitch;
    if(remote) {
        field("url",localized("BackupPlan","HTTPS folder"),"webDavUrl");field("username",localized("BackupPlan","Account"),"webDavUser");field("password",localized("BackupPlan","Account password"),"webDavPassword",true);
        field("backup_password",localized("BackupPlan","Backup password"),"remoteBackupPassword",true);field("confirm",localized("BackupPlan","Confirm backup password"),"remoteBackupConfirm",true);
        route_=new CompactComboBox;route_->setObjectName("webDavRoute");route_->addItem(localized("BackupPlan","Direct").render(),"direct");route_->addItem(localized("BackupPlan","Through current core").render(),"core");route_->setMinimumWidth(UiTheme::SettingFieldWidth);
        options->addField(localized("BackupPlan","Transfer route"),route_,FieldWidth::Medium);option_->setObjectName("webDavPrivate");
        options->addRow(localized("BackupPlan","Local network server"),option_);UiText::set(option_,"toolTip",localized("BackupPlan","Allow a local network server; a valid HTTPS certificate is still required"));
    } else {
        option_->setObjectName("localBackupBeforeChanges");options->addRow(localized("BackupPlan","Snapshot before major changes"),option_);
        retain_=new CompactSpinBox;retain_->setObjectName("localBackupRetain");retain_->setRange(1,30);retain_->setButtonSymbols(QAbstractSpinBox::NoButtons);UiText::set(retain_,"suffix",localized("BackupPlan"," copies"));retain_->setFixedWidth(UiTheme::SettingFieldWidth);
        options->addField(localized("BackupPlan","Keep latest"),retain_,FieldWidth::Short);
        field("password",localized("BackupPlan","Backup password"),"localBackupPassword",true);field("confirm",localized("BackupPlan","Confirm backup password"),"localBackupConfirm",true);
    }
    clear_=WindowParts::button(remote?localized("BackupPlan","Disable and clear credentials"):localized("BackupPlan","Disable and clear password"));clear_->setObjectName(remote?"clearRemoteBackupSettings":"clearLocalBackupSettings");details_->body()->addWidget(clear_,0,Qt::AlignLeft);
    auto* tools=new QHBoxLayout;tools->setSpacing(UiTheme::Spacing2);run_=WindowParts::button(localized("BackupPlan","Back up now"));run_->setObjectName(remote?"uploadRemoteBackup":"runLocalBackup");history_=WindowParts::button(remote?localized("BackupPlan","Remote history"):localized("BackupPlan","Snapshot history"));history_->setObjectName(remote?"remoteBackupHistory":"localBackupHistory");tools->addWidget(run_);tools->addWidget(history_);tools->addStretch();layout->addLayout(tools);
    hint_=new QLabel;hint_->setObjectName(remote?"remoteBackupPlanHint":"localBackupPlanHint");hint_->setTextFormat(Qt::PlainText);hint_->setWordWrap(true);UiTheme::applyTextRole(hint_,UiTheme::TextRole::Caption);layout->addWidget(hint_);
    actions_=new TaskFooter;save_=actions_->addButton(QString(),QDialogButtonBox::AcceptRole);UiText::set(save_,"text",localized("BackupPlan","Apply plan"));save_->setProperty("primary",true);save_->setObjectName(remote?"saveRemoteBackupSettings":"saveLocalBackupSettings");discard_=actions_->addButton(QString(),QDialogButtonBox::ResetRole);discard_->setObjectName("discardBackupPlan");layout->addWidget(actions_);
    connect(save_,&QPushButton::clicked,this,[this]{submit(draft());});
    connect(discard_,&QPushButton::clicked,this,[this]{if(saving_)return;loadSaved();UiText::set(hint_,"text",LocalizedText{});refresh();});
    connect(clear_,&QPushButton::clicked,this,[this]{if(QMessageBox::question(this,localized("BackupPlan","Clear backup protection").render(),localized("BackupPlan","Stop this plan and clear its saved credentials? Existing snapshots stay available and still require the original backup password.").render(),QMessageBox::Yes|QMessageBox::No,QMessageBox::No)==QMessageBox::Yes)submit({});});
    connect(run_,&QPushButton::clicked,this,[this]{if(kind_==Kind::Local)controller_->startLocalBackup();else controller_->startRemoteBackup();});
    connect(history_,&QPushButton::clicked,this,&BackupPlanEditor::historyRequested);
    connect(enabled_,&QCheckBox::toggled,this,[this]{refresh();});connect(option_,&QCheckBox::toggled,this,[this]{refresh();});connect(hours_,&QSpinBox::valueChanged,this,[this]{refresh();});
    if(retain_)connect(retain_,&QSpinBox::valueChanged,this,[this]{refresh();});if(route_)connect(route_,&QComboBox::currentIndexChanged,this,[this]{refresh();});
    connect(controller_,&AppController::stateChanged,this,[this]{if(!saving_&&!loading_&&!hasChanges()&&current()!=saved_)loadSaved();refresh();});
    connect(controller_,&AppController::remoteBackupChanged,this,[this]{refresh();});
    connect(controller_,&AppController::operationFinished,this,[this](bool ok,const QString& message,OperationId id){
        if(!claim_.onFinished(ok,message,id)||!saving_)return;saving_=false;
        if(ok&&property("confirmationWindow").toBool()){loadSaved();accept();return;}
        if(ok){loadSaved();UiText::set(hint_,"text",LocalizedText{});}else UiText::set(hint_,"text",LocalizedText::literal(message));refresh();
    });
    connect(details_,&SettingsDisclosure::expandedChanged,this,[this]{refresh();});
    DialogDraftGuard::protect(this,[this]{return hasChanges();},[this]{return saving_;});auto* language=new TranslationScope(this);language->bind(this,[this]{if(route_){const QSignalBlocker blocker(route_);route_->setItemText(0,localized("BackupPlan","Direct").render());route_->setItemText(1,localized("BackupPlan","Through current core").render());}refresh();});loadSaved();refresh();
}
void BackupPlanEditor::useConfirmationWindow(){
    setProperty("confirmationWindow",true);setProperty("inlineOptions",false);
    findChild<QLabel*>("backupPlanCaption")->hide();
    UiText::set(save_,"text",localized("BackupPlan","Confirm and apply"));discard_->hide();
    auto* cancel=actions_->addButton(QDialogButtonBox::Cancel);UiText::set(cancel,"text",localized("BackupPlan","Cancel"));connect(cancel,&QPushButton::clicked,this,&QDialog::reject);
    setTaskWindowKind(TaskWindowKind::Selection);
    auto* root=qobject_cast<QVBoxLayout*>(layout());
    auto* general=new TaskSection(localized("BackupPlan","Backup plan"));auto* options=new TaskSection(kind_==Kind::Remote?localized("BackupPlan","Connection and protection"):localized("BackupPlan","Protection"));
    // Confirmation tasks expose the whole object; the directory disclosure does not enter this surface.
    while(auto* item=root->takeAt(0)){
        if(auto* widget=item->widget()){if(widget!=actions_&&widget!=details_&&widget!=hint_)general->body()->addWidget(widget);delete item;}
        else if(auto* child=item->layout()){child->setParent(nullptr);general->body()->addLayout(child);}else general->body()->addItem(item);
    }
    while(auto* item=details_->body()->takeAt(0)){
        if(auto* widget=item->widget()){options->body()->addWidget(widget);delete item;}
        else if(auto* child=item->layout()){child->setParent(nullptr);options->body()->addLayout(child);}else options->body()->addItem(item);
    }
    delete details_;details_=nullptr;
    root->addWidget(new TaskColumns(general,options));root->addWidget(hint_);root->addWidget(actions_);
    TaskScrolling::declareEditorOwnsScrolling(this);refresh();
}
bool BackupPlanEditor::hasChanges()const{return draft()!=displayed_||text_.value("confirm")->text()!=text_.value(kind_==Kind::Local?"password":"backup_password")->text();}
BackupPlanValue BackupPlanEditor::current()const{return BackupPlanValue::fromJson(kind_,kind_==Kind::Local?controller_->settings().localBackup:controller_->settings().remoteBackup);}
BackupPlanValue BackupPlanEditor::draft()const {
    BackupPlanValue value;value.kind=kind_;value.configured=true;value.enabled=enabled_->isChecked();value.intervalHours=hours_->value();
    value.backupPassword=text_.value(kind_==Kind::Local?"password":"backup_password")->text();
    if(kind_==Kind::Local){value.retain=retain_->value();value.beforeChanges=option_->isChecked();}
    else{value.url=text_.value("url")->text().trimmed();value.username=text_.value("username")->text();value.accountPassword=text_.value("password")->text();value.route=route_->currentData().toString();value.allowPrivate=option_->isChecked();}
    return value;
}
void BackupPlanEditor::loadSaved() {
    loading_=true;saved_=current();enabled_->setChecked(saved_.enabled);hours_->setValue(saved_.intervalHours);
    const auto passwordKey=kind_==Kind::Local?QString("password"):QString("backup_password");
    text_.value(passwordKey)->setText(saved_.backupPassword);text_.value("confirm")->setText(saved_.backupPassword);
    if(kind_==Kind::Local){option_->setChecked(saved_.beforeChanges);retain_->setValue(saved_.retain);}
    else{text_.value("url")->setText(saved_.url);text_.value("username")->setText(saved_.username);text_.value("password")->setText(saved_.accountPassword);option_->setChecked(saved_.allowPrivate);route_->setCurrentIndex(route_->findData(saved_.route));}
    displayed_=draft();loading_=false;
}
void BackupPlanEditor::submit(const BackupPlanValue& value) {
    saving_=true;claim_.arm(kind_==Kind::Local?OperationId::LocalBackupConfig:OperationId::RemoteBackupConfig,this);refresh();
    if(kind_==Kind::Local)controller_->updateLocalBackupConfig(value.toJson(),saved_.toJson());else controller_->updateRemoteBackupConfig(value.toJson(),saved_.toJson());
}
void BackupPlanEditor::refresh() {
    if(loading_)return;const auto value=draft();const bool dirty=hasChanges(),stale=!saving_&&current()!=saved_;
    const auto checked=kind_==Kind::Local?validateLocalBackup(value.toJson()):validateRemoteBackup(value.toJson());
    const bool match=text_.value("confirm")->text()==text_.value(kind_==Kind::Local?"password":"backup_password")->text();
    const bool available=!saving_&&!controller_->state().busy&&!controller_->state().exiting&&!controller_->state().readOnly;
    enabled_->setEnabled(available);hours_->setEnabled(available);option_->setEnabled(available);for(auto* edit:text_)edit->setEnabled(available);
    if(retain_)retain_->setEnabled(available);if(route_)route_->setEnabled(available);
    save_->setEnabled(available&&dirty&&!stale&&checked.ok&&match);discard_->setEnabled(available);
    UiText::set(discard_,"text",stale?localized("BackupPlan","Load current values"):localized("BackupPlan","Discard changes"));discard_->setVisible(stale||!property("confirmationWindow").toBool());clear_->setEnabled(available&&saved_.configured);clear_->setVisible(!property("confirmationWindow").toBool()||saved_.configured);run_->setVisible(!property("confirmationWindow").toBool());history_->setVisible(!property("confirmationWindow").toBool());run_->setEnabled(available&&!dirty&&!stale&&saved_.configured);history_->setEnabled(!saving_&&!controller_->state().exiting);
    if(stale)UiText::set(hint_,"text",localized("BackupPlan","The plan changed. Discard this draft to edit its current values."));
    else if(dirty&&hint_->text().isEmpty()&&(!checked.ok||!match))UiText::set(hint_,"text",!match?localized("BackupPlan","The backup passwords must match"):checked.errorMessage());
    hint_->setVisible(!hint_->text().isEmpty());actions_->setVisible(property("confirmationWindow").toBool()||dirty||stale||saving_||!hint_->text().isEmpty());
    const auto stamp=current().lastSuccessUtc;last_->setVisible(!property("confirmationWindow").toBool()&&(!stamp.isEmpty()||saved_.configured));UiText::set(last_,"text",stamp.isEmpty()?localized("BackupPlan","No successful backup yet"):localized("BackupPlan","Last success: %1").arg(QDateTime::fromString(stamp,Qt::ISODate).toLocalTime().toString("MM-dd HH:mm")));
    if(details_)details_->setSummary(details_->isExpanded()?QString():dirty?localized("BackupPlan","Unsaved").render():!saved_.configured?localized("BackupPlan","Not configured").render():localized("BackupPlan","Configured").render());
}
}
