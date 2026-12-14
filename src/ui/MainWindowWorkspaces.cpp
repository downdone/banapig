#include <QCoreApplication>
#include "MainWindow.h"
#include "ActivityTableModel.h"
#include "domain/TrafficLedger.h"
#include "NavigationButton.h"
#include "WorkspaceSwitcher.h"
#include "SidebarLayout.h"
#include "TrayController.h"
#include "domain/TunnelMetrics.h"
#include "SidebarTraffic.h"
#include "ImportDialog.h"
#include "TunnelProfilesPage.h"
#include "OverviewProjection.h"
#include "OverviewTrafficPanel.h"
#include "StatusShape.h"
#include "StatusSentence.h"
#include "ViewIds.h"
#include "WindowUiFactories.h"
#include "UiIcons.h"
#include "UiTheme.h"
#include "app/AppController.h"
#include <QDateTime>
#include <QEvent>
#include <QBoxLayout>
#include <QFrame>
#include <QGridLayout>
#include <QHeaderView>
#include <QJsonArray>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QTableWidget>
#include <QSignalBlocker>
#include <QStackedWidget>
#include <QTabBar>
#include <QToolButton>
#include <QVBoxLayout>
#include <QTimer>
#include <algorithm>
#include <functional>

namespace banapig {
namespace {
using Glyph=UiIcons::Glyph;
using Tone=WorkspaceTone;

// 总览状态卡断点（P4.2）：内容宽度低于该值时两张卡改为上下堆叠，让 840×560 与
// 120% 字号下的状态/行动仍有完整宽度；这是布局断点，不随主题或 DPI 变化。
inline constexpr int kOverviewCardsStackBelow = 760;

// 尺寸变化转发器：QBoxLayout 不监听父窗口尺寸，用它把视口 resize 转成重排动作。


using Activity=WorkspaceActivity;

Activity workspaceActivity(const OverviewStatus& status) {
    // Navigation and overview describe observed use, never readiness alone.
    const auto tone=status.state=="success"?Tone::Ready:status.state=="error"?Tone::Error:status.state=="warning"?Tone::Busy:Tone::Idle;
    return {status.text.isEmpty()?QCoreApplication::translate("Navigation","View connection status"):status.text,tone};
}

int workspaceIndex(WorkspaceArea area) { return area==WorkspaceArea::Tunnel?1:0; }

QString workspacePageLabel(WorkspaceArea area,int slot) {
    Q_UNUSED(area)
    switch (slot) {
    case 0: return QCoreApplication::translate("Navigation","Connections");
    case 1: return QStringLiteral("Peer");
    case 2: return QCoreApplication::translate("Navigation","Profiles");
    case 3: return QCoreApplication::translate("Navigation","Active connections");
    case 4: return QCoreApplication::translate("Navigation","Website tests");
    default: return QCoreApplication::translate("Navigation","Logs");
    }
}

Glyph workspacePageGlyph(WorkspaceArea area,int slot) {
    switch (slot) {
    case 0: return Glyph::Home;
    case 1: return area==WorkspaceArea::Tunnel?Glyph::Link:Glyph::Layers;
    case 2: return Glyph::FileSliders;
    case 3: return Glyph::Network;
    case 4: return Glyph::Globe;
    default: return Glyph::LogLines;
    }
}

Route workspacePageRoute(WorkspaceArea area,int slot) {
    switch (slot) {
    case 0: return workspaceRoute(area,WorkspacePage::Run);
    case 1: return workspaceRoute(area,WorkspacePage::Members);
    case 2: return area==WorkspaceArea::Tunnel
        ? Route{ViewIds::TunnelProfiles,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Tunnel}
        : Route{ViewIds::ProxyProfiles,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Proxy};
    case 3: return Route{ViewIds::ProxyConnections,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Proxy};
    case 4: return Route{ViewIds::ProxyTests,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Proxy};
    default: return workspaceRoute(area,WorkspacePage::Logs);
    }
}
}

void MainWindow::updateSidebar() {
    auto* sidebar=findChild<QWidget*>("sidebar");
    if (!sidebar || !settingsNav_) return;
    namespace style=design::ShadowrocketStyle;
    constexpr int resizeSpan=style::fullSidebarWindowWidth-style::minimumSidebarWindowWidth;
    const int resizeProgress=qBound(0,width()-style::minimumSidebarWindowWidth,resizeSpan);
    const int expandedWidth=style::narrowSidebarWidth
        + (UiTheme::SidebarWidth-style::narrowSidebarWidth)*resizeProgress/resizeSpan;
    const QFontMetrics navigationMetrics(UiTheme::navigationFont(true));
    int longestLabel=navigationMetrics.horizontalAdvance(ViewIds::title(ViewIds::Overview));
    for(auto* button:workspacePages_)if(button)longestLabel=qMax(longestLabel,navigationMetrics.horizontalAdvance(button->text()));
    longestLabel=qMax(longestLabel,navigationMetrics.horizontalAdvance(ViewIds::title(ViewIds::Settings)));
    const int labelBudget=longestLabel+style::navigationInset+style::navigationIconSlot+style::navigationIconGap+UiTheme::Spacing3+2*UiTheme::Spacing2;
    // Localized labels may need more than the narrow baseline; keep the existing global upper bound.
    const int desired=sidebarCollapsed_?style::collapsedSidebarWidth:qMax(expandedWidth,qMin(UiTheme::SidebarWidth,labelBudget));
    const bool widthChanged=sidebar->minimumWidth()!=desired;
    if (widthChanged) sidebar->setFixedWidth(desired);

    auto* wordmark=sidebar->findChild<QLabel*>("sidebarBrand");
    auto* brand=wordmark->parentWidget();
    auto* mark=brand->findChild<QLabel*>("brandMark");
    auto* toggle=sidebar->findChild<QToolButton*>("toggleSidebar");
    auto* header=toggle->parentWidget();
    const auto metrics=SidebarLayout::forHeight(height(),sidebarCollapsed_);
    const int horizontalInset=2*UiTheme::Spacing2;
    auto* headerLayout=static_cast<QBoxLayout*>(header->layout());
    headerLayout->setDirection(sidebarCollapsed_?QBoxLayout::TopToBottom:QBoxLayout::LeftToRight);
    // Leave enough width for the approved wordmark at the default sidebar width.
    const int headerInset=sidebarCollapsed_?0:UiTheme::Spacing1;
    headerLayout->setContentsMargins(headerInset,0,headerInset,0);
    headerLayout->setSpacing(UiTheme::Spacing2);headerLayout->setStretch(0,sidebarCollapsed_?0:1);
    const int brandWidth=desired-horizontalInset-toggle->width()-headerLayout->spacing()-2*headerInset;
    wordmark->setVisible(!sidebarCollapsed_&&wordmark->sizeHint().width()+mark->width()+brand->layout()->spacing()<=brandWidth);
    mark->show();brand->setVisible(!metrics.compactBrand);
    if(sidebarCollapsed_)brand->setFixedSize(mark->size());else {brand->setMinimumSize(0,0);brand->setMaximumSize(QWIDGETSIZE_MAX,QWIDGETSIZE_MAX);}
    header->setFixedSize(desired-horizontalInset,metrics.brandHeight);
    headerLayout->setAlignment(brand,sidebarCollapsed_?Qt::AlignCenter:Qt::AlignVCenter);
    headerLayout->setAlignment(toggle,Qt::AlignCenter);
    toggle->setIcon(metrics.compactBrand?TrayController::icon():UiIcons::icon(UiIcons::Glyph::Sidebar));
    toggle->setIconSize(QSize(metrics.compactBrand?mark->width():style::icons.body,metrics.compactBrand?mark->height():style::icons.body));
    if(auto* gap=findChild<QWidget*>("sidebarBrandGap"))gap->setFixedHeight(metrics.brandGap);
    if(auto* gap=findChild<QWidget*>("sidebarFooterGap"))gap->setFixedHeight(qMax(UiTheme::Spacing2,UiTheme::densitySpacing().footerGap));
    for(int i=0;i<navigation_->count();++i)navigation_->item(i)->setSizeHint(QSize(0,metrics.rowHeight));
    navigation_->setFixedHeight(navigation_->count()*metrics.rowHeight);
    settingsNav_->setFixedHeight(metrics.rowHeight);
    for(auto* button:workspacePages_)if(button)button->setFixedHeight(metrics.rowHeight);
    if(auto* rows=findChild<QWidget*>("workspacePageRows"))rows->layout()->setSpacing(metrics.itemGap);

    if (navigation_->property("collapsedSidebar").toBool()!=sidebarCollapsed_) {
        navigation_->setProperty("collapsedSidebar",sidebarCollapsed_);
        for (int i=0;i<navigation_->count();++i) {
            auto* item=navigation_->item(i);
            item->setToolTip(sidebarCollapsed_?item->text():QString());
        }
        navigation_->viewport()->update();
    }
    const QString label=sidebarCollapsed_?QCoreApplication::translate("Navigation","Expand navigation"):QCoreApplication::translate("Navigation","Collapse navigation");
    toggle->setAccessibleName(label);
    toggle->setToolTip(label);
    settingsNav_->setToolButtonStyle(sidebarCollapsed_?Qt::ToolButtonIconOnly:Qt::ToolButtonTextBesideIcon);
    settingsNav_->setFixedWidth(desired-horizontalInset);
    resizeWorkspaceNavigation();
    sidebarTraffic_->setCompact(sidebarCollapsed_,metrics.rowHeight);
    if (widthChanged && centralWidget()) {
        centralWidget()->layout()->activate();
        sidebar->layout()->activate();
        header->layout()->activate();
    }
}

QWidget* MainWindow::workspaceNavigation() {
    auto* box=new QWidget;
    box->setObjectName("workspaceNavigation");
    box->setSizePolicy(QSizePolicy::Preferred,QSizePolicy::Maximum);
    auto* layout=new QVBoxLayout(box);
    layout->setContentsMargins(0,0,0,0);
    layout->setSpacing(0);
    layout->setAlignment(Qt::AlignTop);
    auto* pageRows=new QWidget;pageRows->setObjectName("workspacePageRows");auto* pageLayout=new QVBoxLayout(pageRows);pageLayout->setContentsMargins(0,0,0,0);pageLayout->setSpacing(UiTheme::Spacing1);layout->addWidget(pageRows);
    // Keep the existing slot IDs while the visible task order stays fixed.
    const std::array names{"workspaceRun","workspaceMembers","workspaceProfiles",
                           "workspaceConnections","workspaceTests","workspaceLogs"};
    for (int slot=0;slot<int(workspacePages_.size());++slot) {
        auto* button=new NavigationButton(box);
        workspacePages_[slot]=button;
        // 初次构造即可有名字：updateWorkspaceNavigation 会按当前区/槽位覆盖成正式标签。
        button->setAccessibleName(workspacePageLabel(WorkspaceArea::Proxy,slot));
        button->setObjectName(QString::fromLatin1(names[slot]));
        button->setProperty("workspaceLink",true);
        button->setProperty("workspacePage",slot);
        button->setCheckable(true);
        button->setIconSize(QSize(design::ShadowrocketStyle::navigationIconSize,design::ShadowrocketStyle::navigationIconSize));
        button->setFocusPolicy(Qt::StrongFocus);
        button->setCursor(Qt::PointingHandCursor);
        button->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Fixed);
        button->setFixedHeight(UiTheme::RowStandard);
        pageLayout->addWidget(button);
        connect(button,&QToolButton::clicked,this,[this,slot] {
            const auto area=slot==0||slot==2?WorkspaceArea::Proxy:workspace_.logsArea;
            navigate(workspacePageRoute(area,slot));
        });
    }
    return box;
}

