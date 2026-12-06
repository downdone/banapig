#include <QCoreApplication>
#include "MainWindow.h"
#include "NavigationButton.h"
#include "WorkspaceSwitcher.h"
#include "SidebarLayout.h"
#include "TrayController.h"
#include "domain/TunnelMetrics.h"
#include "ElidedLabel.h"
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

QString areaCaption(WorkspaceArea area) { return area==WorkspaceArea::Tunnel?QCoreApplication::translate("Navigation","Tunnel"):QCoreApplication::translate("Navigation","Proxy"); }

// 工作区页面槽位（§10.1 固定位置）：运行(0) / 成员(1) / 配置(2) / 连接(3) / 测试(4) / 日志(5)。
// 隧道工作区没有连接与测试，但日志仍占末位槽 5；切回代理时六项顺序不重排。
// 2026-11-30：代理工作区不再有「节点与组」入口——节点列表/搜索/筛选/测速/选择已回到运行页，
// 因此成员槽 1 只服务隧道工作区的 Peer 页；代理侧栏渲染为五项（运行/代理配置/连接/网站测试/日志）。
QString workspacePageLabel(WorkspaceArea area,int slot) {
    Q_UNUSED(area)
    switch (slot) {
    case 0: return QCoreApplication::translate("Navigation","Run");
    case 1: return QStringLiteral("Peer");
    case 2: return QCoreApplication::translate("Navigation","Profiles");
    case 3: return QCoreApplication::translate("Navigation","Connections");
    case 4: return QCoreApplication::translate("Navigation","Website tests");
    default: return QCoreApplication::translate("Navigation","Logs");
    }
}

Glyph workspacePageGlyph(WorkspaceArea area,int slot) {
    switch (slot) {
    case 0: return Glyph::Pulse;
    case 1: return area==WorkspaceArea::Tunnel?Glyph::Link:Glyph::Layers;
    case 2: return Glyph::FileSliders;
    case 3: return Glyph::Network;
    case 4: return Glyph::Globe;
    default: return Glyph::LogLines;
    }
}

