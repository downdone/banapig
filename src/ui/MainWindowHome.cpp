#include "diagnostics/StartupProbe.h"
#include "app/AppController.h"
#include "MainWindow.h"
#include "DashboardCardButton.h"
#include "ElidedLabel.h"
#include "HomeMetricsView.h"
#include "NodePresentation.h"
#include "ProxySwitch.h"
#include "ProxyNodesPage.h"
#include "StatusSentence.h"
#include "UiIcons.h"
#include "UiTheme.h"
#include "ViewIds.h"
#include "WindowUiFactories.h"
#include "WidgetStyle.h"
#include <QtWidgets>
#include <algorithm>
#include <tuple>

namespace mlash {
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
    auto* proxyTitle = new QLabel("系统接管", currentRow);
    proxyTitle->setObjectName("homeControlTitle");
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
    proxyEnabled_ = new ProxySwitch(""); proxyEnabled_->setObjectName("systemProxy"); proxyEnabled_->setAccessibleName("代理系统接管");
    currentLayout->addWidget(proxyEnabled_, 0, Qt::AlignVCenter);
    takeoverFields->addWidget(currentRow);
    startupProbeMark("home_current_row");
    const auto toggleTakeover=[this](bool enabled) {
        const auto& state = controller_->state();
        // 这个开关是代理总开关：打开时若内核未运行，setProxyEnabled 内部会先启动内核（ADR 0048）。
        if (enabled && state.activeProfile.isEmpty()) { proxyEnabled_->setChecked(false); openProfileSetup(); return; }
        bool allow = false;
        if (enabled && state.proxy == ProxyState::External) {
            allow = QMessageBox::question(this, "接管系统代理", "系统已有代理或 PAC。允许暂时接管，并在退出时恢复？") == QMessageBox::Yes;
            if (!allow) { updateState(); return; }
        }
        controller_->setProxyEnabled(enabled, allow); updateState();
    };
    connect(proxyEnabled_,&QCheckBox::clicked,this,toggleTakeover);

