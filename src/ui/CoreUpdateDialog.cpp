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
#include "TaskSection.h"
#include "SettingsDisclosure.h"
#include "WrapLayout.h"
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QScrollArea>
#include <QTableWidget>
#include <QDateTime>
#include <QFileInfo>
#include "UiTheme.h"
namespace banapig {
CoreUpdateDialog::CoreUpdateDialog(AppController* controller,QWidget* parent):TaskDialog(parent),controller_(controller) {
    setAttribute(Qt::WA_DeleteOnClose); setObjectName("coreUpdateDialog"); setWindowTitle("内核管理"); resize(610,400);
    // 唯一内容滚动面适应宿主；动作自然排布，局部参数使用统一展开。
    TaskScrolling::declareEditorOwnsScrolling(this);
    auto* outer=new QVBoxLayout(this); WindowParts::dialogInsets(outer);
    auto* scroll=new QScrollArea; scroll->setObjectName("coreUpdateScroll"); scroll->setWidgetResizable(true); scroll->setFrameShape(QFrame::NoFrame); scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto* body=new TaskSection; auto* layout=body->body();layout->setSizeConstraint(QLayout::SetMinimumSize); layout->setSpacing(UiTheme::Spacing2);
    scroll->setWidget(body); outer->addWidget(scroll,1);
    auto* current=new QLabel;current->setObjectName("coreCurrentSummary");current->setWordWrap(true);current->setTextFormat(Qt::PlainText);current->setProperty("secondary",true);layout->addWidget(current);
    const auto refreshCurrent=[this,current]{const auto& state=controller_->state();current->setText((state.core==CoreState::Running&&!state.coreVersion.isEmpty()?state.coreVersion:QString("未运行"))+" · "+QFileInfo(controller_->settings().corePath).fileName());current->setToolTip(controller_->settings().corePath);};
    connect(controller_,&AppController::stateChanged,current,refreshCurrent);refreshCurrent();
    auto* official=new WrapLayout; official->setProperty("updateActionRow",true); checkOfficial_ = WindowParts::button("检查官方稳定版"); checkOfficial_->setObjectName("checkOfficialCore");checkOfficial_->setToolTip("官方内核需预检后应用；代理TUN仅支持随包固定版本"); downloadOfficial_ = WindowParts::button("下载并预检"); downloadOfficial_->setObjectName("downloadOfficialCore"); official->addWidget(checkOfficial_); official->addWidget(downloadOfficial_); layout->addLayout(official);
    connect(checkOfficial_,&QPushButton::clicked,this,[this] { previewing_=true; officialChecked_=false;details_->clear(); token_.clear(); hint_->setText("正在检查MetaCubeX/mihomo官方稳定版本…"); updateActions(); const QPointer<CoreUpdateDialog> guard(this); controller_->checkOfficialCore([guard](Result result) { if (!guard) return; guard->previewing_=false; guard->officialChecked_=result.ok; if (result.ok) { guard->technical_->setSummary("官方 "+result.data.value("version").toString());guard->details_->setPlainText("官方稳定版："+result.data.value("version").toString()+"\n资产："+result.data.value("asset").toString()+"\nZIP SHA-256："+result.data.value("sha256").toString()+"\n当前运行内核："+guard->controller_->state().coreVersion); guard->hint_->setText("下载后可预检并应用。"); } else guard->hint_->setText(result.error); guard->updateActions(); }); });
    connect(downloadOfficial_,&QPushButton::clicked,this,[this] { previewing_=true; token_.clear(); hint_->setText("正在下载、核验SHA-256并预检独立副本…"); updateActions(); const QPointer<CoreUpdateDialog> guard(this); controller_->downloadOfficialCore([guard](Result result) { if (guard) guard->presentPreview(result); }); });
    auto* local=new SettingsDisclosure("从本地文件预检",UiIcons::Glyph::Folder);local->setObjectName("coreLocalFileDisclosure");layout->addWidget(local);
    auto* row=new QHBoxLayout; path_=new QLineEdit; path_->setObjectName("coreUpdatePath"); path_->setMaxLength(4096); path_->setPlaceholderText("选择本地 mihomo.exe"); row->addWidget(path_,1); browse_ = WindowParts::button("选择…"); row->addWidget(browse_); preview_ = WindowParts::button("预检版本"); preview_->setObjectName("previewCoreUpdate"); local->body()->addLayout(row);local->body()->addWidget(preview_,0,Qt::AlignLeft);
    // History stays newest-first and is bounded by the same copy limit; the running version is marked in place.
    history_=new QTableWidget(0,4); history_->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel); history_->setObjectName("coreHistory"); history_->setSelectionBehavior(QAbstractItemView::SelectRows); history_->setSelectionMode(QAbstractItemView::SingleSelection); history_->setEditTriggers(QAbstractItemView::NoEditTriggers); history_->setShowGrid(false);history_->horizontalHeader()->setDefaultAlignment(Qt::AlignLeft|Qt::AlignVCenter); history_->verticalHeader()->hide(); history_->horizontalHeader()->setStretchLastSection(true); history_->horizontalHeader()->setSectionResizeMode(0,QHeaderView::ResizeToContents); history_->horizontalHeader()->setSectionResizeMode(1,QHeaderView::Stretch); history_->horizontalHeader()->setSectionResizeMode(2,QHeaderView::ResizeToContents); history_->horizontalHeader()->setSectionResizeMode(3,QHeaderView::ResizeToContents); history_->setHorizontalHeaderLabels({"版本","记录时间","来源","状态"}); history_->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff); history_->setAccessibleName("内核历史版本"); layout->addWidget(history_);
    emptyHistory_=new QLabel("暂无历史版本");emptyHistory_->setProperty("secondary",true);layout->addWidget(emptyHistory_);
    technical_=new SettingsDisclosure("版本与校验详情",UiIcons::Glyph::Info);layout->addWidget(technical_);
    details_=new QPlainTextEdit; details_->setObjectName("coreUpdateDetails"); details_->setReadOnly(true); details_->setMinimumHeight(UiTheme::Spacing5*3); technical_->body()->addWidget(details_);technical_->hide();
    auto* tools=new WrapLayout; tools->setProperty("updateActionRow",true); useHistory_ = WindowParts::button("预检所选版本"); useHistory_->setObjectName("previewHistoryCore"); rollback_ = WindowParts::button("预检上次内核"); rollback_->setObjectName("rollbackCoreUpdate"); clean_ = WindowParts::button("清理未使用副本"); clean_->setObjectName("cleanCoreCopies"); cancel_ = WindowParts::button("取消预检"); cancel_->setObjectName("cancelCorePreview"); tools->addWidget(useHistory_); tools->addWidget(rollback_); tools->addWidget(clean_); tools->addWidget(cancel_); layout->addLayout(tools); hint_=new QLabel; hint_->setObjectName("coreUpdateHint"); hint_->setTextFormat(Qt::PlainText); hint_->setWordWrap(true); layout->addWidget(hint_); auto* buttons=new QDialogButtonBox(QDialogButtonBox::Close); buttons->button(QDialogButtonBox::Close)->setText("关闭"); apply_=buttons->addButton("应用此版本",QDialogButtonBox::AcceptRole); apply_->setObjectName("applyCoreUpdate"); apply_->setProperty("primary",true); outer->addWidget(buttons);
    connect(buttons,&QDialogButtonBox::rejected,this,&QDialog::reject); connect(apply_,&QPushButton::clicked,this,[this] { const auto token=token_; token_.clear(); saving_=true; claim_.arm(OperationId::CoreUpdate,this);updateActions(); controller_->applyCoreUpdate(token); }); connect(preview_,&QPushButton::clicked,this,&CoreUpdateDialog::inspect); connect(browse_,&QPushButton::clicked,this,[this] { const auto file=QFileDialog::getOpenFileName(this,"选择本地Mihomo",{},"Windows程序 (*.exe)"); if (!file.isEmpty()) path_->setText(file); }); connect(path_,&QLineEdit::textChanged,this,[this] { token_.clear();details_->clear();technical_->setSummary({}); updateActions(); });
    connect(rollback_,&QPushButton::clicked,this,[this] { path_->setText(controller_->settings().previousCorePath); inspect(); }); connect(useHistory_,&QPushButton::clicked,this,[this] { const auto rows=history_->selectionModel()->selectedRows(); if (rows.isEmpty()) return; const auto path=history_->item(rows.first().row(),0)->data(Qt::UserRole).toString(); if (path==controller_->settings().corePath) { hint_->setText("这是当前内核，无需重复应用。"); return; } path_->setText(path); inspect(); }); connect(history_,&QTableWidget::itemSelectionChanged,this,[this] { updateActions(); }); connect(history_,&QTableWidget::itemDoubleClicked,this,[this] { useHistory_->click(); }); connect(cancel_,&QPushButton::clicked,controller,&AppController::cancelCoreUpdatePreview); connect(clean_,&QPushButton::clicked,this,[this] { cleaning_=true;claim_.arm(OperationId::CoreUpdate,this); updateActions(); controller_->cleanCoreCopies(); });
    connect(controller,&AppController::stateChanged,this,[this] { rebuildHistory(); updateActions(); }); connect(controller,&AppController::profilesChanged,this,[this] { rebuildHistory(); updateActions(); }); connect(controller,&AppController::operationFinished,this,[this](bool ok,const QString& message,OperationId id) { if (!claim_.onFinished(ok,message,id))return;if (cleaning_) { cleaning_=false; hint_->setText(ok?"已清理未使用且清单完整的内核副本；当前、上次和历史中的副本保留":message); rebuildHistory(); updateActions(); } else if (saving_) { saving_=false; if (ok) accept(); else { hint_->setText(message+"；重新预检后可再试"); updateActions(); } } }); DialogDraftGuard::protect(this,[this] { return !path_->text().isEmpty()||!token_.isEmpty(); },[this] { return saving_||cleaning_; }); rebuildHistory(); updateActions();
}
CoreUpdateDialog::~CoreUpdateDialog() { if (previewing_) controller_->cancelCoreUpdatePreview(); }
void CoreUpdateDialog::inspect() {
    token_.clear();details_->clear();technical_->setSummary({}); previewing_=true; hint_->setText("正在建立副本并预检版本…"); updateActions(); const QPointer<CoreUpdateDialog> guard(this);
    controller_->previewCoreUpdate(path_->text().trimmed(),[guard](Result result) { if (guard) guard->presentPreview(result); });
}
void CoreUpdateDialog::presentPreview(Result result) {
    previewing_=false;
    if (!result.ok) { hint_->setText(result.error); updateActions(); return; }
    path_->setText(result.data.value("path").toString()); token_=result.data.value("token").toString();
    technical_->setSummary("预检 "+result.data.value("version").toString());
    details_->setPlainText("预检版本："+result.data.value("version").toString()+"\n文件大小："+QString::number(result.data.value("bytes").toDouble(),'f',0)+" B\nSHA-256："+result.data.value("sha256").toString()+"\n独立副本："+result.data.value("path").toString());
    hint_->setText("预检通过，可应用此版本。"); updateActions();
}
void CoreUpdateDialog::rebuildHistory() {
    const auto& settings=controller_->settings(); history_->setRowCount(settings.coreHistory.size());
    for (int row=0;row<settings.coreHistory.size();++row) {
        const auto& entry=settings.coreHistory[row]; const bool current=entry.path==settings.corePath;
        auto* version=new QTableWidgetItem(entry.version); version->setData(Qt::UserRole,entry.path); version->setToolTip(entry.sha256); version->setData(Qt::AccessibleTextRole,entry.version+(current?QString("，当前版本"):QString()));
        auto* time=new QTableWidgetItem(QDateTime::fromString(entry.recordedAt,Qt::ISODate).toLocalTime().toString("yyyy-MM-dd HH:mm"));
        auto* origin=new QTableWidgetItem(entry.source=="official"?QString("官方"):entry.source=="local"?QString("本地"):entry.source=="rollback"?QString("切换前"):QString("随包"));
        auto* state=new QTableWidgetItem(current?QString("当前"):entry.path==settings.previousCorePath?QString("上次"):QString());
        for (auto* item:{version,time,origin,state}) item->setFlags(item->flags()&~Qt::ItemIsEditable);
        history_->setItem(row,0,version); history_->setItem(row,1,time); history_->setItem(row,2,origin); history_->setItem(row,3,state);
    }
    history_->setVisible(history_->rowCount()>0);emptyHistory_->setVisible(history_->rowCount()==0);
    if (history_->rowCount()&&history_->selectionModel()->selectedRows().isEmpty()) history_->selectRow(0);
    // 表高随历史行数变化（上限来自存储的 8 条），不再固定 112；窗口滚动由 coreUpdateScroll 承担。
    const int rows=qMax(0,history_->rowCount());
    history_->setFixedHeight(history_->horizontalHeader()->sizeHint().height()+
        rows*history_->verticalHeader()->defaultSectionSize()+2);
}
void CoreUpdateDialog::updateActions() { const bool available=!controller_->state().busy&&!controller_->state().readOnly&&!controller_->state().exiting&&!previewing_&&!saving_&&!cleaning_; hint_->setVisible(!hint_->text().isEmpty());technical_->setVisible(!details_->toPlainText().isEmpty());checkOfficial_->setEnabled(available);downloadOfficial_->setVisible(officialChecked_);apply_->setVisible(!token_.isEmpty()||saving_);cancel_->setVisible(previewing_);useHistory_->setVisible(history_->rowCount()>0);rollback_->setVisible(!controller_->settings().previousCorePath.isEmpty()&&controller_->settings().previousCorePath!=controller_->settings().corePath); downloadOfficial_->setEnabled(available&&officialChecked_); preview_->setEnabled(available&&!path_->text().trimmed().isEmpty()); browse_->setEnabled(available); path_->setEnabled(available); apply_->setEnabled(available&&!token_.isEmpty()); rollback_->setEnabled(available&&!controller_->settings().previousCorePath.isEmpty()&&controller_->settings().previousCorePath!=controller_->settings().corePath); useHistory_->setEnabled(available&&history_->rowCount()>0&&!history_->selectionModel()->selectedRows().isEmpty()); clean_->setEnabled(available); cancel_->setEnabled(previewing_); }
}