bool workspacePageVisible(WorkspaceArea area,int slot) {
    // 成员槽 1（Peer）只属于隧道工作区：代理的节点信息就在运行页内，不再单列为入口。
    if (slot==1) return false; // Peer 为运行页进入的二级诊断，不占一级入口。
    // 隧道工作区没有「连接 / 网站测试」两种能力：直接不渲染，而不是渲染成禁用项。
    return area==WorkspaceArea::Proxy || (slot!=3 && slot!=4);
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
    headerLayout->setContentsMargins(sidebarCollapsed_?0:UiTheme::Spacing3,0,sidebarCollapsed_?0:UiTheme::Spacing3,0);
    headerLayout->setSpacing(UiTheme::Spacing2);headerLayout->setStretch(0,sidebarCollapsed_?0:1);
    const int brandWidth=desired-horizontalInset-toggle->width()-UiTheme::Spacing2-2*UiTheme::Spacing3;
    wordmark->setVisible(!sidebarCollapsed_&&wordmark->sizeHint().width()+mark->width()+brand->layout()->spacing()<=brandWidth);
    mark->show();brand->setVisible(!metrics.compactBrand);
    if(sidebarCollapsed_)brand->setFixedSize(mark->size());else {brand->setMinimumSize(0,0);brand->setMaximumSize(QWIDGETSIZE_MAX,QWIDGETSIZE_MAX);}
    header->setFixedSize(desired-horizontalInset,metrics.brandHeight);
    headerLayout->setAlignment(brand,sidebarCollapsed_?Qt::AlignCenter:Qt::AlignVCenter);
    headerLayout->setAlignment(toggle,Qt::AlignCenter);
    toggle->setIcon(metrics.compactBrand?TrayController::icon():UiIcons::icon(UiIcons::Glyph::Sidebar));
    toggle->setIconSize(QSize(metrics.compactBrand?mark->width():style::icons.body,metrics.compactBrand?mark->height():style::icons.body));
    if(auto* gap=findChild<QWidget*>("sidebarBrandGap"))gap->setFixedHeight(metrics.brandGap);
    for(int i=0;i<navigation_->count();++i)navigation_->item(i)->setSizeHint(QSize(0,metrics.rowHeight));
    navigation_->setFixedHeight(navigation_->count()*metrics.rowHeight);
    settingsNav_->setFixedHeight(metrics.rowHeight);
    for(auto* button:workspacePages_)if(button)button->setFixedHeight(metrics.rowHeight);
    if(auto* gap=findChild<QWidget*>("workspaceTopGap"))gap->setFixedHeight(metrics.workspaceGap);
    if(auto* gap=findChild<QWidget*>("workspacePageGap"))gap->setFixedHeight(metrics.sectionGap);
    if(auto* rows=findChild<QWidget*>("workspacePageRows"))rows->layout()->setSpacing(metrics.itemGap);

    if (navigation_->property("collapsedSidebar").toBool()!=sidebarCollapsed_) {
        navigation_->setProperty("collapsedSidebar",sidebarCollapsed_);
        for (int i=0;i<navigation_->count();++i) {
            auto* item=navigation_->item(i);
            item->setToolTip(sidebarCollapsed_?item->text():QString());
        }
        navigation_->viewport()->update();
    }
    // The switcher owns the workspace identity; a second group heading is redundant.
    if (workspaceGroupTitle_) workspaceGroupTitle_->hide();
    const QString label=sidebarCollapsed_?QCoreApplication::translate("Navigation","Expand navigation"):QCoreApplication::translate("Navigation","Collapse navigation");
    toggle->setAccessibleName(label);
    toggle->setToolTip(label);
    settingsNav_->setToolButtonStyle(sidebarCollapsed_?Qt::ToolButtonIconOnly:Qt::ToolButtonTextBesideIcon);
    settingsNav_->setFixedWidth(desired-horizontalInset);
    resizeWorkspaceNavigation();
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
    auto* separator=new QFrame(box);
    separator->setObjectName("sidebarDivider");
    separator->setFixedHeight(UiTheme::SpacingLineTight);
    separator->hide();
    auto* topGap=new QWidget;topGap->setObjectName("workspaceTopGap");topGap->setFixedHeight(UiTheme::Spacing4);layout->addWidget(topGap);
    // 组标题写当前工作区名（代理工作区 / 隧道工作区）：页面项的区名靠它，折叠态改为 tooltip。
    workspaceGroupTitle_=new QLabel(box);
    workspaceGroupTitle_->setObjectName("workspaceGroupTitle");
    workspaceGroupTitle_->setProperty("secondary",true);
    workspaceGroupTitle_->setProperty("groupTitle",true);
    workspaceGroupTitle_->setFixedHeight(UiTheme::RowSection);
    workspaceGroupTitle_->hide();
    auto* switcher=new WorkspaceSwitcher(box); workspaceSelector_=switcher;
    const std::array areas{WorkspaceArea::Proxy,WorkspaceArea::Tunnel};
    for (const auto area:areas) {
        const int index=workspaceIndex(area);
        auto* button=switcher->choice(index);
        workspaceChoices_[index]=button;
        // §10.1：切区恢复该区上次页面（显式取代 ADR 0062 §3 的「总回运行」）。
        // 书签里保存的是该区最近一次实际路由（syncSectionNavigation 写入），
        // 从未进入过的区保持默认「运行」。
        connect(button,&QToolButton::clicked,this,[this,area] {
            const int index=workspaceIndex(area);
            const Route stored=workspace_.routes[index];
            navigate(stored.area==area?stored:workspaceRoute(area,WorkspacePage::Run));
        });
    }
    layout->addWidget(workspaceSelector_);
    auto* pageGap=new QWidget;pageGap->setObjectName("workspacePageGap");pageGap->setFixedHeight(UiTheme::Spacing3);layout->addWidget(pageGap);
    auto* pageRows=new QWidget;pageRows->setObjectName("workspacePageRows");auto* pageLayout=new QVBoxLayout(pageRows);pageLayout->setContentsMargins(0,0,0,0);pageLayout->setSpacing(UiTheme::Spacing1);layout->addWidget(pageRows);
    // 页面项按区渲染：代理五项、隧道三项，槽位固定；点击直达对应视图。
    // 数据类页面（连接 / 测试 / 日志）自此各有独立视图，侧栏不再有旧的四链接数组。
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
            navigate(workspacePageRoute(workspace_.area,slot));
        });
    }
    return box;
}

