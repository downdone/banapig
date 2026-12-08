// CONTRACT owner=ui layer=ui
// invariant: exact current leaf and global target select the existing generation-bound delay cache
// forbidden: implicit probes, copied network state, or cancelling another origin task
// lifecycle: scoped signal consumers; no new timer or network object
// tests: overview_readonly_tests, appearance_tests
// spec: docs/adr/0093-overview-quick-controls.md
#include "UiText.h"
#include "common/TranslationScope.h"
#include <QCoreApplication>
#include "OverviewNodeSummary.h"
#include "app/AppController.h"
#include "ElidedLabel.h"
#include "UiTheme.h"
#include "WindowUiFactories.h"
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QStyle>

namespace banapig {
namespace {
bool measurableNode(const AppController& controller,const QString& node){
    const auto type=controller.proxies().value(node).toObject().value("type").toString();
    return !controller.websiteNode(node).isEmpty()&&!QStringList{"Direct","Reject","RejectDrop","Pass"}.contains(type);
}
}
OverviewNodeSummary::OverviewNodeSummary(AppController* controller,QWidget* parent):QWidget(parent),controller_(controller){
    setObjectName("overviewCurrentNode");
    auto* row=new QHBoxLayout(this);row->setContentsMargins(0,0,0,0);row->setSpacing(UiTheme::Spacing3);
    node_=new ElidedLabel(this);node_->setObjectName("overviewCurrentNodeName");node_->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);
    latency_=new QLabel(this);latency_->setObjectName("overviewCurrentNodeDelay");latency_->setProperty("cardState",true);latency_->setProperty("secondary",true);
    UiTheme::applyTextRole(latency_,UiTheme::TextRole::Caption);
    test_=WindowParts::button(localized("OverviewNodeSummary","Test"),WindowParts::ButtonTier::Quiet);test_->setObjectName("overviewCurrentNodeTest");
    row->addWidget(node_,1);row->addWidget(latency_);row->addWidget(test_);
    connect(test_,&QPushButton::clicked,this,[this]{
        const auto node=controller_->homeNode();
        if(controller_->testingNodes()){
            if(requestedNode_==node&&!node.isEmpty())controller_->cancelTests();
            return;
        }
        if(!measurableNode(*controller_,node))return;
        requestedNode_=node;controller_->testNodes({node});
        if(!controller_->testingNodes())requestedNode_.clear();
        refresh();
    });
    const auto refresh=[this]{this->refresh();};
    connect(controller_,&AppController::stateChanged,this,refresh);
    connect(controller_,&AppController::proxiesChanged,this,refresh,Qt::QueuedConnection);
    connect(controller_,&AppController::trayDelaysChanged,this,refresh);
    connect(controller_,&AppController::trafficChanged,this,refresh);
    connect(controller_,&AppController::delayProgress,this,refresh);
    connect(controller_,&AppController::nodeTestsFinished,this,[this]{requestedNode_.clear();this->refresh();});
    connect(UiTheme::notifier(),&UiTheme::AppearanceNotifier::changed,this,refresh);
    // Language changes repaint existing observations; they do not start work.
    auto* language=new TranslationScope(this);language->bind(this,[this]{this->refresh();});
    this->refresh();
}
void OverviewNodeSummary::refresh(){
    const auto& state=controller_->state();const bool running=state.ready&&state.core==CoreState::Running;
    if(isHidden()==running)setVisible(running);
    if(!running)return;
    const auto node=controller_->homeNode();const auto value=controller_->trayNodeDelay(node);
    const bool measurable=measurableNode(*controller_,node);
    const bool own=controller_->testingNodes()&&!requestedNode_.isEmpty()&&requestedNode_==node;
    const bool pending=own||value.value("pending").toBool();const bool known=value.value("known").toBool();
    const int delay=value.value("delay").toInt(-1);
    const auto name=node.isEmpty()?QCoreApplication::translate("OverviewNodeSummary","Selected by policy"):node;
    const auto text=!measurable?QString("—"):pending?QCoreApplication::translate("OverviewNodeSummary","Testing…"):known?
        (delay>0?QString::number(delay)+" ms":QCoreApplication::translate("OverviewNodeSummary","Test failed")):value.value("cached").toBool()?QCoreApplication::translate("OverviewNodeSummary","Expired"):QCoreApplication::translate("OverviewNodeSummary","Not tested");
    const auto tone=pending?QString("warning"):known?(delay>0?QString("success"):QString("error")):QString();
    if(node_->text()!=name)node_->setText(name);
    const auto nodeHint=name+(state.mode=="rule"?QCoreApplication::translate("OverviewNodeSummary","\nActual member of the current proxy group; different rules may select different nodes"):QString());
    if(node_->toolTip()!=nodeHint)node_->setToolTip(nodeHint);
    if(latency_->text()!=text)latency_->setText(text);
    const auto hint=QCoreApplication::translate("OverviewNodeSummary","Node latency to the global test URL")+(value.value("measured_at").toString().isEmpty()?QString():"\n"+value.value("measured_at").toString())+
        (value.value("error").toString().isEmpty()?QString():"\n"+value.value("error").toString());
    if(latency_->toolTip()!=hint)latency_->setToolTip(hint);
    if(latency_->property("tone").toString()!=tone){latency_->setProperty("tone",tone);latency_->setProperty("secondary",tone.isEmpty());latency_->style()->unpolish(latency_);latency_->style()->polish(latency_);}
    UiText::set(test_,"text",own?localized("OverviewNodeSummary","Cancel"):localized("OverviewNodeSummary","Test"));
    test_->setEnabled(own||(!controller_->testingNodes()&&measurable&&!state.busy&&!state.exiting&&!state.readOnly));
    test_->setToolTip(controller_->testingNodes()&&!own?QCoreApplication::translate("OverviewNodeSummary","Another test is running; browsing and node switching remain available"):own?QCoreApplication::translate("OverviewNodeSummary","Cancel this node test"):QCoreApplication::translate("OverviewNodeSummary","Measure the current node latency to the global test URL"));
}
}
