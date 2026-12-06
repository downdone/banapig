// CONTRACT owner=ui layer=ui
// invariant: main-window creation and restoration preserve one application shell and route state
// forbidden: creating duplicate tray windows or performing OS networking mutations in UI
// lifecycle: GuiHost owns window lifetime; Controller owns effects
// tests: page_lifecycle_tests, gui_smoke
// spec: docs/architecture.md
#include <QAbstractItemView>
#include "WindowUiFactories.h"
#include "app/AppController.h"
#include "TaskDialog.h"
#include "MainWindow.h"
#include "NavigationItem.h"
#include "SidebarLayout.h"
#include "FrostedMaterial.h"
#include "NavigationButton.h"
#include "diagnostics/StartupProbe.h"
#include "ContainerBinding.h"
#include "ContainerIds.h"
#include "BrandSignature.h"
#include "WindowChrome.h"
#include "WindowControls.h"
#include "ProfileCollectionTools.h"
#include "ProxyProfilesPage.h"
#include "ProfileCardList.h"
#include "WindowOutline.h"
#include "ElidedLabel.h"
#include "ConnectionOptions.h"
#include "StatusSentence.h"
#include "FeedbackSync.h"
#include "TunDialog.h"
#include "TrayController.h"
#include "NodePresentation.h"
#include "WidgetStyle.h"
#include "UiTheme.h"
#include "WebsiteTestsPage.h"
#include "LogPanel.h"
#include "ProxyConnectionsPage.h"
#include "ProxyLogsPage.h"
#include "ProxyTestsPage.h"
#include "TunnelPeersPage.h"
#include "TunnelLogsPage.h"
#include "UiDpi.h"
#include "UiIcons.h"
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QMimeData>
#include <QDialog>
#include <QDialogButtonBox>
#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QCloseEvent>
#include <QComboBox>
#include <QDateTime>
#include <QDesktopServices>
#include <QFileDialog>
#include <QFormLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QJsonArray>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QStackedWidget>
#include <QStatusBar>
#include <QTableView>
#include <QTableWidget>
#include <QVBoxLayout>
#include <QFrame>
#include <QStyle>
#include <QShortcut>
#include <QMenu>
#include <QScrollArea>
#include <QAction>
#include <QScrollBar>
#include <QPainter>
#include <QPainterPath>
#include <QGridLayout>
#include <QTabWidget>
#include <QToolButton>
#include <QTabBar>
#include <QStyledItemDelegate>
#include <QStyleHints>
#include <QStyleOptionButton>
#include <QFocusEvent>
#include <QMouseEvent>
#include <QResizeEvent>
#include <QHelpEvent>
#include <QToolTip>
#include <QKeyEvent>
#include <QWindow>
#include <functional>
#include <algorithm>