QWidget* MainWindow::sidebarTraffic(QWidget* parent) {
    auto* panel=new SidebarTraffic(parent);
    sidebarTraffic_=panel;
    connect(panel,&QToolButton::clicked,this,&MainWindow::openTrafficDetails);
    const auto refresh=[this,panel] {
        const bool tunnel=route_.view==ViewIds::Tunnel||route_.view==ViewIds::TunnelPeers||
            (route_.view!=ViewIds::Home&&workspace_.homeArea==WorkspaceArea::Tunnel);
        const auto link=tunnel?TrafficLink::Tunnel:TrafficLink::Proxy;
        const auto title=tunnel?QCoreApplication::translate("SidebarTraffic","Tunnel traffic"):
            QCoreApplication::translate("SidebarTraffic","Proxy traffic");
        const auto reading=controller_->trafficRates();
        const bool known=tunnel?reading.tunnelKnown:reading.proxyKnown;
        const auto speed=[](qint64 bytes) { return ActivityTableModel::formatBytes(bytes)+QStringLiteral("/s"); };
        const auto up=known?speed(tunnel?reading.tunnelUp:reading.proxyUp):QStringLiteral("—");
        const auto down=known?speed(tunnel?reading.tunnelDown:reading.proxyDown):QStringLiteral("—");
        const auto daily=controller_->trafficSnapshot().forLink(link);
        const auto used=QCoreApplication::translate("OverviewTrafficPanel","Today ↑ %1 · ↓ %2")
            .arg(ActivityTableModel::formatBytes(daily.todayUp),ActivityTableModel::formatBytes(daily.todayDown));
        panel->setReadings(tunnel,title,up,down,ActivityTableModel::formatBytes(double(daily.todayUp)+double(daily.todayDown)),used);
    };
    connect(controller_,&AppController::trafficChanged,panel,refresh);
    connect(this,&MainWindow::displayRouteChanged,panel,refresh);
    connect(UiTheme::notifier(),&UiTheme::AppearanceNotifier::changed,panel,refresh);
    refresh();
    return panel;
}

