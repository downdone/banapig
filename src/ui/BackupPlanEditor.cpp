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
    setWindowTitle(remote?"WebDAV备份计划":"本地备份计划");
    setObjectName(remote?"remoteBackupPlan":"localBackupPlan");setProperty("inlineOptions",true);
    auto* layout=new QVBoxLayout(this);WindowParts::dialogInsets(layout);layout->setSpacing(UiTheme::Spacing2);
    auto* title=new QLabel(remote?"WebDAV":"本地快照");title->setObjectName("backupPlanCaption");UiTheme::applyTextRole(title,UiTheme::TextRole::Caption);title->setProperty("secondary",true);layout->addWidget(title);
    auto* general=new FormLayout;layout->addLayout(general);
    enabled_=new WindowParts::ProxySwitch;enabled_->setObjectName(remote?"remoteBackupEnabled":"localBackupEnabled");
    general->addRow("定时备份",enabled_);
    hours_=new CompactSpinBox;hours_->setRange(1,168);hours_->setButtonSymbols(QAbstractSpinBox::NoButtons);hours_->setSuffix(" 小时");hours_->setObjectName(remote?"remoteBackupHours":"localBackupHours");hours_->setFixedWidth(UiTheme::SettingFieldWidth);
    general->addField("备份周期",hours_,FieldWidth::Short);
    last_=new QLabel;last_->setTextFormat(Qt::PlainText);last_->setWordWrap(true);last_->setProperty("secondary",true);UiTheme::applyTextRole(last_,UiTheme::TextRole::Caption);layout->addWidget(last_);
    details_=new SettingsDisclosure(remote?"连接与保护":"保护参数",UiIcons::Glyph::Settings);layout->addWidget(details_);
    auto* options=new FormLayout;details_->body()->addLayout(options);
    const auto field=[this,options](const QString& key,const QString& title,const QString& object,bool password=false) {
        auto* edit=new QLineEdit;edit->setObjectName(object);edit->setAccessibleName(title);edit->setMaxLength(1024);if(password)edit->setEchoMode(QLineEdit::Password);
        text_.insert(key,edit);options->addField(title,edit);
        connect(edit,&QLineEdit::textChanged,this,[this]{if(!loading_)hint_->clear();refresh();});return edit;
    };
    option_=new WindowParts::ProxySwitch;
    if(remote) {
        field("url","HTTPS目录","webDavUrl");field("username","账户","webDavUser");field("password","账户密码","webDavPassword",true);
        field("backup_password","备份密码","remoteBackupPassword",true);field("confirm","确认备份密码","remoteBackupConfirm",true);
        route_=new CompactComboBox;route_->setObjectName("webDavRoute");route_->addItem("直连","direct");route_->addItem("经当前内核","core");route_->setMinimumWidth(UiTheme::SettingFieldWidth);
        options->addField("传输路径",route_,FieldWidth::Medium);option_->setObjectName("webDavPrivate");
        options->addRow("本地网络服务器",option_);option_->setToolTip("允许本地网络服务器，仍须有效HTTPS证书");
    } else {
        option_->setObjectName("localBackupBeforeChanges");options->addRow("重大变更前快照",option_);
        retain_=new CompactSpinBox;retain_->setObjectName("localBackupRetain");retain_->setRange(1,30);retain_->setButtonSymbols(QAbstractSpinBox::NoButtons);retain_->setSuffix(" 份");retain_->setFixedWidth(UiTheme::SettingFieldWidth);
        options->addField("保留最近",retain_,FieldWidth::Short);
        field("password","备份密码","localBackupPassword",true);field("confirm","确认备份密码","localBackupConfirm",true);
    }
    clear_=WindowParts::button(remote?"停用并清除凭据":"停用并清除密码");clear_->setObjectName(remote?"clearRemoteBackupSettings":"clearLocalBackupSettings");details_->body()->addWidget(clear_,0,Qt::AlignLeft);
    auto* tools=new QHBoxLayout;tools->setSpacing(UiTheme::Spacing2);run_=WindowParts::button("立即备份");run_->setObjectName(remote?"uploadRemoteBackup":"runLocalBackup");history_=WindowParts::button(remote?"远端历史":"快照历史");history_->setObjectName(remote?"remoteBackupHistory":"localBackupHistory");tools->addWidget(run_);tools->addWidget(history_);tools->addStretch();layout->addLayout(tools);
    hint_=new QLabel;hint_->setObjectName(remote?"remoteBackupPlanHint":"localBackupPlanHint");hint_->setTextFormat(Qt::PlainText);hint_->setWordWrap(true);UiTheme::applyTextRole(hint_,UiTheme::TextRole::Caption);layout->addWidget(hint_);
    actions_=new TaskFooter;save_=actions_->addButton("应用计划",QDialogButtonBox::AcceptRole);save_->setProperty("primary",true);save_->setObjectName(remote?"saveRemoteBackupSettings":"saveLocalBackupSettings");discard_=actions_->addButton("放弃修改",QDialogButtonBox::ResetRole);discard_->setObjectName("discardBackupPlan");layout->addWidget(actions_);
    connect(save_,&QPushButton::clicked,this,[this]{submit(draft());});
    connect(discard_,&QPushButton::clicked,this,[this]{if(saving_)return;loadSaved();hint_->clear();refresh();});
    connect(clear_,&QPushButton::clicked,this,[this]{if(QMessageBox::question(this,"清除备份保护","停止本计划并清除本机保存的凭据？已有快照保留，恢复仍需原备份密码。",QMessageBox::Yes|QMessageBox::No,QMessageBox::No)==QMessageBox::Yes)submit({});});
    connect(run_,&QPushButton::clicked,this,[this]{if(kind_==Kind::Local)controller_->startLocalBackup();else controller_->startRemoteBackup();});
    connect(history_,&QPushButton::clicked,this,&BackupPlanEditor::historyRequested);
    connect(enabled_,&QCheckBox::toggled,this,[this]{refresh();});connect(option_,&QCheckBox::toggled,this,[this]{refresh();});connect(hours_,&QSpinBox::valueChanged,this,[this]{refresh();});
    if(retain_)connect(retain_,&QSpinBox::valueChanged,this,[this]{refresh();});if(route_)connect(route_,&QComboBox::currentIndexChanged,this,[this]{refresh();});
    connect(controller_,&AppController::stateChanged,this,[this]{if(!saving_&&!loading_&&!hasChanges()&&current()!=saved_)loadSaved();refresh();});
    connect(controller_,&AppController::remoteBackupChanged,this,[this]{refresh();});
    connect(controller_,&AppController::operationFinished,this,[this](bool ok,const QString& message,OperationId id){
        if(!claim_.onFinished(ok,message,id)||!saving_)return;saving_=false;
        if(ok&&property("confirmationWindow").toBool()){loadSaved();accept();return;}
        if(ok){loadSaved();hint_->clear();}else hint_->setText(message);refresh();
    });
    connect(details_,&SettingsDisclosure::expandedChanged,this,[this]{refresh();});
    DialogDraftGuard::protect(this,[this]{return hasChanges();},[this]{return saving_;});loadSaved();refresh();
}
void BackupPlanEditor::useConfirmationWindow(){
    setProperty("confirmationWindow",true);setProperty("inlineOptions",false);
    findChild<QLabel*>("backupPlanCaption")->hide();
    save_->setText("确认并生效");discard_->hide();
    auto* cancel=actions_->addButton(QDialogButtonBox::Cancel);cancel->setText("取消");connect(cancel,&QPushButton::clicked,this,&QDialog::reject);
    setTaskWindowKind(TaskWindowKind::Selection);
    auto* root=qobject_cast<QVBoxLayout*>(layout());
    auto* general=new TaskSection("备份计划");auto* options=new TaskSection(kind_==Kind::Remote?"连接与保护":"保护参数");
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
    discard_->setText(stale?"载入新值":"放弃修改");discard_->setVisible(stale||!property("confirmationWindow").toBool());clear_->setEnabled(available&&saved_.configured);clear_->setVisible(!property("confirmationWindow").toBool()||saved_.configured);run_->setVisible(!property("confirmationWindow").toBool());history_->setVisible(!property("confirmationWindow").toBool());run_->setEnabled(available&&!dirty&&!stale&&saved_.configured);history_->setEnabled(!saving_&&!controller_->state().exiting);
    if(stale)hint_->setText("计划已更新；放弃本区修改后可编辑新值");
    else if(dirty&&hint_->text().isEmpty()&&(!checked.ok||!match))hint_->setText(!match?"两次备份密码须一致":checked.error);
    hint_->setVisible(!hint_->text().isEmpty());actions_->setVisible(property("confirmationWindow").toBool()||dirty||stale||saving_||!hint_->text().isEmpty());
    const auto stamp=current().lastSuccessUtc;last_->setVisible(!property("confirmationWindow").toBool()&&(!stamp.isEmpty()||saved_.configured));last_->setText(stamp.isEmpty()?"尚无成功备份":"最近成功："+QDateTime::fromString(stamp,Qt::ISODate).toLocalTime().toString("MM-dd HH:mm"));
    if(details_)details_->setSummary(details_->isExpanded()?QString():dirty?QString("未保存"):!saved_.configured?QString("未配置"):QString("已配置"));
}
}
