#include "FormLayout.h"
#include "TaskFooter.h"
// CONTRACT owner=ui layer=ui
// invariant: preview tokens bind explicit candidates; only the claimed core-update receipt settles apply or cleanup
// forbidden: consuming unrelated receipts, changing active files directly, or bypassing preflight
// lifecycle: parent guards callbacks; pending apply and cleanup block dismissal; destruction cancels its preview
// tests: core_update_tests, flat_workspace_tests
// spec: docs/design/settings-information-architecture.md
#include <QAbstractItemView>
#include "WindowUiFactories.h"
#include "app/AppController.h"
#include "CoreUpdateDialog.h"
#include "CoreVersionCatalog.h"
#include <QSignalBlocker>
#include "TaskSection.h"
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QScrollArea>
#include <QTableWidget>
#include <QDateTime>
#include <QMenu>
#include <QToolButton>
#include <QAction>
#include <QFormLayout>
#include <QFileInfo>
#include "UiTheme.h"
namespace banapig {
CoreUpdateDialog::CoreUpdateDialog(AppController* controller,QWidget* parent):TaskDialog(parent),controller_(controller) {
    setAttribute(Qt::WA_DeleteOnClose); setObjectName("coreUpdateDialog"); setWindowTitle("内核管理");setTaskWindowKind(TaskWindowKind::Selection); // 预检结果直接可见；历史集合保留独立工作面积。
    TaskScrolling::declareEditorOwnsScrolling(this);
    auto* outer=new QVBoxLayout(this); WindowParts::dialogInsets(outer);
    auto* scroll=new QScrollArea; scroll->setObjectName("coreUpdateScroll"); scroll->setWidgetResizable(true); scroll->setFrameShape(QFrame::NoFrame); scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto* body=new QWidget; auto* layout=new QVBoxLayout(body);layout->setContentsMargins(0,0,0,0);layout->setSizeConstraint(QLayout::SetMinimumSize);layout->setSpacing(UiTheme::Spacing3);
    auto* versionSection=new TaskSection("当前内核");versionSection->setObjectName("coreVersionSection");layout->addWidget(versionSection);
    scroll->setWidget(body); outer->addWidget(scroll,1);
    auto* current=versionSection->heading();current->setObjectName("coreCurrentSummary");current->setWordWrap(false);current->setTextFormat(Qt::PlainText);current->setProperty("secondary",true);
    const auto refreshCurrent=[this,current]{const auto& state=controller_->state();current->setText((state.core==CoreState::Running&&!state.coreVersion.isEmpty()?state.coreVersion:QString("尚未运行")));current->setToolTip(controller_->settings().corePath);};
    connect(controller_,&AppController::stateChanged,current,refreshCurrent);refreshCurrent();
    checkOfficial_ = WindowParts::button("检查更新");checkOfficial_->setObjectName("checkOfficialCore");checkOfficial_->setToolTip("检查MetaCubeX/mihomo官方稳定版；需预检后应用，代理TUN仅支持随包固定版本");
    downloadOfficial_ = WindowParts::button("下载并预检");downloadOfficial_->setObjectName("downloadOfficialCore");versionSection->addHeaderAction(checkOfficial_);versionSection->addHeaderAction(downloadOfficial_);
    connect(checkOfficial_,&QPushButton::clicked,this,[this] { previewing_=true; officialChecked_=false;details_->clear(); token_.clear(); hint_->setText("正在检查MetaCubeX/mihomo官方稳定版本…"); updateActions(); const QPointer<CoreUpdateDialog> guard(this); controller_->checkOfficialCore([guard](Result result) { if (!guard) return; guard->previewing_=false; guard->officialChecked_=result.ok; if (result.ok) { guard->technical_->heading()->setText("官方 "+result.data.value("version").toString());guard->details_->setText("官方稳定版："+result.data.value("version").toString()+"\n资产："+result.data.value("asset").toString()+"\nZIP SHA-256："+result.data.value("sha256").toString()+"\n当前运行内核："+guard->controller_->state().coreVersion); guard->hint_->setText("下载后可预检并应用。"); } else guard->hint_->setText(result.error); guard->updateActions(); }); });
    connect(downloadOfficial_,&QPushButton::clicked,this,[this] { previewing_=true; token_.clear(); hint_->setText("正在下载、核验SHA-256并预检独立副本…"); updateActions(); const QPointer<CoreUpdateDialog> guard(this); controller_->downloadOfficialCore([guard](Result result) { if (guard) guard->presentPreview(result); }); });
    auto* fileForm=new FormLayout;fileForm->setContentsMargins(0,0,0,0);fileForm->setHorizontalSpacing(UiTheme::Spacing2);
    auto* row=new QHBoxLayout;row->setSpacing(UiTheme::Spacing2);path_=new QLineEdit;path_->setObjectName("coreUpdatePath");path_->setAccessibleName("本地内核文件");path_->setMaxLength(4096);path_->setPlaceholderText("选择本地 mihomo.exe");row->addWidget(path_,1);
    browse_=WindowParts::quietButton(UiIcons::icon(UiIcons::Glyph::Folder),"选择本地内核文件");row->addWidget(browse_);
    preview_=WindowParts::button("预检");preview_->setObjectName("previewCoreUpdate");preview_->setAccessibleName("预检本地内核");row->addWidget(preview_);fileForm->addRow("本地文件",row);versionSection->body()->addLayout(fileForm);
    auto* historySection=new TaskSection("内核版本");historySection->setObjectName("coreHistorySection");layout->addWidget(historySection);
    // Current and previous come first; remaining receipts retain their bounded persisted order.
    history_=WindowParts::table(0,4); history_->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel); history_->setObjectName("coreHistory"); history_->setSelectionBehavior(QAbstractItemView::SelectRows); history_->setSelectionMode(QAbstractItemView::SingleSelection); history_->setEditTriggers(QAbstractItemView::NoEditTriggers); history_->setShowGrid(false);history_->horizontalHeader()->setDefaultAlignment(Qt::AlignLeft|Qt::AlignVCenter); history_->verticalHeader()->hide(); history_->horizontalHeader()->setStretchLastSection(true); history_->horizontalHeader()->setSectionResizeMode(0,QHeaderView::Stretch); history_->horizontalHeader()->setSectionResizeMode(1,QHeaderView::ResizeToContents); history_->horizontalHeader()->setSectionResizeMode(2,QHeaderView::ResizeToContents); history_->horizontalHeader()->setSectionResizeMode(3,QHeaderView::ResizeToContents); history_->setHorizontalHeaderLabels({"版本","记录时间","来源","状态"}); history_->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff); history_->setAccessibleName("内核版本列表"); historySection->body()->addWidget(history_);
    emptyHistory_=new QLabel("尚无可用内核");emptyHistory_->setProperty("secondary",true);historySection->addHeaderAction(emptyHistory_);
    technical_=new TaskSection("版本与校验详情");layout->addWidget(technical_);
    details_=new QLabel;details_->setObjectName("coreUpdateDetails");details_->setTextFormat(Qt::PlainText);details_->setWordWrap(true);details_->setTextInteractionFlags(Qt::TextSelectableByMouse);technical_->body()->addWidget(details_);technical_->hide();
    useHistory_=WindowParts::button("预检并切换…");useHistory_->setObjectName("previewHistoryCore");rollback_=WindowParts::button("预检上次");rollback_->setObjectName("rollbackCoreUpdate");historySection->addHeaderAction(useHistory_);historySection->addHeaderAction(rollback_);
    auto* maintenance=new QToolButton;maintenance->setObjectName("coreHistoryMenu");maintenance->setProperty("quiet",true);maintenance->setIcon(UiIcons::icon(UiIcons::Glyph::More));maintenance->setIconSize(QSize(design::ShadowrocketStyle::icons.nav,design::ShadowrocketStyle::icons.nav));maintenance->setFixedSize(UiTheme::MinimumTarget,UiTheme::MinimumTarget);maintenance->setAccessibleName("版本维护");maintenance->setToolTip("版本维护");maintenance->setPopupMode(QToolButton::InstantPopup);
    auto* menu=new QMenu(maintenance);clean_=menu->addAction("清理未使用副本");clean_->setObjectName("cleanCoreCopies");maintenance->setMenu(menu);historySection->addHeaderAction(maintenance);
    hint_=new QLabel;hint_->setObjectName("coreUpdateHint");hint_->setTextFormat(Qt::PlainText);hint_->setWordWrap(true);layout->addWidget(hint_);
    auto* buttons=new TaskFooter(QDialogButtonBox::Close);buttons->button(QDialogButtonBox::Close)->setText("关闭");cancel_=buttons->addButton("取消预检",QDialogButtonBox::ActionRole);cancel_->setObjectName("cancelCorePreview");apply_=buttons->addButton("应用此版本",QDialogButtonBox::AcceptRole);apply_->setObjectName("applyCoreUpdate");apply_->setProperty("primary",true);outer->addWidget(buttons);
    connect(buttons,&QDialogButtonBox::rejected,this,&QDialog::reject); connect(apply_,&QPushButton::clicked,this,[this] { const auto token=token_; token_.clear(); saving_=true; claim_.arm(OperationId::CoreUpdate,this);updateActions(); controller_->applyCoreUpdate(token); }); connect(preview_,&QPushButton::clicked,this,&CoreUpdateDialog::inspect); connect(browse_,&QPushButton::clicked,this,[this] { const auto file=QFileDialog::getOpenFileName(this,"选择本地Mihomo",{},"Windows程序 (*.exe)"); if (!file.isEmpty()) path_->setText(file); }); connect(path_,&QLineEdit::textChanged,this,[this] { token_.clear();details_->clear();technical_->heading()->setText({}); updateActions(); });
    connect(rollback_,&QPushButton::clicked,this,[this] { path_->setText(controller_->settings().previousCorePath); inspect(); }); connect(useHistory_,&QPushButton::clicked,this,[this] { const auto rows=history_->selectionModel()->selectedRows(); if (rows.isEmpty()) return; const auto path=history_->item(rows.first().row(),0)->data(Qt::UserRole).toString(); if (path==controller_->settings().corePath) { hint_->setText("这是当前内核，无需重复应用。"); return; } path_->setText(path); inspect(); }); connect(history_,&QTableWidget::itemSelectionChanged,this,[this] { updateActions(); }); connect(history_,&QTableWidget::itemDoubleClicked,this,[this] { useHistory_->click(); }); connect(cancel_,&QPushButton::clicked,controller,&AppController::cancelCoreUpdatePreview); connect(clean_,&QAction::triggered,this,[this] { cleaning_=true;claim_.arm(OperationId::CoreUpdate,this); updateActions(); controller_->cleanCoreCopies(); });
    connect(controller,&AppController::stateChanged,this,[this] { rebuildHistory(); updateActions(); }); connect(controller,&AppController::profilesChanged,this,[this] { rebuildHistory(); updateActions(); }); connect(controller,&AppController::operationFinished,this,[this](bool ok,const QString& message,OperationId id) { if (!claim_.onFinished(ok,message,id))return;if (cleaning_) { cleaning_=false; hint_->setText(ok?"已清理未使用且清单完整的内核副本；当前、上次和历史中的副本保留":message); rebuildHistory(); updateActions(); } else if (saving_) { saving_=false; if (ok) accept(); else { hint_->setText(message+"；重新预检后可再试"); updateActions(); } } }); DialogDraftGuard::protect(this,[this] { return !path_->text().isEmpty()||!token_.isEmpty(); },[this] { return saving_||cleaning_; }); rebuildHistory(); updateActions();
}
CoreUpdateDialog::~CoreUpdateDialog() { if (previewing_) controller_->cancelCoreUpdatePreview(); }
void CoreUpdateDialog::inspect() {
    token_.clear();details_->clear();technical_->heading()->setText({}); previewing_=true; hint_->setText("正在建立副本并预检版本…"); updateActions(); const QPointer<CoreUpdateDialog> guard(this);
    controller_->previewCoreUpdate(path_->text().trimmed(),[guard](Result result) { if (guard) guard->presentPreview(result); });
}
void CoreUpdateDialog::presentPreview(Result result) {
    previewing_=false;
    if (!result.ok) { hint_->setText(result.error); updateActions(); return; }
    path_->setText(result.data.value("path").toString()); token_=result.data.value("token").toString();
    technical_->heading()->setText("预检 "+result.data.value("version").toString());
    details_->setText("预检版本："+result.data.value("version").toString()+"\n文件大小："+QString::number(result.data.value("bytes").toDouble(),'f',0)+" B\nSHA-256："+result.data.value("sha256").toString()+"\n独立副本："+result.data.value("path").toString());
    hint_->setText("预检通过，可应用此版本。"); updateActions();
}
void CoreUpdateDialog::rebuildHistory() {
    const auto& settings=controller_->settings();QString selected;
    const auto selection=history_->selectionModel()->selectedRows();
    if(!selection.isEmpty()&&history_->item(selection.first().row(),0))selected=history_->item(selection.first().row(),0)->data(Qt::UserRole).toString();
    const QSignalBlocker blocker(history_);const auto rows=coreVersionRows(settings,controller_->state());history_->setRowCount(rows.size());
    int selectedRow=-1;
    for(int row=0;row<rows.size();++row){const auto& entry=rows[row];
        auto* version=new QTableWidgetItem(entry.version);version->setData(Qt::UserRole,entry.path);version->setToolTip(entry.path);version->setData(Qt::AccessibleTextRole,entry.version+"，"+entry.status);
        auto* time=new QTableWidgetItem(entry.recordedAt.isEmpty()?QString("—"):QDateTime::fromString(entry.recordedAt,Qt::ISODate).toLocalTime().toString("yyyy-MM-dd HH:mm"));
        auto* origin=new QTableWidgetItem(entry.source);auto* state=new QTableWidgetItem(entry.status);
        for(auto* item:{version,time,origin,state})item->setFlags(item->flags()&~Qt::ItemIsEditable);
        history_->setItem(row,0,version);history_->setItem(row,1,time);history_->setItem(row,2,origin);history_->setItem(row,3,state);
        if(entry.path==selected)selectedRow=row;
    }
    history_->setVisible(!rows.isEmpty());emptyHistory_->setVisible(rows.isEmpty());
    if(!rows.isEmpty())history_->selectRow(selectedRow<0?0:selectedRow);
    // Identity, not row number, preserves selection across runtime observations and newest-first changes.
    history_->setFixedHeight(history_->horizontalHeader()->sizeHint().height()+rows.size()*history_->verticalHeader()->defaultSectionSize()+2);
}

