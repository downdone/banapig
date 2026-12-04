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
    setAttribute(Qt::WA_DeleteOnClose);setObjectName("localBackupDialog");setWindowTitle("本地快照历史");TaskScrolling::declareEditorOwnsScrolling(this);
    auto* outer=new QVBoxLayout(this);WindowParts::dialogInsets(outer);
    auto* scroll=new QScrollArea;scroll->setObjectName("localBackupScroll");scroll->setFrameShape(QFrame::NoFrame);scroll->setWidgetResizable(true);scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto* surface=new QWidget;auto* layout=new QVBoxLayout(surface);layout->setContentsMargins(0,0,0,0);scroll->setWidget(surface);outer->addWidget(scroll,1);
    auto* tools=new WrapLayout;tools->setProperty("backupActionRow",true);tools->setSpacing(UiTheme::Spacing2);
    run_=WindowParts::button("立即备份");run_->setObjectName("runLocalBackup");refresh_=WindowParts::button("刷新列表");
    auto* directory=WindowParts::button("打开目录");restore_=WindowParts::button("预览恢复…");restore_->setObjectName("restoreLocalBackup");
    tools->addWidget(run_);tools->addWidget(refresh_);tools->addWidget(directory);tools->addWidget(restore_);layout->addLayout(tools);
    files_=WindowParts::table(0,4);files_->setObjectName("localBackupFiles");files_->setHorizontalHeaderLabels({"创建时间","原因","订阅数","完整性"});
    files_->setShowGrid(false);files_->setFrameShape(QFrame::NoFrame);files_->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    files_->verticalHeader()->setDefaultSectionSize(UiTheme::TableRow);files_->horizontalHeader()->setDefaultAlignment(Qt::AlignLeft|Qt::AlignVCenter);
    files_->setEditTriggers(QAbstractItemView::NoEditTriggers);files_->setSelectionBehavior(QAbstractItemView::SelectRows);files_->setSelectionMode(QAbstractItemView::SingleSelection);files_->verticalHeader()->hide();
    files_->horizontalHeader()->setSectionResizeMode(0,QHeaderView::Stretch);for(int column=1;column<files_->columnCount();++column)files_->horizontalHeader()->setSectionResizeMode(column,QHeaderView::ResizeToContents);
    files_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);files_->setMinimumHeight(UiTheme::TableRow*3);layout->addWidget(files_,1);
    empty_=new QLabel("暂无本地快照");empty_->setObjectName("localBackupEmpty");empty_->setTextFormat(Qt::PlainText);empty_->setProperty("secondary",true);empty_->hide();files_->hide();layout->addWidget(empty_);
    hint_=new QLabel;hint_->setObjectName("localBackupHint");hint_->setTextFormat(Qt::PlainText);hint_->setWordWrap(true);layout->addWidget(hint_);
    auto* buttons=new TaskFooter(QDialogButtonBox::Close);outer->addWidget(buttons);connect(buttons,&QDialogButtonBox::rejected,this,&QDialog::reject);
    connect(run_,&QPushButton::clicked,this,[this]{working_=true;claim_.arm(OperationId::Backup,this);updateActions();controller_->startLocalBackup();});
    connect(refresh_,&QPushButton::clicked,this,&LocalBackupDialog::refresh);
    connect(directory,&QPushButton::clicked,this,[this]{QDesktopServices::openUrl(QUrl::fromLocalFile(controller_->dataRoot()+"/backups/local"));});
    connect(restore_,&QPushButton::clicked,this,[this]{const int row=files_->currentRow();if(row<0)return;auto* dialog=new BackupDialog(controller_,true,this);dialog->setBackupPath(files_->item(row,0)->data(Qt::UserRole).toString());presentTaskDialog(dialog);});
    connect(controller_,&AppController::operationFinished,this,[this](bool ok,const QString& message,OperationId id){if(!claim_.onFinished(ok,message,id)||!working_)return;working_=false;hint_->setText(message);updateActions();if(ok)refresh();});
    connect(controller_,&AppController::stateChanged,this,&LocalBackupDialog::updateActions);connect(files_,&QTableWidget::itemSelectionChanged,this,&LocalBackupDialog::updateActions);
    connect(this,&QDialog::finished,this,[this]{claim_.disarm();});DialogDraftGuard::protect(this,[]{return false;},[this]{return working_;});updateActions();refresh();
}
void LocalBackupDialog::updateActions() {
    const bool available=!working_&&!listing_&&!controller_->state().busy&&!controller_->state().exiting&&!controller_->state().readOnly;
    run_->setEnabled(available&&!controller_->settings().localBackup.isEmpty());refresh_->setEnabled(available);
    const int row=files_->currentRow();restore_->setEnabled(available&&row>=0&&files_->item(row,0)->data(Qt::UserRole+1).toBool());
}
void LocalBackupDialog::refresh() {
    if (listing_||controller_->state().busy) return;
    listing_=true;if(files_->rowCount()==0)hint_->setText("正在读取快照…");updateActions(); const QPointer<LocalBackupDialog> guard(this);
    controller_->inspectLocalBackups([guard](Result result) {
        if (!guard) return;
        guard->listing_=false;
        if (!result.ok) { guard->hint_->setText(result.error); guard->updateActions(); return; }
        if(guard->hint_->text()=="正在读取快照…")guard->hint_->clear();
        guard->files_->setRowCount(0);
        for (const auto& item:result.data.value("rows").toArray()) {
            const auto value=item.toObject(); const int row=guard->files_->rowCount(); guard->files_->insertRow(row);
            const auto reason=value.value("reason").toString();
            const auto stamp=QDateTime::fromString(value.value("created_utc").toString(),Qt::ISODateWithMs).toLocalTime();
            const QStringList columns{stamp.isValid()?stamp.toString("MM-dd HH:mm:ss"):QString("—"),
                reason=="manual"?"手动":reason=="scheduled"?"计划":reason=="before-change"?"变更前":"—",value.value("profiles").isDouble()?QString::number(value.value("profiles").toInt()):QString("—"),value.value("valid").toBool()?"已校验":"需检查"};
            for (int col=0;col<4;++col) { auto* cell=new QTableWidgetItem(columns[col]); cell->setToolTip(value.value("valid").toBool()?QString("文件SHA-256匹配；恢复时还会验证密码和档案认证"):value.value("error").toString()); guard->files_->setItem(row,col,cell); }
            guard->files_->item(row,0)->setData(Qt::UserRole,value.value("path")); guard->files_->item(row,0)->setData(Qt::UserRole+1,value.value("valid"));
        }
        const bool empty=guard->files_->rowCount()==0;
        guard->files_->setVisible(!empty);
        guard->empty_->setVisible(empty);
        guard->updateActions();
    });
}
}