    // ② 路由方式：整行可点，行下方弹出浮层菜单（原型 03）；当前项带勾。
    homeRouteRow_ = new DashboardCardButton; homeRouteRow_->setObjectName("homeRouteRow"); homeRouteRow_->setProperty("controlRow", true); homeRouteRow_->setFixedHeight(UiTheme::RowHeight);
    auto* routeLayout = new QHBoxLayout(homeRouteRow_); routeLayout->setContentsMargins(0, UiTheme::SpacingHairline, 0, UiTheme::SpacingHairline); routeLayout->setSpacing(UiTheme::Spacing2);
    auto* routeIcon=new QLabel; routeIcon->setFixedSize(design::ShadowrocketStyle::icons.large,design::ShadowrocketStyle::icons.large); routeIcon->setPixmap(UiIcons::icon(UiIcons::Glyph::Route,UiTheme::Brand).pixmap(design::ShadowrocketStyle::icons.large,design::ShadowrocketStyle::icons.large)); routeLayout->addWidget(routeIcon);
    auto* routeTitle = new QLabel("代理路由"); routeTitle->setObjectName("homeControlTitle"); routeTitle->setTextFormat(Qt::PlainText);
    connect(UiTheme::notifier(),&UiTheme::AppearanceNotifier::changed,routeIcon,[routeIcon] { routeIcon->setPixmap(UiIcons::icon(UiIcons::Glyph::Route,UiTheme::Brand).pixmap(design::ShadowrocketStyle::icons.large,design::ShadowrocketStyle::icons.large)); });
    homeRouteRow_->setToolTip("控制代理请求的分流行为");
    routeLayout->addWidget(routeTitle, 1, Qt::AlignVCenter);
    homeRouteValue_ = new ElidedLabel; homeRouteValue_->setObjectName("homeControlValue"); homeRouteValue_->setTextFormat(Qt::PlainText); homeRouteValue_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred); routeLayout->addWidget(homeRouteValue_, 0, Qt::AlignVCenter);
    auto* routeChevron = new QLabel("›"); routeChevron->setObjectName("homeControlChevron"); routeChevron->setTextFormat(Qt::PlainText); routeLayout->addWidget(routeChevron, 0, Qt::AlignVCenter);
    // 每次打开从观察状态重建；菜单是临时对象，避免嵌套事件循环。
    connect(homeRouteRow_, &QPushButton::clicked, this, [this] {
        for (auto* old:homeRouteRow_->findChildren<QMenu*>("routeModeMenu")) { old->setObjectName({}); old->close(); }
        auto* menu=new QMenu(homeRouteRow_);
        menu->setObjectName("routeModeMenu");
        auto* choices=new QActionGroup(menu); choices->setExclusive(true);
        for (const auto& mode : QList<QPair<QString,QString>>{{"规则模式 · 按配置规则分流","rule"},{"全局模式 · 所有请求走代理","global"},{"直连模式 · 不经代理转发","direct"}}) {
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
    auto* connectivityLabel = new QLabel("节点连通性"); connectivityLabel->setObjectName("homeControlTitle"); connectivityLabel->setTextFormat(Qt::PlainText);
    connectivityLayout->addWidget(connectivityLabel, 1, Qt::AlignVCenter);
    startupProbeMark("home_connectivity");
    homeConnectivityButton_ = WindowParts::button("开始测试", WindowParts::ButtonTier::Quiet); homeConnectivityButton_->setObjectName("homeConnectivityTest"); homeConnectivityButton_->setAutoDefault(false); connectivityLayout->addWidget(homeConnectivityButton_, 0, Qt::AlignVCenter);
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
    if (qEnvironmentVariableIntValue("MLASH_STAGE_SKIP_ROW_HINT") == 0) syncControlRowHeight();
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
    auto addLink=[this,linkRowHeight](const QString& name,UiIcons::Glyph glyph,const QString& key) {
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
        auto* title=new QLabel(name);
        title->setObjectName("sectionTitle");
        line->addWidget(title,1);
        auto* action = WindowParts::button(QString()); action->setAccessibleName(QStringLiteral("空态操作"));
        action->setProperty("engineAction",true);
        action->setAutoDefault(false);
        line->addWidget(action);
        return std::tuple{row,title,line,action};
    };
    auto [localRow,localTitle,localLine,localAction]=addLink("本地代理",UiIcons::Glyph::Globe,"mihomoHomeSection");
    auto [tunnelRow,tunnelTitle,tunnelLine,tunnelAction]=addLink("WireGuard 分流隧道",UiIcons::Glyph::Link,"wireGuardHomeSection");
    Q_UNUSED(tunnelLine);
    localRow->setSizePolicy(QSizePolicy::Preferred,QSizePolicy::Fixed);
    Q_UNUSED(tunnelTitle);
    // 状态单独一行：位于行下方，不参与行布局，也不推高行高。
    auto* localStatusLabel=new ElidedLabel;
    localStatusLabel->setObjectName("localProxyStatus");
    localStatusLabel->setProperty("secondary",true);
    localStatusLabel->setContentsMargins(UiTheme::Spacing2+design::ShadowrocketStyle::icons.large,0,0,0);
    auto* tunnelStatusLabel=new ElidedLabel;
    tunnelStatusLabel->setObjectName("tunnelProxyStatus");
    tunnelStatusLabel->setProperty("secondary",true);
    localProxyHome_=localRow;
    auto* localSeparator=new QFrame;
    localProxyDivider_=localSeparator;
    localSeparator->setObjectName("homeControlSeparator");
    localSeparator->setFixedHeight(UiTheme::SpacingLineTight);
    summary->insertWidget(0,localRow);
    summary->insertWidget(1,localStatusLabel);
    summary->insertWidget(2,localSeparator);
    tunnelLayout->addWidget(tunnelStatusLabel);
    tunnelLayout->addWidget(tunnelRow);
    tunnelAction->setObjectName("wireGuardHomeToggle");
    localAction->setObjectName("mihomoLocalHomeToggle");
    auto* localToggle=new ProxySwitch("");
    localToggle->setObjectName("proxyWorkspaceToggle");
    localToggle->setAccessibleName("本地代理");
    localLine->addWidget(localToggle);
    startupProbeMark("home_local_toggle");
    connect(tunnelAction,&QPushButton::clicked,tunnelCard,[this,tunnelAction] { invokeTunnelAction(tunnelAction); });
    connect(localToggle,&QCheckBox::clicked,localAction,[this,localToggle,localAction] {
        const auto& state=controller_->state();
        localToggle->setChecked(state.ready&&!state.tunObserved);
        localAction->click();
    });
    connect(localAction,&QPushButton::clicked,localRow,[this] {
        if (controller_->state().activeProfile.isEmpty()) { openProfileSetup(); return; }
        if (controller_->state().ready) controller_->stopCore();
        else controller_->startCore(false);
    });
    const auto updateLinks=[this,tunnelStatusLabel,tunnelAction,localStatusLabel,localAction,localToggle] {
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
        const QString tunnelState=phase=="connecting"?"正在连接":phase=="disconnecting"?"正在清理":
            cleanup?"待清理":on&&active!=profiles.cend()?active->name+" · 已连接":on?"已连接":
            !error.isEmpty()?error:!block.isEmpty()?block:"未连接";
        tunnelStatusLabel->setText(tunnelState);
        tunnelStatusLabel->setToolTip(tunnelState);
        tunnelStatusLabel->setVisible(!tunnelState.isEmpty());
        const bool serviceIssue=error.contains("服务");
        tunnelAction->setText(on?"断开":cleanup?"重试清理":serviceIssue?"权限服务…":profiles.size()==1?"连接":"选择配置");
        tunnelAction->setEnabled(!state.busy&&!state.exiting&&phase.isEmpty()&&
            (on||cleanup||serviceIssue||(!state.readOnly&&block.isEmpty())));
        const bool starting=state.core==CoreState::Starting||(state.core==CoreState::Running&&!state.ready);
        const bool stopping=state.core==CoreState::Stopping;
        const bool failed=state.core==CoreState::Failed;
        const bool requiresTun=controller_->settings().tunEnabled;
        const bool scoped=route_.area==WorkspaceArea::Proxy;
        const QString localStatus=starting?"正在启动":stopping?"正在停止":state.tunObserved?"TUN 正在接管":
            state.ready?"运行中":failed?"启动或运行失败":requiresTun?"通过系统接管启动":"未启动";
        // 状态单独一行：只显示一行文本，开关/启动/停止过程中行高不变。
        QString localDetails=localStatus;
        if (state.ready&&!state.tunObserved&&!starting&&!stopping)
            localDetails+=QString(" · 127.0.0.1:%1").arg(controller_->settings().mixedPort);
        localStatusLabel->setText(localDetails);
        localStatusLabel->setToolTip(localDetails);
        localStatusLabel->setVisible(!localDetails.isEmpty());
        localAction->setText(state.ready?"停止":state.activeProfile.isEmpty()?
            profileSetupCopy(!controller_->profiles().isEmpty()).action:failed?"重试启动":"启动");
        localAction->setEnabled(!state.busy&&!state.exiting&&!state.readOnly&&!starting&&!stopping&&
            (state.activeProfile.isEmpty()||(!requiresTun&&!state.tunObserved)));
        localToggle->setChecked(state.ready&&!state.tunObserved);
        localToggle->setEnabled(localAction->isEnabled());
        localToggle->setAccessibleDescription(localStatus);
        localToggle->setToolTip(localStatus);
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
    homeControlHint_ = new ElidedLabel; homeControlHint_->setObjectName("homeControlHint");
    homeControlHint_->setAccessibleName("代理开关与切换结果"); homeControlHint_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    homeControlHint_->hide(); layout->addWidget(homeControlHint_);

    // 运行页下方提供同一份策略组和节点视图，切页时节点页接管它。
    homeNodeHost_=new QWidget;
    auto* nodeLayout=new QVBoxLayout(homeNodeHost_);
    nodeLayout->setContentsMargins(0,0,0,0);
    nodeSection_=nodeSection();
    nodeLayout->addWidget(nodeSection_);
    layout->addWidget(homeNodeHost_,1);
    startupProbeMark("home_node_host");
    connect(nodeSection_->findChild<QAction*>("systemTakeoverInMenu"),&QAction::triggered,this,toggleTakeover);
    auto* empty=new QWidget; empty->setObjectName("prototypeHomeEmpty"); empty->setMaximumHeight(130); auto* emptyLayout=new QVBoxLayout(empty); emptyLayout->setContentsMargins(UiTheme::Spacing4,UiTheme::Spacing4,UiTheme::Spacing4,UiTheme::Spacing4);
    auto* emptyTitle=new QLabel; emptyTitle->setObjectName("homeSetupTitle"); emptyTitle->setAlignment(Qt::AlignCenter); emptyLayout->addWidget(emptyTitle);
    auto* emptyText=new QLabel; emptyText->setObjectName("homeSetupHint"); emptyText->setAlignment(Qt::AlignCenter); emptyText->setWordWrap(true); emptyText->setProperty("secondary",true); emptyLayout->addWidget(emptyText);
    auto* import = WindowParts::button(QString(), WindowParts::ButtonTier::Primary); import->setObjectName("homeSetupAction"); emptyLayout->addWidget(import,0,Qt::AlignHCenter);
    connect(import,&QPushButton::clicked,this,&MainWindow::openProfileSetup);
    layout->addWidget(empty);
    // 列表底部一行轻量摘要（原型 01 的 inline-stat / 设计文档「只留一行」裁决）。
    layout->addStretch();

    auto* scroll=new QScrollArea; scroll->setObjectName("homeScroll"); homeScroll_=scroll; scroll->setWidgetResizable(true); scroll->setFrameShape(QFrame::NoFrame); scroll->setWidget(page); auto* surface=new QWidget;
    auto* outer=new QVBoxLayout(surface); outer->setContentsMargins(0,0,0,0); outer->addWidget(scroll); return surface;
}

void MainWindow::updateHomeOutbound(bool capture) {
    const auto& state=controller_->state(); const auto* diagnostics=controller_->outboundDiagnostics();
    if (!isVisible()||state.exiting||homeOutboundGeneration_!=state.generation||homeOutboundReady_!=state.ready||(homeOutboundSnapshot_.value("route")=="core"&&!state.ready)||diagnostics->busy()) homeOutboundSnapshot_={};
    homeOutboundGeneration_=state.generation; homeOutboundReady_=state.ready;
    const auto& result=diagnostics->result(); const auto route=result.value("route").toString();
    if (capture&&isVisible()&&!state.busy&&!state.exiting&&!diagnostics->busy()&&result.value("kind")!="services"&&result.contains("ip")&&(route=="direct"||(route=="core"&&state.ready))) {
        homeOutboundSnapshot_={}; for (const auto* key:{"ip","country","region","asn","route","mode","measured_utc"}) if (result.value(key).isString()&&!result.value(key).toString().isEmpty()) homeOutboundSnapshot_[key]=result.value(key).toString().left(128);
    }
    QString text,tooltip="不会自动查询公网；通过右侧出口诊断选择传输路径并显式检测。隐藏界面或运行上下文变化清空摘要。";
    if (!homeOutboundSnapshot_.isEmpty()) { const auto& value=homeOutboundSnapshot_; const auto time=QDateTime::fromString(value.value("measured_utc").toString(),Qt::ISODateWithMs).toLocalTime(); const auto path=value.value("route")=="core"?QString("经内核 · %1模式").arg(value.value("mode").toString("未知")):QString("直连"); text=QString("上次出口：%1 · %2 · %3 · %4 · %5").arg(value.value("ip").toString(),value.value("country").toString("地区未知"),value.value("asn").toString("ASN未知"),path,time.isValid()?time.toString("HH:mm:ss"):QString("时间未知")); tooltip=text+"\n地区："+value.value("region").toString("未知")+"\n采样："+(time.isValid()?time.toString("yyyy-MM-dd HH:mm:ss t"):QString("未知"))+"\n打开界面期间的上次检测快照；经内核按当时模式/规则分流，不代表指定叶子出口。"; }
    else if (diagnostics->busy()) text="诊断进行中 · 暂无出口快照";
    homeOutboundSummary_->setText(text); homeOutboundSummary_->setToolTip(tooltip);
    homeOutboundSummary_->setVisible(!text.isEmpty()&&route_.area!=WorkspaceArea::Tunnel);
}

void MainWindow::updateHome() {
    const auto& current=controller_->state();
    const bool hasActive=!current.activeProfile.isEmpty();
    const bool scoped=route_.area==WorkspaceArea::Proxy;
    const bool dual=hasTunnelSection(*controller_);
    if (route_.view==ViewIds::Home) {
        const bool showNodesPage=scoped&&route_.anchor==HomeAnchor::Nodes;
        const bool noProfiles=controller_->profiles().isEmpty();
        if (showNodesPage) proxyNodesPage_->attachNodes(nodeSection_);
        else if (nodeSection_->parentWidget()!=homeNodeHost_) homeNodeHost_->layout()->addWidget(nodeSection_);
        nodeSection_->setVisible(hasActive);
        homeNodeHost_->setVisible(hasActive&&!showNodesPage);
        proxyNodesPage_->setAvailability(hasActive,!noProfiles,!current.busy&&!current.exiting&&(!noProfiles||!current.readOnly));
        proxyPages_->setCurrentIndex(showNodesPage?1:0);
        legacyTunnelHome_->setVisible(!scoped&&dual);
        localProxyHome_->setVisible(scoped||dual);
        localProxyDivider_->setVisible(scoped||dual);
        proxyRunFields_->findChild<QWidget*>("legacyTakeoverControls")->setVisible(!scoped);
        if (auto* toggle=localProxyHome_->findChild<QCheckBox*>("proxyWorkspaceToggle")) toggle->setVisible(scoped&&hasActive);
        if (auto* button=localProxyHome_->findChild<QPushButton*>("mihomoLocalHomeToggle")) button->setVisible(!scoped||!hasActive);
    }
    if (auto* empty=findChild<QWidget*>("prototypeHomeEmpty")) {
        const bool noProfiles=controller_->profiles().isEmpty();
        const auto copy=profileSetupCopy(!noProfiles);
        empty->findChild<QLabel*>("homeSetupTitle")->setText(copy.title);
        empty->findChild<QLabel*>("homeSetupHint")->setText(noProfiles?"导入订阅链接或本地配置文件即可开始。":"在配置卡片上点「使用」，然后回到首页开启代理。");
        auto* action=empty->findChild<QPushButton*>("homeSetupAction");
        action->setText(copy.action);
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
        action->setText("系统接管 · "+takeover);
        action->setChecked(proxyEnabled_->isChecked());
        action->setEnabled(proxyEnabled_->isEnabled());
        action->setToolTip(proxyEnabled_->toolTip());
    }
    if (auto* tool=nodeSection_->findChild<QToolButton*>("nodeToolsButton")) {
        tool->setAccessibleName(scoped?"更多代理操作":"更多节点操作");
        tool->setToolTip(tool->accessibleName());
    }
    // 控制区第 2 行：当前路由方式。
    if (homeRouteValue_) homeRouteValue_->setText(current.mode=="global"?"全局模式":current.mode=="direct"?"直连模式":"规则模式");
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
        homeConnectivityButton_->setAccessibleName(running?"停止本组测速":"测试当前策略组全部节点");
        homeConnectivityButton_->setEnabled(running || ready);
        homeConnectivityButton_->setToolTip(running?"停止本组测速":ready?"测试当前策略组所有可测成员":"连接并浏览当前配置后可测速");
    }
    
}

}