namespace banapig {
using namespace WindowParts;
using ui::bindContainer;
namespace {

class SidebarNavigationDelegate final : public QStyledItemDelegate {
public:
    using QStyledItemDelegate::QStyledItemDelegate;
    void paint(QPainter* painter,const QStyleOptionViewItem& option,const QModelIndex& index) const override {
        const bool active=index.data(ActiveNavigationRole).toBool();
        const auto kind=navKindOfView(index.data(Qt::UserRole).toInt());
        const bool collapsed=option.widget&&option.widget->property("collapsedSidebar").toBool();
        const bool focus=option.state.testFlag(QStyle::State_HasFocus)&&option.widget&&
            option.widget->property("keyboardFocus").toBool();
        paintNavigationItem(*painter,option.rect,index.data().toString(),
            UiIcons::navigation(navigationGlyph(kind),UiIcons::NavigationTone::Indigo),
            NavigationItemState{active,option.state.testFlag(QStyle::State_MouseOver),focus,collapsed,true,option.state.testFlag(QStyle::State_Sunken)});
    }
};
}

void MainWindow::resizeEvent(QResizeEvent* event) {
    QMainWindow::resizeEvent(event);
    updateSidebar();
}
void MainWindow::updateSidebar() {
    auto* sidebar=findChild<QWidget*>("sidebar");
    if (!sidebar || !settingsNav_) return;
    namespace style=design::ShadowrocketStyle;
    constexpr int resizeSpan=style::fullSidebarWindowWidth-style::minimumSidebarWindowWidth;
    const int resizeProgress=qBound(0,width()-style::minimumSidebarWindowWidth,resizeSpan);
    const int expandedWidth=style::narrowSidebarWidth
        + (UiTheme::SidebarWidth-style::narrowSidebarWidth)*resizeProgress/resizeSpan;
    const int desired=sidebarCollapsed_?style::collapsedSidebarWidth:expandedWidth;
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
MainWindow::MainWindow(AppController* controller, QWidget* parent) : QMainWindow(parent), controller_(controller), model_(this), filter_(this) {
    setAcceptDrops(true);
    startupProbeMark("after_base");
    // Use the same bundled Widgets style for the window and its dialogs on Windows.
    WidgetStyle::install();
    startupProbeMark("after_widgetstyle");
    UiTheme::setPreferences(controller_->settings().appearance,controller_->settings().textScale);
    setWindowTitle("Banapig"); setWindowIcon(TrayController::icon());
    startupProbeMark("after_icon");
    resize(design::ShadowrocketStyle::fullSidebarWindowWidth,720);
    setMinimumSize(design::ShadowrocketStyle::minimumSidebarWindowWidth,560);
    startupProbeMark("after_geometry");

    auto* central = new QWidget(this); auto* layout = new QHBoxLayout(central);
    startupProbeMark("ctor_start");
    central->setObjectName("mainSurface"); central->setAttribute(Qt::WA_StyledBackground, true);
    layout->setContentsMargins(0,0,0,0); layout->setSpacing(0);
    auto* sidebar = new FrostedMaterial::Surface; sidebar->setObjectName("sidebar"); sidebar->setFixedWidth(UiTheme::SidebarWidth); sidebar->setAttribute(Qt::WA_StyledBackground); auto* sideLayout = new QVBoxLayout(sidebar); sideLayout->setContentsMargins(UiTheme::Spacing2,design::ShadowrocketStyle::sidebarTopInset,UiTheme::Spacing2,UiTheme::Spacing2); sideLayout->setSpacing(0);
    auto* brandHeader=new QWidget(sidebar); brandHeader->setObjectName("sidebarBrandHeader");
    auto* brandLayout=new QHBoxLayout(brandHeader); brandLayout->setContentsMargins(0,0,0,0); brandLayout->setSpacing(UiTheme::InlineGap1);
    brandLayout->addWidget(makeBrandSignature(brandHeader,28,"sidebarBrand"),1);
    auto* toggleSidebar=new QToolButton(brandHeader); toggleSidebar->setAccessibleName(QStringLiteral("折叠或展开侧栏"));
    toggleSidebar->setObjectName("toggleSidebar"); toggleSidebar->setProperty("quiet",true);
    toggleSidebar->setFixedSize(UiTheme::MinimumTarget,UiTheme::MinimumTarget); toggleSidebar->setIconSize(QSize(design::ShadowrocketStyle::icons.body,design::ShadowrocketStyle::icons.body));
    toggleSidebar->setFocusPolicy(Qt::StrongFocus);
    brandLayout->addWidget(toggleSidebar,0,Qt::AlignVCenter);
    brandHeader->setProperty("windowDragRegion",true); brandHeader->installEventFilter(this);
    for (auto* label:brandHeader->findChildren<QLabel*>()) { label->setProperty("windowDragRegion",true); label->installEventFilter(this); }
    sideLayout->addWidget(brandHeader); auto* brandGap=new QWidget;brandGap->setObjectName("sidebarBrandGap");brandGap->setFixedHeight(UiTheme::Spacing3);sideLayout->addWidget(brandGap);
    navigation_ = new QListWidget(sidebar); navigation_->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel); navigation_->setObjectName("navigation");
    // 设置保留左下角齿轮入口（用户 2026-11-27 决定），一级列表只放「总览」。
    // 规则跟订阅右键进入；配置已在工作区内拆成代理配置 / 隧道配置，不再占一级入口。
    // 既然一级列表只有一项，就不再加「页面」组标题——单项目分组只是噪声（§10.1）。
    const QList<int> pageOrder{ViewIds::Overview};
    for (const int view:pageOrder) navigation_->addItem(ViewIds::title(view));
    navigation_->setItemDelegate(new SidebarNavigationDelegate(navigation_));
    navigation_->setViewMode(QListView::ListMode);
    navigation_->setSpacing(0);
    navigation_->setResizeMode(QListView::Adjust); navigation_->setUniformItemSizes(true);
    navigation_->setFrameShape(QFrame::NoFrame); navigation_->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff); navigation_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    navigation_->setMouseTracking(true);
    navigation_->setAccessibleName(QCoreApplication::translate("Navigation","Page navigation"));
    const int navigationRowHeight=design::ShadowrocketStyle::navigationRowHeight;
    for (int i=0;i<pageOrder.size();++i) {
        auto* item=navigation_->item(i);
        item->setData(Qt::UserRole,pageOrder[i]);
        item->setSizeHint(QSize(0,navigationRowHeight));
    }
    navigation_->setFixedHeight(navigation_->count()*(navigationRowHeight+2*navigation_->spacing()));
    sideLayout->addWidget(navigation_);
    sideLayout->addWidget(workspaceNavigation());
    sideLayout->addStretch(1);
    auto* divider=new QFrame(sidebar); divider->setObjectName("sidebarDivider"); divider->setFixedHeight(UiTheme::SpacingLineTight); sideLayout->addWidget(divider); divider->hide(); sideLayout->addSpacing(UiTheme::InlineGap1);
    settingsNav_=new NavigationButton(sidebar); settingsNav_->setObjectName("sidebarSettings"); settingsNav_->setText(ViewIds::title(ViewIds::Settings));
    settingsNav_->setIconSize(QSize(design::ShadowrocketStyle::navigationIconSize,design::ShadowrocketStyle::navigationIconSize)); settingsNav_->setToolButtonStyle(Qt::ToolButtonIconOnly); settingsNav_->setCheckable(true);
    settingsNav_->setFixedSize(UiTheme::RowStandard,UiTheme::RowStandard);
    settingsNav_->setFocusPolicy(Qt::StrongFocus);
    settingsNav_->setAccessibleName(ViewIds::title(ViewIds::Settings)); settingsNav_->setCursor(Qt::PointingHandCursor);
    settingsNav_->setToolTip(ViewIds::title(ViewIds::Settings));
    auto* settingsLayout=new QHBoxLayout;
    settingsLayout->setContentsMargins(0,0,0,0);
    settingsLayout->addWidget(settingsNav_,0,Qt::AlignLeft);
    sideLayout->addLayout(settingsLayout);
    connect(toggleSidebar,&QToolButton::clicked,this,[this] {
        sidebarCollapsed_=!sidebarCollapsed_;
        updateSidebar();
    });
    connect(settingsNav_,&QToolButton::clicked,this,[this] { navigate(Route{ViewIds::Settings}); });
    // 视图栈顺序与 ViewIds 一致。工作区流量和日志复用同一数据页。
    pages_ = new QStackedWidget; pages_->setObjectName("mainPages");
    auto pagePolicy=pages_->sizePolicy(); pagePolicy.setRetainSizeWhenHidden(true); pages_->setSizePolicy(pagePolicy);
    startupProbeMark("after_sidebar");
    // 2026-11-30：代理的节点列表/搜索/筛选/测速/选择回到运行页内，不再有独立节点页。
    // 首页承载节点区；视图号 7（旧 ProxyNodes）保留为空槽只为维持「视图号 = 页栈下标」，
    // 旧键与旧整数入口都已归一化到运行页，不产生可导航空页。
    auto* homePageWidget=homePage();
    bindContainer(homePageWidget, ContainerIds::Home);
    pages_->addWidget(homePageWidget);             // ViewIds::Home
    startupProbeMark("after_home_page");
    startupProbeMark("after_home");
    // P2.4：影子配置页退役。视图号 1 保留为空槽以维持「视图号 = 页栈下标」；
    // ViewIds::Profiles 只是旧键别名（值等同 ProxyProfiles），解析后归一化到两个配置页。
    pages_->addWidget(new QWidget);                    // ViewIds::Profiles（退役别名槽）
    startupProbeMark("after_profiles");
    auto* rulesPageWidget = rulesPage(); bindContainer(rulesPageWidget, ContainerIds::Rules);
    pages_->addWidget(rulesPageWidget);                // ViewIds::Rules
    startupProbeMark("after_rules");
    // W3：Data 视图退役。视图号 3 保留为一个不可路由的空槽，只为维持「视图号 = 页栈下标」
    // （MainWindowWorkspaces.cpp 不在本批所有权内，仍按该编号书写死分支）；不再登记容器。
    pages_->addWidget(new QWidget);                    // ViewIds::Data（退役）
    startupProbeMark("after_data");
    auto* settingsPageWidget = settingsPage(); bindContainer(settingsPageWidget, ContainerIds::Settings);
    pages_->addWidget(settingsPageWidget);             // ViewIds::Settings
    startupProbeMark("after_settings");
    auto* overviewPageWidget = overviewPage(); bindContainer(overviewPageWidget, ContainerIds::Overview);
    pages_->addWidget(overviewPageWidget);             // ViewIds::Overview
    startupProbeMark("after_overview");
    auto* tunnelPageWidget = tunnelPage(); bindContainer(tunnelPageWidget, ContainerIds::Tunnel);
    pages_->addWidget(tunnelPageWidget);               // ViewIds::Tunnel
    // W3 + 2026-11-30：数据页退役、节点区回到运行页；页序必须与视图号一致。
    // ProxyNodes 退役后视图号只保留不可路由空槽（旧键与旧整数入口都已归一化到运行页），
    // 不再进入下面的页面构造分支。
    pages_->addWidget(new QWidget);                     // ViewIds::ProxyNodes（退役空槽）
    for (int view=ViewIds::ProxyProfiles; view<=ViewIds::TunnelLogs; ++view) {
        QWidget* slot=nullptr;
        switch (view) {
        case ViewIds::ProxyProfiles: {
            // 规范容器 + 旧键别名（view:profiles）绑定同一个页面实体：旧键仍可按名寻址。
            auto* page=proxyProfilesPage();
            ui::bindContainer(page, ContainerIds::ProxyProfiles);
    ui::bindContainer(page, ContainerIds::Profiles);   // 旧键别名
                    slot=page;
            break;
        }
        case ViewIds::ProxyConnections: slot=proxyConnectionsPage_=new ProxyConnectionsPage(controller_); break;
        case ViewIds::ProxyTests: slot=proxyTestsPage_=new ProxyTestsPage(controller_); break;
        case ViewIds::ProxyLogs: slot=proxyLogsPage_=new ProxyLogsPage(controller_); break;
        case ViewIds::TunnelPeers: {
            // Peer 为运行页进入的二级诊断；表首次接入后固定留在本页。
            auto* peers=new TunnelPeersPage(controller_);
            connect(peers,&TunnelPeersPage::runPageRequested,this,[this] {
                navigate(workspaceRoute(WorkspaceArea::Tunnel,WorkspacePage::Run));
                if (auto* entry=findChild<QPushButton*>("workspaceTunnelInspectPeers")) entry->setFocus(Qt::OtherFocusReason);
            });
            slot=peers; break;
        }
        case ViewIds::TunnelProfiles: slot=tunnelProfilesPage(); break;
        case ViewIds::TunnelLogs: slot=tunnelLogsPage_=new TunnelLogsPage(controller_); break;
        default: slot=new QWidget; slot->setObjectName(QStringLiteral("pagePlaceholder%1").arg(view)); break;
        }
        switch (view) {
        // ProxyProfiles 已在构造分支里连同旧键别名一起绑定。
        case ViewIds::ProxyProfiles: break;
        case ViewIds::ProxyConnections: ui::bindContainer(slot, ContainerIds::ProxyConnections); break;
        case ViewIds::ProxyTests: ui::bindContainer(slot, ContainerIds::ProxyTests); break;
        case ViewIds::ProxyLogs: ui::bindContainer(slot, ContainerIds::ProxyLogs); break;
        case ViewIds::TunnelPeers: ui::bindContainer(slot, ContainerIds::TunnelPeers); break;
        case ViewIds::TunnelProfiles: ui::bindContainer(slot, ContainerIds::TunnelProfiles); break;
        case ViewIds::TunnelLogs: ui::bindContainer(slot, ContainerIds::TunnelLogs); break;
        default: break;
        }
        pages_->addWidget(slot);
    }
    startupProbeMark("after_tunnel");
    websitePage_=proxyTestsPage_->tests();
    connect(websitePage_,&WebsiteTestsPage::pageRequested,this,[this](int page) {
        if (page==0) navigate(workspaceRoute(WorkspaceArea::Proxy,WorkspacePage::Run));
        else if (page==1) openProfileSetup();
        else setPage(page);
    });
    for (auto area : {WorkspaceArea::Proxy, WorkspaceArea::Tunnel})
        connect(logPanelFor(area), &LogPanel::runPageRequested, this, [this,area] {
            navigate(workspaceRoute(area,WorkspacePage::Run));
        });
    connect(proxyConnectionsPage_,&ProxyConnectionsPage::detailsRequested,this,&MainWindow::connectionDetails);
    connect(proxyConnectionsPage_,&ProxyConnectionsPage::logRequested,this,[this] { navigate(Route{ViewIds::ProxyLogs,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Proxy}); });
    connect(proxyConnectionsPage_,&ProxyConnectionsPage::profileSetupRequested,this,&MainWindow::openProfileSetup);
    connect(controller_,&AppController::stateChanged,proxyConnectionsPage_,&ProxyConnectionsPage::syncState);
    for (int page = 0; page < pages_->count(); ++page) { if (pages_->widget(page)->objectName().isEmpty()) pages_->widget(page)->setObjectName("pageSurface"); pages_->widget(page)->setProperty("pageSurface",true); pages_->widget(page)->setAttribute(Qt::WA_StyledBackground, true); pages_->widget(page)->setAutoFillBackground(true); }
    layout->addWidget(sidebar);
    // 共享框架的顶栏高度和两侧动作槽由风格几何规格统一提供。
    auto* content = new QWidget(central); content->setObjectName("contentSurface"); content->installEventFilter(this); auto* contentLayout = new QVBoxLayout(content); contentLayout->setContentsMargins(0,0,0,0); contentLayout->setSpacing(0); pages_->setContentsMargins(UiTheme::ContentInset,UiTheme::ContentTop,UiTheme::ContentInset,UiTheme::ContentTop);
    auto* topbar = new QWidget(content); topbar->setObjectName("topbar"); topbar->setFixedHeight(UiTheme::TopbarHeight);
    chromeDragArea_=topbar; topbar->installEventFilter(this);
    auto* topbarLayout = new QHBoxLayout(topbar); topbarLayout->setContentsMargins(design::ShadowrocketStyle::geometry.topbarHorizontalInset,0,design::ShadowrocketStyle::geometry.topbarHorizontalInset,0); topbarLayout->setSpacing(0);
    topbarTitle_ = new QLabel; topbarTitle_->setObjectName("topbarTitle");UiTheme::applyTextRole(topbarTitle_,UiTheme::TextRole::PageTitle); UiTheme::applyTextRole(topbarTitle_,UiTheme::TextRole::PageTitle); topbarTitle_->setTextFormat(Qt::PlainText); topbarTitle_->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    topbarTitle_->installEventFilter(this);
    topbarLayout->addWidget(topbarTitle_,1);
    // Retain readback labels for diagnostics without duplicating visible status.
    auto* auxiliary = new QWidget(topbar); auxiliary->hide();
    topbarSubtitle_ = new QLabel(auxiliary); topbarSubtitle_->setObjectName("topbarSubtitle");
    topbarDot_ = new QLabel(auxiliary); topbarDot_->setObjectName("topbarDot");
    topbarStatusText_ = new QLabel(auxiliary); topbarStatusText_->setObjectName("topbarStatusText");
    auto* trailingSlot = new QWidget(topbar); trailingSlot->setFixedWidth(design::ShadowrocketStyle::geometry.topbarActionSlotWidth);
    chromeTrailing_=trailingSlot;
    auto* trailingLayout = new QHBoxLayout(trailingSlot); trailingLayout->setContentsMargins(0,0,0,0); trailingLayout->setSpacing(design::ShadowrocketStyle::geometry.topbarActionGap);
    auto* collectionTools=new ProfileCollectionTools(topbar);topbarLayout->addWidget(collectionTools);topbarLayout->addSpacing(UiTheme::Spacing4);
    connect(collectionTools,&ProfileCollectionTools::batchToggled,proxyProfilesPage_->cards(),&ProfileCardList::setBatchMode);
    connect(collectionTools,&ProfileCollectionTools::updateRequested,this,[this] {
        if(controller_->profileBatch().value("active").toBool()) {showProfileBatch();return;}
        QStringList ids;for(const auto& profile:controller_->profiles())if(!profile.source.isEmpty())ids.append(profile.id);
        if(!ids.isEmpty())controller_->updateProfilesBatch(ids);
    });
    connect(collectionTools,&ProfileCollectionTools::previewRequested,this,[this] {if(auto* action=findChild<QAction*>("previewActiveConfig"))action->trigger();});
    connect(collectionTools,&ProfileCollectionTools::reloadRequested,controller_,&AppController::reloadActive);
    const auto syncCollection=[this,collectionTools] {
        const auto& state=controller_->state();
        ProfileCollectionTools::State tools;
        tools.hasItems=!controller_->profiles().isEmpty();tools.writable=!state.busy&&!state.readOnly&&!state.exiting;
        tools.hasCurrent=!state.activeProfile.isEmpty();tools.batch=proxyProfilesPage_->cards()->batchMode();
        tools.updating=controller_->profileBatch().value("active").toBool();
        for(const auto& profile:controller_->profiles())tools.canUpdate|=!profile.source.isEmpty();
        collectionTools->sync(tools);
    };
    connect(controller_,&AppController::stateChanged,collectionTools,syncCollection);
    connect(controller_,&AppController::profilesChanged,collectionTools,syncCollection);
    connect(controller_,&AppController::profileBatchChanged,collectionTools,syncCollection);
    connect(proxyProfilesPage_->cards(),&ProfileCardList::batchModeChanged,collectionTools,syncCollection);syncCollection();
    topbarLayout->addWidget(trailingSlot);
    auto* addButton=new QToolButton; addButton->setObjectName("toolbarAdd"); addButton->setProperty("prototypeIcon",true); addButton->setIcon(UiIcons::icon(UiIcons::Glyph::Plus,UiTheme::Brand)); addButton->setIconSize(QSize(design::ShadowrocketStyle::icons.large,design::ShadowrocketStyle::icons.large)); addButton->setFixedSize(UiTheme::MinimumTarget,UiTheme::MinimumTarget); addButton->setToolTip("添加配置"); trailingLayout->addStretch(); trailingLayout->addWidget(addButton);
    connect(addButton,&QToolButton::clicked,this,&MainWindow::addUrl);
    trailingLayout->addSpacing(UiTheme::Spacing4);
    chromeControls_=new WindowControls(this,trailingSlot); trailingLayout->addWidget(chromeControls_);
    contentLayout->addWidget(topbar);
    contentStack_=new QStackedWidget(content); contentStack_->setObjectName("contentHost"); contentStack_->addWidget(pages_); contentLayout->addWidget(contentStack_,1);
    connect(contentStack_,&QStackedWidget::currentChanged,collectionTools,[this,collectionTools] {collectionTools->setVisible(route_.view==ViewIds::ProxyProfiles && contentStack_->currentIndex()==0);});
    layout->addWidget(content, 1); setCentralWidget(central);
    TopbarInfo topbarInfo; topbarInfo.title=topbarTitle_; topbarInfo.subtitle=topbarSubtitle_; topbarInfo.statusText=topbarStatusText_; topbarInfo.dot=topbarDot_; registerTopbar(this,topbarInfo);
    operationStatus_=new QStatusBar(this); operationStatus_->setObjectName("operationStatusBar"); operationStatus_->setSizeGripEnabled(false); operationStatus_->setContentsMargins(0,0,12,0); contentLayout->addWidget(operationStatus_);
    // 两段并存（P4.1）：最近操作 = 跨页结果，当前告警 = 仍然成立的系统问题。两者互不覆盖。
    message_=new ElidedLabel("正在初始化"); message_->setObjectName("operationMessage"); message_->setAccessibleName("操作状态"); message_->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Expanding); operationStatus_->addWidget(message_,1);
    // 瞬时提示与「最近操作」并列：导航/提交/恢复的短句只借这一格，操作结果原样保留。
    transientNotice_=new ElidedLabel(operationStatus_); transientNotice_->setObjectName("transientNotice"); transientNotice_->setAccessibleName("瞬时提示"); transientNotice_->setSizePolicy(QSizePolicy::Preferred,QSizePolicy::Expanding); transientNotice_->hide();
    operationStatus_->addPermanentWidget(transientNotice_);
    auto* details=new QToolButton; details->setObjectName("statusDetails"); details->setText("详情"); details->setToolTip("查看及复制完整状态信息"); operationStatus_->addPermanentWidget(details);
    connect(details,&QToolButton::clicked,this,[this] {
        const auto text=message_->toolTip().isEmpty()?message_->text():message_->toolTip();
        if (auto* previous=qobject_cast<QDialog*>(taskWorkspace()->editor("operation-details"))) previous->reject();
        auto* task=new TaskDialog(this); task->setObjectName("statusDetailsDialog"); task->setWindowTitle("操作信息");
        task->setAttribute(Qt::WA_DeleteOnClose);
        auto* box=new QVBoxLayout(task); WindowParts::dialogInsets(box); auto* content=new QPlainTextEdit(text); content->setReadOnly(true); box->addWidget(content,1);
        auto* copy = WindowParts::button("复制消息"); box->addWidget(copy,0,Qt::AlignRight); connect(copy,&QPushButton::clicked,task,[text] { QApplication::clipboard()->setText(text); }); presentTask(task,"operation-details");
    });
    statusAlarm_=new QFrame(operationStatus_);
    statusAlarm_->setObjectName("statusAlarm");
    auto* alarmLayout=new QHBoxLayout(statusAlarm_);
    alarmLayout->setContentsMargins(8,0,UiTheme::SpacingHairline,0);
    alarmLayout->setSpacing(UiTheme::OpticalNudge);
    statusAlarmMark_=new QLabel(statusAlarm_);
    statusAlarmMark_->setFixedSize(design::ShadowrocketStyle::statusMark.badge,design::ShadowrocketStyle::statusMark.badge);
    alarmLayout->addWidget(statusAlarmMark_,0,Qt::AlignVCenter);
    operationAlarm_=new QLabel(statusAlarm_);
    operationAlarm_->setObjectName("operationAlarm");
    alarmLayout->addWidget(operationAlarm_);

    statusAlarmDetails_=new QToolButton(statusAlarm_);
    statusAlarmDetails_->setObjectName("statusAlarmDetails");
    statusAlarmDetails_->setText("详情");
    statusAlarmDetails_->setAccessibleName("查看只读保护详情");
    statusAlarmDetails_->setToolTip("查看原因与数据目录");
    statusResolve_=new QToolButton(statusAlarm_);
    statusResolve_->setObjectName("statusResolve");
    statusResolve_->setText("处理");
    statusResolve_->setAccessibleName("处理告警");
    statusResolve_->setPopupMode(QToolButton::InstantPopup);
    for (auto* button : {statusAlarmDetails_,statusResolve_}) {
        button->setProperty("statusAction",true);
        button->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        button->setLayoutDirection(Qt::RightToLeft);
        button->setIconSize(QSize(design::ShadowrocketStyle::icons.small,design::ShadowrocketStyle::icons.small));
        button->setFocusPolicy(Qt::StrongFocus);
        alarmLayout->addWidget(button,0,Qt::AlignVCenter);
    }
    connect(statusAlarmDetails_,&QToolButton::clicked,this,&MainWindow::showStatusAlarm);
    auto* resolveMenu=new QMenu(statusResolve_);
    statusResolve_->setMenu(resolveMenu);
    connect(resolveMenu,&QMenu::aboutToShow,this,[this,resolveMenu] {
        resolveMenu->clear();
        const auto issue=currentAlarmPresentation();
        if(!issue.visible())return;
        resolveMenu->addAction("查看原因与处理建议",this,&MainWindow::showStatusAlarm);
        const auto& observed=controller_->state();
        if(!observed.readOnly&&!feedbackError_.isEmpty()&&!observed.lastError.isEmpty()&&observed.lastError!=feedbackError_&&!(observed.lastError==acknowledgedError_&&observed.generation==acknowledgedGeneration_))resolveMenu->addAction("查看运行状态问题",this,[this]{showStatusAlarm(true);});
        switch(issue.target) {
        case RecoveryTarget::Proxy:
            if(feedbackCode_=="PROXY_CONSENT_REQUIRED")resolveMenu->addAction("接管系统代理…",this,[this]{requestProxyEnabled(true);});
            else resolveMenu->addAction("返回代理运行页",this,[this]{navigate(workspaceRoute(WorkspaceArea::Proxy,WorkspacePage::Run));});break;
        case RecoveryTarget::Updates:
            resolveMenu->addAction("更新与版本",this,[this]{openSettingsTask("update");});return;
        case RecoveryTarget::Profiles:
            resolveMenu->addAction("打开配置页",this,[this,origin=feedbackOrigin_]{navigate(Route{origin.area==WorkspaceArea::Tunnel?ViewIds::TunnelProfiles:ViewIds::ProxyProfiles,kNoCategory,HomeAnchor::Control,-1,origin.area});});break;
        case RecoveryTarget::Network:
            resolveMenu->addAction("打开网络设置",this,[this]{openSettingsTask("network");});break;
        case RecoveryTarget::Component:
            resolveMenu->addAction("检查运行组件",this,[this]{openSettingsTask("engine");});break;
        case RecoveryTarget::Data: return;
        case RecoveryTarget::Runtime: break;
        }
        resolveMenu->addAction("查看相关日志",this,[this]{navigate(workspaceRoute(route_.area,WorkspacePage::Logs));});
        resolveMenu->addAction("重新检查运行状态",controller_,&AppController::refresh);
    });
    operationStatus_->addPermanentWidget(statusAlarm_);
    statusAlarm_->hide();
    connect(&refreshTimer_, &QTimer::timeout, this, [this] { if (!controller_->state().busy) controller_->refresh(); });
    // 样式重绘可能重置 QListWidget 的 currentRow。路由只接受明确的点击或键盘激活。
    auto activateNavigation=[this](QListWidgetItem* item) {
        if (item) navigate(Route{item->data(Qt::UserRole).toInt()});
    };
    connect(navigation_, &QListWidget::itemClicked, this, activateNavigation);
    connect(navigation_, &QListWidget::itemActivated, this, activateNavigation);
    syncSectionNavigation(route_);
    updateSidebar();
    connect(controller_, &AppController::stateChanged, this, &MainWindow::updateState);
    connect(controller_, &AppController::wireGuardChanged, this, &MainWindow::updateState);
    connect(controller_, &AppController::stateChanged, this, &MainWindow::applyWindowChrome);
    connect(controller_,&AppController::stateChanged,this,[this] { UiTheme::setPreferences(controller_->settings().appearance,controller_->settings().textScale); });
    startupProbeMark("after_prefs");
    connect(controller_, &AppController::profilesChanged, this, &MainWindow::updateProfiles);
    connect(controller_, &AppController::profilesChanged, this, &MainWindow::updateRulesProfiles);
    // 对象被删除时，按它打开的窗口（DNS/节点编辑/代理链）必须一起关闭，
    // 否则窗口会对着一个已经不存在的订阅继续发命令（S2）。
    connect(controller_, &AppController::profilesChanged, this, [this] {
        QSet<QString> alive;
        for (const auto& profile : controller_->profiles()) alive.insert(profile.id);
        for (const auto& tool : {"dns", "proxy-editor", "proxy-chain", "profile-task-nodes", "profile-task-rules", "profile-task-dns", "profile-task-chain", "profile-task-providers", "profile-task-compatibility", "profile-task-source", "profile-task-candidate"}) toolWindows_.closeMissing(tool, alive);
    });
    connect(controller_, &AppController::connectionsChanged, this, &MainWindow::updateConnections);
    connect(controller_->homeMetrics(), &HomeMetrics::changed, this, &MainWindow::updateHome);
    // 出口摘要属于「数据 › 流量」（K6）：它跟随出站诊断与运行上下文变化刷新。
    connect(controller_->outboundDiagnostics(), &OutboundDiagnostics::changed, this, [this] { updateHomeOutbound(true); });
    connect(controller_, &AppController::stateChanged, this, [this] { updateHomeOutbound(); });
    connect(controller_, &AppController::rulesChanged, this, [this] { rulesModel_.setRows(controller_->activeRules()); updateActions(); });
    connect(controller_, &AppController::proxiesChanged, this, &MainWindow::updateProxies);
    connect(controller_, &AppController::nodeDelay, this, [this](const QString& name, int delay, const QString& error) { if (controller_->lastNodeTestUrl()==controller_->groupTestUrl(selectedGroup_)) model_.setDelay(name, delay, error); updateCurrentMember(); updateHome(); });
    feedbackTimer_.setSingleShot(true); feedbackTimer_.setInterval(3000);
    connect(&feedbackTimer_,&QTimer::timeout,this,[this] { recentFeedback_=false; noticeOperation_=OperationId::Unspecified; updateState(); });
    // 「最近操作」段只承载跨页结果；页面级结果由 routeOperationFeedback 落到所属页面。
    connect(controller_, &AppController::operationStarted, this, [this](const QString& text, OperationId id) {
        operationOrigin_=route_;operationOriginId_=id;
        if (id != OperationId::Unspecified) { updateState(); return; }
        recentFeedback_=false; feedbackError_.clear(); noticeOperation_=OperationId::Unspecified; feedbackTimer_.stop();
        message_->setText(text); message_->setToolTip(text);
        refreshStatusSegments();
        findChild<QToolButton*>("statusDetails")->show();
    });
    connect(controller_, &AppController::operationClassified, this, [this](ErrorCategory category, const QString& code) {
        classifiedCode_=code;
        switch (category) {
        case ErrorCategory::Rejected: statusCategoryHint_ = QStringLiteral("需要修正输入或配置"); break;
        case ErrorCategory::Retryable: statusCategoryHint_ = QStringLiteral("可重试"); break;
        case ErrorCategory::UserAction: statusCategoryHint_ = QStringLiteral("需要用户处理"); break;
        case ErrorCategory::Reload: statusCategoryHint_ = QStringLiteral("需重新载入后再操作"); break;
        case ErrorCategory::Internal: statusCategoryHint_ = QStringLiteral("内部错误"); break;
        case ErrorCategory::Unspecified: statusCategoryHint_.clear(); break;
        }
    });
    connect(controller_, &AppController::operationFinished, this, [this](bool ok, const QString& text, OperationId id) {
        routeOperationFeedback(ok,text,id);statusCategoryHint_.clear();
    });
    // 测速进度只落在状态栏：节点区不再有底部按钮条（H3），单独一行进度会随列表变化跳位。
    connect(controller_, &AppController::delayProgress, this, [this](int done, int total) { if(auto* button=findChild<QToolButton*>("nodeTestButton"))button->setProperty("probeProgress",QString("测速 %1 / %2").arg(done).arg(total)); updateActions(); });
    connect(controller_->diagnostics(), &Diagnostics::lineAdded, this, [this](const QString& line) {
        // W3：每一行只进当前可见的日志页；隐藏的页面不维持第二份模型状态。
        if (isVisible()) {
            if (onLogsPage(WorkspaceArea::Proxy)) { if (proxyLogsPage_) proxyLogsPage_->panel()->appendLine(line); }
            else if (onLogsPage(WorkspaceArea::Tunnel)) { if (tunnelLogsPage_) tunnelLogsPage_->panel()->appendLine(line); }
        }
        if (isVisible() && route_.view == ViewIds::Home) updateHome();
    });
    connect(controller_->diagnostics(), &Diagnostics::viewCleared, this, [this] {
        if (proxyLogsPage_) proxyLogsPage_->panel()->refresh();
        if (tunnelLogsPage_) tunnelLogsPage_->panel()->refresh();
    });
