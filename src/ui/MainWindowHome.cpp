#include "diagnostics/StartupProbe.h"
#include "app/AppController.h"
#include "MainWindow.h"
#include "LinkHelpers.h"
#include "DashboardCardButton.h"
#include "ElidedLabel.h"
#include "HomeMetricsView.h"
#include "NodePresentation.h"
#include "ProxySwitch.h"
#include "StatusSentence.h"
#include "UiIcons.h"
#include "UiText.h"
#include "UiTheme.h"
#include "ViewIds.h"
#include "common/TranslationScope.h"
#include "WindowUiFactories.h"
#include "WidgetStyle.h"
#include <QtWidgets>
#include <QCoreApplication>
#include <algorithm>
#include <tuple>

namespace banapig {
using namespace WindowParts;
namespace {
void syncHomeChoices(QComboBox* combo, const QJsonArray& choices) {
    if (combo->property("choiceIdentities").toJsonArray()==choices) return;
    combo->setProperty("choiceIdentities",choices);
    combo->clear();
    for (const auto& entry:choices) {
        const auto pair=entry.toArray(); const auto name=pair[0].toString(),key=pair[1].toString();
        if (key.isEmpty()) combo->addItem(name,name);
        else combo->addItem(NodePresentation::icon(name,key=="group"),name,name);
    }
}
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
    auto* page = new QWidget; auto* layout = new QVBoxLayout(page); layout->setContentsMargins(0, 0, 0, 0); layout->setSpacing(4);
    // 控制区（H1 / ADR 0048）：一张卡片、三行——当前代理 / 路由方式 / 连通性。
    // 行尾动作即主控件，标题行不再单独占位（原型 01）。
    auto* control = panel(); control->setObjectName("homeControlCard");
    auto* summary = new QVBoxLayout(control); summary->setContentsMargins(12, 0, 12, 0); summary->setSpacing(0);
    summary->setVerticalSizeConstraint(QLayout::SetFixedSize);
    proxyRunFields_=new QWidget;
    auto* fields=new QVBoxLayout(proxyRunFields_);
    fields->setContentsMargins(0,0,0,0);
    fields->setSpacing(0);
    summary->addWidget(proxyRunFields_);
    startupProbeMark("home_summary");
    auto* legacyTakeover=new QWidget;
    legacyTakeover->setObjectName("legacyTakeoverControls");
    auto* takeoverFields=new QVBoxLayout(legacyTakeover);
    takeoverFields->setContentsMargins(0,0,0,0);
    takeoverFields->setSpacing(0);
    fields->addWidget(legacyTakeover);

    // 每行只表达一个任务；固定同一行高，状态变化不推动后续内容。
    auto* currentRow = new QWidget; currentRow->setObjectName("homeControlRow"); currentRow->setProperty("first", true); currentRow->setFixedHeight(UiTheme::RowHeight);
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
    const auto toggleTakeover=[this](bool enabled) {
        const auto& state = controller_->state();
        // 这个开关是代理总开关：打开时若内核未运行，setProxyEnabled 内部会先启动内核（ADR 0048）。
        if (enabled && state.activeProfile.isEmpty()) { proxyEnabled_->setChecked(false); openProfileSetup(); return; }
        requestProxyEnabled(enabled);
    };
    connect(proxyEnabled_,&QCheckBox::clicked,this,toggleTakeover);

