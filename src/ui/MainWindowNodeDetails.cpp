// CONTRACT owner=ui layer=ui
// invariant: 节点详情绑定配置版本、组和测试地址；失效上下文不发写命令
// forbidden: 详情直接访问平台或存储；把浏览的节点当作当前运行节点
// lifecycle: 内容由 DetailsDrawer 持有；导航关闭详情，异步观测随控件销毁断开
// tests: ui_components, website_tests
// spec: docs/design/dual-link-ui-implementation.md
#include "MainWindow.h"
#include "app/AppController.h"
#include "DetailsDrawer.h"
#include "NodePresentation.h"
#include "PrototypeUi.h"
#include "UiIcons.h"
#include "UiText.h"
#include "ViewIds.h"
#include "WebsiteTestsPage.h"
#include "common/TranslationScope.h"
#include <QtWidgets>
#include <QPointer>
#include <memory>

namespace banapig {
using namespace WindowParts;
namespace {
// 打开时冻结的结构化快照；语言事件只按它重绘呈现，不重读控制器、不重建内容、不发命令。
struct NodeDetailsSnapshot {
    QString name,type;
    bool automatic=false;
    bool isGroup=false;
    bool current=false;
    bool favorite=false;
    bool latencyFailed=false;
    QString latencyText;
};
struct NodeDetailsView {
    std::shared_ptr<NodeDetailsSnapshot> snapshot;
    QPointer<QLabel> type,location,latency,selection,hint;
    QPointer<PrototypeUi::ActionRow> favorite,retest,websites;
};
void renderNodeDetails(const NodeDetailsView& view) {
    if (!view.snapshot) return;
    if (!view.type && !view.location && !view.latency && !view.selection && !view.hint && !view.favorite && !view.retest && !view.websites) return;
    const auto& snapshot=*view.snapshot;
    const auto region=NodePresentation::location(snapshot.name);
    const auto set=[&](QLabel* label,LocalizedText value) { if (label) UiText::set(label,"text",value); };
    set(view.type.data(), snapshot.isGroup?localized("Nodes","Nested group"):(snapshot.type.isEmpty()?localized("Nodes","Unknown"):LocalizedText::literal(snapshot.type)));
    set(view.location.data(), region.code.isEmpty()?localized("Nodes","Not identified (inferred from the name; not the actual IP)")
        :localized("Nodes","%1 · %2").arg(region.label).arg(region.code));
    set(view.latency.data(), snapshot.latencyFailed?localized("Nodes","Failed")
        :LocalizedText::literal(snapshot.latencyText.isEmpty()?QStringLiteral("—"):snapshot.latencyText));
    set(view.selection.data(), snapshot.automatic?(snapshot.current?localized("Nodes","Kernel selection"):localized("Nodes","Not selected by the kernel"))
        :(snapshot.current?localized("Nodes","Active"):localized("Nodes","Not selected")));
    set(view.hint.data(), snapshot.automatic?localized("Nodes","This policy group routes automatically by the core; clicking a member cannot override the current result.")
        :localized("Nodes","Latency only reflects the most recent speed test; it is not the actual access performance of every website."));
    if (view.favorite) view.favorite->setTitle((snapshot.favorite?localized("Nodes","Remove favorite"):localized("Nodes","Favorite node")).render());
    if (view.retest) view.retest->setTitle(localized("Nodes","Retest").render());
    if (view.websites) view.websites->setTitle(localized("Nodes","Test websites").render());
}
}
void MainWindow::showNodeDetails(const QString& name) {
    if (name.isEmpty()) return;
    const auto group = selectedGroup_;
    const auto object = controller_->proxies().value(group).toObject();
    const bool automatic = QStringList{"URLTest", "Fallback"}.contains(object.value("type").toString());
    const auto node = controller_->proxies().value(name).toObject();
    auto* drawer = qobject_cast<DetailsDrawer*>(detailsDrawer_.data());
    if (!drawer) {
        auto* host = findChild<QWidget*>("contentSurface");
        drawer = new DetailsDrawer(host);
        detailsDrawer_ = drawer;
    }
    // 上一份节点的语言回调随其控件一起失效；连接详情复用同一抽屉，不能留下悬挂指针。
    delete drawer->findChild<QObject*>("nodeDetailsLanguage");
    drawer->clearContent();
    const int row=model_.names().indexOf(name);
    drawer->setHeader(LocalizedText::literal(name), localized("Nodes","%1 · Node details").arg(group));
    drawer->addKeyValueRow(localized("Nodes","Policy group"),group);
    QLabel* typeValue=nullptr; drawer->addKeyValueRow(localized("Nodes","Type"),QString(),&typeValue); typeValue->setObjectName("nodeDetailType");
    QLabel* locationValue=nullptr; drawer->addKeyValueRow(localized("Nodes","Location"),QString(),&locationValue); locationValue->setObjectName("nodeDetailLocation");
    QLabel* latencyValue=nullptr; drawer->addKeyValueRow(localized("Nodes","Latency"),QString(),&latencyValue); latencyValue->setObjectName("nodeDetailLatency");
    QLabel* selectionValue=nullptr; drawer->addKeyValueRow(localized("Nodes","Selection"),QString(),&selectionValue); selectionValue->setObjectName("nodeDetailSelection");
    auto* hintLabel=drawer->addHint(QString()); hintLabel->setObjectName("nodeDetailHint");
    drawer->addKeyValueRow(localized("Nodes","Test target"),controller_->groupTestUrl(group));
    auto* operations=new QWidget; auto* column=new QVBoxLayout(operations); column->setContentsMargins(0,0,0,0); column->setSpacing(8);
    column->addSpacing(2);
    auto* actionsLabel=UiText::label(localized("Nodes","Actions"),operations); actionsLabel->setObjectName("prototypeSection"); UiTheme::applyTextRole(actionsLabel,UiTheme::TextRole::Section); actionsLabel->setProperty("secondary",true); column->addWidget(actionsLabel);
    auto* rows=PrototypeUi::group(column);
    const auto profile=controller_->state().activeProfile; QString version; for (const auto& item:controller_->profiles()) if (item.id==profile) version=item.active;
    const auto url=controller_->groupTestUrl(group);
    const auto contextCurrent=[this,profile,version,group,url] { if (controller_->state().activeProfile!=profile||controller_->groupTestUrl(group)!=url) return false; for (const auto& item:controller_->profiles()) if (item.id==profile) return item.active==version; return false; };
    auto* favorite=PrototypeUi::row(rows,"nodeDetailsFavorite",QString(),UiIcons::Glyph::Layers);
    auto* retest=PrototypeUi::row(rows,"nodeDetailsRetest",QString(),UiIcons::Glyph::Gauge);
    auto* websites=PrototypeUi::row(rows,"nodeDetailsWebsites",QString(),UiIcons::Glyph::Globe);
    auto snapshot=std::make_shared<NodeDetailsSnapshot>();
    snapshot->name=name; snapshot->type=node.value("type").toString(); snapshot->automatic=automatic;
    snapshot->isGroup=node.value("all").isArray(); snapshot->current=name==object.value("now").toString();
    snapshot->latencyFailed=row>=0 && model_.data(model_.index(row,0),ProxyTableModel::DelayFailed).toBool();
    snapshot->latencyText=row>=0?model_.data(model_.index(row,2)).toString():QString();
    NodeDetailsView view; view.snapshot=snapshot; view.type=typeValue; view.location=locationValue; view.latency=latencyValue; view.selection=selectionValue; view.hint=hintLabel; view.favorite=favorite; view.retest=retest; view.websites=websites;
    const auto render=[view] { renderNodeDetails(view); };
    auto* language=new TranslationScope(drawer); language->setObjectName("nodeDetailsLanguage"); language->bind(drawer,render);
    connect(controller_,&AppController::nodeDelay,latencyValue,[this,latencyValue,snapshot,render,name,group](const QString& tested,int delay,const QString& error) {
        if (tested!=name||controller_->lastNodeTestUrl()!=controller_->groupTestUrl(group)) return;
        snapshot->latencyFailed=false;
        snapshot->latencyText=error.isEmpty()?QString("%1 ms").arg(delay):error;
        render();
    });
    const auto updateFavorite=[this,profile,snapshot,render] {
        snapshot->favorite=controller_->nodePreferences(profile).value("favorites").toArray().contains(snapshot->name);
        render();
    };
    connect(controller_,&AppController::profilesChanged,favorite,updateFavorite); updateFavorite();
    connect(favorite,&QPushButton::clicked,this,[this,profile,snapshot,contextCurrent] {
        if (!contextCurrent()) return;
        const auto expected=controller_->nodePreferences(profile); auto next=expected; auto values=next.value("favorites").toArray();
        if (values.contains(snapshot->name)) { for (int i=values.size()-1;i>=0;--i) if (values[i].toString()==snapshot->name) values.removeAt(i); } else values.append(snapshot->name);
        next["favorites"]=values; controller_->updateNodePreferences(profile,next,expected);
    });
    const auto enabled=[this,retest,favorite,contextCurrent] { const auto& state=controller_->state(); const bool valid=state.ready&&contextCurrent()&&!state.busy&&!state.exiting; retest->setEnabled(valid&&!controller_->testingNodes()); favorite->setEnabled(valid&&!state.readOnly); };
    connect(controller_,&AppController::stateChanged,retest,enabled); connect(controller_,&AppController::delayProgress,retest,enabled); enabled();
    connect(retest,&QPushButton::clicked,this,[this,snapshot,group,contextCurrent] { if (contextCurrent()) controller_->testNodes({snapshot->name},group); });
    const auto updateWebsites=[this,websites,contextCurrent,snapshot] {
        websites->setEnabled(contextCurrent() && controller_->state().ready
            && !controller_->websiteTests()->running() && controller_->websiteNode(snapshot->name)==snapshot->name);
    };
    connect(controller_,&AppController::stateChanged,websites,updateWebsites);
    updateWebsites();
    connect(websites,&QPushButton::clicked,this,[this,drawer,snapshot,contextCurrent] {
        if (!contextCurrent() || controller_->websiteTests()->running()) return;
        drawer->close();
        navigate(Route{ViewIds::ProxyTests,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Proxy});
        websitePage_->suggestNode(snapshot->name);
    });
    render();
    drawer->addWidget(operations);
    drawer->open();
}

}
