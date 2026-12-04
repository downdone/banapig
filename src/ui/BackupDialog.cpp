// CONTRACT owner=ui layer=ui
// invariant: restore applies only the explicit validated preview and selected import scope
// forbidden: writing archives directly or exporting credentials through feedback
// lifecycle: draft guard retains input; Controller owns asynchronous backup and restore
// tests: backup_tests, remote_backup_tests
// spec: docs/architecture.md
#include "WindowUiFactories.h"
#include "app/AppController.h"
#include "DialogDraftGuard.h"
#include "BackupDialog.h"
#include "FormLayout.h"
#include "TaskFooter.h"
#include "TaskSection.h"
#include "TaskColumns.h"
#include "profile/BackupArchive.h"
#include "ElidedLabel.h"
#include <QListWidget>
#include <QSignalBlocker>
#include <QScrollArea>
#include <QCheckBox>
#include <QDateTime>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QFrame>
#include <QFormLayout>
#include <QJsonArray>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QVBoxLayout>
#include <QTimer>

namespace banapig {
BackupDialog::BackupDialog(AppController* controller, bool restore, QWidget* parent) : TaskDialog(parent), controller_(controller), restore_(restore) {
    setAttribute(Qt::WA_DeleteOnClose); setObjectName("backupDialog"); setWindowTitle(restore ? "恢复本地备份" : "创建本地备份"); // 备份窗自管滚动：唯一的滚动源是 backupScroll，任务工作区不再外包 taskScroll。
    if(restore)setTaskWindowKind(TaskWindowKind::Selection);
    TaskScrolling::declareEditorOwnsScrolling(this);
    auto* outer=new QVBoxLayout(this); WindowParts::dialogInsets(outer);  auto* scroll=new QScrollArea; scroll->setObjectName("backupScroll"); scroll->setWidgetResizable(true); scroll->setFrameShape(QFrame::NoFrame); scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff); auto* body=new QWidget;
    auto* bodyLayout=new QVBoxLayout(body);
    bodyLayout->setContentsMargins(0,0,0,0);
    bodyLayout->setSizeConstraint(QLayout::SetMinimumSize);
    auto* panel=new TaskSection;
    panel->setProperty("backupForm",true);
    if(!restore)panel->setMaximumWidth(UiTheme::TaskFormMaxWidth);
    auto* layout=panel->body();
    layout->setSpacing(UiTheme::InlineGap2);
    auto* selectionPanel=new TaskSection;
    selectionPanel_=selectionPanel;selectionPanel->setObjectName("backupSelectionSection");
    auto* selectionLayout=selectionPanel->body();selectionLayout->setSpacing(UiTheme::Spacing2);
    columns_=new TaskColumns(panel,selectionPanel);bodyLayout->addWidget(columns_);
    selectionPanel->hide();bodyLayout->addStretch(1);
    scroll->setWidget(body);
    scroll->setSizePolicy(QSizePolicy::Preferred,QSizePolicy::Preferred);
    outer->addWidget(scroll,1);
    auto* description = new QLabel(restore ? "恢复为新订阅，保留现有数据。" : "使用密码加密保存所选内容。"); description->setWordWrap(true); description->setProperty("secondary",true); layout->addWidget(description);
    auto* form = new FormLayout; auto* source = new QWidget; auto* sourceRow = new QHBoxLayout(source); sourceRow->setContentsMargins(0,0,0,0); path_ = new QLineEdit; path_->setObjectName("backupPath"); sourceRow->addWidget(path_,1); auto* browse = WindowParts::button("浏览…"); sourceRow->addWidget(browse); form->addRow("备份文件", source);
    password_ = new QLineEdit; password_->setObjectName("backupPassword"); password_->setEchoMode(QLineEdit::Password); password_->setMaxLength(1024); password_->setPlaceholderText("至少 8 个字符"); form->addField("备份密码", password_);
    confirm_ = new QLineEdit(this); confirm_->setObjectName("backupPasswordConfirm"); confirm_->setEchoMode(QLineEdit::Password); confirm_->setMaxLength(1024); if (!restore) form->addField("确认密码", confirm_); else confirm_->hide(); layout->addLayout(form);
    profiles_ = new QCheckBox("包含订阅、节点机密与自定义规则"); profiles_->setObjectName("backupIncludeProfiles"); profiles_->setChecked(true); profiles_->setVisible(!restore); layout->addWidget(profiles_);
    settings_ = new QCheckBox("同时恢复界面与本地偏好"); settings_->setObjectName("backupRestoreSettings"); settings_->setChecked(true); settings_->setVisible(restore); selectionLayout->addWidget(settings_);
    hint_ = new ElidedLabel(restore ? "" : "请妥善保存密码；无法找回备份密码。"); hint_->setObjectName("backupHint"); hint_->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred); hint_->setMinimumHeight(hint_->fontMetrics().height()+6); hint_->setProperty("secondary",true); layout->addWidget(hint_);
    contents_ = new QLabel; contents_->setObjectName("backupContents"); contents_->setTextFormat(Qt::PlainText); contents_->setWordWrap(true); contents_->setProperty("secondary",true); contents_->setVisible(restore); selectionLayout->insertWidget(0,contents_);
    // Only the current stage is presented; preview and commit never compete as two primary actions.
    emptyState_=new QLabel("待预览");
    emptyState_->setObjectName("backupEmptyState"); emptyState_->setTextFormat(Qt::PlainText); emptyState_->setWordWrap(true); emptyState_->setProperty("secondary",true);
    emptyState_->setVisible(restore); layout->addWidget(emptyState_);
    auto* selectionTools=new QWidget; auto* toolRow=new QHBoxLayout(selectionTools); toolRow->setContentsMargins(0,0,0,0); toolRow->addWidget(new QLabel("选择新增订阅")); toolRow->addStretch(); selectAll_ = WindowParts::button("全选"); selectAll_->setAutoDefault(false); selectNone_ = WindowParts::button("清空"); selectNone_->setAutoDefault(false); toolRow->addWidget(selectAll_); toolRow->addWidget(selectNone_); selectionTools->hide(); selectionLayout->addWidget(selectionTools);
    selection_=new QListWidget; selection_->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel); selection_->setUniformItemSizes(false); selection_->setObjectName("backupSelection"); selection_->setAccessibleName("选择恢复的订阅及新增名称"); selection_->setMinimumHeight(UiTheme::RowStandard*2); selection_->setWordWrap(true); selection_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff); selection_->setVisible(restore); selectionLayout->addWidget(selection_);
    connect(selection_,&QListWidget::itemChanged,this,[this] { updateActions(); }); connect(settings_,&QCheckBox::toggled,this,[this] { updateActions(); });
    const auto checkAll=[this](Qt::CheckState state) { const QSignalBlocker blocker(selection_); for (int i=0;i<selection_->count();++i) selection_->item(i)->setCheckState(state); updateActions(); }; connect(selectAll_,&QPushButton::clicked,this,[checkAll] { checkAll(Qt::Checked); }); connect(selectNone_,&QPushButton::clicked,this,[checkAll] { checkAll(Qt::Unchecked); });
    auto* actions = new TaskFooter(QDialogButtonBox::Cancel); actions->button(QDialogButtonBox::Cancel)->setText("取消"); preview_ = actions->addButton("预览校验", QDialogButtonBox::ActionRole); preview_->setObjectName("previewBackup"); preview_->setVisible(restore); submit_ = actions->addButton(restore ? "恢复备份" : "创建备份", QDialogButtonBox::ActionRole); submit_->setObjectName("submitBackup"); static_cast<TaskFooter*>(actions)->setPrimaryAction(submit_);
    auto* footer=new QWidget;
    if(!restore)footer->setMaximumWidth(UiTheme::TaskFormMaxWidth);
    auto* footerLayout=new QHBoxLayout(footer);
    footerLayout->setContentsMargins(0,0,0,0);
    footerLayout->setProperty("backupActionRow",true);
    footerLayout->addWidget(actions);
    auto* footerRow=new QHBoxLayout;
    footerRow->addWidget(footer,1);
    footerRow->addStretch(0);
    outer->addLayout(footerRow);
    outer->addStretch(0);
    connect(actions, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(browse, &QPushButton::clicked, this, [this] { const auto path = restore_ ? QFileDialog::getOpenFileName(this,"选择备份",{},"Banapig 备份 (*.banapigbackup)") : QFileDialog::getSaveFileName(this,"保存备份","Banapig-"+QDateTime::currentDateTime().toString("yyyyMMdd-HHmmss")+".banapigbackup","Banapig 备份 (*.banapigbackup)"); if (!path.isEmpty()) path_->setText(path); });
    for (auto* field : {path_,password_,confirm_}) connect(field,&QLineEdit::textChanged,this,[this] {
        digest_.clear(); contents_->clear(); previewNames_.clear(); selection_->clear();
        if (restore_) hint_->clear();
        updateActions();
    });
    connect(controller_,&AppController::stateChanged,this,[this] { updateActions(); });
    connect(this,&QDialog::finished,this,[this] { claim_.disarm(); });
    connect(preview_,&QPushButton::clicked,this,[this] {
        previewing_ = true; updateActions(); const QPointer<BackupDialog> guard(this);
        controller_->previewBackup(path_->text(),password_->text(),[guard](Result result) {
            if (!guard) return; guard->previewing_ = false;
            if (!result.ok) guard->hint_->setText(result.error);
            else { guard->digest_ = result.data.value("sha256").toString(); QStringList names; for (const auto& name : result.data.value("profiles").toArray()) names.append(name.toString()); const auto stamp=result.data.value("created_utc").toString(); const auto date=QDateTime::fromString(stamp,Qt::ISODate); guard->contents_->setText(QString("创建时间：%1\n备份订阅：%2").arg(date.isValid()?date.toLocalTime().toString("yyyy-MM-dd HH:mm"):QString("未知")).arg(names.size())); guard->contents_->setToolTip(stamp); guard->previewNames_=names; { const QSignalBlocker blocker(guard->selection_); guard->selection_->clear(); for (const auto& name:names) { auto* item=new QListWidgetItem(name,guard->selection_); item->setFlags(item->flags()|Qt::ItemIsUserCheckable); item->setCheckState(Qt::Checked); } } guard->hint_->clear(); }
            guard->updateActions();
        });
    });
    connect(submit_,&QPushButton::clicked,this,[this] {
        if (!restore_ && QFileInfo::exists(path_->text()) && QMessageBox::question(this,"覆盖备份","替换现有备份文件？",QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes) return;
        if(restore_&&(controller_->state().core!=CoreState::Stopped||controller_->state().proxy==ProxyState::Owned)&&QMessageBox::question(this,"确认恢复","恢复将停止本程序的代理连接，并将所选内容恢复为新订阅。现有订阅保留。继续？",QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes)return;
        submitted_ = true; claim_.arm(restore_?OperationId::Restore:OperationId::BackupExport,this); updateActions();
        if (restore_) { QJsonArray selected; for (int i=0;i<selection_->count();++i) if (selection_->item(i)->checkState()==Qt::Checked) selected.append(i); controller_->restoreBackup(path_->text(),password_->text(),digest_,settings_->isChecked(),selected); } else controller_->exportBackup(path_->text(),password_->text(),profiles_->isChecked());
    });
    connect(controller_,&AppController::operationFinished,this,[this](bool ok,const QString& message,OperationId id) {
        if (!claim_.onFinished(ok,message,id)) return;
        if (controller_->state().busy) return;
        if (!submitted_) return;
        submitted_=false;
        if (ok) { password_->clear(); confirm_->clear(); accept(); }
        else { hint_->setText(message); updateActions(); }
    });
    updateActions();
    connect(columns_,&TaskColumns::columnsChanged,this,&BackupDialog::updateActions);
    selection_->installEventFilter(this);
    DialogDraftGuard::protect(this,[this] { return !path_->text().isEmpty()||!password_->text().isEmpty()||!confirm_->text().isEmpty(); },[this] { return submitted_||previewing_; });
}
void BackupDialog::setBackupPath(const QString& path) { path_->setText(path); }
bool BackupDialog::eventFilter(QObject* watched,QEvent* event){
    if(watched==selection_&&(event->type()==QEvent::Resize||event->type()==QEvent::FontChange)&&!selectionSizingPending_){
        selectionSizingPending_=true;QTimer::singleShot(0,this,[this]{selectionSizingPending_=false;updateActions();});
    }
    return TaskDialog::eventFilter(watched,event);
}
void BackupDialog::updateActions() {
    hint_->setVisible(!hint_->text().isEmpty());
    const auto& state=controller_->state();
    const bool available = !state.busy && !state.exiting && !previewing_ && !submitted_;
    const bool stopped=state.core==CoreState::Stopped&&state.proxy!=ProxyState::Owned;
    const bool previewed=restore_&&!digest_.isEmpty();
    if (restore_) {
        selectionPanel_->setVisible(previewed);
        contents_->setVisible(previewed);
        emptyState_->setVisible(!previewed);
        settings_->setVisible(previewed);
        selectAll_->parentWidget()->setVisible(previewed&&!previewNames_.isEmpty());
        selection_->setVisible(previewed&&!previewNames_.isEmpty());
    }
    QStringList chosen; for (int i=0;i<selection_->count();++i) if (selection_->item(i)->checkState()==Qt::Checked) chosen.append(previewNames_.value(i)); const auto targets=restoreProfileNames(chosen,controller_->profiles()); int target=0; { const QSignalBlocker blocker(selection_); for (int i=0;i<selection_->count();++i) { auto* item=selection_->item(i); const auto name=previewNames_.value(i); const auto text=item->checkState()==Qt::Checked?name+" → "+targets.value(target++):name+"（不恢复）"; item->setText(text); item->setToolTip(text); } }
    selection_->setEnabled(available); settings_->setEnabled(available); profiles_->setEnabled(available); selectAll_->setEnabled(available&&!previewNames_.isEmpty()); selectNone_->setEnabled(available&&!previewNames_.isEmpty());
    // Small selections must be visible together; only a genuinely long collection needs list scrolling.
    const int rowHeight=qMax(UiTheme::RowStandard,selection_->fontMetrics().height()+UiTheme::Spacing2);
    const int rows=qBound(2,selection_->count(),columns_->sideBySide()?design::ShadowrocketStyle::taskSelectionVisibleRows:2);
    int selectionHeight=selection_->frameWidth()*2;
    for(int row=0;row<rows;++row)selectionHeight+=qMax(rowHeight,selection_->sizeHintForRow(row));
    selection_->setFixedHeight(selectionHeight);
    const bool valid = !path_->text().isEmpty() && password_->text().size() >= 8;
    preview_->setVisible(restore_&&!previewed);submit_->setVisible(!restore_||previewed);
    if(auto* box=qobject_cast<QDialogButtonBox*>(submit_->parentWidget()))if(auto* footer=dynamic_cast<TaskFooter*>(box))footer->setPrimaryAction(restore_&&!previewed?preview_:submit_);
    preview_->setEnabled(available && valid);
    submit_->setEnabled(available && valid && !state.readOnly && (restore_ ? !digest_.isEmpty()&&(!chosen.isEmpty()||settings_->isChecked()) : password_->text() == confirm_->text()));
    submit_->setText(previewed?QString("恢复 %1 项").arg(chosen.size()+(settings_->isChecked()?1:0)):
                     restore_?QString("恢复备份"):QString("创建备份"));
    submit_->setToolTip(restore_&&!stopped?"确认后安全停止本程序连接并恢复；取消保留当前连接和选择。":QString());
    for (auto* field : {path_,password_,confirm_}) field->setEnabled(available);
}
}
