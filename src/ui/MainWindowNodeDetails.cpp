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
#include "ViewIds.h"
#include "WebsiteTestsPage.h"
#include <QtWidgets>

namespace banapig {
using namespace WindowParts;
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
    drawer->clearContent();
    drawer->setHeader(name, QString("%1 · 节点详情").arg(group));
    const auto region = NodePresentation::location(name);
    drawer->addKeyValue("策略组", group);
    drawer->addKeyValue("类型", node.value("all").isArray() ? QString("子策略组") : node.value("type").toString("未知"));
    drawer->addKeyValue("位置", region.code.isEmpty() ? QString("未识别（按名称判断，不代表实际 IP）") : region.label + " · " + region.code);
    auto* latencyValue=drawer->addKeyValue("延迟", model_.data(model_.index(model_.names().indexOf(name), 2)).toString());
    drawer->addKeyValue("选择状态", automatic ? (name == object.value("now").toString() ? QString("内核当前选路") : QString("未被选中"))
                                             : name == object.value("now").toString() ? QString("当前生效") : QString("未选中"));
    drawer->addHint(automatic ? QString("该策略组由内核按规则自动选路，不能通过点击成员强制改写当前结果。")
                              : QString("延迟只表示最近一次测速结果，不代表所有网站的实际访问性能。"));
    drawer->addKeyValue("测试目标",controller_->groupTestUrl(group));
    auto* operations=new QWidget; auto* column=new QVBoxLayout(operations); column->setContentsMargins(0,0,0,0); column->setSpacing(8); auto* rows=PrototypeUi::group(column,"操作");
    const auto profile=controller_->state().activeProfile; QString version; for (const auto& item:controller_->profiles()) if (item.id==profile) version=item.active;
    const auto url=controller_->groupTestUrl(group);
    const auto contextCurrent=[this,profile,version,group,url] { if (controller_->state().activeProfile!=profile||controller_->groupTestUrl(group)!=url) return false; for (const auto& item:controller_->profiles()) if (item.id==profile) return item.active==version; return false; };
    connect(controller_,&AppController::nodeDelay,latencyValue,[this,latencyValue,name,group](const QString& tested,int delay,const QString& error) { if (tested==name&&controller_->lastNodeTestUrl()==controller_->groupTestUrl(group)) latencyValue->setText(error.isEmpty()?QString("%1 ms").arg(delay):error); });
    auto* favorite=PrototypeUi::row(rows,"nodeDetailsFavorite","收藏节点",UiIcons::Glyph::Layers);
    const auto updateFavorite=[this,favorite,profile,name] { const bool saved=controller_->nodePreferences(profile).value("favorites").toArray().contains(name); favorite->setTitle(saved?"取消收藏":"收藏节点"); };
    connect(controller_,&AppController::profilesChanged,favorite,updateFavorite); updateFavorite();
    connect(favorite,&QPushButton::clicked,this,[this,profile,name,contextCurrent] {
        if (!contextCurrent()) return;
        const auto expected=controller_->nodePreferences(profile); auto next=expected; auto values=next.value("favorites").toArray();
        if (values.contains(name)) { for (int i=values.size()-1;i>=0;--i) if (values[i].toString()==name) values.removeAt(i); } else values.append(name);
        next["favorites"]=values; controller_->updateNodePreferences(profile,next,expected);
    });
    auto* retest=PrototypeUi::row(rows,"nodeDetailsRetest","重新测试",UiIcons::Glyph::Gauge);
    const auto enabled=[this,retest,favorite,contextCurrent] { const auto& state=controller_->state(); const bool valid=state.ready&&contextCurrent()&&!state.busy&&!state.exiting; retest->setEnabled(valid&&!controller_->testingNodes()); favorite->setEnabled(valid&&!state.readOnly); };
    connect(controller_,&AppController::stateChanged,retest,enabled); connect(controller_,&AppController::delayProgress,retest,enabled); enabled();
    connect(retest,&QPushButton::clicked,this,[this,name,group,contextCurrent] { if (contextCurrent()) controller_->testNodes({name},group); });
    auto* websites=PrototypeUi::row(rows,"nodeDetailsWebsites","测试网站",UiIcons::Glyph::Globe);
    const auto updateWebsites=[this,websites,contextCurrent,name] {
        websites->setEnabled(contextCurrent() && controller_->state().ready
            && !controller_->websiteTests()->running() && controller_->websiteNode(name)==name);
    };
    connect(controller_,&AppController::stateChanged,websites,updateWebsites);
    updateWebsites();
    connect(websites,&QPushButton::clicked,this,[this,drawer,name,contextCurrent] {
        if (!contextCurrent() || controller_->websiteTests()->running()) return;
        drawer->close();
        navigate(Route{ViewIds::ProxyTests,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Proxy});
        websitePage_->suggestNode(name);
    });
    drawer->addWidget(operations);
    drawer->open();
}

}
