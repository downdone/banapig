#include "UiText.h"
#include "common/Translation.h"
#include "app/AppController.h"
#include "TrayController.h"
#include "ContainerBinding.h"
#include "ContainerIds.h"
#include "StatusSentence.h"
#include "FeedbackSync.h"
#include "ProxyTakeoverDecision.h"
#include "NodePresentation.h"
#include "LinkHelpers.h"
#include "WidgetStyle.h"
#include "UiTheme.h"
#include "UiIcons.h"
#include "design/ShadowrocketStyle.h"
#include <QPainter>
#include <QPixmap>
#include <QJsonArray>
#include <QMessageBox>
#include <QMainWindow>
#include <QHash>
#include <QElapsedTimer>
#include <QApplication>
#include <QPointer>
#include <QMouseEvent>
#include <QKeyEvent>
#include <algorithm>

static void initializeBrand() { static const bool initialized = [] { Q_INIT_RESOURCE(brand); return true; }(); Q_UNUSED(initialized); }

namespace banapig {
namespace {
bool updatePanelVisible(){
    for(auto* window:QApplication::topLevelWidgets()){
        if(!window->isVisible())continue;
        if(window->objectName()=="appUpdateDialog")return true;
        if(auto* panel=window->findChild<QWidget*>("appUpdateDialog");panel&&panel->isVisible())return true;
    }
    return false;
}
QIcon makeTrayBadge(const QIcon& mark, const QString& key) {
    if (key == "idle") return mark;
    const auto& colors = design::ShadowrocketStyle::dark;
    const bool ready = key.startsWith("ready-");
    const bool external = key.startsWith("external-");
    const QString mode = key.section('-', -1);
    const bool pending = key == "working" || key == "checking";
    const bool tun = key.startsWith("tun-") || key.startsWith("tun+proxy-");
    const QColor fill(key == "attention" ? colors.error : pending ? colors.warning :
                      ready ? colors.focus : external ? colors.secondary : colors.switchOn);
    const QColor ink(colors.sidebar);
    QIcon icon;
    for (const int size : {16, 24, 32, 48, 64}) {
        QPixmap tile(size, size);
        tile.fill(Qt::transparent);
        QPainter painter(&tile);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.scale(size / 64.0, size / 64.0);
        painter.drawPixmap(QRect(0, 0, 52, 52), mark.pixmap(size, size));
        painter.setBrush(fill);
        painter.setPen(QPen(ink, banapig::UiTheme::TrayOutlineStroke));
        // TUN 用方形徽标，系统代理用圆形：形状差异不依赖颜色，色盲用户也能分辨。
    if (tun) painter.drawRoundedRect(QRectF(34, 34, 28, 28), banapig::UiTheme::TrayBadgeCorner, banapig::UiTheme::TrayBadgeCorner);
    else painter.drawEllipse(QPointF(48, 48), 14, 14);
        painter.setBrush(Qt::NoBrush);
        painter.setPen(QPen(ink, banapig::UiTheme::TraySymbolStroke, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        if (mode == "rule") {
            UiIcons::paint(painter,UiIcons::Glyph::Check,QRectF(37,37,22,22),ink,UiTheme::TraySymbolStroke);
        } else if (mode == "global") {
            UiIcons::paint(painter,UiIcons::Glyph::Globe,QRectF(38,38,20,20),ink,UiTheme::TraySymbolStroke);
        } else if (mode == "direct") {
            UiIcons::paint(painter,UiIcons::Glyph::ArrowRight,QRectF(37,37,22,22),ink,UiTheme::TraySymbolStroke);
        } else if (key == "working") {
            UiIcons::paint(painter,UiIcons::Glyph::Minus,QRectF(36,36,24,24),ink,UiTheme::TraySymbolStroke);
        } else if (key == "checking") {
            painter.drawPolyline(QPolygonF{{43,43},{51,43},{53,46},{48,50}});
            painter.drawPoint(QPointF(48,55));
        } else {
            painter.drawLine(QPointF(48,41),QPointF(48,49));
            painter.drawPoint(QPointF(48,55));
        }
        painter.end();
        icon.addPixmap(tile);
    }
    return icon;
}
}
qint64 TrayController::measureMenuPreparation() { QElapsedTimer timer; timer.start(); rebuildMenu(); return timer.nsecsElapsed(); }
QIcon TrayController::icon() {
    initializeBrand();
    // PNG decoding is built into QtGui; ICO needs a plugin absent in minimal packages.
    QIcon result;
    for(int size:{16,20,24,32,48,64,128,256})
        result.addPixmap(QPixmap(QString(":/brand/banapig-icon-%1.png").arg(size)));
    return result;
}
QString TrayController::appearance(const AppState& state) {
    if (state.exiting || state.core == CoreState::Starting || state.core == CoreState::Stopping) return "working";
    if (state.core == CoreState::Failed || (state.proxy == ProxyState::Owned && (!state.ready || state.core != CoreState::Running))) return "attention";
    if (state.core != CoreState::Running || !state.ready) return "idle";
    if (state.proxy == ProxyState::Unknown || !QStringList{"rule", "global", "direct"}.contains(state.mode)) return "checking";
    // U1：系统代理与 TUN 是两种不同的接管方式，必须给出不同的键，
    // 否则"隧道在跑"与"系统代理在接管"在托盘上完全同形。
    const bool ownsProxy = state.proxy == ProxyState::Owned;
    if (ownsProxy && state.tunObserved) return "tun+proxy-" + state.mode;
    if (state.tunObserved) return "tun-" + state.mode;
    if (ownsProxy) return state.mode;
    if (state.proxy == ProxyState::External) return "external-" + state.mode;
    return "ready-" + state.mode;
}
QIcon TrayController::statusIcon(const AppState& state) {
    initializeBrand(); static QHash<QString, QIcon> icons;
    const auto key = appearance(state);
    if (!icons.contains(key)) icons.insert(key, makeTrayBadge(icon(), key));
    return icons.value(key);
}
QString TrayController::statusTooltip(const AppState& state, const Settings& settings, const QString& profileName) {
    const auto sentence=statusSentence(statusFacts(state,settings,profileName));QStringList parts{QStringLiteral("Banapig")};
    if(!sentence.line1.isEmpty())parts.append(sentence.line1);if(!sentence.line2.isEmpty())parts.append(sentence.line2);
    if(state.ready){if(state.mode=="rule")parts.append(localized("Tray","Rule mode").render());else if(state.mode=="global")parts.append(localized("Tray","Global mode").render());else if(state.mode=="direct")parts.append(localized("Tray","Direct mode").render());}
    return parts.join(QChar(10));
}
TrayController::TrayController(AppController* controller, QObject* parent)
    : QObject(parent), controller_(controller), tray_(this), available_(QSystemTrayIcon::isSystemTrayAvailable()) {
    WidgetStyle::install();
    tray_.setContextMenu(&menu_);
    ui::bindContainer(&menu_, ContainerIds::TrayMenu);
    groupDwell_.setSingleShot(true); groupDwell_.setInterval(300);
    connect(&groupDwell_,&QTimer::timeout,this,[this] { if (autoTestGroups_ && activeGroupMenu_ && activeGroupMenu_->isVisible()) controller_->testTrayGroup(activeGroupMenu_->property("groupName").toString()); });
    connect(&menu_,&QMenu::aboutToHide,this,[this] { groupDwell_.stop(); activeGroupMenu_=nullptr; controller_->cancelTrayTests(); });
    connect(controller_,&AppController::trayDelaysChanged,this,&TrayController::updateGroupMenu);
    clickTimer_.setSingleShot(true); connect(&clickTimer_,&QTimer::timeout,this,[this] {
        const auto action=controller_->settings().trayClick;
        if (action=="proxy-page") { emit showRoute(workspaceRoute(WorkspaceArea::Proxy,WorkspacePage::Members)); return; }
        if (action!="toggle-proxy") { emit showWindow(); return; }
        // 与首页代理总开关同一命令与同一确认规则（5.9 约束）。
        const auto& state=controller_->state();
        const auto control=proxyControlView(*controller_);
        if (!control.enabled) return;
        if (needsProxyConsent(state,controller_->settings(),!control.checked)) {
            if (!confirmProxyTakeover(nullptr)) return;
            controller_->setProxyEnabled(true,true); return;
        }
        controller_->setProxyEnabled(!control.checked);
    });
    connect(&tray_, &QSystemTrayIcon::activated, this, [this](QSystemTrayIcon::ActivationReason reason) {
        if (reason==QSystemTrayIcon::DoubleClick) {
            clickTimer_.stop(); doubleClick_.start(); emit showWindow(); return;
        }
        if (reason!=QSystemTrayIcon::Trigger) return;
        if (doubleClick_.isValid() && doubleClick_.elapsed()<QApplication::doubleClickInterval()) return;
        clickTimer_.start(QApplication::doubleClickInterval());
    });
    connect(&menu_, &QMenu::aboutToShow, this, &TrayController::rebuildMenu);
    connect(controller_, &AppController::stateChanged, this, &TrayController::updateState);
    connect(controller_, &AppController::wireGuardChanged, this, &TrayController::updateState);
    connect(controller_, &AppController::operationFinished, this, [this](bool ok, const QString& text, OperationId id) {
        // 只用气泡承载「没有页面可以显示」的失败（P4.1）：页面级结果已经落在所属页面，
        // 窗口可见时再弹一次就是同一句话出现两遍。
        if (ok || !available_ || controller_->state().exiting) return;
        if (feedbackTarget(id).kind != FeedbackTarget::StatusNotice) return;
        const auto windows=QApplication::topLevelWidgets();
        if (std::any_of(windows.cbegin(),windows.cend(),[](QWidget* window){
            return window->isVisible()&&qobject_cast<QMainWindow*>(window);
        })) return;
        tray_.showMessage("Banapig", text, QSystemTrayIcon::Warning, 5000);
    });
    connect(controller_,&AppController::applicationUpdateAvailable,this,[this](const QString& version){
        if(available_&&!updatePanelVisible())tray_.showMessage(localized("Tray","Application update available").render(),localized("Tray","Banapig v%1 is available to download. Open Settings to review it.").arg(version).render(),QSystemTrayIcon::Information,8000);
    });
    connect(controller_,&AppController::applicationUpdatePrepared,this,[this]{
        const auto& candidate=controller_->appUpdateCandidate();
        if(available_&&!updatePanelVisible())tray_.showMessage(localized("Tray","Application update ready").render(),candidate.value("installed").toBool()?localized("Tray","Restart Banapig to use the update. Confirm the restart in Settings.").render():localized("Tray","The portable update is ready. Open the update package in Settings.").render(),QSystemTrayIcon::Information,10000);
    });
    connect(&tray_,&QSystemTrayIcon::messageClicked,this,[this]{if(!controller_->availableAppUpdateVersion().isEmpty()||!controller_->appUpdateCandidate().isEmpty())emit showSettingsTask("update");});
    connect(&Translation::instance(),&Translation::languageChanged,this,&TrayController::refreshPresentation);
    updateState(); if (available_) tray_.show();
}
TrayController::~TrayController() { groupDwell_.stop(); controller_->cancelTrayTests(); }
bool TrayController::eventFilter(QObject* watched,QEvent* event) {
    auto* menu=qobject_cast<QMenu*>(watched); QAction* action=nullptr;
    if (menu && event->type()==QEvent::MouseButtonRelease) { auto* mouse=static_cast<QMouseEvent*>(event); if (mouse->button()==Qt::LeftButton) action=menu->actionAt(mouse->position().toPoint()); }
    if (menu && event->type()==QEvent::KeyPress) { const auto key=static_cast<QKeyEvent*>(event)->key(); if (key==Qt::Key_Return || key==Qt::Key_Enter || key==Qt::Key_Space) action=menu->activeAction(); }
    if (action && action->objectName()=="trayRetestGroup" && action->isEnabled()) { action->trigger(); return true; }
    return QObject::eventFilter(watched,event);
}
QString TrayController::activeProfileName() const {
    const auto id = controller_->state().activeProfile;
    if (id.isEmpty()) return {};
    for (const auto& profile : controller_->profiles()) if (profile.id == id) return profile.name;
    return {};
}
void TrayController::updateState() {
    const auto& state = controller_->state(); const auto key = appearance(state);
    if (key != visualKey_) { visualKey_ = key; tray_.setIcon(statusIcon(state)); }
    refreshPresentation();
    if (!state.ready || state.busy || state.exiting) { groupDwell_.stop(); controller_->cancelTrayTests(); }
}
void TrayController::refreshPresentation(){
    const auto& state=controller_->state();
    auto tooltip = statusTooltip(state, controller_->settings(), activeProfileName());
    const auto links = controller_->linkStates();
    tooltip += "\n" + listenerText(findLink(links, LinkKind::Proxy));
    // 隧道状态取自投影，不再直读观测 JSON。
    if (const auto link=controller_->tunnelLink()) {
        if (link->session==LinkSession::CleanupPending) tooltip+=localized("Tray","\nWireGuard · cleanup required").render();
        else if (link->session==LinkSession::Running) tooltip+=localized("Tray","\nWireGuard · split routing enabled").render();
    }
    if (state.appUpdateConfirmationFailed&&!state.appUpdateWarning.isEmpty()) tooltip+="\n"+updateWarningPresentation(state).title;
    if (tray_.toolTip() != tooltip) tray_.setToolTip(tooltip);

    if(auto* header=menu_.findChild<QAction*>("trayStatusHeader")){
        header->setText(state.ready?localized("Tray","Banapig · Core running").render():localized("Tray","Banapig · Core %1").arg(coreStateText(state.core)).render());
        header->setToolTip(statusTooltip(state,controller_->settings(),activeProfileName()));
    }
    updateGroupMenu();
}
void TrayController::updateGroupMenu() {
    if (!activeGroupMenu_) return;
    const auto group=controller_->proxies().value(activeGroupMenu_->property("groupName").toString()).toObject();
    const auto& state=controller_->state(); const bool idle=state.ready && !state.busy && !state.exiting && !state.readOnly;
    const bool selectable=QStringList{"Selector","URLTest","Fallback"}.contains(group.value("type").toString()); bool pending=false; QAction* retest=nullptr;
    QList<QMenu*> actionMenus{activeGroupMenu_};
    for (auto* child:activeGroupMenu_->findChildren<QMenu*>(QString(),Qt::FindDirectChildrenOnly))
        if (child->objectName()=="trayAllNodes") actionMenus.append(child);
    for (auto* actionMenu:actionMenus) for (auto* action:actionMenu->actions()) {
        const auto name=action->property("memberName").toString();
        if (name.isEmpty()) { if (action->objectName()=="trayRetestGroup") retest=action; continue; }
        const auto result=controller_->trayNodeDelay(name,activeGroupMenu_->property("groupName").toString());
        pending=pending || result.value("pending").toBool();
        const auto type=controller_->proxies().value(name).toObject().value("type").toString();
        const bool builtin=QStringList{"Direct","Reject","RejectDrop","Pass"}.contains(type);
        const auto delay=builtin?QString():result.value("pending").toBool()?localized("Tray","Testing…").render():!result.value("known").toBool()?QString("—"):result.value("delay").toInt()>0?QString::number(result.value("delay").toInt())+" ms":localized("Tray","Failed").render();
        action->setText(QString(name).replace('&',"&&")+(delay.isEmpty()?QString():"\t"+delay));
        action->setChecked(!state.unconfirmedGroups.contains(activeGroupMenu_->property("groupName").toString()) && name==group.value("now").toString()); action->setEnabled(idle && selectable);
        action->setToolTip(name+(builtin?QString():localized("Tray","\nManual target latency, for this selection only").render())+(result.value("error").toString().isEmpty()?QString():"\n"+result.value("error").toString()));
    }
    if (retest) retest->setEnabled(idle && !pending);
}
void TrayController::rebuildMenu() {
    groupDwell_.stop(); activeGroupMenu_=nullptr; controller_->cancelTrayTests();
    // clear() removes actions, but child menus created by addMenu(title) remain owned.
    QList<QPointer<QMenu>> previousMenus;
    for (auto* child : menu_.findChildren<QMenu*>(QString(), Qt::FindDirectChildrenOnly)) previousMenus.append(child);
    menu_.clear();
    for (const auto& child : previousMenus) if (child) delete child.data();
    menuIcons_.clear();
    const auto state = controller_->state(); const bool enabled = !state.busy && !state.exiting;
    // 跨对象六组（设计 5.9）：窗口 / 代理 / 运行控制 / 订阅 / 页面 / 退出。
    // 托盘只承载动作与状态，不镜像完整页面列表；「节点」不再单独占入口（策略组子菜单已承担）。
    auto* status=menu_.addAction(state.ready?localized("Tray","Banapig · Core running").render():localized("Tray","Banapig · Core %1").arg(coreStateText(state.core)).render());
    status->setEnabled(false); status->setObjectName("trayStatusHeader"); status->setToolTip(statusTooltip(state, controller_->settings(), activeProfileName())); menu_.setToolTipsVisible(true);
    connect(UiText::action(&menu_,localized("Tray","Show main window")), &QAction::triggered, this, &TrayController::showWindow);
    menu_.addSeparator();

    const auto tunnel=controller_->tunnelLink();
    const bool wireGuardBusy=tunnel && tunnel->session==LinkSession::Starting;
    const bool ownsRoutes=tunnel && (tunnel->owns(OwnsRouteLease)||tunnel->owns(OwnsTun)||wireGuardBusy);
    const auto proxyControl=proxyControlView(*controller_);
    auto* master = UiText::action(&menu_,proxyControl.checked ? localized("Tray","Turn proxy off") : localized("Tray","Turn proxy on")); master->setObjectName("trayProxyMaster");
    master->setEnabled(proxyControl.enabled);
    connect(master, &QAction::triggered, this, [this] {
        const auto& s = controller_->state();
        const auto control=proxyControlView(*controller_);
        if (!control.enabled) return;
        if (needsProxyConsent(s,controller_->settings(),!control.checked)) {
            if (!confirmProxyTakeover(nullptr)) return;
            controller_->setProxyEnabled(true, true); return;
        }
        controller_->setProxyEnabled(!control.checked);
    });
    const auto systemProxy=systemProxyControlView(*controller_);
    auto* proxy=UiText::action(&menu_,localized("Tray","System proxy"));
    proxy->setCheckable(true);
    proxy->setChecked(systemProxy.checked);
    proxy->setEnabled(systemProxy.enabled);
    proxy->setToolTip(systemProxy.hint);
    connect(proxy,&QAction::triggered,this,[this,proxy](bool checked) {
        const auto current=systemProxyControlView(*controller_);
        proxy->setChecked(current.checked);
        if (!current.enabled||checked==current.checked) return;
        bool allow = false;
        if (needsProxyConsent(controller_->state(),controller_->settings(),checked,true)) {
            allow = confirmProxyTakeover(nullptr);
            if (!allow) return;
        }
        controller_->setSystemProxy(checked, allow);
    });
    auto* tun=UiText::action(&menu_,localized("Tray","TUN settings…"));
    tun->setObjectName("trayTunSettings");
    tun->setEnabled(!state.exiting);
    connect(tun,&QAction::triggered,this,[this]{emit showSettingsTask("tun");});
    if (wireGuardBusy) {
        UiText::action(&menu_,tunnel && tunnel->detail=="connecting" ? localized("Tray","WireGuard · connecting") : localized("Tray","WireGuard · disconnecting"))->setEnabled(false);
    } else if (ownsRoutes) {
        auto* disconnect=UiText::action(&menu_,tunnel && tunnel->session==LinkSession::Running ? localized("Tray","Disconnect WireGuard") : localized("Tray","Continue WireGuard cleanup"));
        disconnect->setObjectName("trayWireGuardAction");
        disconnect->setEnabled(enabled);
        connect(disconnect,&QAction::triggered,this,[this] { controller_->disconnectWireGuard(); });
    } else if (!controller_->wireGuardProfiles().isEmpty()) {
        const auto block=tunnel ? tunnel->blockedReason : QString();
        auto* available=menu_.addMenu(QString());UiText::set(available,"title",block.isEmpty()?localized("Tray","Connect WireGuard"):LocalizedText::literal("WireGuard · "+block));
        available->setObjectName("trayWireGuardProfiles");
        available->setEnabled(enabled&&!state.readOnly&&block.isEmpty());
        for (const auto& item:controller_->wireGuardProfiles()) {
            auto* entry=available->addAction(item.name);
            entry->setEnabled(!item.summary.value("full_v4").toBool()&&!item.summary.value("full_v6").toBool());
            connect(entry,&QAction::triggered,this,[this,id=item.id,version=item.candidate] { controller_->connectWireGuard(id,version); });
        }
    }
    menu_.addSeparator();

    const auto routeLabel = state.mode.isEmpty() ? LocalizedText{} : state.mode == "global" ? localized("Tray","Global") : state.mode == "direct" ? localized("Tray","Direct") : localized("Tray","Rules");
    auto* mode=menu_.addMenu(QString());UiText::set(mode,"title",state.mode.isEmpty()?localized("Tray","Routing mode"):localized("Tray","Routing mode · %1").arg(routeLabel)); mode->setEnabled(enabled && state.ready);
    for (const auto& entry : QList<QPair<QString, QString>>{{localized("Tray","Rules").render(),"rule"},{localized("Tray","Global").render(),"global"},{localized("Tray","Direct").render(),"direct"}}) {
        auto* action=UiText::action(mode,entry.second=="rule"?localized("Tray","Rules"):entry.second=="global"?localized("Tray","Global"):localized("Tray","Direct")); action->setCheckable(true); action->setChecked(entry.second == state.mode);
        connect(action, &QAction::triggered, this, [this, entry] { controller_->setMode(entry.second); });
    }
    auto* groups = menu_.addMenu(QString());UiText::set(groups,"title",localized("Tray","Policy groups")); groups->setEnabled(enabled && state.ready);
    auto* automatic=UiText::action(groups,localized("Tray","Test latency when expanded")); automatic->setObjectName("trayAutoTestGroups"); automatic->setCheckable(true); automatic->setChecked(autoTestGroups_); UiText::set(automatic,"toolTip",localized("Tray","For this app session; reuse results for 60 seconds"));
    connect(automatic,&QAction::toggled,this,[this](bool checked) { autoTestGroups_=checked; if (!checked) { groupDwell_.stop(); controller_->cancelTrayTests(); } }); groups->addSeparator();
    const auto& proxies = controller_->proxies();
    const auto preferences=controller_->nodePreferences();
    const auto common=preferences.value("common_groups").toArray();
    const auto allNames=proxies.keys();
    QStringList names;
    const auto appendGroup=[&](const QString& name) { if (!name.isEmpty() && !names.contains(name) && proxies.value(name).toObject().value("all").isArray()) names.append(name); };
    appendGroup(preferences.value("last_group").toString());
    for (const auto& value:common) appendGroup(value.toString());
    for (const auto& name:allNames) appendGroup(name);
    for (const auto& name:names) {
        const auto group=proxies.value(name).toObject(); if (!group.value("all").isArray()) continue;
        auto* sub = groups->addMenu((common.contains(name)?QString("★ "):QString())+name); sub->setProperty("groupName",name); sub->setToolTipsVisible(true); sub->installEventFilter(this);
        connect(sub, &QMenu::aboutToShow, sub, [this, sub, name] {
            groupDwell_.stop(); controller_->cancelTrayTests(); activeGroupMenu_=sub;
            sub->clear(); const auto group = controller_->proxies().value(name).toObject();
            const auto members=group.value("all").toArray();
            const auto current=controller_->state().unconfirmedGroups.contains(name)?QString():group.value("now").toString();
            const auto favorites=controller_->nodePreferences().value("favorites").toArray();
            QStringList quick;
            const auto appendMember=[&](const QString& value) { if (!value.isEmpty() && members.contains(value) && !quick.contains(value)) quick.append(value); };
            appendMember(current);
            for (const auto& value:favorites) { if (quick.size()>=6) break; appendMember(value.toString()); }
            for (const auto& member:members) { if (quick.size()>=6) break; appendMember(member.toString()); }
            for (const auto& value:quick) {
                auto* action = sub->addAction(value); action->setCheckable(true); action->setChecked(value == current);
                action->setProperty("memberName",value); const bool nested=controller_->proxies().value(value).toObject().value("all").isArray();
                const auto iconKey=NodePresentation::iconKey(value,nested);
                if (!menuIcons_.contains(iconKey)) menuIcons_.insert(iconKey,NodePresentation::icon(value,nested)); action->setIcon(menuIcons_.value(iconKey));
                connect(action, &QAction::triggered, this, [this, name, value] { controller_->selectMember(name, value); });
            }
            if (members.size()>quick.size()) {
                auto* all=sub->addMenu(localized("Tray","All nodes (%1)").arg(members.size()).render());
                all->setObjectName("trayAllNodes");
                connect(all,&QMenu::aboutToShow,all,[this,all,name] {
                    all->clear();
                    const auto group=controller_->proxies().value(name).toObject();
                    const auto members=group.value("all").toArray();
                    const auto current=controller_->state().unconfirmedGroups.contains(name)?QString():group.value("now").toString();
                    for (const auto& member:members) {
                        const auto value=member.toString();
                        auto* action=all->addAction(value); action->setCheckable(true); action->setChecked(value==current);
                        action->setProperty("memberName",value);
                        const bool nested=controller_->proxies().value(value).toObject().value("all").isArray();
                        const auto iconKey=NodePresentation::iconKey(value,nested);
                        if (!menuIcons_.contains(iconKey)) menuIcons_.insert(iconKey,NodePresentation::icon(value,nested));
                        action->setIcon(menuIcons_.value(iconKey));
                        connect(action,&QAction::triggered,this,[this,name,value]{ controller_->selectMember(name,value); });
                    }
                    updateGroupMenu();
                });
            }
            sub->addSeparator();
            auto* retest=UiText::action(sub,localized("Tray","Retest this group")); retest->setObjectName("trayRetestGroup"); connect(retest,&QAction::triggered,this,[this,sub,name] { groupDwell_.stop(); if (activeGroupMenu_==sub && sub->isVisible()) controller_->testTrayGroup(name,true); });
            updateGroupMenu(); if (autoTestGroups_) groupDwell_.start();
        });
        connect(sub,&QMenu::aboutToHide,this,[this,sub] { if (activeGroupMenu_!=sub) return; groupDwell_.stop(); activeGroupMenu_=nullptr; controller_->cancelTrayTests(); });
    }
    groups->addSeparator(); auto* browse=UiText::action(groups,localized("Tray","Open all nodes…")); connect(browse,&QAction::triggered,this,[this] { emit showRoute(workspaceRoute(WorkspaceArea::Proxy,WorkspacePage::Members)); });
    menu_.addSeparator();

    auto* subscriptions=menu_.addMenu(QString());UiText::set(subscriptions,"title",localized("Tray","Profiles")); subscriptions->setEnabled(enabled);
    QList<QPair<QString,QString>> quickProfiles;
    const auto appendProfile=[&](const auto& profile) {
        if (quickProfiles.size()<5) quickProfiles.append({profile.id,profile.name});
    };
    for (const auto& profile:controller_->profiles()) if (profile.id==state.activeProfile) appendProfile(profile);
    for (const auto& profile:controller_->profiles()) if (profile.id!=state.activeProfile) appendProfile(profile);
    for (const auto& [id,name]:quickProfiles) {
        auto* action=subscriptions->addAction(name); action->setCheckable(true); action->setChecked(id==state.activeProfile);
        connect(action,&QAction::triggered,this,[this,id] { controller_->selectProfile(id); });
    }
    subscriptions->addSeparator(); auto* update = UiText::action(subscriptions,localized("Tray","Update current profile"));
    bool canUpdate = false; for (const auto& p : controller_->profiles()) if (p.id == state.activeProfile && p.sourceType == "url") canUpdate = true;
    update->setEnabled(canUpdate);
    connect(update, &QAction::triggered, this, [this] { controller_->updateProfile(controller_->settings().activeProfile); });
    connect(UiText::action(subscriptions,localized("Tray","Open Profiles…")), &QAction::triggered, this, [this] { emit showPage(1); });
    menu_.addSeparator();

    // 页面只保留连接与设置；网站测试、规则、日志只走侧栏，不在托盘重复。
    connect(UiText::action(&menu_,localized("Tray","Connections…")), &QAction::triggered, this, [this] { emit showPage(4); });
    if(!controller_->appUpdateCandidate().isEmpty()||!controller_->availableAppUpdateVersion().isEmpty())
        connect(UiText::action(&menu_,controller_->appUpdateCandidate().isEmpty()?localized("Tray","Update available…"):localized("Tray","Update ready…")),&QAction::triggered,this,[this]{emit showSettingsTask("update");});
    connect(UiText::action(&menu_,localized("Tray","Settings…")), &QAction::triggered, this, [this] { emit showSettingsTask({}); });
    menu_.addSeparator();
    connect(UiText::action(&menu_,localized("Tray","Quit Banapig")), &QAction::triggered, this, &TrayController::exitRequested);
}
}
