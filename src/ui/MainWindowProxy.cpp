#include "FormLayout.h"
#include "TaskFooter.h"
#include "app/AppController.h"
#include "common/TranslationScope.h"
#include "domain/LocalizedText.h"
#include "NodeDirectoryView.h"
#include "NodeSelectionHint.h"
#include "TaskDialog.h"
#include "TaskWorkspace.h"
#include "MainWindow.h"
#include "CompactComboBox.h"
#include "DetailsDrawer.h"
#include "GroupPickerPopup.h"
#include "DialogDraftGuard.h"
#include "NodeCardView.h"
#include "NodePresentation.h"
#include "NodeRowDelegate.h"
#include "NodeRowModel.h"
#include "NodeRowView.h"
#include "NodeFilterPopup.h"
#include "PrototypeUi.h"
#include "UiIcons.h"
#include "UiTheme.h"
#include "ViewIds.h"
#include "WidgetStyle.h"
#include "WindowUiFactories.h"
#include "WebsiteTestsPage.h"
#include <QtWidgets>
#include "WrapLayout.h"
namespace banapig {
using namespace WindowParts;
namespace {
// 节点切换被拒的唯一归因：写入被拒必须有理由、不许静默 return（与"进行中"共用 nodeActionHint）。
LocalizedText nodeSwitchBlock(const AppState& state) {
    if (state.exiting) return localized("ProxyNodes","The app is exiting; nodes cannot be switched right now");
    if (state.readOnly) return localized("ProxyNodes","Read-only protection is active; nodes cannot be switched");
    if (state.busy) return localized("ProxyNodes","A task is in progress (core start/stop, speed test, or subscription update); wait for it to finish before switching nodes");
    return {};
}
void setNodeActionHint(QWidget* root,const LocalizedText& text,bool blocked) {
    auto* hint=root->findChild<QLabel*>("nodeActionHint"); if (!hint) return;
    hint->setProperty("blocked",blocked);
    UiText::set(hint,"text",text); UiText::set(hint,"toolTip",text);
    hint->setVisible(!text.render().isEmpty());
}
}
QWidget* MainWindow::nodeSection() {
    auto* page = new QWidget; page->setObjectName("nodeSection"); auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(0, 0, 0, 0);
    auto* heading = new QWidget; heading->setObjectName("nodeHeading"); heading->setMinimumHeight(UiTheme::ControlHeight); heading->setSizePolicy(QSizePolicy::Preferred,QSizePolicy::Minimum);
    auto* headingLayout = new WrapLayout(heading); headingLayout->setContentsMargins(UiTheme::SpacingHairline, 0, UiTheme::SpacingHairline, 0); const auto updateSpacing=[layout,headingLayout] {
        const auto density=UiTheme::densitySpacing();
        layout->setSpacing(density.rowGap);
        headingLayout->setSpacing(density.toolbarGap);
    };
    connect(UiTheme::notifier(),&UiTheme::AppearanceNotifier::changed,page,updateSpacing);
    updateSpacing();
    nodeHeadingTitle_ = new QLabel; nodeHeadingTitle_->setObjectName("nodeHeadingTitle");UiTheme::applyTextRole(nodeHeadingTitle_,UiTheme::TextRole::Section); UiText::set(nodeHeadingTitle_,"text",localized("ProxyNodes","Nodes")); nodeHeadingTitle_->setSizePolicy(QSizePolicy::Preferred,QSizePolicy::Preferred);
    nodeCount_ = new QLabel; nodeCount_->setObjectName("nodeHeadingCount");UiTheme::applyTextRole(nodeCount_,UiTheme::TextRole::Caption); nodeCount_->setProperty("secondary", true);
    profilesCombo_ = new CompactComboBox; profilesCombo_->setObjectName("nodeProfile"); profilesCombo_->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon); profilesCombo_->setMinimumContentsLength(4); profilesCombo_->setMaximumWidth(150); profilesCombo_->setParent(heading); profilesCombo_->hide();
    auto* groupPicker=new QToolButton; groupPicker->setMinimumHeight(UiTheme::MinimumTarget); groupPicker->setMinimumWidth(UiTheme::CompactButtonWidth); groupPicker->setObjectName("browseGroup"); groupPicker->setToolButtonStyle(Qt::ToolButtonTextBesideIcon); UiText::set(groupPicker,"toolTip",localized("ProxyNodes","Choose node group")); groupPicker->setIcon(UiIcons::icon(UiIcons::Glyph::Layers,UiTheme::Secondary)); groupPicker->setIconSize(QSize(design::ShadowrocketStyle::icons.nav,design::ShadowrocketStyle::icons.nav)); UiText::set(groupPicker,"text",localized("ProxyNodes","Choose policy group")); headingLayout->addWidget(groupPicker);
    connect(groupPicker,&QToolButton::clicked,this,[this,groupPicker] {
        auto* popup=new GroupPickerPopup(groupPicker);
        for (auto* action:groupMenu_->actions())
            if (action->isEnabled()) popup->addChoice(action->text(),action->isChecked());
        popup->chosen=[this](const QString& group) { groupHistory_.clear(); selectGroup(group); };
        popup->openBelow(groupPicker);
    });
    search_ = new QLineEdit; search_->setObjectName("nodeSearch"); UiText::set(search_,"placeholderText",localized("ProxyNodes","Search nodes")); UiText::set(search_,"accessibleName",localized("ProxyNodes","Search nodes")); search_->setClearButtonEnabled(true); search_->setMinimumWidth(UiTheme::SettingFieldWidth); search_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed); headingLayout->addWidget(search_);
    testSelectedAction_ = new QAction(this); UiText::set(testSelectedAction_,"text",localized("ProxyNodes","Speed test selected"));
    cancelTestAction_ = new QAction(this); cancelTestAction_->setObjectName("cancelNodeTests"); UiText::set(cancelTestAction_,"text",localized("MainWindowState","Cancel speed test"));
    auto* testButton=new QToolButton; testButton->setObjectName("nodeTestButton"); testButton->setProperty("prototypeIcon",true); UiText::set(testButton,"text",localized("MainWindowState","Speed test"));
    testButton->setIcon(UiIcons::icon(UiIcons::Glyph::Gauge,UiTheme::Secondary)); testButton->setIconSize(QSize(design::ShadowrocketStyle::icons.nav,design::ShadowrocketStyle::icons.nav));
    testButton->setToolButtonStyle(Qt::ToolButtonIconOnly); testButton->setFixedHeight(UiTheme::MinimumTarget);
    UiText::set(testButton,"accessibleName",localized("MainWindowState","Speed test")); UiText::set(testButton,"toolTip",localized("MainWindowState","Test the selected node's latency; this does not switch nodes"));
    connect(testButton,&QToolButton::clicked,this,[this] {
        if (cancelTestAction_->isEnabled()) cancelTestAction_->trigger();
        else if (testSelectedAction_->isEnabled()) testSelectedAction_->trigger();
    });
    connect(cancelTestAction_,&QAction::triggered,this,&MainWindow::cancelNodeSpeedTest);
    connect(controller_,&AppController::homeGroupTestsChanged,this,&MainWindow::updateActions);
    auto* testAll=new QToolButton; testAll->setObjectName("testAllNodes");
    testAll->setMinimumHeight(UiTheme::MinimumTarget);
    auto* update=new QToolButton; update->setObjectName("nodeUpdateProfile"); update->setProperty("prototypeIcon",true);
    UiText::set(update,"text",localized("MainWindowState","Update subscription"));
    connect(update,&QToolButton::clicked,this,[this,update] {
        const auto id=controller_->state().activeProfile;
        if (id.isEmpty()) return;
        update->setProperty("pendingProfileUpdate",true);
        controller_->updateProfile(id);
    });
    auto* sort = new QToolButton; sort->setObjectName("nodeSortButton"); sort->setIcon(UiIcons::icon(UiIcons::Glyph::Sliders)); sort->setPopupMode(QToolButton::InstantPopup); sort->setAutoRaise(true); UiText::set(sort,"toolTip",localized("ProxyNodes","Sort"));
    auto* sortMenu = new QMenu(sort); sortMenu->setObjectName("nodeSortMenu");
    for (const auto& option:QList<QPair<LocalizedText,int>>{{localized("ProxyNodes","Original order"),-1},{localized("ProxyNodes","Name ascending"),0},{localized("ProxyNodes","Latency ascending"),2}}) {
        auto* action = UiText::action(sortMenu,option.first); action->setCheckable(true); action->setData(option.second); action->setChecked(option.second==-1);
        connect(action,&QAction::triggered,this,[this,option,sortMenu] { for (auto* entry:sortMenu->actions()) entry->setChecked(entry->data().toInt()==option.second); filter_.sort(option.second, Qt::AscendingOrder); });
    }
    sort->setMenu(sortMenu); sort->setParent(heading); sort->hide();
    auto* tools = new QToolButton; tools->setObjectName("nodeToolsButton"); tools->setProperty("prototypeIcon",true); tools->setIcon(UiIcons::icon(UiIcons::Glyph::More)); tools->setPopupMode(QToolButton::InstantPopup); tools->setAutoRaise(true); UiText::set(tools,"toolTip",localized("ProxyNodes","More node actions")); headingLayout->addWidget(tools);
    layout->addWidget(heading);
    // 测速进度只走 delayProgress：它不改 AppState.busy 的取值时刻，进行中状态须单独刷新。
    connect(controller_,&AppController::delayProgress,this,[this](int,int) { updateCurrentMember(); });
    auto* restoreFilters = WindowParts::button(localized("ProxyNodes","Showing current members · Restore filters"), WindowParts::ButtonTier::Quiet); restoreFilters->setObjectName("restoreNodeFilters"); restoreFilters->setProperty("backLink",true); restoreFilters->hide(); layout->addWidget(restoreFilters,0,Qt::AlignLeft);
    connect(restoreFilters,&QPushButton::clicked,this,[this,restoreFilters] { const auto saved=revealedNodeFilters_; revealedNodeFilters_={}; restoreNodeBookmark(saved); restoreFilters->hide(); });
    auto* useProfile = WindowParts::button(localized("ProxyNodes","Use this profile")); useProfile->setObjectName("useBrowsedProfile");
    UiText::set(useProfile,"toolTip",localized("ProxyNodes","Use the browsed profile explicitly and start the core")); useProfile->setParent(heading); useProfile->hide();
    connect(useProfile, &QPushButton::clicked, this, [this] {
        const auto id = profilesCombo_->currentData().toString();
        if (!id.isEmpty() && id != controller_->state().activeProfile) controller_->selectProfile(id);
    });
    connect(profilesCombo_, &QComboBox::currentIndexChanged, this, [this] { groupHistory_.clear(); updateProxies(); });
    // 行列表（原型 01 的 list-card）：组头与成员行都由 NodeRowModel 拍平，
    // 视图只负责画与把点击分流到折叠、详情、切换三条路径。
    nodeList_ = new NodeRowView; static_cast<NodeRowView*>(nodeList_)->bindRefresh(update); nodeList_->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel); nodeList_->setObjectName("nodeList"); nodeList_->setProperty("flat",true); nodeList_->setUniformItemSizes(false);
    static_cast<NodeRowView*>(nodeList_)->delayClicked=[this](const QModelIndex& index) { if (nodeList_->property("nodeTestEnabled").toBool()) controller_->testNodes({nodeRows_->memberAt(index.row())},selectedGroup_); };
    static_cast<NodeRowView*>(nodeList_)->infoClicked=[this](const QModelIndex& index) { if (nodeRows_->rowIsHeader(index.row())) editNodePreferences(); else showNodeDetails(nodeRows_->memberAt(index.row())); };
    nodeList_->setItemDelegate(new NodeRowDelegate(nodeList_)); nodeList_->setSelectionMode(QAbstractItemView::SingleSelection);
    nodeList_->setEditTriggers(QAbstractItemView::NoEditTriggers); nodeList_->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    nodeList_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff); nodeList_->setMouseTracking(true);
    UiText::set(nodeList_,"accessibleName",localized("ProxyNodes","Node row list")); nodeList_->setContextMenuPolicy(Qt::CustomContextMenu);
    filter_.setSourceModel(&model_); filter_.setFilterCaseSensitivity(Qt::CaseInsensitive); filter_.setFilterKeyColumn(0); filter_.setSortRole(Qt::UserRole); filter_.sort(-1);
    nodeRows_ = new NodeRowModel(this); nodeRows_->setSource(&filter_); nodeList_->setModel(nodeRows_);
    const auto favoriteMenu=[this](QWidget* view,const QPoint& point) { const auto index=qobject_cast<QAbstractItemView*>(view)->indexAt(point); if (!index.isValid()) return; const auto name=memberView()==1?index.data(Qt::UserRole).toString():nodeRows_->memberAt(index.row()); if (name.isEmpty()) return; const auto id=profilesCombo_->currentData().toString(); const auto expected=controller_->nodePreferences(id); auto* menu=new QMenu(view); menu->setObjectName("nodeFavoriteMenu"); menu->setAttribute(Qt::WA_DeleteOnClose); const bool saved=expected.value("favorites").toArray().contains(name); auto* action=UiText::action(menu,saved?localized("ProxyNodes","Remove this member from favorites"):localized("ProxyNodes","Favorite this member")); action->setEnabled(!controller_->state().busy&&!controller_->state().readOnly); connect(action,&QAction::triggered,this,[this,id,name,expected,saved] { auto next=expected; auto values=next.value("favorites").toArray(); if (saved) for (int i=values.size()-1;i>=0;--i) { if (values[i].toString()==name) values.removeAt(i); } else values.append(name); next["favorites"]=values; controller_->updateNodePreferences(id,next,expected); }); connect(menu,&QMenu::aboutToHide,menu,&QObject::deleteLater); WidgetStyle::popupMenu(menu,view->mapToGlobal(point)); };
    connect(nodeList_,&QWidget::customContextMenuRequested,this,[this,favoriteMenu](const QPoint& p) { favoriteMenu(nodeList_,p); });
    // 卡片视图保留为工具条里的显示偏好（P0 推论一：不删能力）。
    nodeCards_=new NodeCardView; nodeCards_->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel); nodeCards_->setObjectName("nodeCards"); nodeCards_->setProperty("flat", true); nodeCards_->setModel(&filter_);
    nodeCards_->setContextMenuPolicy(Qt::CustomContextMenu); connect(nodeCards_,&QWidget::customContextMenuRequested,this,[this,favoriteMenu](const QPoint& p) { favoriteMenu(nodeCards_,p); });
    nodeCards_->setItemDelegate(new NodeCardDelegate(nodeCards_)); nodeCards_->setViewMode(QListView::IconMode);
    nodeCards_->setResizeMode(QListView::Adjust); nodeCards_->setMovement(QListView::Static); nodeCards_->setUniformItemSizes(true);
    nodeCards_->setWrapping(true); nodeCards_->setSelectionMode(QAbstractItemView::SingleSelection); nodeCards_->setSelectionBehavior(QAbstractItemView::SelectRows);
    nodeCards_->setEditTriggers(QAbstractItemView::NoEditTriggers); nodeCards_->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    nodeCards_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff); UiText::set(nodeCards_,"accessibleName",localized("ProxyNodes","Node cards"));    static_cast<NodeCardView*>(nodeCards_)->gridChanged=[this] { if (memberView()==1) updateNodeCount(); };
    nodeViews_=new QStackedWidget; nodeViews_->setObjectName("nodeViews"); nodeViews_->addWidget(nodeList_); nodeViews_->addWidget(nodeCards_);
    layout->addWidget(nodeViews_, 1);
    auto* emptySpace=new QWidget; emptySpace->setObjectName("homeNodeEmptySpace");
    layout->addWidget(emptySpace,1); emptySpace->hide();
    const auto emptyReason=localized("ProxyNodes","Add and use a subscription, then select a policy group to view nodes");
    nodeEmpty_ = emptyState(nodeList_, QString(),true); UiText::set(nodeEmpty_,"text",emptyReason);
    nodeCardsEmpty_=emptyState(nodeCards_,QString(),true); UiText::set(nodeCardsEmpty_,"text",emptyReason);
    for (auto* label:{nodeEmpty_,nodeCardsEmpty_}) {
        label->setAlignment(Qt::AlignLeft|Qt::AlignVCenter);
        auto* viewport=label->parentWidget();
        viewport->layout()->setAlignment(label,Qt::AlignTop);
        viewport->layout()->setContentsMargins(UiTheme::Spacing4,UiTheme::Spacing3,UiTheme::Spacing4,0);
        auto* action=viewport->findChild<QPushButton*>("emptyStateAction");
        WindowParts::applyButtonTier(action,WindowParts::ButtonTier::Secondary);
        viewport->layout()->setAlignment(action,Qt::AlignLeft);
    }
    auto* more=new QMenu(tools);
    connect(UiText::action(more,localized("Navigation","Website tests")),&QAction::triggered,this,[this] { navigate(Route{ViewIds::ProxyTests}); });
    auto* takeover=UiText::action(more,localized("ProxyNodes","System takeover")); takeover->setObjectName("systemTakeoverInMenu");
    takeover->setCheckable(true); takeover->setVisible(false);
    more->addSeparator();
    UiText::set(sortMenu,"title",localized("ProxyNodes","Sort order")); more->addMenu(sortMenu);
    homeGroupTestAction_=UiText::action(more,localized("Home","Test every node in the current policy group"));
    homeGroupTestAction_->setObjectName("homeConnectivityTest");
    connect(homeGroupTestAction_,&QAction::triggered,this,[this] { controller_->startHomeGroupTests(selectedGroup_); });
    automaticAction_ = UiText::action(more,localized("MainWindowState","Restore automatic selection")); automaticAction_->setObjectName("automaticAction"); automaticAction_->setEnabled(false);
    recentNodes_ = UiText::action(more,localized("ProxyNodes","Recent selections…")); recentNodes_->setObjectName("recentNodes"); recentMenu_ = new QMenu(more); recentNodes_->setMenu(recentMenu_);
    connect(recentMenu_, &QMenu::aboutToShow, this, &MainWindow::rebuildRecentMenu);
    more->addSeparator();
    // 浏览组（原 groupSwitcher_ + proxyGroups_ 卡片选择器）：产品支持多层策略组，
    // 原型只有一屏，所以把「换组」收进菜单——它是浏览，不是节点切换，不进控制区预算。
    groupMenu_ = more->addMenu(QString()); groupMenu_->setObjectName("nodeGroupMenu"); UiText::set(groupMenu_,"title",localized("ProxyNodes","Policy groups"));
    auto* filterAction=UiText::action(more,localized("ProxyNodes","Filter…")); filterAction->setObjectName("nodeFilterAction");
    auto* filterPanel=new NodeFilterPopup(tools);
    nodeRegion_ = new CompactComboBox; nodeRegion_->setObjectName("nodeRegion"); nodeRegion_->addItem(localized("ProxyNodes","All regions").render(),""); UiText::set(nodeRegion_,"toolTip",localized("ProxyNodes","Location is inferred from the name; not the actual IP"));
    nodeProtocol_ = new CompactComboBox; nodeProtocol_->setObjectName("nodeProtocol"); nodeProtocol_->addItem(localized("ProxyNodes","All protocols").render(),"");
    nodeHealth_ = new CompactComboBox; nodeHealth_->setObjectName("nodeHealth"); nodeHealth_->addItems({localized("ProxyNodes","All states").render(),localized("ProxyNodes","Has latency result").render(),localized("ProxyNodes","Speed test failed").render(),localized("ProxyNodes","Not tested yet").render()});
    nodeMaximum_ = new CompactComboBox; nodeMaximum_->setObjectName("nodeMaximumDelay"); nodeMaximum_->addItem(localized("ProxyNodes","Unlimited latency").render(),0); for (const auto ms:{100,200,500,1000}) nodeMaximum_->addItem(localized("ProxyNodes","≤ %1 ms").arg(ms).render(),ms);
    nodeFavoritesOnly_ = new QCheckBox; nodeFavoritesOnly_->setObjectName("nodeFavoritesOnly"); UiText::set(nodeFavoritesOnly_,"text",localized("ProxyNodes","Favorites only"));
    for (auto* field:QList<QWidget*>{nodeRegion_, nodeProtocol_, nodeHealth_, nodeMaximum_, nodeFavoritesOnly_}) filterPanel->addField(field);
    connect(filterAction,&QAction::triggered,filterPanel,[filterPanel,tools] { QTimer::singleShot(0,filterPanel,[filterPanel,tools] { filterPanel->openBelow(tools); }); });
    for (auto* field:{nodeRegion_,nodeProtocol_,nodeHealth_,nodeMaximum_})
        connect(field,&QComboBox::currentIndexChanged,this,[this,filterPanel](int) { filterPanel->clearNotice(); applyNodeFilters(); });
    connect(nodeFavoritesOnly_,&QCheckBox::toggled,this,[this,filterPanel](bool) { filterPanel->clearNotice(); applyNodeFilters(); });
    // P2.7：弹层内唯一的重置入口；与逐项修改走同一条 applyNodeFilters 路径。
    auto* resetFilters=filterPanel->addFooterAction(QString(),"resetNodeFilters");
    const auto resetLabel=localized("ProxyNodes","Reset filters");
    UiText::set(resetFilters,"text",resetLabel); UiText::set(resetFilters,"accessibleName",resetLabel);
    connect(resetFilters,&QPushButton::clicked,this,[this,filterPanel] {
        filterPanel->clearNotice();
        const QSignalBlocker b1(nodeRegion_),b2(nodeProtocol_),b3(nodeHealth_),b4(nodeMaximum_),b5(nodeFavoritesOnly_);
        nodeRegion_->setCurrentIndex(0); nodeProtocol_->setCurrentIndex(0);
        nodeHealth_->setCurrentIndex(0); nodeMaximum_->setCurrentIndex(0); nodeFavoritesOnly_->setChecked(false);
        applyNodeFilters();
    });
    auto* viewMenu = more->addMenu(QString()); viewMenu->setObjectName("nodeViewMenu"); UiText::set(viewMenu,"title",localized("ProxyNodes","Display"));
    for (const auto& item:QList<QPair<LocalizedText,int>>{{localized("ProxyNodes","Row list"),0},{localized("ProxyNodes","Cards"),1}}) {
        auto* action = UiText::action(viewMenu,item.first); action->setCheckable(true); action->setChecked(item.second==0);
        connect(action,&QAction::triggered,this,[this,item] { setMemberView(item.second); });
    }
    more->addSeparator();
    auto* preferences = UiText::action(more,localized("ProxyNodes","Node options…")); preferences->setObjectName("nodePreferences"); connect(preferences,&QAction::triggered,this,&MainWindow::editNodePreferences);
    enterGroup_ = UiText::action(more,localized("ProxyNodes","Enter selected policy group")); enterGroup_->setObjectName("enterGroup"); connect(enterGroup_, &QAction::triggered, this, &MainWindow::enterSelectedGroup);
    backGroup_ = UiText::action(more,localized("ProxyNodes","Back to parent group")); backGroup_->setObjectName("backGroup"); backGroup_->setVisible(false);
    connect(backGroup_, &QAction::triggered, this, [this] { if (groupHistory_.isEmpty()) return; const auto previous = groupHistory_.takeLast(); selectedGroup_ = previous; search_->clear(); updateProxies(); });
    locateAction_ = UiText::action(more,localized("ProxyNodes","Locate current member")); locateAction_->setObjectName("locateCurrent"); locateAction_->setIcon(UiIcons::icon(UiIcons::Glyph::Locate,UiTheme::Secondary)); connect(locateAction_, &QAction::triggered, this, &MainWindow::locateCurrentNode);
    auto* locate = new QToolButton; locate->setObjectName("nodeLocateButton"); locate->setDefaultAction(locateAction_); locate->setProperty("prototypeIcon",true);
    locate->setIcon(UiIcons::icon(UiIcons::Glyph::Locate,UiTheme::Secondary)); locate->setToolButtonStyle(Qt::ToolButtonIconOnly); locate->setAutoRaise(true);
    headingLayout->addWidget(locate);
    { QList<QLayoutItem*> cells; while (auto* item=headingLayout->takeAt(0)) cells.append(item);
      headingLayout->addWidget(nodeHeadingTitle_);
      nodeCount_->setParent(heading); nodeCount_->hide();
      headingLayout->addWidget(groupPicker);
      for (auto* widget:QList<QWidget*>{search_,testButton,testAll,tools}) headingLayout->addWidget(widget);
      for (auto* cell:cells) delete cell;
    }
    UiText::set(tools,"text",localized("ProxyNodes","More"));
    for (auto* control:QList<QToolButton*>{update,tools}) {
        control->setToolButtonStyle(Qt::ToolButtonTextOnly);
        control->setFixedHeight(UiTheme::MinimumTarget);
        control->setAccessibleName(control->text());
    }
    for (auto* control:QList<QToolButton*>{locate}) { control->setToolButtonStyle(Qt::ToolButtonIconOnly); control->setFixedHeight(UiTheme::MinimumTarget); }
    UiText::set(locate,"accessibleName",localized("ProxyNodes","Locate current member")); UiText::set(locate,"toolTip",localized("ProxyNodes","Locate current member"));
    locate->hide();
    update->setIcon(UiIcons::icon(UiIcons::Glyph::Refresh,UiTheme::Brand));
    update->setToolButtonStyle(Qt::ToolButtonIconOnly);
    tools->setToolButtonStyle(Qt::ToolButtonIconOnly);
    auto* refreshAction=more->addAction(update->icon(),update->text());
    connect(refreshAction,&QAction::triggered,update,&QToolButton::click);
    connect(more,&QMenu::aboutToShow,refreshAction,[refreshAction,update] {
        refreshAction->setText(update->text());
        refreshAction->setEnabled(update->isEnabled());
    });
    tools->setMenu(more);
    nodeGroupHint_ = new QLabel; nodeGroupHint_->setObjectName("nodeGroupHint"); nodeGroupHint_->setProperty("secondary", true); nodeGroupHint_->setSizePolicy(QSizePolicy::Preferred,QSizePolicy::Maximum); nodeGroupHint_->setTextFormat(Qt::PlainText);
    layout->addWidget(nodeGroupHint_);
    // P3-A：节点区唯一的"动作归因"行：测速进行中 / 切换被拒的原因。
    auto* actionHint=new NodeSelectionHint(controller_); actionHint->setObjectName("nodeActionHint"); actionHint->setProperty("secondary", true); actionHint->setProperty("blocked", false); actionHint->setTextFormat(Qt::PlainText);
    actionHint->setSizePolicy(QSizePolicy::Preferred,QSizePolicy::Maximum); actionHint->setWordWrap(true); actionHint->hide(); layout->addWidget(actionHint);
    // 筛选选项是有限集合：语言切换只按 itemData 重绘显示名并阻断信号，不改选中与筛选值。
    auto* language=new TranslationScope(page);
    language->bind(page,[this,page] {
        if (!nodeRegion_) return;
        { const QSignalBlocker block(nodeRegion_);
          for (int i=0;i<nodeRegion_->count();++i) { const auto code=nodeRegion_->itemData(i).toString(); nodeRegion_->setItemText(i,code.isEmpty()?localized("ProxyNodes","All regions").render():NodePresentation::location(code).label+" ("+code+")"); } }
        { const QSignalBlocker block(nodeProtocol_);
          for (int i=0;i<nodeProtocol_->count();++i) { const auto code=nodeProtocol_->itemData(i).toString(); nodeProtocol_->setItemText(i,code.isEmpty()?localized("ProxyNodes","All protocols").render():code); } }
        { const QSignalBlocker block(nodeHealth_);
          const QStringList health{localized("ProxyNodes","All states").render(),localized("ProxyNodes","Has latency result").render(),localized("ProxyNodes","Speed test failed").render(),localized("ProxyNodes","Not tested yet").render()};
          for (int i=0;i<qMin(nodeHealth_->count(),int(health.size()));++i) nodeHealth_->setItemText(i,health.at(i)); }
        { const QSignalBlocker block(nodeMaximum_);
          for (int i=0;i<nodeMaximum_->count();++i) { const auto ms=nodeMaximum_->itemData(i).toInt(); nodeMaximum_->setItemText(i,i==0?localized("ProxyNodes","Unlimited latency").render():localized("ProxyNodes","≤ %1 ms").arg(ms).render()); } }
        if (auto* panelWidget=page->findChild<QWidget*>("nodeFilterPopup")) {
            auto* panel=static_cast<NodeFilterPopup*>(panelWidget);
            if (auto* notice=panel->findChild<QLabel*>("nodeFilterNotice"); notice&&notice->isVisible()) {
                const auto keys=panel->property("droppedNodeFilters").toStringList();
                if (!keys.isEmpty()) {
                    QStringList labels;
                    for (const auto& key:keys) labels.append(key.startsWith("region:")?localized("ProxyNodes","Region %1").arg(key.mid(7)).render():localized("ProxyNodes","Protocol %1").arg(key.mid(9)).render());
                    panel->reportDroppedFilters(labels);
                }
            }
        }
    });
    layout->addStretch(0); // Absorb surplus below short lists, never between the toolbar and group.
    connect(testSelectedAction_, &QAction::triggered, this, [this] {
        const auto name = memberView() == 1 ? nodeCards_->currentIndex().data(Qt::UserRole).toString()
                                            : nodeRows_->memberAt(nodeList_->currentIndex().row());
        if (!name.isEmpty()) controller_->testNodes({name}, selectedGroup_);
    });
    connect(automaticAction_, &QAction::triggered, this, [this] { controller_->clearAutomaticSelection(selectedGroup_); });
    connect(search_, &QLineEdit::textChanged, &filter_, &QSortFilterProxyModel::setFilterFixedString);
    connect(search_, &QLineEdit::textChanged, this, [this] { updateNodeCount(); updateActions(); });
    // 行列表的三条点击路径：组头折叠、行尾信息按钮看详情、成员按组类型决定是否提交。
    connect(nodeList_, &QListView::clicked, this, [this](const QModelIndex& index) {
        if (!index.isValid()) return;
        const auto row = index.row();
        if (nodeRows_->rowIsHeader(row)) { nodeRows_->setCollapsed(nodeRows_->rowAutomatic(row), !nodeRows_->collapsed(nodeRows_->rowAutomatic(row))); return; }
        selectNodeInHome(index);
    });
    auto* enter = new QShortcut(QKeySequence(Qt::Key_Return), nodeList_); enter->setContext(Qt::WidgetWithChildrenShortcut); connect(enter, &QShortcut::activated, this, &MainWindow::chooseSelectedNode);
    auto* rowTest=new QShortcut(QKeySequence(Qt::Key_F5),nodeList_); rowTest->setContext(Qt::WidgetWithChildrenShortcut); connect(rowTest,&QShortcut::activated,this,[this] { if (testSelectedAction_->isEnabled()) testSelectedAction_->trigger(); });
    auto* rowInfo=new QShortcut(QKeySequence(Qt::CTRL|Qt::Key_I),nodeList_); rowInfo->setContext(Qt::WidgetWithChildrenShortcut); connect(rowInfo,&QShortcut::activated,this,[this] { const auto index=nodeList_->currentIndex(); if (!index.isValid()) return; if (nodeRows_->rowIsHeader(index.row())) editNodePreferences(); else showNodeDetails(nodeRows_->memberAt(index.row())); });
    auto* right = new QShortcut(QKeySequence(Qt::Key_Right), nodeList_); right->setContext(Qt::WidgetWithChildrenShortcut); connect(right, &QShortcut::activated, this, &MainWindow::enterSelectedGroup);
    connect(nodeCards_->selectionModel(), &QItemSelectionModel::currentChanged, this, [this] { updateActions(); });
    connect(nodeCards_, &QListView::clicked, this, [this](const QModelIndex& index) { if (index.isValid()) selectNodeInHomeFromCards(index); });
    connect(nodeCards_, &QListView::doubleClicked, this, [this] { chooseSelectedNode(); });
    auto* cardEnter = new QShortcut(QKeySequence(Qt::Key_Return), nodeCards_); cardEnter->setContext(Qt::WidgetWithChildrenShortcut); connect(cardEnter, &QShortcut::activated, this, &MainWindow::chooseSelectedNode);
    auto* cardRight = new QShortcut(QKeySequence(Qt::Key_Right), nodeCards_); cardRight->setContext(Qt::WidgetWithChildrenShortcut); connect(cardRight, &QShortcut::activated, this, &MainWindow::enterSelectedGroup);
    static_cast<NodeCardView*>(nodeCards_)->delayClicked = [this](const QModelIndex& index) { if (nodeCards_->property("nodeTestEnabled").toBool() && index.isValid()) controller_->testNodes({index.data(Qt::UserRole).toString()}, selectedGroup_); };
    static_cast<NodeCardView*>(nodeCards_)->infoClicked = [this](const QModelIndex& index) { if (index.isValid()) showNodeDetails(index.data(Qt::UserRole).toString()); };
    auto* retest = new QShortcut(QKeySequence(Qt::Key_F5), nodeCards_); retest->setContext(Qt::WidgetWithChildrenShortcut); connect(retest, &QShortcut::activated, this, [this] { if (testSelectedAction_->isEnabled()) testSelectedAction_->trigger(); });
    auto* cardInfo = new QShortcut(QKeySequence(Qt::CTRL|Qt::Key_I), nodeCards_); cardInfo->setContext(Qt::WidgetWithChildrenShortcut); connect(cardInfo,&QShortcut::activated,this,[this] { const auto index=nodeCards_->currentIndex(); if (index.isValid()) showNodeDetails(index.data(Qt::UserRole).toString()); });
    connect(nodeList_->selectionModel(), &QItemSelectionModel::currentChanged, this, [this] { updateActions(); updateCurrentMember(); });
    connect(nodeList_->selectionModel(), &QItemSelectionModel::selectionChanged, this, [this] { updateActions(); });
    auto* escape = new QShortcut(QKeySequence(Qt::Key_Escape), page); escape->setContext(Qt::WidgetWithChildrenShortcut);
    connect(escape, &QShortcut::activated, this, [this] { if (auto* popup = QApplication::activePopupWidget()) { popup->close(); return; } nodeList_->selectionModel()->clear(); updateActions(); });
    auto* searchShortcut = new QShortcut(QKeySequence::Find, page); searchShortcut->setContext(Qt::WidgetWithChildrenShortcut);
    connect(searchShortcut, &QShortcut::activated, search_, [this] { search_->setFocus(Qt::ShortcutFocusReason); search_->selectAll(); });
    return page;
}
void MainWindow::applyNodeFilters() {
    if (!nodeRegion_) return;
    QSet<QString> favorites; for (const auto& value:controller_->nodePreferences(profilesCombo_->currentData().toString()).value("favorites").toArray()) favorites.insert(value.toString());
    model_.setFavorites(favorites);
    filter_.setConditions(nodeRegion_->currentData().toString(),nodeProtocol_->currentData().toString(),nodeHealth_->currentIndex(),nodeMaximum_->currentData().toInt(),nodeFavoritesOnly_->isChecked(),favorites);
    updateNodeCount();
}
// 计数只在标题行显示（原型 01 的 section-count）：过滤后与全部不一致时给出两个数。
void MainWindow::updateNodeCount() {
    if (!nodeCount_) return;
    if (nodeViews_&&filter_.rowCount()>0) {
        const int cardWidth=nodeCards_->gridSize().width();
        const int columns=cardWidth>0?qMax(1,nodeCards_->viewport()->width()/cardWidth):1;
        int rows=nodeRows_->rowCount();
        if (memberView()==1) {
            rows=(filter_.rowCount()+columns-1)/columns;
            // QListView may have wrapped before the new viewport width was available.
            if (filter_.rowCount()>0) {
                const auto last=nodeCards_->visualRect(filter_.index(filter_.rowCount()-1,0));
                const int extent=last.bottom()+1+nodeCards_->verticalScrollBar()->value();
                rows=qMax(rows,(extent+UiTheme::NodeCardHeight-1)/UiTheme::NodeCardHeight);
            }
        }
        if (nodeViews_->property("sharesConnectionPage").toBool()) rows=qMin(rows,memberView()==1?2:qMax(1,5*UiTheme::NodeRowHeight/qMax(1,nodeList_->sizeHintForRow(0))));
        const int rowHeight=memberView()==1?UiTheme::NodeCardHeight:nodeList_->sizeHintForRow(0);
        const int target=qMax(UiTheme::ControlHeight*2,rows*rowHeight+UiTheme::Spacing1);
        nodeViews_->setMaximumHeight(target);
        // 连接页单独展示代理时节点卡随内容收紧，整页滚动；双开时才在卡内限高共享空间。
        if (nodeViews_->property("sharesConnectionPage").toBool()) nodeViews_->setMinimumHeight(0);
        else nodeViews_->setFixedHeight(target);
    }
    const auto& directory=controller_->nodeDirectory();
    const bool partial=!controller_->state().ready && directory.available && !directory.complete;
    nodeCount_->setToolTip(partial?directory.error:QString());
    nodeCount_->setAccessibleDescription(partial?directory.error:QString());
    UiText::set(nodeCount_,"text",filter_.rowCount() == model_.rowCount() ? localized("ProxyNodes","Nodes: %1").arg(model_.rowCount())
                                                                          : localized("ProxyNodes","Nodes: %1 / %2").arg(filter_.rowCount()).arg(model_.rowCount()));
}
QJsonObject MainWindow::nodeBookmark() const {
    return {{"profile",profilesCombo_->currentData().toString()},{"group",selectedGroup_},{"view",memberView()},{"sort",0},{"search",search_->text().left(512)},{"region",nodeRegion_->currentData() .toString()},{"protocol",nodeProtocol_->currentData().toString()},{"health",nodeHealth_->currentIndex()},{"maximum",nodeMaximum_->currentData().toInt()},{"favorites",nodeFavoritesOnly_->isChecked()},{"member",selectedVisibleNode()},{"scroll",memberView()==1?nodeCards_->verticalScrollBar()->value():nodeList_->verticalScrollBar()->value()}};
}
void MainWindow::restoreNodeBookmark(const QJsonObject& value) {
    if (value.value("profile").toString()!=controller_->state().activeProfile || value.value("group").toString().isEmpty()) return;
    selectGroup(value.value("group").toString()); setMemberView(value.value("view").toInt()); search_->setText(value.value("search").toString().left(512));
    nodeRegion_->setCurrentIndex(qMax(0,nodeRegion_->findData(value.value("region").toString()))); nodeProtocol_->setCurrentIndex(qMax(0,nodeProtocol_->findData(value.value("protocol").toString()))); nodeHealth_->setCurrentIndex(qBound(0,value.value("health").toInt(),3)); nodeMaximum_->setCurrentIndex(qMax(0,nodeMaximum_->findData(value.value("maximum").toInt()))); nodeFavoritesOnly_->setChecked(value.value("favorites").toBool());
    const auto member=value.value("member").toString();
    const auto scrollTo=qMax(0,value.value("scroll").toInt());
    const auto restore=[this,member,scrollTo] {
        const auto row=nodeRows_->rowOfMember(member);
        if (row>=0) {
            if (memberView()==1) {
                for (int i=0;i<filter_.rowCount();++i) if (filter_.index(i,0).data(Qt::UserRole).toString()==member) { nodeCards_->setCurrentIndex(filter_.index(i,0)); break; }
            } else nodeList_->setCurrentIndex(nodeRows_->indexForRow(row));
        }
        auto* scroll=memberView()==1?nodeCards_->verticalScrollBar():nodeList_->verticalScrollBar();
        scroll->setValue(scrollTo);
        return row>=0 || member.isEmpty();
    };
    if (restore()) return;
    QTimer::singleShot(0,this,[restore] { restore(); });
}
void MainWindow::editNodePreferences() {
    const auto id=profilesCombo_->currentData().toString(),group=selectedGroup_; if (id.isEmpty()||group.isEmpty()||controller_->state().busy) return;
    if (groupEditor_) {
        if (groupEditor_->property("profileId").toString()==id&&groupEditor_->property("groupName").toString()==group) { groupEditor_->show(); return; }
        if (!DialogDraftGuard::allowLeave(groupEditor_)) return;
        groupEditor_->done(QDialog::Rejected); groupEditor_=nullptr;
    }
    const auto expected=controller_->nodePreferences(id),initial=expected.value("groups").toObject().value(group).toObject();
    auto* dialog=new TaskDialog(this); groupEditor_=dialog; dialog->setProperty("profileId",id); dialog->setProperty("groupName",group); dialog->setProperty("guardReject",true); dialog->setProperty("retainHiddenDraft",true); dialog->setAttribute(Qt::WA_DeleteOnClose); dialog->setObjectName("nodePreferencesDialog"); UiText::set(dialog,"windowTitle",localized("ProxyNodes","Policy group settings · %1").arg(group)); auto* box=new QVBoxLayout(dialog); WindowParts::dialogInsets(box);  box->setSpacing(12);
    auto* label=new QLabel(group); label->setTextFormat(Qt::PlainText); label->setObjectName("sectionTitle");UiTheme::applyTextRole(label,UiTheme::TextRole::Section); box->addWidget(label);
    auto* form=new FormLayout; form->setContentsMargins(0,0,0,0); form->setHorizontalSpacing(UiTheme::InlineGap3); form->setVerticalSpacing(UiTheme::InlineGap2);
    auto* url=new QLineEdit(initial.value("test_url").toString()); url->setObjectName("groupTestUrl"); url->setMaxLength(2048); UiText::set(url,"placeholderText",localized("ProxyNodes","Use the default test URL")); form->addRow(localized("ProxyNodes","Test URL"),url);
    auto* view=new CompactComboBox; view->addItems({localized("ProxyNodes","Row list").render(),localized("ProxyNodes","Cards").render()}); view->setCurrentIndex(memberView()); form->addRow(localized("ProxyNodes","Display"),view); box->addLayout(form);
    auto* language=new TranslationScope(dialog);
    language->bind(dialog,[view] { const QSignalBlocker block(view); view->setItemText(0,localized("ProxyNodes","Row list").render()); view->setItemText(1,localized("ProxyNodes","Cards").render()); });
    auto* common=new QCheckBox; UiText::set(common,"text",localized("ProxyNodes","Common policy group")); UiText::set(common,"toolTip",localized("ProxyNodes","Prefer this group in the group list and the tray")); common->setChecked(expected.value("common_groups").toArray().contains(group)); box->addWidget(common);
    auto* subscriptionScope=new QLabel; UiText::set(subscriptionScope,"text",localized("ProxyNodes","Switching behaviour for this profile")); subscriptionScope->setProperty("secondary",true); box->addWidget(subscriptionScope);
    auto* disconnect=new QCheckBox; disconnect->setObjectName("disconnectAffected"); disconnect->setChecked(expected.value("disconnect_affected").toBool()); UiText::set(disconnect,"text",localized("ProxyNodes","Disconnect affected connections after switching members")); UiText::set(disconnect,"toolTip",localized("ProxyNodes","Applies to every policy group in this subscription. On by default. Only connections routed through the switched group are handled, at most 32 at a time; other connections stay, and the read-back result is authoritative.")); box->addWidget(disconnect);
    auto* note=new QLabel; note->setTextFormat(Qt::PlainText); note->setWordWrap(true); box->addWidget(note); auto* buttons=new TaskFooter(QDialogButtonBox::Save|QDialogButtonBox::Cancel); buttons->setActionText(QDialogButtonBox::Save,localized("ProxyNodes","Save")); buttons->setActionText(QDialogButtonBox::Cancel,localized("ProxyNodes","Cancel")); box->addWidget(buttons);
    const auto draft=[expected,group,url,view,common,disconnect] { auto value=expected; auto groups=value.value("groups").toObject(); groups[group]=QJsonObject{{"test_url",url->text().trimmed()},{"view",view->currentIndex()}}; value["groups"]=groups; value["last_group"]=group; value["disconnect_affected"]=disconnect->isChecked(); auto commons=value.value("common_groups").toArray(); for (int i=commons.size()-1;i>=0;--i) if (commons[i].toString()==group) commons.removeAt(i); if (common->isChecked()) commons.append(group); value["common_groups"]=commons; return value; };
    const auto baseline=draft(); auto pending=std::make_shared<bool>(false); DialogDraftGuard::protect(dialog,[draft,baseline] { return draft()!=baseline; },[pending] { return *pending; }); connect(buttons,&QDialogButtonBox::rejected,dialog,&QDialog::reject);
    connect(buttons,&QDialogButtonBox::accepted,dialog,[this,id,expected,draft,pending,buttons] { *pending=true; buttons->setEnabled(false); controller_->updateNodePreferences(id,draft(),expected); });
    connect(controller_,&AppController::operationFinished,dialog,[this,dialog,pending,buttons,note,view](bool ok,const QString& message) { if (!*pending) return; *pending=false; buttons->setEnabled(true); if (ok) { setMemberView(view->currentIndex()); dialog->accept(); } else note->setText(message); });
    connect(dialog,&QDialog::finished,dialog,&QObject::deleteLater); dialog->show();
}
void MainWindow::updateProxies() {
    nodeView_=nodeDisplaySnapshot(*controller_);
    const auto lastGroup = selectedGroup_;
    const bool viewingActive = !controller_->state().activeProfile.isEmpty() && profilesCombo_->currentData().toString() == controller_->state().activeProfile;
    if (auto* use = findChild<QPushButton*>("useBrowsedProfile")) {
        use->setVisible(false);
        use->setEnabled(!controller_->state().busy && !controller_->state().readOnly);
    }
    const auto proxies = viewingActive ? nodeView_ : QJsonObject{}; QStringList groups;
    for (auto it = proxies.begin(); it != proxies.end(); ++it) if (it.value().toObject().value("all").isArray()) groups.append(it.key());
    groups.sort(Qt::CaseInsensitive);
    const auto preferences=controller_->nodePreferences(profilesCombo_->currentData().toString()); const auto common=preferences.value("common_groups").toArray(); std::stable_sort(groups.begin(),groups.end(),[common](const QString& a,const QString& b) { return common.contains(a)&&!common.contains(b); });
    if (selectedGroup_.isEmpty()&&groups.contains(preferences.value("last_group").toString())) selectedGroup_=preferences.value("last_group").toString();
    if (!groups.contains(selectedGroup_)) {
        selectedGroup_.clear(); groupHistory_.clear(); int largest = -1;
        for (const auto& name : groups) if (name != "GLOBAL" || groups.size() == 1) {
            const int count = proxies.value(name).toObject().value("all").toArray().size();
            if (count > largest) { selectedGroup_ = name; largest = count; }
        }
        if(largest<=0 && groups.contains("GLOBAL")) selectedGroup_="GLOBAL";
    }
    groupMenu_->clear();
    for (const auto& name : groups) {
        auto* action = groupMenu_->addAction(name); action->setCheckable(true); action->setChecked(name == selectedGroup_);
        action->setEnabled(!name.isEmpty());
        connect(action, &QAction::triggered, this, [this, name] { selectGroup(name); });
    }
    if (groups.isEmpty()) UiText::action(groupMenu_,localized("ProxyNodes","No browsable policy groups"))->setEnabled(false);
    groupMenu_->menuAction()->setEnabled(!groups.isEmpty());
    const bool groupChanged=selectedGroup_!=lastGroup;
    updateGroup();
    if (groupChanged) { const auto stored=preferences.value("groups").toObject().value(selectedGroup_).toObject(); if (stored.contains("view")) setMemberView(stored.value("view").toInt()); }
    updateHome();
}
void MainWindow::updateGroup() {
    if (groupEditor_) groupEditor_->setVisible(route_.view==ViewIds::Home&&groupEditor_->property("profileId").toString()==profilesCombo_->currentData().toString()&&groupEditor_->property("groupName").toString()==selectedGroup_);
    websitePage_->suggestGroup(selectedGroup_);
    const auto group = selectedGroup_; const bool sameProfile = profilesCombo_->currentData().toString() == controller_->state().activeProfile;
    const auto object = nodeView_.value(group).toObject();
    const auto type = object.value("type").toString();
    const bool automatic = QStringList{"URLTest", "Fallback"}.contains(type);
    model_.setTestContext(controller_->groupTestUrl(group)); model_.setGroup(sameProfile ? nodeView_ : QJsonObject{}, group);
    model_.setCurrent(controller_->state().unconfirmedGroups.contains(group)?QString():object.value("now").toString());
    controller_->setHomeProbeGroup(sameProfile?group:QString());
    for (const auto& name:model_.names()) { const auto result=controller_->trayNodeDelay(name,group); if (result.value("cached").toBool()) model_.setDelay(name,result.value("delay").toInt(-1),result.value("error").toString(),QDateTime::fromString(result.value("measured_at").toString(),Qt::ISODateWithMs)); }
    if (nodeRegion_) {
        const QSignalBlocker a(nodeRegion_),b(nodeProtocol_); const auto oldRegion=nodeRegion_->currentData().toString(),oldProtocol=nodeProtocol_->currentData().toString(); QSet<QString> regions,protocols; for (const auto& name:model_.names()) { const auto code=NodePresentation::location(name).code; if (!code.isEmpty()) regions.insert(code); protocols.insert(nodeView_.value(name).toObject().value("type").toString()); }
        auto regionList=regions.values(),protocolList=protocols.values(); regionList.sort(); protocolList.sort();
        const auto matches=[](QComboBox* combo,const QStringList& values) {
            if (combo->count()!=values.size()+1) return false;
            for (int i=0;i<values.size();++i) if (combo->itemData(i+1).toString()!=values[i]) return false;
            return true;
        };
        QStringList droppedKeys;
        if (!matches(nodeRegion_,regionList)) {
            nodeRegion_->clear(); nodeRegion_->addItem(localized("ProxyNodes","All regions").render(),"");
            for (const auto& code:regionList) nodeRegion_->addItem(NodePresentation::icon(code),NodePresentation::location(code).label+" ("+code+")",code);
            const int index=nodeRegion_->findData(oldRegion);
            nodeRegion_->setCurrentIndex(qMax(0,index));
            if (!oldRegion.isEmpty() && index<0) droppedKeys.append("region:"+oldRegion);
        }
        if (!matches(nodeProtocol_,protocolList)) {
            nodeProtocol_->clear(); nodeProtocol_->addItem(localized("ProxyNodes","All protocols").render(),"");
            for (const auto& type:protocolList) nodeProtocol_->addItem(type,type);
            const int index=nodeProtocol_->findData(oldProtocol);
            nodeProtocol_->setCurrentIndex(qMax(0,index));
            if (!oldProtocol.isEmpty() && index<0) droppedKeys.append("protocol:"+oldProtocol);
        }
        if (auto* panel=findChild<QWidget*>("nodeFilterPopup")) {
            panel->setProperty("droppedNodeFilters",droppedKeys);
            if (!droppedKeys.isEmpty()) {
                QStringList labels;
                for (const auto& key:droppedKeys) labels.append(key.startsWith("region:")?localized("ProxyNodes","Region %1").arg(key.mid(7)).render():localized("ProxyNodes","Protocol %1").arg(key.mid(9)).render());
                static_cast<NodeFilterPopup*>(panel)->reportDroppedFilters(labels);
            }
        }
    }
    const auto observed=object.value("now").toString();
    nodeRows_->setGroupContext(group,controller_->state().unconfirmedGroups.contains(group)
        ?localized("ProxyNodes","Pending · last observed %1").arg(observed)
        :LocalizedText::literal(observed));
    for (const auto& source:controller_->profiles()) if (source.id==profilesCombo_->currentData().toString()) {
        const auto when=QDateTime::fromString(source.updated,Qt::ISODate).toLocalTime();
        nodeRows_->setSourceContext(source.name,(when.isValid()?when.toString("MM-dd HH:mm")+" · ":QString())+group); break;
    }
    nodeRows_->setGroupAutomatic(automatic);
    nodeRows_->setCurrent(controller_->state().unconfirmedGroups.contains(group)?QString():object.value("now").toString());
    applyNodeFilters();
    const bool fixed = !object.value("fixed").toString().isEmpty();
    if (auto* picker=findChild<QToolButton*>("browseGroup")) {
        UiText::set(picker,"text",group.isEmpty()?localized("ProxyNodes","Choose policy group"):LocalizedText::literal(QFontMetrics(picker->font()).elidedText(group,Qt::ElideRight,104)));
        UiText::set(picker,"toolTip",automatic ? (fixed ? localized("ProxyNodes","%1 · Fixed manually").arg(group) : localized("ProxyNodes","%1 · Automatic").arg(group)) : localized("ProxyNodes","%1 · Manual selection").arg(group));
    }
    const auto hint = group.isEmpty() ? localized("ProxyNodes","No nodes: import and activate a subscription, or check the core state.")
        : automatic ? localized("ProxyNodes","Automatic policy groups route by core rules; members cannot be switched manually%1").arg(fixed ? localized("ProxyNodes","; currently fixed manually") : LocalizedText{})
        : localized("ProxyNodes","Click a member to switch; automatic policy groups cannot be switched manually.");
    UiText::set(nodeGroupHint_,"text",hint);
    nodeGroupHint_->hide();
    UiText::set(nodeList_,"toolTip",hint); UiText::set(nodeCards_,"toolTip",hint);
    updateCurrentMember();
    updateNodeCount();
    updateActions(); updateHome();
}
void MainWindow::selectGroup(QString group, bool nested) {
    if (!nodeView_.value(group).toObject().value("all").isArray()) return;
    if (nested) {
        if (group == selectedGroup_ || groupHistory_.contains(group) || groupHistory_.size() >= 16) {
            const auto notice=localized("ProxyNodes","The policy group reference forms a cycle or is nested too deeply; did not enter"); UiText::set(message_,"text",notice); UiText::set(message_,"toolTip",notice); return;
        }
        groupHistory_.append(selectedGroup_);
    } else groupHistory_.clear();
    if (selectedGroup_ != group) search_->clear(); selectedGroup_ = group;
    updateProxies();
    const auto preferences=controller_->nodePreferences(profilesCombo_->currentData().toString()).value("groups").toObject().value(group).toObject(); if (preferences.contains("view")) setMemberView(preferences.value("view").toInt());
}
void MainWindow::enterSelectedGroup() {
    const auto name = selectedVisibleNode(); if (name.isEmpty()) return;
    if (!nodeView_.value(name).toObject().value("all").isArray()) return;
    if (!(memberView()==1?nodeCards_:nodeList_)->isEnabled()) return;
    selectGroup(name, true);
}
QString MainWindow::selectedVisibleNode() const {
    return memberView()==1 ? nodeCards_->currentIndex().data(Qt::UserRole).toString()
                           : nodeRows_->memberAt(nodeList_->currentIndex().row());
}
void MainWindow::updateCurrentMember() {
    const auto now = nodeView_.value(selectedGroup_).toObject().value("now").toString();
    const bool viewingActive = profilesCombo_->currentData().toString() == controller_->state().activeProfile;
    const bool confirmed=!controller_->state().unconfirmedGroups.contains(selectedGroup_);
    nodeRows_->setCurrent(viewingActive && confirmed ? now : QString());
    model_.setCurrent(viewingActive && confirmed ? now : QString());
    if (nodeGroupHint_) {
        const auto type = nodeView_.value(selectedGroup_).toObject().value("type").toString();
        const auto hint = type == "Selector" ? localized("ProxyNodes","Click a member to switch; automatic policy groups cannot be switched manually.")
            : (type == "URLTest" || type == "Fallback") ? localized("ProxyNodes","Automatic policy groups are routed by the core; members cannot be switched manually.") : LocalizedText{};
        UiText::set(nodeGroupHint_,"text",hint); nodeGroupHint_->hide();
    }
    if (auto* hint=findChild<QLabel*>("nodeActionHint"); hint&&hint->property("blocked").toBool()) {
        const auto blocked=nodeSwitchBlock(controller_->state()); setNodeActionHint(this,blocked,!blocked.render().isEmpty());
    }
}
void MainWindow::rebuildRecentMenu() {
    recentMenu_->clear(); const auto group = selectedGroup_; const auto members = nodeView_.value(group).toObject().value("all").toArray();
    for (const auto& profile : controller_->profiles()) if (profile.id == controller_->state().activeProfile) for (const auto& value : profile.recentSelections) {
        const auto pair = value.toObject(); const auto member = pair.value("member").toString(); if (pair.value("group").toString() != group || !members.contains(member)) continue;
        auto* action = recentMenu_->addAction(member); action->setCheckable(true); action->setChecked(!controller_->state().unconfirmedGroups.contains(group) && member == nodeView_.value(group).toObject().value("now").toString()); connect(action, &QAction::triggered, this, [this, group, member] { controller_->selectMember(group, member); });
    }
    if (recentMenu_->isEmpty()) UiText::action(recentMenu_,localized("ProxyNodes","No recent selections"))->setEnabled(false);
}
void MainWindow::selectNodeInHome(const QModelIndex& index) {
    if (!index.isValid()) return;
    const auto name=nodeRows_->memberAt(index.row()); if (nodeRows_->rowAutomatic(index.row())) { showNodeDetails(name); return; } commitMemberSelection(name);
}
void MainWindow::selectNodeInHomeFromCards(const QModelIndex& index) {
    if (!index.isValid()) return;
    const auto name=index.data(Qt::UserRole).toString(); if (nodeView_.value(selectedGroup_).toObject().value("type").toString()!="Selector") { showNodeDetails(name); return; } commitMemberSelection(name);
}
void MainWindow::commitMemberSelection(const QString& name) {
    if (name.isEmpty()) return;
    const auto& state = controller_->state();
    const auto group = nodeView_.value(selectedGroup_).toObject();
    if (group.value("type").toString() != "Selector") { updateActions(); return; }
    if (name == group.value("now").toString()) { updateActions(); return; }
    if (const auto blocked=nodeSwitchBlock(state); !blocked.render().isEmpty()) { setNodeActionHint(this,blocked,true); updateActions(); return; }
    if (!state.ready) {
        if (auto* hint=dynamic_cast<NodeSelectionHint*>(findChild<QLabel*>("nodeActionHint"))) hint->choose(selectedGroup_,name);
        return;
    }
    setNodeActionHint(this,LocalizedText{},false);
    controller_->selectMember(selectedGroup_, name);
}
void MainWindow::chooseSelectedNode() {
    const bool inCards = memberView() == 1;
    const auto index = inCards ? nodeCards_->currentIndex() : nodeList_->currentIndex();
    if (!index.isValid()) return;
    const auto name = inCards ? index.data(Qt::UserRole).toString() : nodeRows_->memberAt(index.row());
    if (name.isEmpty()) return;
    const auto type = nodeView_.value(selectedGroup_).toObject().value("type").toString();
    if (type != "Selector") { showNodeDetails(name); return; }
    commitMemberSelection(name);
}
void MainWindow::locateCurrentNode() {
    const auto now=nodeView_.value(selectedGroup_).toObject().value("now").toString(); if (now.isEmpty()) return;
    if (nodeRows_->rowOfMember(now)<0) {
        revealedNodeFilters_=nodeBookmark();
        if (auto* restore=findChild<QPushButton*>("restoreNodeFilters")) restore->show();
        search_->clear(); for (auto* box:{nodeRegion_,nodeProtocol_,nodeHealth_,nodeMaximum_}) box->setCurrentIndex(0); nodeFavoritesOnly_->setChecked(false); applyNodeFilters();
    }
    if (memberView()==1) {
        for (int row=0;row<filter_.rowCount();++row) if (filter_.index(row,0).data(Qt::UserRole).toString()==now) { const auto index=filter_.index(row,0); nodeCards_->setCurrentIndex(index); nodeCards_->scrollTo(index,QAbstractItemView::PositionAtCenter); nodeCards_->setFocus(); break; }
    } else {
        const auto row=nodeRows_->rowOfMember(now); if (row<0) return; const auto index=nodeRows_->indexForRow(row); nodeList_->setCurrentIndex(index); nodeList_->scrollTo(index,QAbstractItemView::PositionAtCenter); nodeList_->setFocus();
    }
}
void MainWindow::setMemberView(int mode) {
    const int index = mode == 1 ? 1 : 0;
    if (!nodeViews_ || nodeViews_->currentIndex() == index) return;
    const auto name=selectedVisibleNode();
    nodeViews_->setCurrentIndex(index); updateNodeCount();
    if (!name.isEmpty()) {
        const auto row = model_.names().indexOf(name);
        if (row>=0) {
            const auto source = filter_.mapFromSource(model_.index(row, 0));
            if (index == 1 && source.isValid()) { nodeCards_->setCurrentIndex(source); nodeCards_->scrollTo(source); }
            else if (index == 0) { const auto target=nodeRows_->indexForRow(nodeRows_->rowOfMember(name)); if (target.isValid()) { nodeList_->setCurrentIndex(target); nodeList_->scrollTo(target); } }
        }
    }
    updateActions();
}
}
