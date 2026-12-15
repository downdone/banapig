#include "diagnostics/StartupProbe.h"
#include "app/AppController.h"
#include "MainWindow.h"
#include "LinkHelpers.h"
#include "ElidedLabel.h"
#include "OverviewNodeSummary.h"
#include "HomeMetricsView.h"
#include "OverviewProjection.h"
#include "ProxySwitch.h"
#include "StatusSentence.h"
#include "UiIcons.h"
#include "UiText.h"
#include "UiTheme.h"
#include "ViewIds.h"
#include "common/TranslationScope.h"
#include "WindowUiFactories.h"
#include "ProfileEmptyView.h"
#include "WidgetStyle.h"
#include "WrapLayout.h"
#include <QtWidgets>
#include <QCoreApplication>
#include <algorithm>
#include <tuple>

namespace banapig {
using namespace WindowParts;
namespace {
bool hasTunnelSection(const AppController& controller) {
    // 有配置，或隧道正在运行/待清理/正在连接，才显示隧道段。
    // 注意：投影总会给出一个隧道链路（未配置时为 Unconfigured），不能只看指针非空。
    auto link = controller.tunnelLink();
    const bool busy = link && link->session != LinkSession::Unconfigured &&
                      link->session != LinkSession::Configured &&
                      link->session != LinkSession::Stopped;
    return !controller.wireGuardProfiles().isEmpty() || busy;
}
}

QWidget* MainWindow::homePage() {
    auto* page = new QWidget; auto* layout = new QVBoxLayout(page); layout->setContentsMargins(0, 0, 0, 0); layout->setSpacing(UiTheme::Spacing1);
    auto* workspace=new QWidget;
    workspace->setObjectName("connectionWorkspace");
    workspace->setSizePolicy(QSizePolicy::Preferred,QSizePolicy::Maximum);
    auto* sections=new QVBoxLayout(workspace);
    sections->setContentsMargins(0,0,0,0);
    sections->setSpacing(UiTheme::densitySpacing().sections);
    sections->setAlignment(Qt::AlignTop);
    layout->addWidget(workspace,0,Qt::AlignTop);
    const auto sectionLayout=[this,sections](QWidget* card) {
        auto* content=new QVBoxLayout(card);
        const auto adjust=[content] {
            const auto density=UiTheme::densitySpacing();
            const int verticalInset=qMax(UiTheme::Spacing1,density.cardPadding-UiTheme::SpacingLineTight);
            content->setContentsMargins(UiTheme::PanelInset,verticalInset,UiTheme::PanelInset,verticalInset);
            content->setSpacing(qMax(UiTheme::SpacingHairline,density.rowGap-UiTheme::SpacingLineTight));
        };
        connect(UiTheme::notifier(),&UiTheme::AppearanceNotifier::changed,card,adjust);
        adjust();
        sections->addWidget(card);
        return content;
    };
    auto* control=panel(); control->setObjectName("homeControlCard"); control->setSizePolicy(QSizePolicy::Preferred,QSizePolicy::Maximum);
    auto* summary=sectionLayout(control);
    auto* statusBar=new QWidget; statusBar->setObjectName("connectionRuntimeBar");
    auto* statusLine=new QHBoxLayout(statusBar);
    statusLine->setContentsMargins(0,0,0,0);
    statusLine->setSpacing(UiTheme::Spacing3);
    auto* controls=new QWidget; auto* runtime=new QVBoxLayout(controls);
    runtime->setContentsMargins(0,0,0,0);
    statusLine->addWidget(controls,1);
    summary->addWidget(statusBar);
    startupProbeMark("home_summary");
    auto* legacyTakeover=new QWidget; legacyTakeover->setObjectName("legacyTakeoverControls");
    auto* takeoverFields=new QVBoxLayout(legacyTakeover);
    takeoverFields->setContentsMargins(0,0,0,0);
    takeoverFields->setSpacing(0);
    summary->addWidget(legacyTakeover);

    // 每行只表达一个任务；固定同一行高，状态变化不推动后续内容。
    auto* currentRow = new QWidget; currentRow->setObjectName("homeControlRow"); currentRow->setProperty("first", true);
    currentRow->setFixedHeight(UiTheme::controlHeight()+2*UiTheme::controlInset());
    auto* currentLayout = new QHBoxLayout(currentRow); currentLayout->setContentsMargins(0, UiTheme::SpacingHairline, 0, UiTheme::SpacingHairline); currentLayout->setSpacing(UiTheme::Spacing2);
    auto* currentIcon=new QLabel; currentIcon->setPixmap(UiIcons::icon(UiIcons::Glyph::Rocket,UiTheme::Brand).pixmap(design::ShadowrocketStyle::icons.large,design::ShadowrocketStyle::icons.large)); currentIcon->setFixedSize(design::ShadowrocketStyle::icons.large,design::ShadowrocketStyle::icons.large); currentLayout->addWidget(currentIcon,0,Qt::AlignVCenter);
    auto* proxyTitle = new QLabel(currentRow);
    proxyTitle->setObjectName("homeControlTitle");
    UiText::set(proxyTitle,"text",localized("Home","System takeover"));
    homeCurrentNode_ = new ElidedLabel(currentRow);
    homeCurrentNode_->setObjectName("homeCurrentNode");
    homeCurrentNode_->setProperty("secondary", true);
    homeCurrentNode_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    homeTakeoverStatus_ = new ElidedLabel(currentRow);
    homeTakeoverStatus_->setTextFormat(Qt::PlainText); homeTakeoverStatus_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    homeTakeoverStatus_->setObjectName("homeTakeoverStatus");
    homeTakeoverStatus_->setProperty("secondary", true);
    connect(UiTheme::notifier(),&UiTheme::AppearanceNotifier::changed,currentIcon,[currentIcon] { currentIcon->setPixmap(UiIcons::icon(UiIcons::Glyph::Rocket,UiTheme::Brand).pixmap(design::ShadowrocketStyle::icons.large,design::ShadowrocketStyle::icons.large)); });
    currentLayout->addWidget(proxyTitle);
    currentLayout->addWidget(homeCurrentNode_, 1);
    currentLayout->addWidget(homeTakeoverStatus_);
    // 行尾开关就是代理总开关（ADR 0048 的 setProxyEnabled）；原来的「开启代理」按钮移入
    // 「更多运行信息」，两处同源同命令，只是首屏只留一个入口（原型 01/02）。
    proxyEnabled_ = new ProxySwitch(""); proxyEnabled_->setObjectName("systemProxy");
    UiText::set(proxyEnabled_,"accessibleName",localized("Home","System proxy takeover"));
    currentLayout->addWidget(proxyEnabled_, 0, Qt::AlignVCenter);
    takeoverFields->addWidget(currentRow);
    startupProbeMark("home_current_row");
    connect(proxyEnabled_,&QCheckBox::clicked,this,&MainWindow::requestProxyEnabled);

    homeRouteRow_=button(QString(),ButtonTier::Quiet);
    homeRouteRow_->setObjectName("homeRouteRow");
    homeRouteRow_->setLayoutDirection(Qt::RightToLeft);
    homeRouteRow_->setIcon(UiIcons::icon(UiIcons::Glyph::ChevronDown));
    // 每次打开从观察状态重建；菜单是临时对象，避免嵌套事件循环。
    connect(homeRouteRow_, &QPushButton::clicked, this, [this] {
        for (auto* old:homeRouteRow_->findChildren<QMenu*>("routeModeMenu")) { old->setObjectName({}); old->close(); }
        auto* menu=new QMenu(homeRouteRow_);
        menu->setObjectName("routeModeMenu");
        auto* choices=new QActionGroup(menu); choices->setExclusive(true);
        // 菜单每次打开重建，直接取当前语言；提交的仍是稳定模式代码。
        for (const auto& mode : QList<QPair<QString,QString>>{
                 {QCoreApplication::translate("Home","Rule mode · route by the configured rules"),"rule"},
                 {QCoreApplication::translate("Home","Global mode · send every request through the proxy"),"global"},
                 {QCoreApplication::translate("Home","Direct mode · do not proxy any request"),"direct"}}) {
            auto* action = menu->addAction(mode.first);
            action->setCheckable(true);
            action->setChecked(controller_->state().mode == mode.second);
            action->setProperty("mode", mode.second);
            choices->addAction(action);
            connect(action, &QAction::triggered, this, [this, mode] { controller_->setMode(mode.second); updateState(); });
        }
        connect(menu,&QMenu::aboutToHide,menu,&QObject::deleteLater);
        WidgetStyle::popupMenu(menu,homeRouteRow_->mapToGlobal(QPoint(homeRouteRow_->width(),homeRouteRow_->height())),true);
    });
    auto* firstSeparator=new QFrame; firstSeparator->setObjectName("homeControlSeparator"); firstSeparator->setFixedHeight(UiTheme::SpacingLineTight); takeoverFields->addWidget(firstSeparator);
    auto* routeLine=new QWidget; auto* routeRows=new QVBoxLayout(routeLine);
    routeRows->setContentsMargins(0,0,0,0);
    routeRows->setSpacing(UiTheme::Spacing1);
    auto* routeDivider=new QFrame;
    routeDivider->setObjectName("runtimeRouteDivider");
    routeDivider->setFixedHeight(UiTheme::SpacingLineTight);
    routeRows->addWidget(routeDivider);
    auto* routeLayout=new QHBoxLayout;
    routeRows->addLayout(routeLayout);
    routeLayout->setContentsMargins(0,0,0,0);
    routeLayout->setSpacing(UiTheme::Spacing3);
    routeLayout->addWidget(UiText::label(localized("Home","Proxy routing")));
    routeLayout->addStretch();
    routeLayout->addWidget(homeRouteRow_);
    summary->addWidget(routeLine);
    const auto updateSpacing=[sections,runtime,statusLine,routeRows,summary] {
        const auto density=UiTheme::densitySpacing();
        sections->setSpacing(density.sections);
        // Separators already occupy a layout cell on both sides of each row.
        const int gap=qMax(0,density.rowGap/2-UiTheme::SpacingLineTight);
        summary->setContentsMargins(UiTheme::PanelInset,2*gap,UiTheme::PanelInset,2*gap);
        summary->setSpacing(gap);
        runtime->setSpacing(gap);
        statusLine->setSpacing(density.toolbarGap);
        routeRows->setSpacing(gap);
    };
    connect(UiTheme::notifier(),&UiTheme::AppearanceNotifier::changed,workspace,updateSpacing);
    updateSpacing();
    startupProbeMark("home_route_row");
    startupProbeMark("home_tunnel_card");
    auto addLink=[runtime](const QString& key) {
        auto* row=new QWidget;
        row->setObjectName(key);
        auto* line=new QHBoxLayout(row);
        line->setContentsMargins(0,0,0,0);
        line->setSpacing(UiTheme::Spacing2);
        auto* action=button(QString(),ButtonTier::Quiet);
        line->addWidget(action);
        runtime->addWidget(row);
        return std::tuple{row,line,action};
    };
    auto [localRow,localLine,localAction]=addLink("mihomoHomeSection");
    auto [tunnelRow,tunnelLine,tunnelAction]=addLink("wireGuardHomeSection");
    auto* empty=new QWidget;
    empty->setObjectName("prototypeHomeEmpty");
    auto* import=populateProfileEmptyView(empty,"homeSetupAction");
    import->setMenu(createProfileImportMenu(import,true));
    layout->addWidget(empty,1);
    // 状态单独一行：位于行下方，不参与行布局，也不推高行高。
    auto* localStatusLabel=new ElidedLabel;
    localStatusLabel->setObjectName("localProxyStatus");
    localStatusLabel->setProperty("secondary",true);
    localStatusLabel->setContentsMargins(UiTheme::Spacing2+design::ShadowrocketStyle::icons.large,0,0,0);
    summary->addWidget(localStatusLabel);
    const auto addIssue=[summary](const QString& key) {
        auto* issue=new QLabel;
        issue->setObjectName(key);
        issue->setTextFormat(Qt::PlainText);
        issue->setWordWrap(true);
        issue->setProperty("cardState",true);
        issue->setProperty("tone","error");
        summary->addWidget(issue);
        return issue;
    };
    auto* proxyIssue=addIssue("connectionProxyIssue");
    auto* tunnelIssue=addIssue("connectionTunnelIssue");
    tunnelAction->setObjectName("wireGuardHomeToggle");
    localAction->setObjectName("mihomoLocalHomeToggle");
    auto* localToggle=new ProxySwitch("");
    localToggle->setObjectName("proxyWorkspaceToggle");
    localLine->addWidget(localToggle);
    startupProbeMark("home_local_toggle");
    auto* tunnelToggle=new ProxySwitch("");
    tunnelToggle->setObjectName("connectionTunnelToggle");
    UiText::set(tunnelToggle,"accessibleName",localized("Home","WireGuard split tunnel"));
    auto* linkTitle=new QLabel;
    auto* tunnelTitle=new QLabel;
    auto* tunnelProfileName=new ElidedLabel;
    tunnelProfileName->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);
    localLine->insertWidget(0,linkTitle);
    auto* current=new OverviewNodeSummary(controller_,localRow);
    localLine->insertWidget(1,current,1);
    auto* nodeName=current->findChild<QLabel*>("overviewCurrentNodeName");
    nodeName->setProperty("locateMember",true);
    nodeName->setCursor(Qt::PointingHandCursor);
    nodeName->installEventFilter(this);
    tunnelLine->insertWidget(0,tunnelTitle);
    tunnelLine->insertWidget(1,tunnelProfileName,1);
    auto* linkDivider=new QFrame;
    linkDivider->setObjectName("runtimeRouteDivider");
    linkDivider->setFixedHeight(UiTheme::SpacingLineTight);
    runtime->insertWidget(1,linkDivider);
    tunnelLine->addWidget(tunnelToggle);
    auto* tunSettings=button(localized("Settings","Proxy TUN"),ButtonTier::Quiet);
    tunnelLine->insertWidget(tunnelLine->count()-1,tunSettings);
    connect(tunSettings,&QPushButton::clicked,this,[this] { openSettingsTask("tun"); });
    connect(tunnelAction,&QPushButton::clicked,tunnelRow,[this,tunnelAction] {
        if (!controller_->wireGuardProfiles().isEmpty()&&controller_->selectedWireGuardProfile().isEmpty()
            && !controller_->tunnelDetail().active && !controller_->tunnelDetail().cleanupPending
            && !controller_->tunnelDetail().serviceIssue) {
            navigate(Route{ViewIds::TunnelProfiles});
            return;
        }
        invokeTunnelAction(tunnelAction);
    });
    connect(tunnelToggle,&QCheckBox::clicked,tunnelAction,[this,tunnelToggle,tunnelAction] {
        tunnelToggle->setChecked(controller_->tunnelDetail().active);
        tunnelAction->click();
    });
    connect(localToggle,&QCheckBox::clicked,localAction,[this,localToggle,localAction] {
        const auto& state=controller_->state();
        localToggle->setChecked(state.proxy==ProxyState::Owned || state.tunObserved);
        localAction->click();
    });
    connect(localAction,&QPushButton::clicked,localRow,[this] {
        if (controller_->profiles().isEmpty()) { addUrl(); return; }
        if (controller_->state().activeProfile.isEmpty()) { openProfileSetup(); return; }
        requestProxyEnabled(controller_->state().proxy!=ProxyState::Owned && !controller_->state().tunObserved);
    });
    const auto updateLinks=[this,workspace,tunnelAction,localStatusLabel,localAction,localToggle,tunnelToggle,tunSettings,proxyIssue,tunnelIssue,empty,import,localRow,tunnelRow,linkDivider,routeLine,linkTitle,tunnelTitle,tunnelProfileName] {
        // 隧道状态取自投影：语义字段只有一处提取（AppControllerLinkState.cpp）。
        const auto link=controller_->tunnelLink();
        const bool on=link&&link->session==LinkSession::Running;
        const bool cleanup=link&&link->session==LinkSession::CleanupPending;
        const auto phase=link?link->detail:QString();
        const auto block=link?link->blockedReason:QString();
        const auto& state=controller_->state();
        const auto& profiles=controller_->wireGuardProfiles();
        const auto active=std::find_if(profiles.cbegin(),profiles.cend(),[&](const auto& profile) {
            return link && profile.id==link->profileId;
        });
        const bool serviceIssue=link&&link->serviceIssue;
        const auto seen=controller_->tunnelDetail();
        const auto chosen=on||cleanup||!phase.isEmpty()?seen.profileId:controller_->selectedWireGuardProfile();
        const auto selected=std::find_if(profiles.cbegin(),profiles.cend(),[&](const auto& profile) { return profile.id==chosen; });
        const auto tunnelStatus=overviewTunnelStatus(seen);
        const bool usesTun=state.tunObserved || (state.proxy!=ProxyState::Owned&&controller_->settings().tunEnabled);
        const auto proxyName=usesTun?localized("Settings","Proxy TUN"):localized("Home","System proxy");
        const bool proxyOn=state.proxy==ProxyState::Owned||state.tunObserved;
        const bool noProxy=controller_->profiles().isEmpty()&&state.activeProfile.isEmpty()&&!proxyOn;
        const bool commonImport=noProxy&&!hasTunnelSection(*controller_)&&!cleanup&&!serviceIssue&&phase.isEmpty();
        workspace->setVisible(!commonImport);
        empty->setVisible(commonImport);
        localRow->setVisible(!commonImport);
        tunnelRow->setVisible(!commonImport);
        import->setEnabled(!state.busy&&!state.readOnly&&!state.exiting);
        const bool tunBlocks=(!on&&!block.isEmpty()&&(state.tunObserved||controller_->settings().tunEnabled));
        tunSettings->setVisible(tunBlocks&&!commonImport);
        UiText::set(tunnelAction,"text",on?localized("Home","Disconnect"):cleanup?localized("Home","Retry cleanup")
            :serviceIssue?localized("Home","Permission service…"):profiles.isEmpty()?localized("Home","Import tunnel")
            :active!=profiles.cend()&&tunnelNeedsReview(*active)?localized("Home","Review profile"):localized("Home","Connect"));
        tunnelAction->setEnabled(!state.busy&&!state.exiting&&phase.isEmpty()&&
            (on||cleanup||serviceIssue||(!state.readOnly&&block.isEmpty())));
        if (!profiles.isEmpty()&&chosen.isEmpty()&&!cleanup&&!serviceIssue)
            UiText::set(tunnelAction,"text",localized("ProfileSetup","Select profile"));
        const bool tunnelFailed=tunnelStatus.state=="error"&&!cleanup&&!serviceIssue;
        if (tunnelFailed&&selected!=profiles.cend()&&!tunnelNeedsReview(*selected))
            UiText::set(tunnelAction,"text",localized("Home","Retry"));
        const bool simpleToggle=!cleanup&&(seen.active||(!serviceIssue&&!tunnelFailed&&selected!=profiles.cend()&&!tunnelNeedsReview(*selected)));
        const auto tunnelName=localized("Overview","Split tunnel");
        tunnelProfileName->setText(selected==profiles.cend()?QString():selected->name);
        UiText::set(tunnelTitle,"text",phase.isEmpty()?tunnelName:localized("Home","%1 · %2").arg(tunnelName).arg(LocalizedText::literal(tunnelStatus.text)));
        UiText::set(tunnelToggle,"accessibleDescription",LocalizedText::literal(tunnelStatus.text));
        tunnelToggle->setVisible(!commonImport&&simpleToggle);
        tunnelToggle->setChecked(seen.active);
        tunnelToggle->setEnabled(tunnelAction->isEnabled());
        tunnelToggle->setToolTip(block);
        applyButtonTier(tunnelAction, on || serviceIssue ? ButtonTier::Secondary : ButtonTier::Primary);
        tunnelAction->setVisible(!commonImport&&!simpleToggle);
        const bool starting=state.core==CoreState::Starting||(state.core==CoreState::Running&&!state.ready);
        const bool stopping=state.core==CoreState::Stopping;
        const bool failed=state.core==CoreState::Failed;
        const bool requiresTun=controller_->settings().tunEnabled;
        const auto localStatus=starting?localized("Home","Starting"):stopping?localized("Home","Stopping"):
            state.tunObserved?localized("Home","TUN is taking over"):state.ready?localized("Home","Running"):
            failed?localized("Home","Failed to start or run"):requiresTun?localized("Home","Starts through system takeover")
            :localized("Home","Not started");
        // 状态单独一行：只显示一行文本，开关/启动/停止过程中行高不变。
        const auto links = controller_->linkStates();
        const auto* proxyLink = findLink(links, LinkKind::Proxy);
        // 一条格式串承载状态与监听事实；监听文字归 Status，语言事件后按当前语言重建本行。
        const auto listener=LocalizedText::literal(listenerText(proxyLink));
        const auto proxyAlert=failed?overviewProxyAlert(proxyLink):OverviewAlert{};
        const auto tunnelAlert=overviewTunnelAlert(link?&*link:nullptr,seen);
        proxyIssue->setText(proxyName.render()+" · "+proxyAlert.reason);
        proxyIssue->setVisible(!proxyAlert.reason.isEmpty());
        const auto tunnelIssueText=tunBlocks?block:tunnelStatus.state=="error"?tunnelAlert.reason:QString();
        tunnelIssue->setText(tunnelName.render()+" · "+tunnelIssueText);
        tunnelIssue->setVisible(!tunnelIssueText.isEmpty());
        const auto localDetails=proxyLink&&proxyLink->owns(OwnsLocalPort)
            ?localized("Home","%1 · %2 · 127.0.0.1:%3").arg(localStatus).arg(listener).arg(proxyLink->listenerPort)
            :localized("Home","%1 · %2").arg(localStatus).arg(listener);
        UiText::set(localStatusLabel,"text",localDetails);
        UiText::set(localStatusLabel,"toolTip",localDetails);
        UiText::set(localStatusLabel,"accessibleDescription",localDetails);
        localStatusLabel->hide();
        const auto actionText=failed&&proxyOn?localized("Home","Turn off proxy"):
            noProxy?localized("Home","Import proxy"):state.activeProfile.isEmpty()?
            profileSetupCopy(true).action:failed?localized("Home","Retry"):localized("Home","Turn on proxy");
        UiText::set(localAction,"text",actionText);
        const bool showProxyToggle=!commonImport&&!failed&&(!state.activeProfile.isEmpty()||proxyOn);
        applyButtonTier(localAction, failed && proxyOn ? ButtonTier::Secondary : ButtonTier::Primary);
        localAction->setVisible(!commonImport&&!showProxyToggle);
        localToggle->setVisible(showProxyToggle);
        linkDivider->setVisible(!commonImport);
        routeLine->setVisible(proxyOn);
        if (!proxyOn) for (auto* menu:homeRouteRow_->findChildren<QMenu*>("routeModeMenu")) menu->close();
        UiText::set(localToggle,"accessibleName",proxyName);
        UiText::set(linkTitle,"text",starting||stopping?localized("Home","%1 · %2").arg(proxyName).arg(localStatus):proxyName);
        localAction->setEnabled(!state.busy&&!state.exiting&&!state.readOnly&&!starting&&!stopping);
        localToggle->setChecked(state.proxy==ProxyState::Owned || state.tunObserved);
        localToggle->setEnabled(localAction->isEnabled());
        UiText::set(localToggle,"accessibleDescription",localDetails);
        UiText::set(localToggle,"toolTip",localDetails);
    };
    connect(controller_,&AppController::stateChanged,control,updateLinks);
    connect(controller_,&AppController::profilesChanged,control,updateLinks);
    connect(controller_,&AppController::proxiesChanged,control,updateLinks);
    connect(controller_,&AppController::trayDelaysChanged,control,updateLinks);
    connect(controller_,&AppController::wireGuardChanged,control,updateLinks);
    connect(this,&MainWindow::displayRouteChanged,control,updateLinks);
    updateLinks();
    startupProbeMark("home_update_links");
    startupProbeMark("home_control_done");
    startupProbeMark("home_tunnel_done");
    // 节点控件留在同一实例，切换链路时保留筛选、滚动位置与测速结果。
    homeNodeHost_=panel();
    homeNodeHost_->setObjectName("connectionNodesCard");
    auto* nodeLayout=sectionLayout(homeNodeHost_);
    nodeSection_=nodeSection();
    nodeLayout->addWidget(nodeSection_,1);
    auto* tunnelPanel=panel(); tunnelPanel->setObjectName("connectionTunnelSummary");
    auto* detailLayout=sectionLayout(tunnelPanel);
    auto* heading=new QHBoxLayout;
    heading->setSpacing(UiTheme::Spacing3);
    auto* tunnelHeading=UiText::label(localized("Home","Peers"));
    UiTheme::applyTextRole(tunnelHeading,UiTheme::TextRole::Section);
    heading->addWidget(tunnelHeading);
    auto* peerCount=new QLabel;
    peerCount->setProperty("secondary",true);
    UiTheme::applyTextRole(peerCount,UiTheme::TextRole::Caption);
    heading->addWidget(peerCount,1);
    auto* details=button(localized("Home","Tunnel details"),ButtonTier::Quiet);
    details->setObjectName("connectionTunnelDisclosure");
    details->setCheckable(true);
    details->setLayoutDirection(Qt::RightToLeft);
    heading->addWidget(details);
    detailLayout->addLayout(heading);
    auto* tunnelProfile=new ElidedLabel;
    tunnelProfile->setProperty("secondary",true);
    UiTheme::applyTextRole(tunnelProfile,UiTheme::TextRole::Caption);
    detailLayout->addWidget(tunnelProfile);
    auto* metadata=new QWidget;
    auto* metadataLayout=new QHBoxLayout(metadata);
    metadataLayout->setContentsMargins(0,0,0,0);
    metadataLayout->setSpacing(UiTheme::Spacing2);
    auto* routes=new QLabel;
    routes->setProperty("secondary",true);
    routes->setWordWrap(true);
    routes->setTextFormat(Qt::PlainText);
    routes->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);
    metadataLayout->addWidget(routes,1);
    auto* peers=button(localized("Home","Peer details"),ButtonTier::Quiet);
    metadataLayout->addWidget(peers);
    detailLayout->addWidget(metadata);
    const auto showMetadata=[details,metadata] (bool open) {
        details->setIcon(UiIcons::icon(open?UiIcons::Glyph::ChevronUp:UiIcons::Glyph::ChevronDown));
        metadata->setVisible(open);
    };
    connect(details,&QPushButton::toggled,metadata,showMetadata);
    showMetadata(false);
    auto* peerHost=new QWidget;
    peerHost->setObjectName("connectionPeerHost");
    peerHost->setSizePolicy(QSizePolicy::Preferred,QSizePolicy::Maximum);
    auto* peerLayout=new QVBoxLayout(peerHost);
    peerLayout->setContentsMargins(0,0,0,0);
    auto* noPeers=UiText::label(localized("Home","Waiting for peer data"));
    noPeers->setContentsMargins(UiTheme::Spacing2,UiTheme::Spacing2,UiTheme::Spacing2,UiTheme::Spacing2);
    peerLayout->addWidget(noPeers);
    detailLayout->addWidget(peerHost);
    connect(peers,&QPushButton::clicked,this,[this] { navigate(Route{ViewIds::TunnelPeers}); });
    auto* disconnected=UiText::label(localized("Home","Proxy and tunnel are off"));
    disconnected->setObjectName("connectionDisconnected");
    disconnected->setProperty("secondary",true);
    disconnected->setAlignment(Qt::AlignCenter);
    disconnected->setContentsMargins(0,UiTheme::Spacing2,0,UiTheme::Spacing2);
    summary->addWidget(disconnected);
    const auto refreshDetails=[this,tunnelPanel,routes,disconnected,tunnelProfile,noPeers,details,peerCount] {
        const auto& state=controller_->state();
        const auto detail=controller_->tunnelDetail();
        const bool proxyOn=state.proxy==ProxyState::Owned||state.tunObserved;
        const auto& profiles=controller_->wireGuardProfiles();
        const auto profile=std::find_if(profiles.cbegin(),profiles.cend(),[&](const auto& item) {
            return item.id==detail.profileId;
        });
        UiText::set(peerCount,"text",localized("Home","%1 peers").arg(detail.peers.size()));
        const auto networkCount=localized("Home","%1 split subnets").arg(detail.routes.size());
        UiText::set(tunnelProfile,"text",profile!=profiles.cend()
            ?localized("Home","%1 · %2").arg(LocalizedText::literal(profile->name)).arg(networkCount)
            :networkCount);
        if (!detail.active) details->setChecked(false);
        routes->setVisible(!detail.routes.isEmpty());
        routes->setText(QString("%1 · %2").arg(localized("MainWindowWireGuard","Split subnets").render(),detail.routes.join(", ")));
        noPeers->setVisible(detail.peers.isEmpty());
        // Both lists retain their selection and scroll state when runtime changes.
        const bool browse=!detail.active&&!state.activeProfile.isEmpty()&&
            ((state.ready&&!controller_->proxies().isEmpty())||
             (controller_->nodeDirectory().available&&controller_->nodeDirectory().profileId==state.activeProfile));
        homeNodeHost_->setVisible(proxyOn||browse);
        tunnelPanel->setVisible(detail.active);
        const bool bothOn=proxyOn&&detail.active;
        nodeViews_->setProperty("sharesConnectionPage",bothOn);
        updateNodeCount();
        const bool showOff=!proxyOn&&!detail.active&&(!state.activeProfile.isEmpty()||hasTunnelSection(*controller_));
        disconnected->setVisible(showOff&&!browse);
    };
    connect(controller_,&AppController::stateChanged,tunnelPanel,refreshDetails);
    connect(controller_,&AppController::profilesChanged,tunnelPanel,refreshDetails);
    connect(controller_,&AppController::proxiesChanged,tunnelPanel,refreshDetails);
    connect(controller_,&AppController::wireGuardChanged,tunnelPanel,refreshDetails);
    connect(this,&MainWindow::displayRouteChanged,tunnelPanel,refreshDetails);
    startupProbeMark("home_node_host");
    connect(nodeSection_->findChild<QAction*>("systemTakeoverInMenu"),&QAction::triggered,this,&MainWindow::requestProxyEnabled);

    auto* scroll=new QScrollArea; scroll->setObjectName("homeScroll"); homeScroll_=scroll; scroll->setWidgetResizable(true); scroll->setFrameShape(QFrame::NoFrame); scroll->setWidget(page); auto* surface=new QWidget;
    auto* outer=new QVBoxLayout(surface); outer->setContentsMargins(0,0,0,0); outer->addWidget(scroll);
    // 语言事件只按同一观测事实重绘既有文字：不重建控件、不重测、不改请求代次或出口快照。
    auto* homeLanguage=new TranslationScope(surface);
    homeLanguage->bind(surface,[this,updateLinks,refreshDetails]{updateLinks();updateHome();refreshDetails();});
    refreshDetails();
    return surface;
}