void MainWindow::resizeWorkspaceNavigation() {
    if (!workspaceSelector_) return;
    static_cast<WorkspaceSwitcher*>(workspaceSelector_)->setCollapsed(sidebarCollapsed_);
    for (auto* button:workspacePages_) button->setToolButtonStyle(sidebarCollapsed_?Qt::ToolButtonIconOnly:Qt::ToolButtonTextBesideIcon);
    updateWorkspaceNavigation();
}

void MainWindow::updateWorkspaceNavigation() {
    if (!workspaceSelector_||!workspaceGroupTitle_) return;
    // 选中态由 activeNavigation() 唯一派生：只有工作区路由才点亮分段与页面项。
    const auto highlight=activeNavigation(route_);
    const bool workspaceActive=highlight.area>=0;
    const int areaIndex=workspaceActive?workspaceIndex(WorkspaceArea(highlight.area)):workspaceIndex(workspace_.area);
    const auto proxy=workspaceActivity(overviewProxyStatus(controller_->state()));
    const auto tunnel=workspaceActivity(overviewTunnelStatus(controller_->tunnelDetail()));
    static_cast<WorkspaceSwitcher*>(workspaceSelector_)->setState(areaIndex,workspaceActive,{proxy,tunnel});
    // 组标题随区名变化；折叠态不显示文字（保留行高），但 tooltip 与可访问名仍带区名。
    const auto area=areaIndex==1?WorkspaceArea::Tunnel:WorkspaceArea::Proxy;
    const auto caption=areaCaption(area)+QCoreApplication::translate("Navigation"," workspace");
    workspaceGroupTitle_->setText(sidebarCollapsed_?QString():caption);
    workspaceGroupTitle_->setToolTip(caption);
    workspaceGroupTitle_->setAccessibleName(caption);
    // 页面项：可见性、文案、图标、选中与 tooltip 全部由「当前区域 + 固定槽位」派生。
    // 2026-11-30：代理运行页是代理工作区唯一的节点屏幕；旧 Home@Nodes 兼容路由仍可能带
    // Nodes 锚点，但侧栏只有「运行」一项可点亮（成员槽只属于隧道，代理不渲染）。
    const int activeSlot=workspaceActive&&route_.view==ViewIds::Home?0:highlight.page;
    for (int slot=0;slot<int(workspacePages_.size());++slot) {
        auto* button=workspacePages_[slot];
        button->setVisible(workspacePageVisible(area,slot));
        const auto label=workspacePageLabel(area,slot);
        const bool active=workspaceActive&&activeSlot==slot;
        if (button->text()!=label) button->setText(label);
        button->setAccessibleName(label);
        // 折叠态看不到组标题，tooltip 必须带区名才能区分同名的「运行 / 配置 / 日志」。
        const auto tooltip=sidebarCollapsed_?areaCaption(area)+QCoreApplication::translate("Navigation"," workspace · ")+label:label;
        if (button->toolTip()!=tooltip) button->setToolTip(tooltip);
        if (button->isChecked()!=active) button->setChecked(active);
        constexpr std::array tones{UiIcons::NavigationTone::Blue,UiIcons::NavigationTone::Teal,UiIcons::NavigationTone::Violet,UiIcons::NavigationTone::Teal,UiIcons::NavigationTone::Blue,UiIcons::NavigationTone::Orange};
        button->setIcon(UiIcons::navigation(workspacePageGlyph(area,slot),tones[slot]));
    }
}

void MainWindow::updateWorkspacePage() {
    // 2026-11-30：代理节点信息回到运行页，节点区固定留在首页（由 homePage 构造时挂载）；
    // Peer 表固定归二级诊断页，运行页只读会话摘要。
    if (nodeSection_ && homeNodeHost_ && nodeSection_->parentWidget()!=homeNodeHost_)
        homeNodeHost_->layout()->addWidget(nodeSection_);
    auto* peers=findChild<QTableWidget*>("workspaceTunnelPeers");
    auto* peersPage=findChild<QWidget*>("tunnelPeersPage");
    if (peers && peersPage && peersPage->layout()) {
        // 四列明细只属于二级诊断；运行摘要不搬运、也不复制表格。
        if (peers->parentWidget()!=peersPage) {
            auto* layout=static_cast<QBoxLayout*>(peersPage->layout());
            layout->insertWidget(layout->count()-1,peers);
            if (auto* detail=findChild<QWidget*>("workspaceTunnelPeerDetails"))
                layout->insertWidget(layout->indexOf(peers)+1,detail);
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
