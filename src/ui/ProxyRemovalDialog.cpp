// CONTRACT owner=ui layer=ui
// invariant: impact is a cached observation; only a fresh parent draft may stage removal
// forbidden: querying impact on retranslation, parsing translated tags, Controller or OS writes
// lifecycle: parent guards async delivery; callbacks run on UI thread; no publication is owned here
// tests: proxy_edits_tests, node_links_tests
// spec: docs/adr/0095-qt-internationalization.md
#include "ProxyRemovalDialog.h"
#include "TaskFooter.h"
#include "WindowUiFactories.h"
#include "common/TranslationScope.h"
#include <QCoreApplication>
#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QVBoxLayout>
namespace banapig {
ProxyRemovalDialog::ProxyRemovalDialog(QString name,bool ownDialer,std::function<bool()> current,std::function<bool()> available,std::function<void()> stage,QWidget* parent)
    :TaskDialog(parent),name_(std::move(name)),ownDialer_(ownDialer),current_(std::move(current)),available_(std::move(available)){
    setAttribute(Qt::WA_DeleteOnClose);setObjectName("proxyRemovalDialog");setTaskWindowKind(TaskWindowKind::ListEditor);auto* layout=new QVBoxLayout(this);WindowParts::dialogInsets(layout);
    summary_=new QLabel;summary_->setObjectName("proxyRemovalSummary");summary_->setTextFormat(Qt::PlainText);summary_->setWordWrap(true);layout->addWidget(summary_);
    references_=new QListWidget;references_->setObjectName("proxyRemovalReferences");references_->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);references_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);references_->setTextElideMode(Qt::ElideRight);layout->addWidget(references_,1);
    boundary_=new QLabel;boundary_->setObjectName("proxyRemovalBoundary");boundary_->setTextFormat(Qt::PlainText);boundary_->setWordWrap(true);layout->addWidget(boundary_);
    auto* actions=new TaskFooter(QDialogButtonBox::Cancel);stage_=actions->addButton(QString(),QDialogButtonBox::AcceptRole);stage_->setObjectName("stageProxyRemoval");layout->addWidget(actions);
    connect(actions,&QDialogButtonBox::rejected,this,&QDialog::reject);connect(actions,&QDialogButtonBox::accepted,this,[this,stage=std::move(stage)]{
        updateAvailability();if(!stage_->isEnabled()||!current_()||!available_())return;stage();accept();
    });
    const auto retranslate=[this,actions]{setWindowTitle(QCoreApplication::translate("ProxyRemoval","Removal impact · %1").arg(name_));actions->setActionText(QDialogButtonBox::Cancel,QCoreApplication::translate("ProxyRemoval","Back to edit"));stage_->setText(QCoreApplication::translate("ProxyRemoval","Add removal to draft"));render();};
    auto* language=new TranslationScope(this);language->bind(this,retranslate);retranslate();updateAvailability();
}
void ProxyRemovalDialog::setImpact(Result result){
    impact_=std::move(result);references_->clear();if(impact_->ok){const auto rows=impact_->data.value("references").toArray();for(int i=0;i<qMin(100,int(rows.size()));++i){
        const auto row=rows[i].toObject();auto* item=new QListWidgetItem(references_);item->setData(Qt::UserRole,row.value("kind").toString());item->setData(Qt::UserRole+1,row.value("name").toString());
    }}
    updateAvailability();
}
void ProxyRemovalDialog::updateAvailability(){stale_=!current_();stage_->setEnabled(impact_&&impact_->ok&&!stale_&&available_());render();}
void ProxyRemovalDialog::render(){
    const bool incomplete=impact_&&impact_->ok&&impact_->data.value("incomplete").toBool();
    if(stale_)summary_->setText(QCoreApplication::translate("ProxyRemoval","The source or save state changed. Reopen this task; your draft is preserved."));
    else if(!impact_)summary_->setText(QCoreApplication::translate("ProxyRemoval","Analyzing static references in the current draft…"));
    else if(!impact_->ok)summary_->setText(impact_->error);
    else{
        const int total=impact_->data.value("total").toInt();summary_->setText(total?QCoreApplication::translate("ProxyRemoval","Static references found: %1. Adjust them before saving.%2").arg(total).arg(total>100?QCoreApplication::translate("ProxyRemoval"," Showing the first 100."):QString()):incomplete?QCoreApplication::translate("ProxyRemoval","No recognized static references found; some configuration remains unchecked."):QCoreApplication::translate("ProxyRemoval","No static references found."));
    }
    boundary_->setText((incomplete?QCoreApplication::translate("ProxyRemoval","Complex or dynamic configuration is not fully covered. This list shows recognized static references; final saving still requires core validation."):QCoreApplication::translate("ProxyRemoval","Checks static definitions and saved rules. Final saving validates the whole graph; staging does not change the running configuration."))+(ownDialer_?QCoreApplication::translate("ProxyRemoval"," The node's own dialer override will also be removed."):QString()));
    // Keep item identity, selection and scroll when only its localized prefix changes.
    for(int i=0;i<references_->count();++i){auto* item=references_->item(i);const auto kind=item->data(Qt::UserRole).toString();const auto text=(kind=="group"?QCoreApplication::translate("ProxyRemoval","Group · "):kind=="dialer"?QCoreApplication::translate("ProxyRemoval","Node dialer · "):QCoreApplication::translate("ProxyRemoval","Rule #"))+item->data(Qt::UserRole+1).toString();item->setText(text);item->setToolTip(text);}
}
}
