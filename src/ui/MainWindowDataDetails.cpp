// CONTRACT owner=ui layer=ui
// invariant: traffic and website details reuse existing controller sessions
// forbidden: issuing writes during refresh, navigation or traffic sampling
// lifecycle: the hidden traffic host owns the chart between dialog visits
// tests: overview_readonly_tests, ui_components, appearance_tests
// spec: docs/adr/0093-overview-quick-controls.md
#include <QCoreApplication>
#include "MainWindow.h"
#include "WebsiteTestsPage.h"
#include "app/AccessCheckSession.h"
#include "OverviewAccessCheck.h"
#include "WebsiteTargetsDialog.h"
#include "TaskDialog.h"
#include "OverviewTrafficPanel.h"
#include "SidebarTraffic.h"
#include "ViewIds.h"
#include "UiText.h"
#include "UiTheme.h"
#include "app/AppController.h"
#include <QBoxLayout>
namespace banapig {
QWidget* MainWindow::accessCheckPanel(QWidget* parent) {
    const auto host=qobject_cast<QDialog*>(parent);
    return new OverviewAccessCheck(controller_,[this,host](const AccessCheckResult& result){
        if (host) host->accept();
        switch(result.outcome){
            case AccessCheckOutcome::ProxyOff:
                requestProxyEnabled(true);
                break;
            case AccessCheckOutcome::CurrentPathFailed:
                navigate(workspaceRoute(WorkspaceArea::Proxy,WorkspacePage::Run));
                break;
            case AccessCheckOutcome::ProxyFailed:
                navigate(Route{ViewIds::ProxyTests,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Proxy});
                websitePage_->suggestNode(controller_->websiteNode(controller_->homeNode()));
                websitePage_->focusTarget(result.target.id);
                break;
            default:
                break;
        }
    },
        [this,host] {
            auto* editor=new WebsiteTargetsDialog(controller_,host?static_cast<QWidget*>(host):this);
            if (host) {
                editor->setAttribute(Qt::WA_DeleteOnClose);
                editor->open();
            } else {
                presentTaskDialog(editor);
            }
        },parent);
}

void MainWindow::openWebsiteAccessChecks() {
    if (auto* existing=findChild<QDialog*>("websiteAccessChecksDialog")) {
        existing->raise();
        existing->activateWindow();
        return;
    }
    auto* dialog=new TaskDialog(this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setObjectName("websiteAccessChecksDialog");
    UiText::set(dialog,"windowTitle",localized("OverviewAccessCheck","Access checks"));
    auto* body=new QVBoxLayout(dialog);
    body->setContentsMargins(UiTheme::Spacing3,UiTheme::Spacing3,UiTheme::Spacing3,UiTheme::Spacing3);
    body->addWidget(accessCheckPanel(dialog));
    dialog->open();
}

void MainWindow::openTrafficDetails() {
    // Reuse the live chart so a new window keeps the samples already gathered.
    if (auto* existing=findChild<QDialog*>("trafficDetailsDialog")) {
        existing->raise();
        existing->activateWindow();
        return;
    }
    auto* chart=findChild<QWidget*>("overviewTrafficPanel");
    if (!chart) return;
    auto* original=qobject_cast<QVBoxLayout*>(chart->parentWidget()->layout());
    if (!original) return;
    const int index=original->indexOf(chart);
    auto* dialog=new TaskDialog(this);
    dialog->setObjectName("trafficDetailsDialog");
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    UiText::set(dialog,"windowTitle",localized("OverviewTrafficPanel","Traffic trend"));
    auto* body=new QVBoxLayout(dialog);
    body->setContentsMargins(UiTheme::Spacing3,UiTheme::Spacing3,UiTheme::Spacing3,UiTheme::Spacing3);
    body->addWidget(chart);
    connect(dialog,&QDialog::finished,original,[original,chart,index] {original->insertWidget(index,chart);});
    dialog->open();
}

QWidget* MainWindow::trafficHost() {
    // Keep the series alive between visits to the sidebar dialog.
    auto* host=new QWidget;
    auto* layout=new QVBoxLayout(host);
    auto* trafficPanel=new OverviewTrafficPanel;
    trafficPanel->setSummaryOnly();
    layout->addWidget(trafficPanel);
    UiText::set(trafficPanel,"toolTip",localized("Overview","Only traffic managed by the app is counted; Windows direct traffic is not included"));
    const auto refreshTraffic=[this,trafficPanel] {
        OverviewTrafficPanel::Data data;
        const auto& app=controller_->state();
        const auto rates=controller_->trafficRates();
        data.totals=controller_->trafficSnapshot();
        data.proxyUpRate=rates.proxyUp;
        data.proxyDownRate=rates.proxyDown;
        data.tunnelUpRate=rates.tunnelUp;
        data.tunnelDownRate=rates.tunnelDown;
        data.proxyRateKnown=rates.proxyKnown;
        data.tunnelRateKnown=rates.tunnelKnown;
        // 空态区分「未启动」与「已启动但还没有采样」：只看链路运行态，不猜数据。
        data.proxyRunning=app.core==CoreState::Running;
        const auto link=controller_->tunnelLink();
        data.tunnelRunning=link&&link->session==LinkSession::Running;
        data.sampledAt=controller_->trafficSampledAt();
        trafficPanel->setData(data);
        sidebarTraffic_->setTrends(trafficPanel->seriesFor(TrafficLink::Proxy),trafficPanel->seriesFor(TrafficLink::Tunnel));
    };
    connect(controller_,&AppController::trafficChanged,host,refreshTraffic);
    refreshTraffic();
    return host;
}
}
