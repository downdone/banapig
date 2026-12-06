#include "UiText.h"
#include "common/TranslationScope.h"
#include "TaskFooter.h"
// CONTRACT owner=ui layer=ui
// invariant: history consumes saved plans; plan and password editing belongs only to BackupPlanEditor
// forbidden: duplicating plan inputs, OS writes, restoring an unverified row
// lifecycle: parent-bound asynchronous listing; only the owned Backup receipt ends manual backup
// tests: backup_tests, flat_workspace_tests
// spec: docs/design/settings-information-architecture.md
#include "LocalBackupDialog.h"
#include "app/AppController.h"
#include "TaskWorkspace.h"
#include "BackupDialog.h"
#include "WindowUiFactories.h"
#include "WrapLayout.h"
#include <QDateTime>
#include <QDesktopServices>
#include <QDialogButtonBox>
#include <QHeaderView>
#include <QLabel>
#include <QPushButton>
#include <QScrollArea>
#include <QTableWidget>
#include <QVBoxLayout>
namespace banapig {
LocalBackupDialog::LocalBackupDialog(AppController* controller,QWidget* parent):TaskDialog(parent),controller_(controller) {
    setTaskWindowKind(TaskWindowKind::ListEditor);
    setAttribute(Qt::WA_DeleteOnClose);setObjectName("localBackupDialog");UiText::set(this,"windowTitle",localized("LocalBackups","Local snapshot history"));TaskScrolling::declareEditorOwnsScrolling(this);
    auto* outer=new QVBoxLayout(this);WindowParts::dialogInsets(outer);
    auto* scroll=new QScrollArea;scroll->setObjectName("localBackupScroll");scroll->setFrameShape(QFrame::NoFrame);scroll->setWidgetResizable(true);scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto* surface=new QWidget;auto* layout=new QVBoxLayout(surface);layout->setContentsMargins(0,0,0,0);scroll->setWidget(surface);outer->addWidget(scroll,1);
    auto* tools=new WrapLayout;tools->setProperty("backupActionRow",true);tools->setSpacing(UiTheme::Spacing2);
    run_=WindowParts::button(localized("LocalBackups","Back up now"));run_->setObjectName("runLocalBackup");refresh_=WindowParts::button(localized("LocalBackups","Refresh list"));
    auto* directory=WindowParts::button(localized("LocalBackups","Open folder"));restore_=WindowParts::button(localized("LocalBackups","Preview restore…"));restore_->setObjectName("restoreLocalBackup");
    tools->addWidget(run_);tools->addWidget(refresh_);tools->addWidget(directory);tools->addWidget(restore_);layout->addLayout(tools);
    files_=WindowParts::table(0,4);files_->setObjectName("localBackupFiles");
    files_->setShowGrid(false);files_->setFrameShape(QFrame::NoFrame);files_->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    files_->verticalHeader()->setDefaultSectionSize(UiTheme::TableRow);files_->horizontalHeader()->setDefaultAlignment(Qt::AlignLeft|Qt::AlignVCenter);
    files_->setEditTriggers(QAbstractItemView::NoEditTriggers);files_->setSelectionBehavior(QAbstractItemView::SelectRows);files_->setSelectionMode(QAbstractItemView::SingleSelection);files_->verticalHeader()->hide();
    files_->horizontalHeader()->setSectionResizeMode(0,QHeaderView::Stretch);for(int column=1;column<files_->columnCount();++column)files_->horizontalHeader()->setSectionResizeMode(column,QHeaderView::ResizeToContents);
    files_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);files_->setMinimumHeight(UiTheme::TableRow*3);layout->addWidget(files_,1);
    empty_=new QLabel;UiText::set(empty_,"text",localized("LocalBackups","No local snapshots yet"));empty_->setObjectName("localBackupEmpty");empty_->setTextFormat(Qt::PlainText);empty_->setProperty("secondary",true);empty_->hide();files_->hide();layout->addWidget(empty_);
    hint_=new QLabel;hint_->setObjectName("localBackupHint");hint_->setTextFormat(Qt::PlainText);hint_->setWordWrap(true);layout->addWidget(hint_);
    auto* buttons=new TaskFooter(QDialogButtonBox::Close);outer->addWidget(buttons);connect(buttons,&QDialogButtonBox::rejected,this,&QDialog::reject);
    connect(run_,&QPushButton::clicked,this,[this]{working_=true;claim_.arm(OperationId::Backup,this);updateActions();controller_->startLocalBackup();});
    connect(refresh_,&QPushButton::clicked,this,&LocalBackupDialog::refresh);
    connect(directory,&QPushButton::clicked,this,[this]{QDesktopServices::openUrl(QUrl::fromLocalFile(controller_->dataRoot()+"/backups/local"));});
    connect(restore_,&QPushButton::clicked,this,[this]{const int row=files_->currentRow();if(row<0)return;auto* dialog=new BackupDialog(controller_,true,this);dialog->setBackupPath(files_->item(row,0)->data(Qt::UserRole).toString());presentTaskDialog(dialog);});
    connect(controller_,&AppController::operationFinished,this,[this](bool ok,const QString& message,OperationId id){if(!claim_.onFinished(ok,message,id)||!working_)return;working_=false;UiText::set(hint_,"text",LocalizedText::literal(message));updateActions();if(ok)refresh();});
    connect(controller_,&AppController::stateChanged,this,&LocalBackupDialog::updateActions);connect(files_,&QTableWidget::itemSelectionChanged,this,&LocalBackupDialog::updateActions);
    connect(this,&QDialog::finished,this,[this]{claim_.disarm();});DialogDraftGuard::protect(this,[]{return false;},[this]{return working_;});auto* language=new TranslationScope(this);language->bind(this,[this]{renderRows();});renderRows();updateActions();refresh();
}
void LocalBackupDialog::renderRows() {
    files_->setHorizontalHeaderLabels({localized("LocalBackups","Created").render(),localized("LocalBackups","Reason").render(),localized("LocalBackups","Subscriptions").render(),localized("LocalBackups","Integrity").render()});
    for(int row=0;row<files_->rowCount();++row){
        const auto* identity=files_->item(row,0);if(!identity)continue;
        auto* reason=files_->item(row,1);const auto code=reason->data(Qt::UserRole).toString();
        reason->setText(code=="manual"?localized("LocalBackups","Manual").render():code=="scheduled"?localized("LocalBackups","Scheduled").render():code=="before-change"?localized("LocalBackups","Before change").render():QString("—"));
        const bool valid=identity->data(Qt::UserRole+1).toBool();
        files_->item(row,3)->setText(valid?localized("LocalBackups","Verified").render():localized("LocalBackups","Needs review").render());
        if(valid)for(int col=0;col<files_->columnCount();++col)files_->item(row,col)->setToolTip(localized("LocalBackups","File SHA-256 matches. Restore will also verify the password and archive authentication.").render());
    }
}
void LocalBackupDialog::updateActions() {
    const bool available=!working_&&!listing_&&!controller_->state().busy&&!controller_->state().exiting&&!controller_->state().readOnly;
    run_->setEnabled(available&&!controller_->settings().localBackup.isEmpty());refresh_->setEnabled(available);
    const int row=files_->currentRow();restore_->setEnabled(available&&row>=0&&files_->item(row,0)->data(Qt::UserRole+1).toBool());
}
void LocalBackupDialog::refresh() {
    if (listing_||controller_->state().busy) return;
    listing_=true;showingLoading_=files_->rowCount()==0;if(showingLoading_)UiText::set(hint_,"text",localized("LocalBackups","Reading snapshots…"));updateActions(); const QPointer<LocalBackupDialog> guard(this);
    controller_->inspectLocalBackups([guard](Result result) {
        if (!guard) return;
        guard->listing_=false;
        if (!result.ok) { guard->showingLoading_=false;UiText::set(guard->hint_,"text",result.errorMessage()); guard->updateActions(); return; }
        if(guard->showingLoading_)UiText::set(guard->hint_,"text",LocalizedText{});guard->showingLoading_=false;
        guard->files_->setRowCount(0);
        for (const auto& item:result.data.value("rows").toArray()) {
            const auto value=item.toObject(); const int row=guard->files_->rowCount(); guard->files_->insertRow(row);
            const auto reason=value.value("reason").toString();
            const auto stamp=QDateTime::fromString(value.value("created_utc").toString(),Qt::ISODateWithMs).toLocalTime();
            const QStringList columns{stamp.isValid()?stamp.toString("MM-dd HH:mm:ss"):QString("—"),
                reason,value.value("profiles").isDouble()?QString::number(value.value("profiles").toInt()):QString("—"),QString()};
            for (int col=0;col<4;++col) { auto* cell=new QTableWidgetItem(columns[col]); cell->setToolTip(value.value("error").toString()); guard->files_->setItem(row,col,cell); }
            guard->files_->item(row,0)->setData(Qt::UserRole,value.value("path")); guard->files_->item(row,0)->setData(Qt::UserRole+1,value.value("valid"));guard->files_->item(row,1)->setData(Qt::UserRole,reason);
        }
        guard->renderRows();const bool empty=guard->files_->rowCount()==0;
        guard->files_->setVisible(!empty);
        guard->empty_->setVisible(empty);
        guard->updateActions();
    });
}
}