#ifdef Q_OS_WIN
    new WindowOutline(this);
#endif
    applyWindowChrome();
    applyAppearance();
    connect(UiTheme::notifier(),&UiTheme::AppearanceNotifier::changed,this,&MainWindow::applyAppearance);
    // 所有页面都在上面建好了，这里才做第一次状态刷新（updateActions 依赖各页的控件）。
    uiReady_ = true;
    updateProfiles(); updateRulesProfiles(); updateProxies(); updateState();
    // 页面对象的副作用各自实现（PageObjects.cpp），这里只做注册。
    const auto registerPage=[this](int view, PageLifecycle* page) {
        page->setParent(this);   // 页面生命周期对象由窗口持有，避免重建窗口时泄漏。
        pageRouter_.registerPage(view, page);
    };
    registerPage(ViewIds::Home, makeHomePage(*this));
    registerPage(ViewIds::Overview,makeOverviewPage(*this));
    registerPage(ViewIds::Rules, makeRulesPage(*this));
    // W3：数据页拆成四页，各自一个生命周期对象；连接、测试、两个日志页分别声明进入/离开。
    registerPage(ViewIds::ProxyConnections, makeConnectionsPage(*this));
    registerPage(ViewIds::ProxyTests, makeTestsPage(*this));
    registerPage(ViewIds::ProxyLogs, makeLogsPage(*this, WorkspaceArea::Proxy));
    registerPage(ViewIds::TunnelLogs, makeLogsPage(*this, WorkspaceArea::Tunnel));
    for (int view=0;view<ViewIds::Count;++view) {
        if (view==ViewIds::Overview||view==ViewIds::Home||view==ViewIds::Rules||view==ViewIds::ProxyConnections
            ||view==ViewIds::ProxyTests||view==ViewIds::ProxyLogs||view==ViewIds::TunnelLogs) continue;
        registerPage(view, makeQuietPage());
    }
    // DPI 生命周期：页面都建好之后才起 watcher；父对象随窗口销毁，
    // 变化时先失效图标缓存再走既有 changed 总线，持久 QIcon/位图消费者按新 DPR 重取。
    auto* dpiWatcher=new UiDpi::DpiWatcher(&UiDpi::applyDpiRefresh,this);
    dpiWatcher->start();
}
void MainWindow::applyAppearance() {
    const int statusHeight=qMax(UiTheme::ControlHeight,QFontMetrics(qApp->font()).height()+10); operationStatus_->setFixedHeight(statusHeight); if (auto* details=findChild<QToolButton*>("statusDetails")) details->setFixedHeight(statusHeight-UiTheme::StatusDetailsInset);
    statusAlarm_->setFixedHeight(statusHeight-UiTheme::StatusAlarmInset);
    statusAlarmDetails_->setIcon(UiIcons::icon(UiIcons::Glyph::ChevronRight,UiTheme::Secondary));
    statusResolve_->setIcon(UiIcons::icon(UiIcons::Glyph::ChevronDown,UiTheme::Secondary));
    if (auto* toggle=findChild<QToolButton*>("toggleSidebar")) toggle->setIcon(UiIcons::icon(UiIcons::Glyph::Sidebar));
    updateSidebar();
    navigation_->viewport()->update();
    settingsNav_->setIcon(UiIcons::navigation(UiIcons::Glyph::Settings,UiIcons::NavigationTone::Slate));
    using G=UiIcons::Glyph;
    // QToolButton 保存 QIcon 值副本：DPR 变化后必须重设，否则一直画旧档位。
    if (auto* button=findChild<QToolButton*>("toolbarAdd")) button->setIcon(UiIcons::icon(G::Plus,UiTheme::Brand));
    if (locateAction_) locateAction_->setIcon(UiIcons::icon(G::Locate,UiTheme::Secondary));
    for (const auto& entry:QList<QPair<QString,G>>{{"browseGroup",G::Layers},{"nodeToolsButton",G::More},{"nodeSortButton",G::Sliders}}) if (auto* button=findChild<QToolButton*>(entry.first)) button->setIcon(UiIcons::icon(entry.second,UiTheme::Secondary));
    for (const auto& pair:QList<QPair<QString,G>>{{"addSubscription",G::Plus},{"updateProfile",G::Refresh},{"clearLogViewButton",G::Clear},{"followLatestLogs",G::Refresh},{"saveCustomRules",G::Save}}) if (auto* control=findChild<QAbstractButton*>(pair.first)) control->setIcon(UiIcons::icon(pair.second,control->property("primary").toBool()?UiTheme::OnPrimary:UiTheme::Secondary));
    for (const auto& name:{"nodeSearch","logSearch","connectionsSearch","activeRulesSearch"}) if (auto* field=findChild<QLineEdit*>(name)) {
        if (!field->property("searchGlyph").toBool()) { field->addAction(UiIcons::icon(G::Search),QLineEdit::LeadingPosition)->setObjectName("searchGlyph"); field->setProperty("searchGlyph",true); }
        else if (auto* action=field->findChild<QAction*>("searchGlyph")) action->setIcon(UiIcons::icon(G::Search));
    }
    for (auto* view:QList<QAbstractItemView*>{nodeList_,nodeCards_}) view->viewport()->update();
    if (proxyConnectionsPage_ && proxyConnectionsPage_->table()) proxyConnectionsPage_->table()->viewport()->update();
    updateState();
}
MainWindow::~MainWindow() {
    // End diagnostic callbacks while the main page widgets still exist.
    if (outboundDialog_) delete outboundDialog_.data();
    NodePresentation::clearTransientCache(); if (proxyConnectionsPage_) proxyConnectionsPage_->flushPreferences(); controller_->setHomeVisible(false); controller_->setWebsiteTestsVisible(false); controller_->clearWebsiteTests(); controller_->setRulesVisible(false); controller_->setConnectionsVisible(false); controller_->setDiagnosticsVisible(false); }
}