    // ② 路由方式：整行可点，行下方弹出浮层菜单（原型 03）；当前项带勾。
    homeRouteRow_ = new DashboardCardButton; homeRouteRow_->setObjectName("homeRouteRow"); homeRouteRow_->setProperty("controlRow", true); homeRouteRow_->setFixedHeight(UiTheme::RowHeight);
    auto* routeLayout = new QHBoxLayout(homeRouteRow_); routeLayout->setContentsMargins(0, UiTheme::SpacingHairline, 0, UiTheme::SpacingHairline); routeLayout->setSpacing(UiTheme::Spacing2);
    auto* routeIcon=new QLabel; routeIcon->setFixedSize(design::ShadowrocketStyle::icons.large,design::ShadowrocketStyle::icons.large); routeIcon->setPixmap(UiIcons::icon(UiIcons::Glyph::Route,UiTheme::Brand).pixmap(design::ShadowrocketStyle::icons.large,design::ShadowrocketStyle::icons.large)); routeLayout->addWidget(routeIcon);
    auto* routeTitle = new QLabel; routeTitle->setObjectName("homeControlTitle"); routeTitle->setTextFormat(Qt::PlainText);
    UiText::set(routeTitle,"text",localized("Home","Proxy routing"));
    connect(UiTheme::notifier(),&UiTheme::AppearanceNotifier::changed,routeIcon,[routeIcon] { routeIcon->setPixmap(UiIcons::icon(UiIcons::Glyph::Route,UiTheme::Brand).pixmap(design::ShadowrocketStyle::icons.large,design::ShadowrocketStyle::icons.large)); });
    UiText::set(homeRouteRow_,"toolTip",localized("Home","Controls how proxy requests are routed"));
    routeLayout->addWidget(routeTitle, 1, Qt::AlignVCenter);
    homeRouteValue_ = new ElidedLabel; homeRouteValue_->setObjectName("homeControlValue"); homeRouteValue_->setTextFormat(Qt::PlainText); homeRouteValue_->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Preferred); routeLayout->addWidget(homeRouteValue_, 0, Qt::AlignVCenter);
    auto* routeChevron = new QLabel("›"); routeChevron->setObjectName("homeControlChevron"); routeChevron->setTextFormat(Qt::PlainText); routeLayout->addWidget(routeChevron, 0, Qt::AlignVCenter);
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
    fields->addWidget(homeRouteRow_);
    startupProbeMark("home_route_row");
    auto* secondSeparator=new QFrame; secondSeparator->setObjectName("homeControlSeparator"); secondSeparator->setFixedHeight(UiTheme::SpacingLineTight); fields->addWidget(secondSeparator);

