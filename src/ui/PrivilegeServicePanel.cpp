#include <QCoreApplication>
// CONTRACT owner=ui layer=ui
// invariant: one scoped service renderer; only Controller commands mutate OS; unknown is never ready
// forbidden: proxy TUN fields in tunnel context; unrelated receipts; ordinary-state technical prose
// lifecycle: parent-owned; async observations guarded by QPointer; completion claimed by operation ID
// tests: tun_tests, wireguard_ui
// spec: docs/design/banapig-vi.md
#include "PrivilegeServicePanel.h"
#include "common/TranslationScope.h"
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
    status_=new QLabel(QCoreApplication::translate("Settings","Reading service…"));status_->setObjectName("tunServiceStatus");status_->setProperty("cardState",true);status_->setTextFormat(Qt::PlainText);status_->setWordWrap(true);UiTheme::applyTextRole(status_,UiTheme::TextRole::Body);row->addWidget(status_,1);layout->addLayout(row);
        refresh_=WindowParts::quietButton(UiIcons::icon(UiIcons::Glyph::Refresh),QCoreApplication::translate("Settings","Refresh service status"),row);refresh_->setObjectName("refreshTunService");
        auto* menu=new QMenu(this);
        repairAction_=menu->addAction(QCoreApplication::translate("Settings","Repair service…"));repairAction_->setObjectName("repairNetworkService");
        removeAction_=menu->addAction(QCoreApplication::translate("Settings","Remove service…"));removeAction_->setObjectName("removeNetworkService");
        repairAction_->setToolTip(QCoreApplication::translate("Settings","Requires Windows administrator permission"));removeAction_->setToolTip(QCoreApplication::translate("Settings","Requires Windows administrator permission"));
        if(scope_!=Scope::Proxy){verifyAction_=menu->addAction(QCoreApplication::translate("Settings","Verify tunnel cleanup"));verifyAction_->setObjectName("verifyWireGuardCleanup");}
        menu->addSeparator();detailsAction_=menu->addAction(QCoreApplication::translate("Settings","Technical details"));detailsAction_->setCheckable(true);
        more_=new WindowParts::ChevronToolButton;more_->setObjectName("networkServiceMore");more_->setProperty("quiet",true);more_->setProperty("iconOnly",true);more_->setIcon(UiIcons::icon(UiIcons::Glyph::More));more_->setIconSize(QSize(design::ShadowrocketStyle::icons.body,design::ShadowrocketStyle::icons.body));more_->setAccessibleName(QCoreApplication::translate("Settings","Service options"));more_->setToolTip(QCoreApplication::translate("Settings","Service options"));more_->setMenu(menu);more_->setPopupMode(QToolButton::InstantPopup);row->addWidget(more_);
        primaryActions_=new QWidget(this);auto* actions=new QHBoxLayout(primaryActions_);actions->setContentsMargins(0,0,0,0);actions->setSpacing(UiTheme::Spacing2);layout->addWidget(primaryActions_);
        install_=WindowParts::button(QCoreApplication::translate("Settings","Install service…"),WindowParts::ButtonTier::Primary);install_->setObjectName("installTunService");actions->addWidget(install_);
        repair_=WindowParts::button(QCoreApplication::translate("Settings","Repair service…"),WindowParts::ButtonTier::Primary);repair_->setObjectName("repairTunService");actions->addWidget(repair_);
        if(scope_!=Scope::Proxy){cleanup_=WindowParts::button(QCoreApplication::translate("Settings","Retry cleanup"),WindowParts::ButtonTier::Primary);cleanup_->setObjectName("retryWireGuardCleanup");actions->addWidget(cleanup_);connect(cleanup_,&QPushButton::clicked,this,[this]{execute(OperationId::WireGuardDisconnect);});}
        authorization_=new QLabel(QCoreApplication::translate("Settings","Requires administrator permission"));UiTheme::applyTextRole(authorization_,UiTheme::TextRole::Caption);authorization_->setProperty("secondary",true);actions->addWidget(authorization_);actions->addStretch();
        details_=new QLabel;details_->setObjectName("tunServiceDetails");details_->setTextFormat(Qt::PlainText);details_->setWordWrap(true);details_->setTextInteractionFlags(Qt::TextSelectableByMouse);layout->addWidget(details_);details_->hide();
        connect(detailsAction_,&QAction::toggled,details_,[this](bool checked){details_->setVisible(checked&&!details_->text().isEmpty());});
        connect(refresh_,&QPushButton::clicked,this,&PrivilegeServicePanel::inspect);
        connect(install_,&QPushButton::clicked,this,[this]{execute(OperationId::TunServiceManage);});
        connect(repair_,&QPushButton::clicked,this,[this]{execute(OperationId::TunServiceRepair);});connect(repairAction_,&QAction::triggered,this,[this]{execute(OperationId::TunServiceRepair);});
        connect(removeAction_,&QAction::triggered,this,[this]{if(QMessageBox::question(this,QCoreApplication::translate("Settings","Remove network permission service"),QCoreApplication::translate("Settings","Proxy TUN and tunnels will not be able to use this service after removal. Profiles are kept and you can reinstall later. Continue?"),QMessageBox::Yes|QMessageBox::No,QMessageBox::No)==QMessageBox::Yes)execute(OperationId::TunServiceManage,false);});
        if(verifyAction_)connect(verifyAction_,&QAction::triggered,this,[this]{execute(OperationId::WireGuardDisconnect);});
    hint_=new QLabel;hint_->setObjectName("networkServiceFeedback");hint_->setTextFormat(Qt::PlainText);hint_->setWordWrap(true);layout->addWidget(hint_);hint_->hide();
    connect(controller_,&AppController::stateChanged,this,&PrivilegeServicePanel::updateActions);connect(controller_,&AppController::wireGuardChanged,this,&PrivilegeServicePanel::updateActions);
    connect(controller_,&AppController::operationFinished,this,[this](bool ok,const QString& text,OperationId id){
        if(!claim_.onFinished(ok,text,id))return;waiting_=false;hint_->setText(ok?QString():text);hint_->setVisible(!ok);inspect();
    });
    auto* language=new TranslationScope(this);language->bind(this,[this]{
        refresh_->setAccessibleName(QCoreApplication::translate("Settings","Refresh service status"));refresh_->setToolTip(QCoreApplication::translate("Settings","Refresh service status"));
        install_->setText(QCoreApplication::translate("Settings","Install service…"));repair_->setText(QCoreApplication::translate("Settings","Repair service…"));repairAction_->setText(QCoreApplication::translate("Settings","Repair service…"));removeAction_->setText(QCoreApplication::translate("Settings","Remove service…"));
        if(cleanup_)cleanup_->setText(QCoreApplication::translate("Settings","Retry cleanup"));if(verifyAction_)verifyAction_->setText(QCoreApplication::translate("Settings","Verify tunnel cleanup"));
        detailsAction_->setText(QCoreApplication::translate("Settings","Technical details"));more_->setAccessibleName(QCoreApplication::translate("Settings","Service options"));more_->setToolTip(QCoreApplication::translate("Settings","Service options"));authorization_->setText(QCoreApplication::translate("Settings","Requires administrator permission"));
        updateActions();renderDetails();
    });
}
void PrivilegeServicePanel::useTaskPresentation(){
    taskPresentation_=true;UiTheme::applyTextRole(details_,UiTheme::TextRole::Caption);details_->setProperty("secondary",true);more_->hide();detailsAction_->setVisible(false);details_->show();
    auto* actions=new QHBoxLayout;actions->setSpacing(UiTheme::Spacing2);
    WindowParts::actionButton(repairAction_,actions,"repairNetworkServiceButton");
    WindowParts::actionButton(removeAction_,actions,"removeNetworkServiceButton");
    if(verifyAction_)WindowParts::actionButton(verifyAction_,actions,"verifyNetworkCleanupButton");
    actions->addStretch();qobject_cast<QVBoxLayout*>(layout())->addLayout(actions);renderDetails();updateActions();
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
        guard->observation_=result;
        guard->running_=result.data.value("running").toBool();guard->proxyCapable_=result.data.value("core_matches").toBool();guard->wireGuardCapable_=result.data.value("wireguard").toBool();
        guard->renderDetails();
        guard->updateActions();emit guard->observed(result);
    });
}
void PrivilegeServicePanel::renderDetails(){
    if(!details_)return;const auto& result=observation_;const auto data=result.data;const auto session=data.value("session").toObject();
    // Missing observations are not user-facing states; list only facts actually returned for this scope.
    QStringList lines;
    if(result.ok){
        if(data.contains("version"))lines.append(QCoreApplication::translate("Settings","Service version: ")+data.value("version").toString());
        if(scope_!=Scope::Proxy&&data.contains("wireguard"))lines.append(QCoreApplication::translate("Settings","WireGuard: ")+(data.value("wireguard").toBool()?QCoreApplication::translate("Settings","Supported"):QCoreApplication::translate("Settings","Unsupported")));
        if(scope_!=Scope::WireGuard&&data.contains("core_matches"))lines.append(QCoreApplication::translate("Settings","Core match: ")+(data.value("core_matches").toBool()?QCoreApplication::translate("Settings","Confirmed"):QCoreApplication::translate("Settings","Mismatch")));
        for(const auto& item:QList<QPair<QString,QString>>{{"active",QCoreApplication::translate("Settings","Active session: ")},{"cleanup_pending",QCoreApplication::translate("Settings","Cleanup pending: ")}})
            if(session.contains(item.first))lines.append(item.second+(session.value(item.first).toBool()?QCoreApplication::translate("Settings","Yes"):QCoreApplication::translate("Settings","No")));
        if(data.contains("recovery_marker"))lines.append(QCoreApplication::translate("Settings","Recovery marker: ")+(data.value("recovery_marker").toBool()?QCoreApplication::translate("Settings","Present"):QCoreApplication::translate("Settings","None")));
    }
    details_->setText(lines.join(taskPresentation_?QStringLiteral(" · "):QStringLiteral("\n")));details_->setVisible(!lines.isEmpty()&&(taskPresentation_||detailsAction_->isChecked()));
}
void PrivilegeServicePanel::updateActions() {
    const auto& state=controller_->state();const auto tunnel=controller_->tunnelDetail();
    const bool active=tunnel.active,pending=tunnel.cleanupPending,busy=!tunnel.phase.isEmpty();
    const bool capable=scope_==Scope::Shared?(proxyCapable_&&wireGuardCapable_):scope_==Scope::WireGuard?wireGuardCapable_:proxyCapable_;
    const bool repair=known_&&installed_&&!capable;
    status_->setText(loading_?QCoreApplication::translate("Settings","Checking…"):!known_?observationError_:!installed_?QCoreApplication::translate("Settings","Network permission service is not installed"):repair?QCoreApplication::translate("Settings","Network permission service needs repair"):running_?QCoreApplication::translate("Settings","Network permission service is ready"):QCoreApplication::translate("Settings","Installed · starts when needed"));
    const bool idle=!state.busy&&!state.exiting&&!state.readOnly&&!waiting_;
    const bool removable=!active&&!pending&&!busy&&!controller_->settings().tunEnabled&&!state.tunObserved&&state.core!=CoreState::Failed;
    install_->setVisible(known_&&!installed_);install_->setEnabled(idle&&removable&&!loading_);
    repair_->setVisible(repair);repair_->setEnabled(idle&&removable&&!loading_);
    authorization_->setVisible(known_&&(!installed_||repair));
    primaryActions_->setVisible((known_&&(!installed_||repair))||(cleanup_&&pending));
    repairAction_->setVisible(taskPresentation_?!repair:known_&&installed_);removeAction_->setVisible(taskPresentation_||(known_&&installed_));
    repairAction_->setEnabled(known_&&installed_&&idle&&removable&&!loading_);removeAction_->setEnabled(known_&&installed_&&idle&&removable&&!loading_);
    const auto maintenanceHint=!known_?QCoreApplication::translate("Settings","Read the service status first"):!installed_?QCoreApplication::translate("Settings","Service is not installed"):!removable?QCoreApplication::translate("Settings","Turn off proxy TUN and tunnels, then wait for cleanup to finish"):QCoreApplication::translate("Settings","Requires Windows administrator permission");
    repairAction_->setToolTip(maintenanceHint);removeAction_->setToolTip(maintenanceHint);
    refresh_->setEnabled(!loading_&&!waiting_);detailsAction_->setEnabled(known_);
    if(cleanup_){const bool allowed=!active&&!busy&&idle&&!state.tunObserved&&!controller_->settings().tunEnabled;
        cleanup_->setVisible(pending);cleanup_->setEnabled(allowed&&pending);verifyAction_->setVisible(known_&&installed_&&capable);verifyAction_->setEnabled(allowed);
    }
    hint_->setVisible(!hint_->text().isEmpty());
}
}
