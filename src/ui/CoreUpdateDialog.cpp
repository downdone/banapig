#include "UiText.h"
#include "common/TranslationScope.h"
#include "FormLayout.h"
#include "TaskFooter.h"
// CONTRACT owner=ui layer=ui
// invariant: preview tokens bind explicit candidates; only the claimed core-update receipt settles apply or cleanup
// forbidden: consuming unrelated receipts, changing active files directly, or bypassing preflight
// lifecycle: parent guards callbacks; pending apply and cleanup block dismissal; destruction cancels its preview
// tests: core_update_tests, core_history_tests, core_update_ui, flat_workspace_tests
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
    setAttribute(Qt::WA_DeleteOnClose); setObjectName("coreUpdateDialog"); UiText::set(this,"windowTitle",localized("CoreManager","Core manager"));setTaskWindowKind(TaskWindowKind::Selection); // 预检结果直接可见；历史集合保留独立工作面积。
    TaskScrolling::declareEditorOwnsScrolling(this);
    auto* outer=new QVBoxLayout(this); WindowParts::dialogInsets(outer);
    auto* scroll=new QScrollArea; scroll->setObjectName("coreUpdateScroll"); scroll->setWidgetResizable(true); scroll->setFrameShape(QFrame::NoFrame); scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto* body=new QWidget; auto* layout=new QVBoxLayout(body);layout->setContentsMargins(0,0,0,0);layout->setSizeConstraint(QLayout::SetMinimumSize);layout->setSpacing(UiTheme::Spacing3);
    auto* versionSection=new TaskSection(localized("CoreManager","Current core"));versionSection->setObjectName("coreVersionSection");layout->addWidget(versionSection);
    scroll->setWidget(body); outer->addWidget(scroll,1);
    auto* current=versionSection->heading();current->setObjectName("coreCurrentSummary");current->setWordWrap(false);current->setTextFormat(Qt::PlainText);current->setProperty("secondary",true);
    const auto refreshCurrent=[this,current]{const auto& state=controller_->state();UiText::set(current,"text",state.core==CoreState::Running&&!state.coreVersion.isEmpty()?LocalizedText::literal(state.coreVersion):localized("CoreManager","Not running"));current->setToolTip(controller_->settings().corePath);};
    connect(controller_,&AppController::stateChanged,current,refreshCurrent);refreshCurrent();
    checkOfficial_ = WindowParts::button(localized("CoreManager","Check for updates"));checkOfficial_->setObjectName("checkOfficialCore");UiText::set(checkOfficial_,"toolTip",localized("CoreManager","Check the official MetaCubeX/mihomo stable release. Preflight is required before applying; proxy TUN supports only the bundled fixed version."));
    downloadOfficial_ = WindowParts::button(localized("CoreManager","Download and preflight"));downloadOfficial_->setObjectName("downloadOfficialCore");versionSection->addHeaderAction(checkOfficial_);versionSection->addHeaderAction(downloadOfficial_);
    connect(checkOfficial_,&QPushButton::clicked,this,[this] { previewing_=true; officialChecked_=false;UiText::set(details_,"text",LocalizedText{}); token_.clear(); UiText::set(hint_,"text",localized("CoreManager","Checking the official MetaCubeX/mihomo stable release…")); updateActions(); const QPointer<CoreUpdateDialog> guard(this); controller_->checkOfficialCore([guard](Result result) { if (!guard) return; guard->previewing_=false; guard->officialChecked_=result.ok; if (result.ok) { UiText::set(guard->technical_->heading(),"text",localized("CoreManager","Official %1").arg(result.data.value("version").toString()));UiText::set(guard->details_,"text",localized("CoreManager","Official stable release: %1\nAsset: %2\nZIP SHA-256: %3\nRunning core: %4").arg(result.data.value("version").toString()).arg(result.data.value("asset").toString()).arg(result.data.value("sha256").toString()).arg(guard->controller_->state().coreVersion)); UiText::set(guard->hint_,"text",localized("CoreManager","Download the release to preflight and apply it.")); } else UiText::set(guard->hint_,"text",result.errorMessage()); guard->updateActions(); }); });
    connect(downloadOfficial_,&QPushButton::clicked,this,[this] { previewing_=true; token_.clear(); UiText::set(hint_,"text",localized("CoreManager","Downloading, verifying SHA-256 and preflighting a separate copy…")); updateActions(); const QPointer<CoreUpdateDialog> guard(this); controller_->downloadOfficialCore([guard](Result result) { if (guard) guard->presentPreview(result); }); });
    auto* fileForm=new FormLayout;fileForm->setContentsMargins(0,0,0,0);fileForm->setHorizontalSpacing(UiTheme::Spacing2);
    auto* row=new QHBoxLayout;row->setSpacing(UiTheme::Spacing2);path_=new QLineEdit;path_->setObjectName("coreUpdatePath");UiText::set(path_,"accessibleName",localized("CoreManager","Local core file"));path_->setMaxLength(4096);UiText::set(path_,"placeholderText",localized("CoreManager","Choose a local mihomo.exe"));row->addWidget(path_,1);
    browse_=WindowParts::quietButton(UiIcons::icon(UiIcons::Glyph::Folder),QString());UiText::set(browse_,"accessibleName",localized("CoreManager","Choose local core file"));UiText::set(browse_,"toolTip",localized("CoreManager","Choose local core file"));row->addWidget(browse_);
    preview_=WindowParts::button(localized("CoreManager","Preflight"));preview_->setObjectName("previewCoreUpdate");UiText::set(preview_,"accessibleName",localized("CoreManager","Preflight local core"));row->addWidget(preview_);fileForm->addRow(localized("CoreManager","Local file"),row);versionSection->body()->addLayout(fileForm);
    auto* historySection=new TaskSection(localized("CoreManager","Core versions"));historySection->setObjectName("coreHistorySection");layout->addWidget(historySection);
    // Current and previous come first; remaining receipts retain their bounded persisted order.
    history_=WindowParts::table(0,4); history_->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel); history_->setObjectName("coreHistory"); history_->setSelectionBehavior(QAbstractItemView::SelectRows); history_->setSelectionMode(QAbstractItemView::SingleSelection); history_->setEditTriggers(QAbstractItemView::NoEditTriggers); history_->setShowGrid(false);history_->horizontalHeader()->setDefaultAlignment(Qt::AlignLeft|Qt::AlignVCenter); history_->verticalHeader()->hide(); history_->horizontalHeader()->setStretchLastSection(true); history_->horizontalHeader()->setSectionResizeMode(0,QHeaderView::Stretch); history_->horizontalHeader()->setSectionResizeMode(1,QHeaderView::ResizeToContents); history_->horizontalHeader()->setSectionResizeMode(2,QHeaderView::ResizeToContents); history_->horizontalHeader()->setSectionResizeMode(3,QHeaderView::ResizeToContents);  history_->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff); UiText::set(history_,"accessibleName",localized("CoreManager","Core version list")); historySection->body()->addWidget(history_);
    emptyHistory_=UiText::label(localized("CoreManager","No core available"));emptyHistory_->setProperty("secondary",true);historySection->addHeaderAction(emptyHistory_);
    technical_=new TaskSection(localized("CoreManager","Version and verification details"));layout->addWidget(technical_);
    details_=new QLabel;details_->setObjectName("coreUpdateDetails");details_->setTextFormat(Qt::PlainText);details_->setWordWrap(true);details_->setTextInteractionFlags(Qt::TextSelectableByMouse);technical_->body()->addWidget(details_);technical_->hide();
    useHistory_=WindowParts::button(localized("CoreManager","Preflight and switch…"));useHistory_->setObjectName("previewHistoryCore");rollback_=WindowParts::button(localized("CoreManager","Preflight previous"));rollback_->setObjectName("rollbackCoreUpdate");historySection->addHeaderAction(useHistory_);historySection->addHeaderAction(rollback_);
    auto* maintenance=new QToolButton;maintenance->setObjectName("coreHistoryMenu");WindowParts::applyButtonTier(maintenance,WindowParts::ButtonTier::Quiet);maintenance->setIcon(UiIcons::icon(UiIcons::Glyph::More));maintenance->setIconSize(QSize(design::ShadowrocketStyle::icons.nav,design::ShadowrocketStyle::icons.nav));maintenance->setFixedSize(UiTheme::MinimumTarget,UiTheme::MinimumTarget);UiText::set(maintenance,"accessibleName",localized("CoreManager","Version maintenance"));UiText::set(maintenance,"toolTip",localized("CoreManager","Version maintenance"));maintenance->setPopupMode(QToolButton::InstantPopup);
    auto* menu=new QMenu(maintenance);clean_=menu->addAction(QString());UiText::set(clean_,"text",localized("CoreManager","Clean up unused copies"));clean_->setObjectName("cleanCoreCopies");maintenance->setMenu(menu);historySection->addHeaderAction(maintenance);
    hint_=new QLabel;hint_->setObjectName("coreUpdateHint");hint_->setTextFormat(Qt::PlainText);hint_->setWordWrap(true);layout->addWidget(hint_);
    auto* buttons=new TaskFooter(QDialogButtonBox::Close);cancel_=buttons->addButton(QString(),QDialogButtonBox::ActionRole);UiText::set(cancel_,"text",localized("CoreManager","Cancel preflight"));cancel_->setObjectName("cancelCorePreview");apply_=buttons->addButton(QString(),QDialogButtonBox::AcceptRole);UiText::set(apply_,"text",localized("CoreManager","Apply this version"));apply_->setObjectName("applyCoreUpdate");buttons->setPrimaryAction(apply_);outer->addWidget(buttons);
    connect(buttons,&QDialogButtonBox::rejected,this,&QDialog::reject); connect(apply_,&QPushButton::clicked,this,[this] { const auto token=token_; token_.clear(); saving_=true; claim_.arm(OperationId::CoreUpdate,this);updateActions(); controller_->applyCoreUpdate(token); }); connect(preview_,&QPushButton::clicked,this,&CoreUpdateDialog::inspect); connect(browse_,&QPushButton::clicked,this,[this] { const auto file=QFileDialog::getOpenFileName(this,localized("CoreManager","Choose local Mihomo").render(),{},localized("CoreManager","Windows programs (*.exe)").render()); if (!file.isEmpty()) path_->setText(file); }); connect(path_,&QLineEdit::textChanged,this,[this] { token_.clear();UiText::set(details_,"text",LocalizedText{});UiText::set(technical_->heading(),"text",LocalizedText{}); updateActions(); });
    connect(rollback_,&QPushButton::clicked,this,[this] { path_->setText(controller_->settings().previousCorePath); inspect(); }); connect(useHistory_,&QPushButton::clicked,this,[this] { const auto rows=history_->selectionModel()->selectedRows(); if (rows.isEmpty()) return; const auto path=history_->item(rows.first().row(),0)->data(Qt::UserRole).toString(); if (path==controller_->settings().corePath) { UiText::set(hint_,"text",localized("CoreManager","This is the current core; applying it again is unnecessary.")); return; } path_->setText(path); inspect(); }); connect(history_,&QTableWidget::itemSelectionChanged,this,[this] { updateActions(); }); connect(history_,&QTableWidget::itemDoubleClicked,this,[this] { useHistory_->click(); }); connect(cancel_,&QPushButton::clicked,controller,&AppController::cancelCoreUpdatePreview); connect(clean_,&QAction::triggered,this,[this] { cleaning_=true;claim_.arm(OperationId::CoreUpdate,this); updateActions(); controller_->cleanCoreCopies(); });
    connect(controller,&AppController::stateChanged,this,[this] { rebuildHistory(); updateActions(); }); connect(controller,&AppController::profilesChanged,this,[this] { rebuildHistory(); updateActions(); }); connect(controller,&AppController::operationReceipt,this,[this](const Result& receipt,OperationId id) { if (!claim_.onFinished(receipt,id))return;const bool ok=receipt.ok;if (cleaning_) { cleaning_=false; UiText::set(hint_,"text",ok?localized("CoreManager","Removed unused core copies with complete manifests; current, previous and historical copies were kept"):receipt.messageText()); rebuildHistory(); updateActions(); } else if (saving_) { saving_=false; if (ok) accept(); else { UiText::set(hint_,"text",localized("CoreManager","%1; run preflight again before retrying").arg(receipt.messageText())); updateActions(); } } }); DialogDraftGuard::protect(this,[this] { return !path_->text().isEmpty()||!token_.isEmpty(); },[this] { return saving_||cleaning_; });auto* language=new TranslationScope(this);language->bind(this,[this]{renderHistory();}); rebuildHistory();renderHistory(); updateActions();
}
CoreUpdateDialog::~CoreUpdateDialog() { if (previewing_) controller_->cancelCoreUpdatePreview(); }
void CoreUpdateDialog::inspect() {
    token_.clear();UiText::set(details_,"text",LocalizedText{});UiText::set(technical_->heading(),"text",LocalizedText{}); previewing_=true; UiText::set(hint_,"text",localized("CoreManager","Creating a separate copy and preflighting its version…")); updateActions(); const QPointer<CoreUpdateDialog> guard(this);
    controller_->previewCoreUpdate(path_->text().trimmed(),[guard](Result result) { if (guard) guard->presentPreview(result); });
}
void CoreUpdateDialog::presentPreview(Result result) {
    previewing_=false;
    if (!result.ok) { UiText::set(hint_,"text",result.errorMessage()); updateActions(); return; }
    path_->setText(result.data.value("path").toString()); token_=result.data.value("token").toString();
    UiText::set(technical_->heading(),"text",localized("CoreManager","Preflight %1").arg(result.data.value("version").toString()));
    UiText::set(details_,"text",localized("CoreManager","Preflight version: %1\nFile size: %2 B\nSHA-256: %3\nSeparate copy: %4").arg(result.data.value("version").toString()).arg(QString::number(result.data.value("bytes").toDouble(),'f',0)).arg(result.data.value("sha256").toString()).arg(result.data.value("path").toString()));
    UiText::set(hint_,"text",localized("CoreManager","Preflight passed. You can apply this version.")); updateActions();
}
void CoreUpdateDialog::rebuildHistory() {
    const auto& settings=controller_->settings();QString selected;
    const auto selection=history_->selectionModel()->selectedRows();
    if(!selection.isEmpty()&&history_->item(selection.first().row(),0))selected=history_->item(selection.first().row(),0)->data(Qt::UserRole).toString();
    const QSignalBlocker blocker(history_);const auto rows=coreVersionRows(settings,controller_->state());history_->setRowCount(rows.size());
    int selectedRow=-1;
    for(int row=0;row<rows.size();++row){const auto& entry=rows[row];
        auto* version=new QTableWidgetItem(entry.version);version->setData(Qt::UserRole,entry.path);version->setToolTip(entry.path);version->setData(Qt::AccessibleTextRole,entry.version+"; "+entry.status);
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

void CoreUpdateDialog::renderHistory(){
    history_->setHorizontalHeaderLabels({localized("CoreManager","Version").render(),localized("CoreManager","Recorded").render(),localized("CoreManager","Source").render(),localized("CoreManager","Status").render()});
    const auto rows=coreVersionRows(controller_->settings(),controller_->state());
    for(int row=0;row<history_->rowCount();++row){
        auto* version=history_->item(row,0);if(!version)continue;const auto path=version->data(Qt::UserRole).toString();
        for(const auto& entry:rows)if(entry.path==path){version->setText(entry.version);version->setData(Qt::AccessibleTextRole,entry.version+" · "+entry.status);history_->item(row,2)->setText(entry.source);history_->item(row,3)->setText(entry.status);break;}
    }
}

void CoreUpdateDialog::updateActions() { const bool available=!controller_->state().busy&&!controller_->state().readOnly&&!controller_->state().exiting&&!previewing_&&!saving_&&!cleaning_; hint_->setVisible(!hint_->text().isEmpty());technical_->setVisible(!details_->text().isEmpty());checkOfficial_->setEnabled(available);downloadOfficial_->setVisible(officialChecked_);apply_->setVisible(!token_.isEmpty()||saving_);cancel_->setVisible(previewing_);useHistory_->setVisible(history_->rowCount()>0);rollback_->setVisible(!controller_->settings().previousCorePath.isEmpty()&&controller_->settings().previousCorePath!=controller_->settings().corePath); downloadOfficial_->setEnabled(available&&officialChecked_); preview_->setEnabled(available&&!path_->text().trimmed().isEmpty()); browse_->setEnabled(available); path_->setEnabled(available); apply_->setEnabled(available&&!token_.isEmpty()); rollback_->setEnabled(available&&!controller_->settings().previousCorePath.isEmpty()&&controller_->settings().previousCorePath!=controller_->settings().corePath); useHistory_->setEnabled(available&&!history_->selectionModel()->selectedRows().isEmpty()&&history_->item(history_->selectionModel()->selectedRows().first().row(),0)->data(Qt::UserRole).toString()!=controller_->settings().corePath); clean_->setEnabled(available); cancel_->setEnabled(previewing_); }
}