void MainWindow::updateHomeOutbound(bool capture) {
    const auto& state=controller_->state(); const auto* diagnostics=controller_->outboundDiagnostics();
    if (!isVisible()||state.exiting||homeOutboundGeneration_!=state.generation||homeOutboundReady_!=state.ready||(homeOutboundSnapshot_.value("route")=="core"&&!state.ready)||diagnostics->busy()) homeOutboundSnapshot_={};
    homeOutboundGeneration_=state.generation; homeOutboundReady_=state.ready;
    const auto& result=diagnostics->result(); const auto route=result.value("route").toString();
    if (capture&&isVisible()&&!state.busy&&!state.exiting&&!diagnostics->busy()&&result.value("kind")!="services"&&result.contains("ip")&&(route=="direct"||(route=="core"&&state.ready))) {
        homeOutboundSnapshot_={}; for (const auto* key:{"ip","country","region","asn","route","mode","measured_utc"}) if (result.value(key).isString()&&!result.value(key).toString().isEmpty()) homeOutboundSnapshot_[key]=result.value(key).toString().left(128);
    }
    // 快照保持结构化：语言事件只重绘这份快照，不重发诊断，也不改请求代次。
    LocalizedText text;
    LocalizedText tooltip=localized("Home","Does not query the public internet by itself; choose a transport path in outbound diagnostics and run an explicit check. Hiding the window or a change in the run context clears this summary.");
    bool hasText=false;
    if (!homeOutboundSnapshot_.isEmpty()) {
        const auto& value=homeOutboundSnapshot_;
        const auto time=QDateTime::fromString(value.value("measured_utc").toString(),Qt::ISODateWithMs).toLocalTime();
        const auto mode=value.value("mode").toString(),country=value.value("country").toString(),asn=value.value("asn").toString();
        // 路径/地区/ASN/时间是同一条格式串的参数；缺省值也是可重译源，不在调用点拼中文标点。
        const auto path=value.value("route")=="core"
            ?localized("Home","Via core · %1 mode").arg(mode.isEmpty()?localized("Home","unknown"):LocalizedText::literal(mode))
            :localized("Home","Direct connection");
        text=localized("Home","Last exit: %1 · %2 · %3 · %4 · %5")
            .arg(LocalizedText::literal(value.value("ip").toString()))
            .arg(country.isEmpty()?localized("Home","unknown region"):LocalizedText::literal(country))
            .arg(asn.isEmpty()?localized("Home","unknown ASN"):LocalizedText::literal(asn))
            .arg(path)
            .arg(time.isValid()?LocalizedText::literal(time.toString("HH:mm:ss")):localized("Home","unknown time"));
        const auto region=value.value("region").toString();
        tooltip=localized("Home","%1\nRegion: %2\nSampled: %3\nThe last check captured while this window was open; a core route shows the mode and rules in effect at that time, not a guaranteed leaf exit.")
            .arg(text)
            .arg(region.isEmpty()?localized("Home","unknown"):LocalizedText::literal(region))
            .arg(time.isValid()?LocalizedText::literal(time.toString("yyyy-MM-dd HH:mm:ss t")):localized("Home","unknown"));
        hasText=true;
    } else if (diagnostics->busy()) {
        text=localized("Home","Diagnostics running · no exit snapshot yet"); hasText=true;
    }
    // W3：出口摘要原属数据页流量面板；该页退役后由 Total 总览（W4）接管，这里只保留快照状态，不建控件。
    if (!homeOutboundSummary_) return;
    UiText::set(homeOutboundSummary_,"text",text);
    UiText::set(homeOutboundSummary_,"toolTip",tooltip);
    homeOutboundSummary_->setVisible(hasText&&route_.area!=WorkspaceArea::Tunnel);
}

