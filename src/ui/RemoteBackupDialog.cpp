#include "UiText.h"
#include "common/TranslationScope.h"
#include "TaskFooter.h"
// CONTRACT owner=ui layer=ui
// invariant: remote history uses the saved plan; listing requires an explicit action
// forbidden: duplicating credential inputs, automatic network listing, restoring unverified downloads
// lifecycle: parent-bound listing callbacks; transport cancellation stays in Controller
// tests: remote_backup_tests, backup_tests, flat_workspace_tests
// spec: docs/design/settings-information-architecture.md
#include "RemoteBackupDialog.h"
#include "app/AppController.h"
#include "TaskWorkspace.h"
#include "BackupDialog.h"
#include "WindowUiFactories.h"
#include "WrapLayout.h"
#include <QDateTime>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QHeaderView>
#include <QLabel>
#include <QPushButton>
#include <QScrollArea>
#include <QTableWidget>
#include <QVBoxLayout>
namespace banapig {
namespace {
QDateTime remoteModifiedTime(const QString& raw) {
    auto stamp=QDateTime::fromString(raw,Qt::RFC2822Date);
    if(!stamp.isValid()&&raw.endsWith(" GMT"))stamp=QDateTime::fromString(raw.chopped(4)+" +0000",Qt::RFC2822Date);
    if(!stamp.isValid())stamp=QDateTime::fromString(raw,Qt::ISODate);
    return stamp;
}
}
RemoteBackupDialog::RemoteBackupDialog(AppController* controller,QWidget* parent):TaskDialog(parent),controller_(controller) {
    setTaskWindowKind(TaskWindowKind::ListEditor);
    setAttribute(Qt::WA_DeleteOnClose);setObjectName("remoteBackupDialog");UiText::set(this,"windowTitle",localized("RemoteBackups","WebDAV backup history"));TaskScrolling::declareEditorOwnsScrolling(this);auto* outer=new QVBoxLayout(this);WindowParts::dialogInsets(outer);
    auto* scroll=new QScrollArea;scroll->setObjectName("remoteBackupScroll");scroll->setFrameShape(QFrame::NoFrame);scroll->setWidgetResizable(true);scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto* body=new QWidget;auto* layout=new QVBoxLayout(body);layout->setContentsMargins(0,0,0,0);scroll->setWidget(body);outer->addWidget(scroll,1);
    auto* actions=new WrapLayout;actions->setProperty("backupActionRow",true);actions->setSpacing(UiTheme::Spacing2);
    upload_=WindowParts::button(localized("RemoteBackups","Back up now"));upload_->setObjectName("uploadRemoteBackup");list_=WindowParts::button(localized("RemoteBackups","Read remote folder"));list_->setObjectName("listRemoteBackups");download_=WindowParts::button(localized("RemoteBackups","Download and preview selection…"));download_->setObjectName("downloadRemoteBackup");cancel_=WindowParts::button(localized("RemoteBackups","Cancel transfer"));cancel_->setObjectName("cancelRemoteBackup");
    actions->addWidget(upload_);actions->addWidget(list_);actions->addWidget(download_);actions->addWidget(cancel_);layout->addLayout(actions);
    files_=WindowParts::table(0,3);files_->setObjectName("remoteBackupFiles");files_->setMinimumHeight(UiTheme::TableRow*4);files_->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    files_->setShowGrid(false);files_->setFrameShape(QFrame::NoFrame);files_->horizontalHeader()->setDefaultAlignment(Qt::AlignLeft|Qt::AlignVCenter);files_->verticalHeader()->setDefaultSectionSize(UiTheme::TableRow);files_->setEditTriggers(QAbstractItemView::NoEditTriggers);files_->setSelectionBehavior(QAbstractItemView::SelectRows);files_->setSelectionMode(QAbstractItemView::SingleSelection);files_->verticalHeader()->hide();
    files_->horizontalHeader()->setSectionResizeMode(0,QHeaderView::Stretch);for(int column=1;column<files_->columnCount();++column)files_->horizontalHeader()->setSectionResizeMode(column,QHeaderView::ResizeToContents);files_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);layout->addWidget(files_,1);
    empty_=UiText::label(localized("RemoteBackups","Remote history has not been read"));empty_->setObjectName("remoteBackupEmpty");empty_->setTextFormat(Qt::PlainText);empty_->setProperty("secondary",true);layout->addWidget(empty_);
    hint_=new QLabel;hint_->setObjectName("remoteBackupHint");hint_->setTextFormat(Qt::PlainText);hint_->setWordWrap(true);layout->addWidget(hint_);
    auto* buttons=new TaskFooter(QDialogButtonBox::Close);outer->addWidget(buttons);connect(buttons,&QDialogButtonBox::rejected,this,&QDialog::reject);
    connect(upload_,&QPushButton::clicked,this,[this]{controller_->startRemoteBackup();});connect(cancel_,&QPushButton::clicked,controller_,&AppController::cancelRemoteBackup);
    connect(list_,&QPushButton::clicked,this,[this] {
        listing_=true;updateActions();const QPointer<RemoteBackupDialog> guard(this);
        controller_->inspectRemoteBackups([guard](Result result) {
            if(!guard)return;guard->listing_=false;
            if(!result.ok){UiText::set(guard->hint_,"text",result.errorMessage());guard->updateActions();return;}
            const auto rows=result.data.value("files").toArray();guard->files_->setRowCount(rows.size());qint64 total=0;
            for(int i=0;i<rows.size();++i) {
                const auto row=rows[i].toObject();total+=qint64(row.value("bytes").toDouble());
                auto* name=new QTableWidgetItem(row.value("name").toString());name->setToolTip(name->text());guard->files_->setItem(i,0,name);
                guard->files_->setItem(i,1,new QTableWidgetItem(QString::number(row.value("bytes").toDouble(),'f',0)));
                const auto modified=remoteModifiedTime(row.value("modified").toString());
                auto* time=new QTableWidgetItem(modified.isValid()?modified.toLocalTime().toString("MM-dd HH:mm"):QString("—"));
                time->setData(Qt::UserRole,modified.isValid());time->setToolTip(modified.isValid()?modified.toUTC().toString(Qt::ISODate):localized("RemoteBackups","The server did not provide a valid timestamp").render());guard->files_->setItem(i,2,time);
            }
            UiText::set(guard->hint_,"text",localized("RemoteBackups","Copies: %1 · %2 KiB").arg(rows.size()).arg(QString::number(total/1024.0,'f',1)));guard->updateActions();
        });
    });
    connect(download_,&QPushButton::clicked,this,[this] { const auto row=files_->currentRow(); if (row<0) return; const auto name=files_->item(row,0)->text(); const auto path=QFileDialog::getSaveFileName(this,localized("RemoteBackups","Save encrypted backup").render(),name,localized("RemoteBackups","Banapig backups (*.banapigbackup)").render()); if (!path.isEmpty()) controller_->downloadRemoteBackup(name,path); }); connect(controller,&AppController::remoteBackupDownloaded,this,[this](const QString& path) { if (!isVisible()) return; auto* dialog=new BackupDialog(controller_,true,this); dialog->setBackupPath(path); presentTaskDialog(dialog); });