void CoreUpdateDialog::updateActions() { const bool available=!controller_->state().busy&&!controller_->state().readOnly&&!controller_->state().exiting&&!previewing_&&!saving_&&!cleaning_; hint_->setVisible(!hint_->text().isEmpty());technical_->setVisible(!details_->text().isEmpty());checkOfficial_->setEnabled(available);downloadOfficial_->setVisible(officialChecked_);apply_->setVisible(!token_.isEmpty()||saving_);cancel_->setVisible(previewing_);useHistory_->setVisible(history_->rowCount()>0);rollback_->setVisible(!controller_->settings().previousCorePath.isEmpty()&&controller_->settings().previousCorePath!=controller_->settings().corePath); downloadOfficial_->setEnabled(available&&officialChecked_); preview_->setEnabled(available&&!path_->text().trimmed().isEmpty()); browse_->setEnabled(available); path_->setEnabled(available); apply_->setEnabled(available&&!token_.isEmpty()); rollback_->setEnabled(available&&!controller_->settings().previousCorePath.isEmpty()&&controller_->settings().previousCorePath!=controller_->settings().corePath); useHistory_->setEnabled(available&&!history_->selectionModel()->selectedRows().isEmpty()&&history_->item(history_->selectionModel()->selectedRows().first().row(),0)->data(Qt::UserRole).toString()!=controller_->settings().corePath); clean_->setEnabled(available); cancel_->setEnabled(previewing_); }
}