void MainWindow::updateHome() {
    const auto& current=controller_->state();
    const bool hasActive=!current.activeProfile.isEmpty();
    const bool scoped=route_.area==WorkspaceArea::Proxy;
    // 2026-11-30：节点信息回到运行页，节点区固定挂在运行页内（不再有独立节点页可接管）。
    // 旧 Home@Nodes 键仍按运行页处理，正文可见性由观测状态驱动。
    if (route_.view==ViewIds::Home && nodeSection_->parentWidget()!=homeNodeHost_)
        homeNodeHost_->layout()->addWidget(nodeSection_);
    nodeSection_->setVisible(hasActive);
    if (route_.view==ViewIds::Home)
        findChild<QWidget*>("legacyTakeoverControls")->setVisible(!scoped);
    findChild<QWidget*>("homeControlCard")->setVisible(true);
    const auto node = controller_->homeNode();
    homeCurrentNode_->setText(current.ready && !node.isEmpty() ? node : QString());
    const auto takeover = takeoverText(statusFacts(current, controller_->settings(), {}));
    homeTakeoverStatus_->setText(takeover);
    proxyEnabled_->setAccessibleDescription(takeover);
    if (auto* action=nodeSection_->findChild<QAction*>("systemTakeoverInMenu")) {
        action->setVisible(scoped);
        UiText::set(action,"text",localized("Home","System proxy"));
        action->setChecked(proxyEnabled_->isChecked());
        action->setEnabled(proxyEnabled_->isEnabled());
        // Same takeover hint source as the proxy control; never reverse-read its tooltip.
        UiText::set(action,"toolTip",localized("Home","%1\n%2")
            .arg(LocalizedText::literal(takeover)).arg(proxyTakeoverHint(tunnelBlocksProxyTakeover(*controller_))));
    }
    if (auto* tool=nodeSection_->findChild<QToolButton*>("nodeToolsButton")) {
        UiText::set(tool,"accessibleName",scoped?localized("Home","More proxy actions"):localized("Home","More node actions"));
        tool->setToolTip(tool->accessibleName());
    }
    UiText::set(homeRouteRow_,"text",current.mode.isEmpty()?localized("Home","Mode not confirmed yet"):
        current.mode=="global"?localized("Home","Global mode"):current.mode=="direct"?localized("Home","Direct mode")
        :localized("Home","Rule mode"));
    UiText::set(homeRouteRow_,"toolTip",current.mode.isEmpty()?localized("Home","Last observed: %1").arg(current.lastObservedMode)
        :localized("Home","Controls how proxy requests are routed"));
    homeRouteRow_->setEnabled(hasActive && current.ready && !current.busy && !current.exiting && !current.readOnly);
    
}

}
