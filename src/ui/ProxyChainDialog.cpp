#include "common/TranslationScope.h"
#include <QSignalBlocker>
#include <QCoreApplication>
#include "UiText.h"
#include "TaskFooter.h"
#include "WindowUiFactories.h"
#include "TaskWorkspace.h"
#include "app/AppController.h"
#include "ChainPreview.h"
#include "EmptyState.h"
#include "DialogDraftGuard.h"
#include "ProxyChainDialog.h"
#include "ContextNote.h"
#include "CompactComboBox.h"
#include <QDialogButtonBox>
#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QVBoxLayout>
namespace banapig {
ProxyChainDialog::ProxyChainDialog(AppController* controller,const QString& id,QWidget* parent):TaskDialog(parent),controller_(controller),id_(id) {
    setTaskWindowKind(TaskWindowKind::ListEditor);
    QString name; for (const auto& p:controller->profiles()) if (p.id==id) { name=p.name; saved_=draft_=p.proxyEdits.value("dialers").toObject(); }
    setAttribute(Qt::WA_DeleteOnClose); setObjectName("proxyChainDialog"); TaskScrolling::declareEditorOwnsScrolling(this); UiText::set(this,"windowTitle",localized("ProxyChainDialog","Upstream proxy chain · %1").arg(name)); auto* layout=new QVBoxLayout(this); WindowParts::dialogInsets(layout);
    layout->addWidget(contextNote(localized("ProxyChainDialog","Choose how a node connects to its upstream."),localized("ProxyChainDialog","Choose the upstream node or proxy group used to reach each static node server. Traffic passes through the upstream first; indirect cycles are checked before saving. Dynamic provider nodes keep their source configuration.")));
    nodes_=new QListWidget; nodes_->setObjectName("chainNodes"); nodes_->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel); nodes_->setUniformItemSizes(true); empty_=createEmptyState(nodes_,QCoreApplication::translate("ProxyChainDialog","This profile has no static nodes with editable upstream links"),false); layout->addWidget(nodes_,1); auto* row=new QHBoxLayout; targetLabel_=UiText::label(localized("ProxyChainDialog","Connection upstream")); row->addWidget(targetLabel_); target_=new CompactComboBox; target_->setObjectName("chainTarget"); target_->addItem(QCoreApplication::translate("ProxyChainDialog","Use subscription or node definition"),QVariant()); target_->addItem(QCoreApplication::translate("ProxyChainDialog","No upstream (direct dial)"),QString()); row->addWidget(target_,1); layout->addLayout(row);
    preview_=new QLabel; preview_->setObjectName("chainFlowPreview"); preview_->setTextFormat(Qt::PlainText); preview_->setWordWrap(true); UiText::set(preview_,"accessibleName",localized("ProxyChainDialog","Proxy chain direction in the draft")); layout->addWidget(preview_);
    reset_ = WindowParts::button(localized("ProxyChainDialog","Use source definitions for all")); reset_->setObjectName("resetProxyDialers"); layout->addWidget(reset_,0,Qt::AlignLeft); hint_=UiText::label(localized("ProxyChainDialog","Reading nodes…")); hint_->setObjectName("chainHint"); hint_->setTextFormat(Qt::PlainText); hint_->setWordWrap(true); layout->addWidget(hint_);
    auto* buttons=new TaskFooter(QDialogButtonBox::Save|QDialogButtonBox::Cancel); save_=buttons->button(QDialogButtonBox::Save); buttons->setActionText(QDialogButtonBox::Save,localized("ProxyChainDialog","Save and validate")); save_->setObjectName("saveProxyDialers");  layout->addWidget(buttons);
    connect(buttons,&QDialogButtonBox::rejected,this,&QDialog::reject); connect(buttons,&QDialogButtonBox::accepted,this,[this] { saving_=true; updateActions(); controller_->updateProxyDialers(id_,draft_,saved_); });
    connect(controller,&AppController::operationFinished,this,[this](bool ok,const QString& message) { if (!saving_) return; saving_=false; if (ok) accept(); else { UiText::set(hint_,"text",LocalizedText::literal(message)); updateActions(); } }); connect(controller,&AppController::stateChanged,this,[this] { updateActions(); });
    connect(nodes_,&QListWidget::currentRowChanged,this,[this] { updateSelection(); }); connect(target_,&QComboBox::currentIndexChanged,this,[this](int index) { if (changing_||!nodes_->currentItem()) return; const auto name=nodes_->currentItem()->data(Qt::UserRole).toString(); if (index==0) draft_.remove(name); else draft_[name]=target_->currentData().toString(); updateActions(); });
    connect(reset_,&QPushButton::clicked,this,[this] { draft_={}; updateSelection(); });
    const QPointer<ProxyChainDialog> guard(this); controller->inspectProxyEntries(id,[guard](Result result) { if (!guard) return; guard->loaded_=result.ok; if (!result.ok) { UiText::set(guard->hint_,"text",result.errorMessage()); guard->updateActions(); return; } guard->observed_=result.data.value("dialers").toObject(); guard->sourceDialers_=result.data.value("source_dialers").toObject(); guard->groupMembers_=result.data.value("group_members").toObject(); for (const auto& target:result.data.value("targets").toArray()) guard->target_->addItem(target.toString(),target.toString()); for (const auto& node:result.data.value("node_names").toArray()) { auto* item=new QListWidgetItem(node.toString(),guard->nodes_); item->setData(Qt::UserRole,node.toString()); } if (guard->nodes_->count()) guard->nodes_->setCurrentRow(0); else UiText::set(guard->hint_,"text",LocalizedText{}); guard->updateActions(); }); updateActions();
    auto* language=new TranslationScope(this);language->bind(this,[this] {
        const QSignalBlocker blocker(target_);
        target_->setItemText(0,QCoreApplication::translate("ProxyChainDialog","Use subscription or node definition"));target_->setItemText(1,QCoreApplication::translate("ProxyChainDialog","No upstream (direct dial)"));
        empty_->setText(QCoreApplication::translate("ProxyChainDialog","This profile has no static nodes with editable upstream links"));
        updatePreview();
    });
    DialogDraftGuard::protect(this,[this] { return draft_!=saved_; },[this] { return saving_; });
}
void ProxyChainDialog::updateSelection() { changing_=true; if (nodes_->currentItem()) { const auto name=nodes_->currentItem()->data(Qt::UserRole).toString(); const auto value=draft_.value(name).toString(); target_->setCurrentIndex(!draft_.contains(name)?0:value.isEmpty()?1:qMax(0,target_->findData(value))); const auto observed=observed_.value(name).toString(); UiText::set(hint_,"text",LocalizedText::literal("%1%2").arg(localized("ProxyChainDialog","Saved upstream: ")).arg(observed.isEmpty()?localized("ProxyChainDialog","None (direct dial)"):LocalizedText::literal(observed))); } changing_=false; updateActions(); }
void ProxyChainDialog::updatePreview() { QSet<QString> nodes,targets; for (int i=0;i<nodes_->count();++i) nodes.insert(nodes_->item(i)->data(Qt::UserRole).toString()); for (int i=2;i<target_->count();++i) targets.insert(target_->itemData(i).toString()); const auto selected=nodes_->currentItem()?nodes_->currentItem()->data(Qt::UserRole).toString():QString(); const auto result=chainPreview(selected,sourceDialers_,draft_,nodes,targets,groupMembers_); preview_->setText(result.ok?result.data.value("preview").toString():result.error); preview_->setToolTip(result.ok?result.data.value("full").toString():result.error); }
void ProxyChainDialog::updateActions() { updatePreview(); const bool empty=loaded_&&nodes_->count()==0; empty_->setVisible(empty); targetLabel_->setVisible(!empty); target_->setVisible(!empty); preview_->setVisible(!empty); reset_->setVisible(!empty); const bool available=loaded_&&!saving_&&!controller_->state().busy&&!controller_->state().readOnly&&!controller_->state().exiting; target_->setEnabled(available&&nodes_->currentItem()); save_->setEnabled(available&&draft_!=saved_); reset_->setEnabled(available&&!draft_.isEmpty()); }
}
