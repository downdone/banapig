// CONTRACT owner=ui layer=ui
// invariant: one scoped service renderer; only Controller commands mutate OS; unknown is never ready
// forbidden: proxy TUN fields in tunnel context; unrelated receipts; ordinary-state technical prose
// lifecycle: parent-owned; async observations guarded by QPointer; completion claimed by operation ID
// tests: tun_tests, wireguard_ui
// spec: docs/design/banapig-vi.md
#include "PrivilegeServicePanel.h"
#include "app/AppController.h"
#include "WindowUiFactories.h"
#include "domain/TunnelMetrics.h"
#include <QLabel>
#include <QPushButton>
#include <QPlainTextEdit>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QMenu>
#include <QAction>
#include <QToolButton>
#include <QPointer>
#include <QMessageBox>
namespace banapig {
PrivilegeServicePanel::PrivilegeServicePanel(AppController* controller,Scope scope,QWidget* parent)
    :QWidget(parent),controller_(controller),scope_(scope) {
    setObjectName("networkPrivilegePanel");setSizePolicy(QSizePolicy::Preferred,QSizePolicy::Maximum);
    auto* layout=new QVBoxLayout(this);layout->setContentsMargins(0,0,0,0);layout->setSpacing(UiTheme::Spacing3);
    auto* row=new QHBoxLayout;row->setSpacing(UiTheme::Spacing2);
    status_=new QLabel("正在读取服务…");status_->setObjectName("tunServiceStatus");status_->setProperty("cardState",true);status_->setTextFormat(Qt::PlainText);status_->setWordWrap(true);UiTheme::applyTextRole(status_,UiTheme::TextRole::Body);row->addWidget(status_,1);layout->addLayout(row);
        refresh_=WindowParts::quietButton(UiIcons::icon(UiIcons::Glyph::Refresh),"刷新服务状态",row);refresh_->setObjectName("refreshTunService");
        auto* menu=new QMenu(this);
        repairAction_=menu->addAction("修复服务…");repairAction_->setObjectName("repairNetworkService");
        removeAction_=menu->addAction("移除服务…");removeAction_->setObjectName("removeNetworkService");
        repairAction_->setToolTip("需要 Windows 管理员授权");removeAction_->setToolTip("需要 Windows 管理员授权");
        if(scope_!=Scope::Proxy){verifyAction_=menu->addAction("核验隧道清理");verifyAction_->setObjectName("verifyWireGuardCleanup");}
        menu->addSeparator();detailsAction_=menu->addAction("技术详情");detailsAction_->setCheckable(true);
        more_=new WindowParts::ChevronToolButton;more_->setObjectName("networkServiceMore");more_->setProperty("quiet",true);more_->setProperty("iconOnly",true);more_->setIcon(UiIcons::icon(UiIcons::Glyph::More));more_->setIconSize(QSize(design::ShadowrocketStyle::icons.body,design::ShadowrocketStyle::icons.body));more_->setAccessibleName("服务选项");more_->setToolTip("服务选项");more_->setMenu(menu);more_->setPopupMode(QToolButton::InstantPopup);row->addWidget(more_);
        auto* actions=new QHBoxLayout;actions->setSpacing(UiTheme::Spacing2);layout->addLayout(actions);
        install_=WindowParts::button("安装服务…",WindowParts::ButtonTier::Primary);install_->setObjectName("installTunService");actions->addWidget(install_);
        repair_=WindowParts::button("修复服务…",WindowParts::ButtonTier::Primary);repair_->setObjectName("repairTunService");actions->addWidget(repair_);
        if(scope_!=Scope::Proxy){cleanup_=WindowParts::button("重试清理",WindowParts::ButtonTier::Primary);cleanup_->setObjectName("retryWireGuardCleanup");actions->addWidget(cleanup_);connect(cleanup_,&QPushButton::clicked,this,[this]{execute(OperationId::WireGuardDisconnect);});}
        authorization_=new QLabel("需要管理员授权");UiTheme::applyTextRole(authorization_,UiTheme::TextRole::Caption);authorization_->setProperty("secondary",true);actions->addWidget(authorization_);actions->addStretch();
        details_=new QLabel;details_->setObjectName("tunServiceDetails");details_->setTextFormat(Qt::PlainText);details_->setWordWrap(true);details_->setTextInteractionFlags(Qt::TextSelectableByMouse);layout->addWidget(details_);details_->hide();
        connect(detailsAction_,&QAction::toggled,details_,&QWidget::setVisible);
        connect(refresh_,&QPushButton::clicked,this,&PrivilegeServicePanel::inspect);
        connect(install_,&QPushButton::clicked,this,[this]{execute(OperationId::TunServiceManage);});
        connect(repair_,&QPushButton::clicked,this,[this]{execute(OperationId::TunServiceRepair);});connect(repairAction_,&QAction::triggered,this,[this]{execute(OperationId::TunServiceRepair);});
        connect(removeAction_,&QAction::triggered,this,[this]{if(QMessageBox::question(this,"移除网络权限服务","移除后代理 TUN 和隧道将无法使用此服务。已有配置保留，之后可以重新安装。继续？",QMessageBox::Yes|QMessageBox::No,QMessageBox::No)==QMessageBox::Yes)execute(OperationId::TunServiceManage,false);});
        if(verifyAction_)connect(verifyAction_,&QAction::triggered,this,[this]{execute(OperationId::WireGuardDisconnect);});
    hint_=new QLabel;hint_->setObjectName("networkServiceFeedback");hint_->setTextFormat(Qt::PlainText);hint_->setWordWrap(true);layout->addWidget(hint_);hint_->hide();
    connect(controller_,&AppController::stateChanged,this,&PrivilegeServicePanel::updateActions);connect(controller_,&AppController::wireGuardChanged,this,&PrivilegeServicePanel::updateActions);
    connect(controller_,&AppController::operationFinished,this,[this](bool ok,const QString& text,OperationId id){
        if(!claim_.onFinished(ok,text,id))return;waiting_=false;hint_->setText(ok?QString():text);hint_->setVisible(!ok);inspect();
    });
}
void PrivilegeServicePanel::useTaskPresentation(){
    taskPresentation_=true;more_->hide();detailsAction_->setVisible(false);details_->show();
    auto* actions=new QHBoxLayout;actions->setSpacing(UiTheme::Spacing2);
    WindowParts::actionButton(repairAction_,actions,"repairNetworkServiceButton");
    WindowParts::actionButton(removeAction_,actions,"removeNetworkServiceButton");
    if(verifyAction_)WindowParts::actionButton(verifyAction_,actions,"verifyNetworkCleanupButton");
    actions->addStretch();qobject_cast<QVBoxLayout*>(layout())->addLayout(actions);updateActions();
}
void PrivilegeServicePanel::execute(OperationId id,bool install) {
    if(waiting_)return;waiting_=true;claim_.arm(id,this);updateActions();
    if(id==OperationId::TunServiceRepair)controller_->repairTunService();
    else if(id==OperationId::WireGuardDisconnect)controller_->disconnectWireGuard(!(controller_->tunnelLink()&&controller_->tunnelLink()->session==LinkSession::CleanupPending));
    else controller_->manageTunService(install);
}
void PrivilegeServicePanel::inspect() {
    if(loading_)return;loading_=true;updateActions();const QPointer<PrivilegeServicePanel> guard(this);
    controller_->inspectTunService([guard](Result result){if(!guard)return;
        guard->loading_=false;guard->known_=result.ok;guard->installed_=result.data.value("installed").toBool();guard->observationError_=result.error;
        guard->running_=result.data.value("running").toBool();guard->proxyCapable_=result.data.value("core_matches").toBool();guard->wireGuardCapable_=result.data.value("wireguard").toBool();
        if(guard->details_){const auto data=result.data;const auto session=data.value("session").toObject();
            const auto fact=[&](const QString& key,const QString& yes,const QString& no){return !result.ok||!data.contains(key)?QString("未确认"):data.value(key).toBool()?yes:no;};
            const auto sessionFact=[&](const QString& key){return !result.ok||!session.contains(key)?QString("未确认"):session.value(key).toBool()?QString("是"):QString("否");};
            const QStringList lines{"服务版本："+data.value("version").toString("未知"),"WireGuard："+fact("wireguard","支持","不支持"),"内核匹配："+fact("core_matches","已确认","不匹配"),"活动会话："+sessionFact("active"),"清理待办："+sessionFact("cleanup_pending"),"恢复标记："+fact("recovery_marker","存在","无")};guard->details_->setText(lines.join('\n'));
        }
        guard->updateActions();emit guard->observed(result);
    });
}
void PrivilegeServicePanel::updateActions() {
    const auto& state=controller_->state();const auto tunnel=controller_->tunnelDetail();
    const bool active=tunnel.active,pending=tunnel.cleanupPending,busy=!tunnel.phase.isEmpty();
    const bool capable=scope_==Scope::Shared?(proxyCapable_&&wireGuardCapable_):scope_==Scope::WireGuard?wireGuardCapable_:proxyCapable_;
    const bool repair=known_&&installed_&&!capable;
    status_->setText(loading_?QString("正在检查…"):!known_?observationError_:!installed_?QString("尚未安装网络权限服务"):repair?QString("需要修复网络权限服务"):running_?QString("网络权限服务已就绪"):QString("已安装 · 按需启动"));
    const bool idle=!state.busy&&!state.exiting&&!state.readOnly&&!waiting_;
    const bool removable=!active&&!pending&&!busy&&!controller_->settings().tunEnabled&&!state.tunObserved&&state.core!=CoreState::Failed;
    install_->setVisible(known_&&!installed_);install_->setEnabled(idle&&removable&&!loading_);
    repair_->setVisible(repair);repair_->setEnabled(idle&&removable&&!loading_);
    authorization_->setVisible(known_&&(!installed_||repair));
    repairAction_->setVisible(taskPresentation_?!repair:known_&&installed_);removeAction_->setVisible(taskPresentation_||(known_&&installed_));
    repairAction_->setEnabled(known_&&installed_&&idle&&removable&&!loading_);removeAction_->setEnabled(known_&&installed_&&idle&&removable&&!loading_);
    const auto maintenanceHint=!known_?QString("请先读取服务状态"):!installed_?QString("尚未安装服务"):!removable?QString("请先关闭代理 TUN 和隧道，并等待清理结束"):QString("需要 Windows 管理员授权");
    repairAction_->setToolTip(maintenanceHint);removeAction_->setToolTip(maintenanceHint);
    refresh_->setEnabled(!loading_&&!waiting_);detailsAction_->setEnabled(known_);
    if(cleanup_){const bool allowed=!active&&!busy&&idle&&!state.tunObserved&&!controller_->settings().tunEnabled;
        cleanup_->setVisible(pending);cleanup_->setEnabled(allowed&&pending);verifyAction_->setVisible(known_&&installed_&&capable);verifyAction_->setEnabled(allowed);
    }
    hint_->setVisible(!hint_->text().isEmpty());
}
}