    connect(controller,&AppController::remoteBackupChanged,this,[this]{UiText::set(hint_,"text",LocalizedText::literal(controller_->remoteBackupStatus().value("message").toString()));updateActions();});
    connect(controller,&AppController::stateChanged,this,[this]{updateActions();});connect(files_,&QTableWidget::itemSelectionChanged,this,[this]{updateActions();});auto* language=new TranslationScope(this);language->bind(this,[this]{renderRows();});renderRows();updateActions();
}
void RemoteBackupDialog::renderRows() {
    files_->setHorizontalHeaderLabels({localized("RemoteBackups","Backup file").render(),localized("RemoteBackups","Bytes").render(),localized("RemoteBackups","Remote modified time").render()});
    for(int row=0;row<files_->rowCount();++row){
        auto* item=files_->item(row,2);if(item&&!item->data(Qt::UserRole).toBool())item->setToolTip(localized("RemoteBackups","The server did not provide a valid timestamp").render());
    }
}
void RemoteBackupDialog::updateActions() {
    const bool available=!listing_&&!controller_->state().busy&&!controller_->state().exiting&&!controller_->state().readOnly;
    const bool configured=!controller_->settings().remoteBackup.isEmpty();
    upload_->setEnabled(available&&configured);list_->setEnabled(available&&configured);download_->setEnabled(available&&configured&&files_->currentRow()>=0);
    cancel_->setEnabled(controller_->remoteBackupStatus().value("cancellable").toBool());
    const bool empty=files_->rowCount()==0;files_->setVisible(!empty);empty_->setVisible(empty);
}
}