QWidget* MainWindow::workspaceViewSelector(QWidget* parent) {
    auto* switcher=new WorkspaceSwitcher(parent);
    switcher->setFixedWidth(UiTheme::SidebarWidth);
    switcher->setCollapsed(false);
    workspaceSelector_=switcher;
    for (const auto area:{WorkspaceArea::Proxy,WorkspaceArea::Tunnel}) {
        connect(switcher->choice(workspaceIndex(area)),&QToolButton::clicked,this,[this,area] {
            navigate(workspaceRoute(area,WorkspacePage::Run));
        });
    }
    return switcher;
}

QWidget* MainWindow::workspaceCategorySelector(QWidget* parent) {
    workspaceCategories_=new QTabBar(parent);
    workspaceCategories_->setObjectName("workspaceCategories");
    workspaceCategories_->setExpanding(false);
    workspaceCategories_->setDrawBase(false);
    workspaceCategories_->setUsesScrollButtons(false);
    workspaceCategories_->installEventFilter(this);
    workspaceCategories_->addTab(QString());
    workspaceCategories_->addTab(QString());
    connect(workspaceCategories_,&QTabBar::currentChanged,this,[this](int index) {
        const int slot=activeNavigation(route_).page;
        if (slot!=2&&slot!=5) return;
        const bool categoryFocused=workspaceCategories_->hasFocus();
        navigate(workspacePageRoute(index==1?WorkspaceArea::Tunnel:WorkspaceArea::Proxy,slot));
        if (categoryFocused&&workspaceCategories_->isVisible()) workspaceCategories_->setFocus();
    });
    return workspaceCategories_;
}