    // ③ 连通性测试：只读测当前浏览策略组的所有可测成员。
    auto* connectivityRow = new QWidget; connectivityRow->setObjectName("homeControlRow"); connectivityRow->setFixedHeight(UiTheme::RowHeight);
    auto* connectivityLayout = new QHBoxLayout(connectivityRow); connectivityLayout->setContentsMargins(0, UiTheme::SpacingHairline, 0, UiTheme::SpacingHairline); connectivityLayout->setSpacing(UiTheme::Spacing2);
    auto* probeIcon=new QLabel; probeIcon->setFixedSize(design::ShadowrocketStyle::icons.large,design::ShadowrocketStyle::icons.large); probeIcon->setPixmap(UiIcons::icon(UiIcons::Glyph::Gauge,UiTheme::Brand).pixmap(design::ShadowrocketStyle::icons.large,design::ShadowrocketStyle::icons.large)); connectivityLayout->addWidget(probeIcon);
    connect(UiTheme::notifier(),&UiTheme::AppearanceNotifier::changed,probeIcon,[probeIcon] { probeIcon->setPixmap(UiIcons::icon(UiIcons::Glyph::Gauge,UiTheme::Brand).pixmap(design::ShadowrocketStyle::icons.large,design::ShadowrocketStyle::icons.large)); });
    auto* connectivityLabel = new QLabel; connectivityLabel->setObjectName("homeControlTitle"); connectivityLabel->setTextFormat(Qt::PlainText);
    UiText::set(connectivityLabel,"text",localized("Home","Node connectivity"));
    connectivityLayout->addWidget(connectivityLabel, 1, Qt::AlignVCenter);
    startupProbeMark("home_connectivity");
    // 该按钮只显示图标，updateHome 会清空文字；不绑定 text，免得语言事件把图标按钮变回文字按钮。
    homeConnectivityButton_ = WindowParts::button(QString(), WindowParts::ButtonTier::Quiet); homeConnectivityButton_->setObjectName("homeConnectivityTest"); homeConnectivityButton_->setAutoDefault(false); connectivityLayout->addWidget(homeConnectivityButton_, 0, Qt::AlignVCenter);
    connect(homeConnectivityButton_, &QPushButton::clicked, this, [this] {
        if (controller_->homeGroupTestStatus().value("running").toBool()) controller_->cancelHomeGroupTests();
        else controller_->startHomeGroupTests(selectedGroup_);
        updateHome();
    });
    connect(controller_, &AppController::homeGroupTestsChanged, this, &MainWindow::updateHome);
    // RowHeight 是视觉下限；开关和图标按钮含内边距后可能更高。
    // 按三个实际控件的上界统一行高，避免 Qt 单独撑开首行。
    const auto syncControlRowHeight=[this,currentRow,connectivityRow,proxyTitle] {
        startupProbeMark("rowh_before");
        // 行高由 token 决定：按钮最小命中区 32 + 上下内边距 2 = 36，保持原有密度不再随控件 sizeHint 漂移。
        const int height=std::max(UiTheme::RowHeight,UiTheme::MinimumTarget+4);
        startupProbeMark("rowh_after");
        currentRow->setFixedHeight(height);
        homeRouteRow_->setFixedHeight(height);
        connectivityRow->setFixedHeight(height);
    };
    // 诊断开关：跳过首次文本度量（行高沿用 token），用于量化其成本。
    if (qEnvironmentVariableIntValue("BANAPIG_STAGE_SKIP_ROW_HINT") == 0) syncControlRowHeight();
    connect(UiTheme::notifier(),&UiTheme::AppearanceNotifier::changed,currentRow,syncControlRowHeight);
    fields->addWidget(connectivityRow);
    auto* tunnelCard=panel();
    startupProbeMark("home_tunnel_card");
    legacyTunnelHome_=tunnelCard;
    tunnelCard->setSizePolicy(QSizePolicy::Preferred,QSizePolicy::Maximum);
    auto* tunnelLayout=new QVBoxLayout(tunnelCard);
    tunnelLayout->setContentsMargins(12,0,12,0);
    tunnelLayout->setSpacing(0);
    // 行内只放图标 + 标题 + 动作；状态单独一行管理，开关/启动过程中不改变行高。
    const int linkRowHeight=std::max(UiTheme::RowHeight,UiTheme::MinimumTarget+4);
    auto addLink=[this,linkRowHeight](LocalizedText name,UiIcons::Glyph glyph,const QString& key) {
        auto* row=new QWidget;
        row->setObjectName(key);
        row->setFixedHeight(linkRowHeight);
        auto* line=new QHBoxLayout(row);
        line->setContentsMargins(0,0,0,0);
        line->setSpacing(UiTheme::Spacing2);
        auto* icon=new QLabel;
        icon->setFixedSize(design::ShadowrocketStyle::icons.large,design::ShadowrocketStyle::icons.large);
        const auto updateIcon=[icon,glyph] { icon->setPixmap(UiIcons::icon(glyph,UiTheme::Brand).pixmap(design::ShadowrocketStyle::icons.large,design::ShadowrocketStyle::icons.large)); };
        updateIcon();
        connect(UiTheme::notifier(),&UiTheme::AppearanceNotifier::changed,icon,updateIcon);
        line->addWidget(icon);
        auto* title=new QLabel;
        title->setObjectName("homeControlTitle");
        UiText::set(title,"text",name);
        line->addWidget(title,1);
        auto* action = WindowParts::button(QString());
        UiText::set(action,"accessibleName",localized("Home","Empty-state action"));
        action->setProperty("engineAction",true);
        action->setAutoDefault(false);
        line->addWidget(action);
        return std::tuple{row,title,line,action};
    };
    auto [localRow,localTitle,localLine,localAction]=addLink(localized("Home","Local proxy"),UiIcons::Glyph::Globe,"mihomoHomeSection");
    auto [tunnelRow,tunnelTitle,tunnelLine,tunnelAction]=addLink(localized("Home","WireGuard split tunnel"),UiIcons::Glyph::Link,"wireGuardHomeSection");
    Q_UNUSED(tunnelLine);
    localRow->setSizePolicy(QSizePolicy::Preferred,QSizePolicy::Fixed);
    Q_UNUSED(tunnelTitle); Q_UNUSED(localTitle);
    // 状态单独一行：位于行下方，不参与行布局，也不推高行高。
    auto* localStatusLabel=new ElidedLabel;
    localStatusLabel->setObjectName("localProxyStatus");
    localStatusLabel->setProperty("secondary",true);
    localStatusLabel->setContentsMargins(UiTheme::Spacing2+design::ShadowrocketStyle::icons.large,0,0,0);
    localProxyHome_=localRow;
    auto* localSeparator=new QFrame;
    localProxyDivider_=localSeparator;
    localSeparator->setObjectName("homeControlSeparator");
    localSeparator->setFixedHeight(UiTheme::SpacingLineTight);
    summary->insertWidget(0,localRow);
    summary->insertWidget(1,localStatusLabel);
    summary->insertWidget(2,localSeparator);
    tunnelLayout->addWidget(tunnelRow);
    tunnelAction->setObjectName("wireGuardHomeToggle");
    localAction->setObjectName("mihomoLocalHomeToggle");
    auto* localToggle=new ProxySwitch("");
    localToggle->setObjectName("proxyWorkspaceToggle");
    UiText::set(localToggle,"accessibleName",localized("Home","Local proxy"));
    localLine->addWidget(localToggle);
    startupProbeMark("home_local_toggle");
    connect(tunnelAction,&QPushButton::clicked,tunnelCard,[this,tunnelAction] { invokeTunnelAction(tunnelAction); });
    connect(localToggle,&QCheckBox::clicked,localAction,[this,localToggle,localAction] {
        const auto& state=controller_->state();
        localToggle->setChecked(state.proxy==ProxyState::Owned || state.tunObserved);
        localAction->click();
    });
    connect(localAction,&QPushButton::clicked,localRow,[this] {
        if (controller_->state().activeProfile.isEmpty()) { openProfileSetup(); return; }
        requestProxyEnabled(controller_->state().proxy!=ProxyState::Owned && !controller_->state().tunObserved);
    });
    const auto updateLinks=[this,tunnelAction,localStatusLabel,localAction,localToggle] {
        // 隧道状态取自投影：语义字段只有一处提取（AppControllerLinkState.cpp）。
        const auto link=controller_->tunnelLink();
        const bool on=link&&link->session==LinkSession::Running;
        const bool cleanup=link&&link->session==LinkSession::CleanupPending;
        const auto phase=link?link->detail:QString();
        const auto error=link?link->lastError:QString();
        const auto block=link?link->blockedReason:QString();
        const auto& state=controller_->state();
        const auto& profiles=controller_->wireGuardProfiles();
        const auto active=std::find_if(profiles.cbegin(),profiles.cend(),[&](const auto& profile) {
            return link && profile.id==link->profileId;
        });
        const bool serviceIssue=link&&link->serviceIssue;
        UiText::set(tunnelAction,"text",on?localized("Home","Disconnect"):cleanup?localized("Home","Retry cleanup")
            :serviceIssue?localized("Home","Permission service…"):profiles.isEmpty()?localized("Home","Import profile")
            :active!=profiles.cend()&&tunnelNeedsReview(*active)?localized("Home","Review profile"):localized("Home","Connect"));
        tunnelAction->setEnabled(!state.busy&&!state.exiting&&phase.isEmpty()&&
            (on||cleanup||serviceIssue||(!state.readOnly&&block.isEmpty())));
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
        const auto localDetails=proxyLink&&proxyLink->owns(OwnsLocalPort)
            ?localized("Home","%1 · %2 · 127.0.0.1:%3").arg(localStatus).arg(listener).arg(proxyLink->listenerPort)
            :localized("Home","%1 · %2").arg(localStatus).arg(listener);
        UiText::set(localStatusLabel,"text",localDetails);
        UiText::set(localStatusLabel,"toolTip",localDetails);
        UiText::set(localStatusLabel,"accessibleDescription",localDetails);
        localStatusLabel->hide();
        const auto actionText=(state.proxy==ProxyState::Owned||state.tunObserved)?localized("Home","Turn off proxy"):state.activeProfile.isEmpty()?
            profileSetupCopy(!controller_->profiles().isEmpty()).action:failed?localized("Home","Retry"):localized("Home","Turn on proxy");
        UiText::set(localAction,"text",actionText);
        localAction->setEnabled(!state.busy&&!state.exiting&&!state.readOnly&&!starting&&!stopping);
        localToggle->setChecked(state.proxy==ProxyState::Owned || state.tunObserved);
        localToggle->setEnabled(localAction->isEnabled());
        UiText::set(localToggle,"accessibleDescription",localDetails);
        UiText::set(localToggle,"toolTip",localDetails);
    };
    connect(controller_,&AppController::stateChanged,tunnelCard,updateLinks);
    connect(controller_,&AppController::profilesChanged,tunnelCard,updateLinks);
    connect(controller_,&AppController::wireGuardChanged,tunnelCard,updateLinks);
    connect(this,&MainWindow::displayRouteChanged,tunnelCard,updateLinks);
    updateLinks();
    startupProbeMark("home_update_links");
    layout->addWidget(control);
    startupProbeMark("home_control_done");
    layout->addWidget(tunnelCard);
    startupProbeMark("home_tunnel_done");
    // 对象内结果（P4.1）：挂到「更多运行信息」抽屉之前的位置无法保证可见，改挂在控制区之后——
    // 「请先激活订阅」这类结论恰恰出现在控制区被隐藏的时候，所以它按原设计留在面板外。

