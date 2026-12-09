#include "UiText.h"
#include "common/TranslationScope.h"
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
    setAttribute(Qt::WA_DeleteOnClose); setObjectName("backupDialog"); UiText::set(this,"windowTitle",restore ? localized("Backup","Restore local backup") : localized("Backup","Create local backup")); // 备份窗自管滚动：唯一的滚动源是 backupScroll，任务工作区不再外包 taskScroll。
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
    auto* description = UiText::label(restore ? localized("Backup","Restore as new subscriptions and keep existing data.") : localized("Backup","Encrypt the selected content with a password.")); description->setWordWrap(true); description->setProperty("secondary",true); layout->addWidget(description);
    auto* form = new FormLayout; auto* source = new QWidget; auto* sourceRow = new QHBoxLayout(source); sourceRow->setContentsMargins(0,0,0,0); path_ = new QLineEdit; path_->setObjectName("backupPath"); sourceRow->addWidget(path_,1); auto* browse = WindowParts::button(localized("Backup","Browse…")); sourceRow->addWidget(browse); form->addRow(localized("Backup","Backup file"), source);
    password_ = new QLineEdit; password_->setObjectName("backupPassword"); password_->setEchoMode(QLineEdit::Password); password_->setMaxLength(1024); UiText::set(password_,"placeholderText",localized("Backup","At least 8 characters")); form->addField(localized("Backup","Backup password"), password_);
    confirm_ = new QLineEdit(this); confirm_->setObjectName("backupPasswordConfirm"); confirm_->setEchoMode(QLineEdit::Password); confirm_->setMaxLength(1024); if (!restore) form->addField(localized("Backup","Confirm password"), confirm_); else confirm_->hide(); layout->addLayout(form);
    profiles_ = new QCheckBox;UiText::set(profiles_,"text",localized("Backup","Include subscriptions, node secrets and custom rules")); profiles_->setObjectName("backupIncludeProfiles"); profiles_->setChecked(true); profiles_->setVisible(!restore); layout->addWidget(profiles_);
    settings_ = new QCheckBox;UiText::set(settings_,"text",localized("Backup","Also restore appearance and local preferences")); settings_->setObjectName("backupRestoreSettings"); settings_->setChecked(true); settings_->setVisible(restore); selectionLayout->addWidget(settings_);
    hint_ = new ElidedLabel; UiText::set(hint_,"text",restore?LocalizedText{}:localized("Backup","Keep the password safe; it cannot be recovered.")); hint_->setObjectName("backupHint"); hint_->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred); hint_->setMinimumHeight(hint_->fontMetrics().height()+6); hint_->setProperty("secondary",true); layout->addWidget(hint_);
    contents_ = new QLabel; contents_->setObjectName("backupContents"); contents_->setTextFormat(Qt::PlainText); contents_->setWordWrap(true); contents_->setProperty("secondary",true); contents_->setVisible(restore); selectionLayout->insertWidget(0,contents_);
    // Only the current stage is presented; preview and commit never compete as two primary actions.
    emptyState_=UiText::label(localized("Backup","Preview required"));
    emptyState_->setObjectName("backupEmptyState"); emptyState_->setTextFormat(Qt::PlainText); emptyState_->setWordWrap(true); emptyState_->setProperty("secondary",true);
    emptyState_->setVisible(restore); layout->addWidget(emptyState_);
    auto* selectionTools=new QWidget; auto* toolRow=new QHBoxLayout(selectionTools); toolRow->setContentsMargins(0,0,0,0); toolRow->addWidget(UiText::label(localized("Backup","Choose subscriptions to add"))); toolRow->addStretch(); selectAll_ = WindowParts::button(localized("Backup","Select all")); selectAll_->setAutoDefault(false); selectNone_ = WindowParts::button(localized("Backup","Clear")); selectNone_->setAutoDefault(false); toolRow->addWidget(selectAll_); toolRow->addWidget(selectNone_); selectionTools->hide(); selectionLayout->addWidget(selectionTools);
    selection_=new QListWidget; selection_->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel); selection_->setUniformItemSizes(false); selection_->setObjectName("backupSelection"); UiText::set(selection_,"accessibleName",localized("Backup","Choose subscriptions to restore and their new names")); selection_->setMinimumHeight(UiTheme::RowStandard*2); selection_->setWordWrap(true); selection_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff); selection_->setVisible(restore); selectionLayout->addWidget(selection_);
    connect(selection_,&QListWidget::itemChanged,this,[this] { updateActions(); }); connect(settings_,&QCheckBox::toggled,this,[this] { updateActions(); });
    const auto checkAll=[this](Qt::CheckState state) { const QSignalBlocker blocker(selection_); for (int i=0;i<selection_->count();++i) selection_->item(i)->setCheckState(state); updateActions(); }; connect(selectAll_,&QPushButton::clicked,this,[checkAll] { checkAll(Qt::Checked); }); connect(selectNone_,&QPushButton::clicked,this,[checkAll] { checkAll(Qt::Unchecked); });
    auto* actions = new TaskFooter(QDialogButtonBox::Cancel);  preview_ = actions->addButton(QString(), QDialogButtonBox::ActionRole); UiText::set(preview_,"text",localized("Backup","Validate preview"));preview_->setObjectName("previewBackup"); preview_->setVisible(restore); submit_ = actions->addButton(QString(), QDialogButtonBox::ActionRole); submit_->setObjectName("submitBackup"); static_cast<TaskFooter*>(actions)->setPrimaryAction(submit_);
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
    connect(browse, &QPushButton::clicked, this, [this] { const auto path = restore_ ? QFileDialog::getOpenFileName(this,localized("Backup","Choose backup").render(),{},localized("Backup","Banapig backups (*.banapigbackup)").render()) : QFileDialog::getSaveFileName(this,localized("Backup","Save backup").render(),"Banapig-"+QDateTime::currentDateTime().toString("yyyyMMdd-HHmmss")+".banapigbackup",localized("Backup","Banapig backups (*.banapigbackup)").render()); if (!path.isEmpty()) path_->setText(path); });
    for (auto* field : {path_,password_,confirm_}) connect(field,&QLineEdit::textChanged,this,[this] {
        digest_.clear(); UiText::set(contents_,"text",LocalizedText{}); previewNames_.clear(); selection_->clear();
        if (restore_) UiText::set(hint_,"text",LocalizedText{});
        updateActions();
    });
    connect(controller_,&AppController::stateChanged,this,[this] { updateActions(); });
    connect(this,&QDialog::finished,this,[this] { claim_.disarm(); });
    connect(preview_,&QPushButton::clicked,this,[this] {
        previewing_ = true; updateActions(); const QPointer<BackupDialog> guard(this);
        controller_->previewBackup(path_->text(),password_->text(),[guard](Result result) {
            if (!guard) return; guard->previewing_ = false;
            if (!result.ok) UiText::set(guard->hint_,"text",result.errorMessage());
            else { guard->digest_ = result.data.value("sha256").toString(); QStringList names; for (const auto& name : result.data.value("profiles").toArray()) names.append(name.toString()); const auto stamp=result.data.value("created_utc").toString(); const auto date=QDateTime::fromString(stamp,Qt::ISODate); UiText::set(guard->contents_,"text",localized("Backup","Created: %1\nSubscriptions: %2").arg(date.isValid()?LocalizedText::literal(date.toLocalTime().toString("yyyy-MM-dd HH:mm")):localized("Backup","Unknown")).arg(names.size())); guard->contents_->setToolTip(stamp); guard->previewNames_=names; { const QSignalBlocker blocker(guard->selection_); guard->selection_->clear(); for (const auto& name:names) { auto* item=new QListWidgetItem(name,guard->selection_); item->setFlags(item->flags()|Qt::ItemIsUserCheckable); item->setCheckState(Qt::Checked); } } UiText::set(guard->hint_,"text",LocalizedText{}); }
            guard->updateActions();
        });
    });
    connect(submit_,&QPushButton::clicked,this,[this] {
        if (!restore_ && QFileInfo::exists(path_->text()) && QMessageBox::question(this,localized("Backup","Overwrite backup").render(),localized("Backup","Replace the existing backup file?").render(),QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes) return;
        if(restore_&&(controller_->state().core!=CoreState::Stopped||controller_->state().proxy==ProxyState::Owned)&&QMessageBox::question(this,localized("Backup","Confirm restore").render(),localized("Backup","Restore will stop this app's proxy connection and add the selected content as new subscriptions. Existing subscriptions will be kept. Continue?").render(),QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes)return;
        submitted_ = true; claim_.arm(restore_?OperationId::Restore:OperationId::BackupExport,this); updateActions();
        if (restore_) { QJsonArray selected; for (int i=0;i<selection_->count();++i) if (selection_->item(i)->checkState()==Qt::Checked) selected.append(i); controller_->restoreBackup(path_->text(),password_->text(),digest_,settings_->isChecked(),selected); } else controller_->exportBackup(path_->text(),password_->text(),profiles_->isChecked());
    });
    connect(controller_,&AppController::operationFinished,this,[this](bool ok,const QString& message,OperationId id) {
        if (!claim_.onFinished(ok,message,id)) return;
        if (controller_->state().busy) return;
        if (!submitted_) return;
        submitted_=false;
        if (ok) { password_->clear(); confirm_->clear(); accept(); }
        else { UiText::set(hint_,"text",LocalizedText::literal(message)); updateActions(); }
    });
    auto* language=new TranslationScope(this);language->bind(this,[this]{updateActions();});updateActions();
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
    QStringList chosen; for (int i=0;i<selection_->count();++i) if (selection_->item(i)->checkState()==Qt::Checked) chosen.append(previewNames_.value(i)); const auto targets=restoreProfileNames(chosen,controller_->profiles()); int target=0; { const QSignalBlocker blocker(selection_); for (int i=0;i<selection_->count();++i) { auto* item=selection_->item(i); const auto name=previewNames_.value(i); const auto caption=item->checkState()==Qt::Checked?name+" → "+targets.value(target++):localized("Backup","%1 (skip restore)").arg(name).render(); item->setText(caption); item->setToolTip(caption); } }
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
    UiText::set(submit_,"text",previewed?localized("Backup","Items to restore: %1").arg(chosen.size()+(settings_->isChecked()?1:0)):
                     restore_?localized("Backup","Restore backup"):localized("Backup","Create backup"));
    UiText::set(submit_,"toolTip",restore_&&!stopped?localized("Backup","Confirm to stop this app's connection safely and restore. Cancel to keep the connection and selection."):LocalizedText{});
    for (auto* field : {path_,password_,confirm_}) field->setEnabled(available);
}
}