void MainWindow::resizeWorkspaceNavigation() {
    for (auto* button:workspacePages_) button->setToolButtonStyle(sidebarCollapsed_?Qt::ToolButtonIconOnly:Qt::ToolButtonTextBesideIcon);
    updateWorkspaceNavigation();
}

void MainWindow::updateWorkspaceNavigation() {
    if (!workspaceSelector_||!workspaceCategories_) return;
    const auto highlight=activeNavigation(route_);
    const bool topLevel=contentStack_&&contentStack_->currentIndex()==0;
    const bool atHome=(route_.view==ViewIds::Home||route_.view==ViewIds::Tunnel)&&topLevel;
    const bool categorized=highlight.page==5&&topLevel;
    workspaceSelector_->setVisible(atHome);
    if (atHome) {
        const auto proxy=workspaceActivity(overviewProxyStatus(controller_->state()));
        const auto tunnel=workspaceActivity(overviewTunnelStatus(controller_->tunnelDetail()));
        static_cast<WorkspaceSwitcher*>(workspaceSelector_)->setState(workspaceIndex(workspace_.homeArea),true,{proxy,tunnel});
    }
    workspaceCategories_->setVisible(categorized);
    if (categorized) {
        const QSignalBlocker guard(workspaceCategories_);
        workspaceCategories_->setTabText(0,QCoreApplication::translate("Navigation","Proxy"));
        workspaceCategories_->setTabText(1,QCoreApplication::translate("Navigation","Tunnel"));
        workspaceCategories_->setAccessibleName(ViewIds::title(route_.view));
        workspaceCategories_->setCurrentIndex(workspaceIndex(route_.area));
    }
    using Tone=UiIcons::NavigationTone;
    constexpr std::array tones{Tone::Blue,Tone::Teal,Tone::Violet,Tone::Teal,Tone::Blue,Tone::Orange};
    settingsNav_->setIcon(UiIcons::navigation(UiIcons::Glyph::Settings,Tone::Slate));
    for (int slot=0;slot<int(workspacePages_.size());++slot) {
        auto* button=workspacePages_[slot];
        button->setVisible(slot!=1);
        const auto label=workspacePageLabel(WorkspaceArea::Proxy,slot);
        if (button->text()!=label) button->setText(label);
        button->setAccessibleName(label);
        button->setToolTip(label);
        button->setChecked(highlight.page==slot);
        button->setIcon(UiIcons::navigation(workspacePageGlyph(WorkspaceArea::Proxy,slot),tones[slot]));
    }
}