    // 运行页下方承载策略组与节点视图（2026-11-30：节点信息回到运行页，不再有独立节点页）。
    homeNodeHost_=new QWidget;
    auto* nodeLayout=new QVBoxLayout(homeNodeHost_);
    nodeLayout->setContentsMargins(0,0,0,0);
    nodeSection_=nodeSection();
    nodeLayout->addWidget(nodeSection_);
    layout->addWidget(homeNodeHost_,1);
    startupProbeMark("home_node_host");
    connect(nodeSection_->findChild<QAction*>("systemTakeoverInMenu"),&QAction::triggered,this,toggleTakeover);
    auto* empty=new QWidget; empty->setObjectName("prototypeHomeEmpty");  auto* emptyLayout=new QVBoxLayout(empty); emptyLayout->setContentsMargins(UiTheme::Spacing4,UiTheme::Spacing5,UiTheme::Spacing4,UiTheme::Spacing5); emptyLayout->setSpacing(UiTheme::Spacing2);
    auto* emptyTitle=new QLabel; emptyTitle->setObjectName("homeSetupTitle"); emptyTitle->setAlignment(Qt::AlignCenter); emptyLayout->addWidget(emptyTitle);
    auto* import = WindowParts::button(QString(), WindowParts::ButtonTier::Primary); import->setObjectName("homeSetupAction"); emptyLayout->addWidget(import,0,Qt::AlignHCenter);
    connect(import,&QPushButton::clicked,this,&MainWindow::openProfileSetup);
    layout->addWidget(empty);
    // 列表底部一行轻量摘要（原型 01 的 inline-stat / 设计文档「只留一行」裁决）。
    layout->addStretch();