void MainWindow::updateWorkspacePage() {
    // 2026-11-30：代理节点信息回到运行页，节点区固定留在首页（由 homePage 构造时挂载）；
    // 对端表在连接页和旧诊断深链之间移动，保留同一份表及当前行。
    if (nodeSection_ && homeNodeHost_ && nodeSection_->parentWidget()!=homeNodeHost_)
        homeNodeHost_->layout()->addWidget(nodeSection_);
    auto* peers=findChild<QTableWidget*>("workspaceTunnelPeers");
    auto* peersPage=findChild<QWidget*>("tunnelPeersPage");
    if (peers && peersPage && peersPage->layout()) {
        // Park the shared table on its detail page whenever the connection page is hidden.
        auto* host=route_.view==ViewIds::Home?findChild<QWidget*>("connectionPeerHost"):peersPage;
        if (host && peers->parentWidget()!=host) {
            auto* layout=static_cast<QBoxLayout*>(host->layout());
            if (host==peersPage) layout->insertWidget(layout->count()-1,peers);
            else layout->addWidget(peers);
            peers->setVisible(peers->rowCount()>0);
        }
        if (auto* detail=findChild<QWidget*>("workspaceTunnelPeerDetails");detail&&detail->parentWidget()!=peersPage) {
            auto* layout=static_cast<QBoxLayout*>(peersPage->layout());
            layout->insertWidget(layout->count()-1,detail);
        }
        peers->setColumnHidden(2,false);
        peers->setColumnHidden(3,false);
        peers->horizontalHeader()->show();
        peers->setFixedHeight(peers->horizontalHeader()->sizeHint().height()+
            qMin(peers->rowCount(),7)*peers->verticalHeader()->defaultSectionSize()+UiTheme::SpacingHairline);
        for (int row=0;row<peers->rowCount();++row)
            if (auto* handshake=peers->item(row,1)) handshake->setTextAlignment(Qt::AlignLeft|Qt::AlignVCenter);
        // Peer 页空态 + 下一步（P4.3）：表为空时不能只剩一个标题。空态与表互斥，
        // 下一步按真实状态给出：导入配置 / 打开隧道配置 / 查看运行页。
        const auto syncPeerEmpty=[this,peers,peersPage] {
            auto* peerEmpty=peersPage->findChild<QWidget*>("tunnelPeerEmptyState");
            if (!peerEmpty) return;
            const bool empty=route_.view==ViewIds::TunnelPeers&&peers->rowCount()==0;
            peerEmpty->setVisible(empty);
            if (!empty) return;
            const auto& catalog=controller_->wireGuardProfiles();
            const auto detail=controller_->tunnelDetail();
            const auto text=catalog.isEmpty()?QCoreApplication::translate("Navigation","No tunnel profiles yet"):
                detail.active?QCoreApplication::translate("Navigation","Waiting for peer data"):
                QCoreApplication::translate("Navigation","No peer data yet");
            auto* copy=peerEmpty->findChild<QLabel*>("tunnelPeerEmptyText");
            copy->setText(text); copy->setToolTip(text);
            auto* next=peerEmpty->findChild<QPushButton*>("tunnelPeerEmptyAction");
            next->setText(catalog.isEmpty()?QCoreApplication::translate("Navigation","Import profile"):
                detail.active?QCoreApplication::translate("Navigation","View run page"):QCoreApplication::translate("Navigation","Open tunnel profiles"));
            next->setAccessibleName(next->text());
            next->setToolTip(text);
        };
        if (!peersPage->findChild<QWidget*>("tunnelPeerEmptyState")) {
            auto* peerEmpty=new QWidget(peersPage);
            peerEmpty->setObjectName("tunnelPeerEmptyState");
            auto* emptyLayout=new QVBoxLayout(peerEmpty);
            emptyLayout->setContentsMargins(0,UiTheme::Spacing4,0,0);
            emptyLayout->setSpacing(UiTheme::InlineGap1);
            auto* copy=new QLabel;
            copy->setObjectName("tunnelPeerEmptyText");
            copy->setTextFormat(Qt::PlainText); copy->setWordWrap(true); copy->setProperty("secondary",true);
            copy->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);
            emptyLayout->addWidget(copy);
            auto* next=WindowParts::button(QString(),WindowParts::ButtonTier::Secondary);
            next->setObjectName("tunnelPeerEmptyAction");
            emptyLayout->addWidget(next,0,Qt::AlignLeft);
            emptyLayout->addStretch(1);
            auto* layout=static_cast<QBoxLayout*>(peersPage->layout());
            layout->insertWidget(layout->count()-1,peerEmpty);
            connect(next,&QPushButton::clicked,this,[this] {
                if (controller_->wireGuardProfiles().isEmpty()) {
                    navigate(Route{ViewIds::TunnelProfiles,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Tunnel});
                    if (tunnelProfilesPage_) tunnelProfilesPage_->focusImport();
                    return;
                }
                navigate(controller_->tunnelDetail().active
                    ?Route{ViewIds::Tunnel,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Tunnel}
                    :Route{ViewIds::TunnelProfiles,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Tunnel});
            });
            const auto refresh=[syncPeerEmpty] { syncPeerEmpty(); };
            connect(controller_,&AppController::wireGuardChanged,peerEmpty,refresh);
            connect(controller_,&AppController::profilesChanged,peerEmpty,refresh);
        }
        syncPeerEmpty();
    }
    if (tunnelControl_ && route_.view==ViewIds::Tunnel) tunnelControl_->setVisible(route_.anchor!=HomeAnchor::Nodes);
    // W3 起连接/测试/日志各有独立视图与页面对象：原「数据页」的页签与日志过滤分支已随 Data 退役删除。
    emit displayRouteChanged();
}

WorkspaceBookmark MainWindow::workspaceBookmark() const {
    auto bookmark=workspace_;
    bookmark.collapsed=sidebarCollapsed_;
    if (const auto* scroll=qobject_cast<QScrollArea*>(homeScroll_.data())) bookmark.proxyScroll=scroll->verticalScrollBar()->value();
    if (tunnelScroll_) bookmark.tunnelScroll=tunnelScroll_->verticalScrollBar()->value();
    return bookmark;
}

void MainWindow::restoreWorkspaceBookmark(const WorkspaceBookmark& value) {
    workspace_=value;
    sidebarCollapsed_=value.collapsed;
    updateSidebar();
    QTimer::singleShot(0,this,[this,value] {
        if (auto* scroll=qobject_cast<QScrollArea*>(homeScroll_.data())) scroll->verticalScrollBar()->setValue(value.proxyScroll);
        if (tunnelScroll_) tunnelScroll_->verticalScrollBar()->setValue(value.tunnelScroll);
    });
}

} // namespace banapig