    auto* scroll=new QScrollArea; scroll->setObjectName("homeScroll"); homeScroll_=scroll; scroll->setWidgetResizable(true); scroll->setFrameShape(QFrame::NoFrame); scroll->setWidget(page); auto* surface=new QWidget;
    auto* outer=new QVBoxLayout(surface); outer->setContentsMargins(0,0,0,0); outer->addWidget(scroll);
    // 语言事件只按同一观测事实重绘既有文字：不重建控件、不重测、不改请求代次或出口快照。
    auto* homeLanguage=new TranslationScope(surface);
    homeLanguage->bind(surface,[this,updateLinks]{updateLinks();updateHome();});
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
    const bool dual=hasTunnelSection(*controller_);
    // 2026-11-30：节点信息回到运行页，节点区固定挂在运行页内（不再有独立节点页可接管）。
    // 旧 Home@Nodes 键仍按运行页处理；节点区的可见性只由「是否有生效配置」决定。
    if (route_.view==ViewIds::Home && nodeSection_->parentWidget()!=homeNodeHost_)
        homeNodeHost_->layout()->addWidget(nodeSection_);
    nodeSection_->setVisible(hasActive);
    if (route_.view==ViewIds::Home) {
        homeNodeHost_->setVisible(hasActive);
        legacyTunnelHome_->setVisible(!scoped&&dual);
        localProxyHome_->setVisible(scoped||dual);
        localProxyDivider_->setVisible(scoped||dual);
        proxyRunFields_->findChild<QWidget*>("legacyTakeoverControls")->setVisible(!scoped);
        if (auto* toggle=localProxyHome_->findChild<QCheckBox*>("proxyWorkspaceToggle")) toggle->setVisible(scoped&&hasActive);
        if (auto* button=localProxyHome_->findChild<QPushButton*>("mihomoLocalHomeToggle")) button->setVisible(!scoped||(!hasActive&&dual));
    }
    if (auto* empty=findChild<QWidget*>("prototypeHomeEmpty")) {
        const bool noProfiles=controller_->profiles().isEmpty();
        const auto copy=profileSetupCopy(!noProfiles);
        UiText::set(empty->findChild<QLabel*>("homeSetupTitle"),"text",copy.title);
        auto* action=empty->findChild<QPushButton*>("homeSetupAction");
        UiText::set(action,"text",copy.action);
        action->setEnabled(!current.busy && !current.exiting && (!noProfiles || !current.readOnly));
        // I10：无配置时即使处于代理工作区（scoped）也要给出唯一行动「导入配置」。
        empty->setVisible(!hasActive&&!dual);
    }
    // 控制卡在任何状态下都保持三行；技术状态和测试进度不额外占行。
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
    // 控制区第 2 行：当前路由方式；提交的仍是稳定模式代码，这里只投影显示名。
    if (homeRouteValue_) {
        UiText::set(homeRouteValue_,"text",current.mode.isEmpty()?localized("Home","Mode not confirmed yet"):
            current.mode=="global"?localized("Home","Global mode"):current.mode=="direct"?localized("Home","Direct mode")
            :localized("Home","Rule mode"));
        UiText::set(homeRouteValue_,"toolTip",current.mode.isEmpty()
            ?localized("Home","Last observed: %1").arg(current.lastObservedMode):LocalizedText());
    }
    homeRouteRow_->setEnabled(hasActive && current.ready && !current.busy && !current.exiting && !current.readOnly);
    // 测试结果和进度留在下方成员列表，控制行只提供启动/停止动作。
    if (homeConnectivityButton_) {
        const auto test=controller_->homeGroupTestStatus();
        const bool running=test.value("running").toBool();
        const bool sameProfile=profilesCombo_ && profilesCombo_->currentData().toString()==current.activeProfile;
        const auto group=controller_->proxies().value(selectedGroup_).toObject();
        const bool ready=hasActive && sameProfile && group.value("all").isArray()
            && current.ready && !current.busy && !current.exiting && !current.readOnly;
        homeConnectivityButton_->setText(QString());
        homeConnectivityButton_->setIcon(UiIcons::icon(running?UiIcons::Glyph::Close:UiIcons::Glyph::Gauge,UiTheme::Brand));
        UiText::set(homeConnectivityButton_,"accessibleName",running?localized("Home","Stop testing this group")
            :localized("Home","Test every node in the current policy group"));
        homeConnectivityButton_->setEnabled(running || ready);
        UiText::set(homeConnectivityButton_,"toolTip",running?localized("Home","Stop testing this group")
            :ready?localized("Home","Test every testable member of the current policy group")
            :localized("Home","Connect to and browse a profile before testing"));
    }
    
}

}
