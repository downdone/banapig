#include "UiTheme.h"
#include "TaskFooter.h"
// CONTRACT owner=ui layer=ui
// invariant: proxy TUN parameters and shared permission observation remain separate concerns
// forbidden: copying shared service state or consuming unrelated settings receipts
// lifecycle: inline draft survives fold and navigation; pending writes veto dismissal
// tests: tun_tests, flat_workspace_tests
// spec: docs/architecture.md
#include <QAbstractItemView>
#include <QApplication>
#include "WindowUiFactories.h"
#include "app/AppController.h"
#include "TaskWorkspace.h"
#include "TaskDialog.h"
#include "TunDialog.h"
#include "PrivilegeServicePanel.h"
#include "TaskSection.h"
#include "TaskColumns.h"
#include "FormLayout.h"
#include "ProxySwitch.h"
#include "domain/TunnelMetrics.h"
#include "SettingRow.h"
#include "CompactComboBox.h"
#include "DialogDraftGuard.h"
#include "domain/TunPolicy.h"
#include <QDialogButtonBox>
#include <QLabel>
#include <QCheckBox>
#include <QPushButton>
#include <QPlainTextEdit>
#include <QSpinBox>
#include <QScrollArea>
#include <QTableWidget>
#include <QHeaderView>
#include <QVBoxLayout>
#include <QFrame>
#include <QPointer>
#include <QStyle>
#include "SettingsDisclosure.h"
#include "TaskEmbedding.h"
#include "InlineDismiss.h"
namespace banapig {
TunDialog::TunDialog(AppController* c,QWidget* parent,bool inlineMode,PrivilegeServicePanel* sharedService):TaskDialog(parent),controller_(c),initial_(c->settings()),inlineMode_(inlineMode) {
    setAttribute(Qt::WA_DeleteOnClose);setObjectName("tunDialog");setWindowTitle("代理 TUN");
    if(!inlineMode)setTaskWindowKind(TaskWindowKind::Selection);
    TaskScrolling::declareEditorOwnsScrolling(this);
    auto* outer=new QVBoxLayout(this);outer->setContentsMargins(0,0,0,0);auto* body=new QWidget;
    auto* layout=new QVBoxLayout(body);layout->setContentsMargins(0,0,0,0);layout->setSpacing(UiTheme::Spacing3);
    QList<TaskSection*> sections;
    const auto group=[layout,inlineMode,&sections](const QString& name,const QString& key) {
        auto* section=new TaskSection(name);section->setProperty("taskGroup",key);section->setProperty("settingsCard",inlineMode);
        if(inlineMode)layout->addWidget(section);else sections.append(section);return section->body();
    };
    servicePanel_=sharedService;
    if(!servicePanel_) {auto* serviceGroup=group("代理网络权限","service");servicePanel_=new PrivilegeServicePanel(c,PrivilegeServicePanel::Scope::Proxy);serviceGroup->addWidget(servicePanel_);}

    if(!inlineMode&&!sharedService)servicePanel_->useTaskPresentation();
    auto* tunGroup=group("代理 TUN","mihomo");
    auto* form=inlineMode?nullptr:new FormLayout;
    if(form)tunGroup->addLayout(form);
    const auto addSetting=[inlineMode,form](QVBoxLayout* target,const QString& title,const QString& subtitle,QWidget* field,bool stacked,const QString& value,UiIcons::Glyph icon){
        if(inlineMode)WindowParts::settingRow(target,title,subtitle,field,stacked,value,icon);
        else form->addRow(title,field);
    };
    enabled_=new WindowParts::ProxySwitch;enabled_->setObjectName("tunEnabledDraft");enabled_->setChecked(initial_.tunEnabled);
    addSetting(tunGroup,"启用代理 TUN",{},enabled_,false,{},UiIcons::Glyph::Layers);
    stack_=new CompactComboBox;stack_->setObjectName("tunStack");stack_->addItem("混合","mixed");stack_->addItem("系统","system");stack_->addItem("gVisor","gvisor");stack_->setCurrentIndex(stack_->findData(initial_.tunStack));stack_->setMinimumWidth(UiTheme::SettingFieldWidth);
    addSetting(tunGroup,"协议栈",{},stack_,false,{},UiIcons::Glyph::Sliders);
    strict_=new WindowParts::ProxySwitch;strict_->setObjectName("tunStrictRoute");strict_->setChecked(initial_.tunStrictRoute);strict_->setToolTip("减少绕过虚拟网卡的流量；可能影响局域网或部分应用，默认关闭");
    auto* advancedLayout=tunGroup;
    if(inlineMode){
        auto* advanced=new SettingsDisclosure("高级参数",UiIcons::Glyph::Sliders);advanced->setObjectName("tunAdvancedSection");
        advanced->toggle()->setObjectName("tunAdvancedToggle");tunGroup->addWidget(advanced);advancedLayout=advanced->body();
    }
    addSetting(advancedLayout,"严格路由",{},strict_,false,{},UiIcons::Glyph::Route);
    mtu_=new QSpinBox; mtu_->setObjectName("tunMtu"); mtu_->setRange(1280,9000); mtu_->setButtonSymbols(QAbstractSpinBox::NoButtons); mtu_->setValue(initial_.tunMtu); mtu_->setFixedWidth(UiTheme::SettingFieldWidth);
    // P5 单位/建议值：此前 MTU 是一个没有单位的裸数字。后缀给单位，旁边的说明给建议区间，
    // 读屏从可访问名里也能读到单位。
    mtu_->setSuffix(" 字节"); mtu_->setAccessibleName("接口 MTU（字节）");
    mtu_->setToolTip("1280–9000 字节；有线/无线以太网通常 1500，PPPoE 常用 1492，跨境或叠加隧道可从 1420 起试");
    addSetting(advancedLayout,"MTU",{},mtu_,false,{},UiIcons::Glyph::Gauge);
    mtu_->setAccessibleName("接口 MTU（字节）");
    dnsHijack_=new WindowParts::ProxySwitch;dnsHijack_->setObjectName("tunDnsHijack");dnsHijack_->setChecked(initial_.tunDnsHijack);dnsHijack_->setToolTip("接管 DNS 53 端口");
    addSetting(advancedLayout,"DNS 接管",{},dnsHijack_,false,{},UiIcons::Glyph::Globe);
    routes_=new QPlainTextEdit(initial_.tunExcludeRoutes.join('\n')); routes_->setObjectName("tunExcludeRoutes"); routes_->setPlaceholderText("每行一个网段\n如 192.168.0.0/16"); routes_->setFixedHeight(UiTheme::linesHeight(routes_->font(),3));
    connect(UiTheme::notifier(),&UiTheme::AppearanceNotifier::changed,routes_,[this] { routes_->setFixedHeight(UiTheme::linesHeight(routes_->font(),3)); }); addSetting(advancedLayout,"排除网段",{},routes_,true,{},UiIcons::Glyph::List);
    auto* operations=new QHBoxLayout; auto* interfaces = WindowParts::button("查看网络接口…",WindowParts::ButtonTier::Quiet); interfaces->setObjectName("inspectNetworkInterfaces"); operations->addWidget(interfaces); cleanup_ = WindowParts::button("重试确认清理"); cleanup_->setObjectName("retryTunCleanup"); operations->addWidget(cleanup_); operations->addStretch(); advancedLayout->addLayout(operations);

    validation_=new QLabel; validation_->setObjectName("tunValidationError"); validation_->setTextFormat(Qt::PlainText); validation_->setWordWrap(true); tunGroup->addWidget(validation_);
    hint_=new QLabel; hint_->setTextFormat(Qt::PlainText); hint_->setWordWrap(true); hint_->setObjectName("secondaryText");UiTheme::applyTextRole(hint_,UiTheme::TextRole::Caption); if(!inlineMode){
        if(sections.size()==2)layout->addWidget(new TaskColumns(sections[0],sections[1]));else for(auto* section:sections)layout->addWidget(section);
    }
    layout->addWidget(hint_);outer->addWidget(body,1);
    auto* buttons=new TaskFooter(QDialogButtonBox::Close);buttons->setObjectName("tunOptionsActions"); buttons->button(QDialogButtonBox::Close)->setText("取消"); apply_=buttons->addButton("确认并生效",QDialogButtonBox::AcceptRole); apply_->setObjectName("applyTunOptions"); apply_->setProperty("primary",true); outer->addWidget(buttons);
    reset_=buttons->addButton("放弃修改",QDialogButtonBox::ResetRole);reset_->setObjectName("discardTunOptions");connect(reset_,&QPushButton::clicked,this,[this]{if(!waiting_)reloadDraft();});
    connect(buttons,&QDialogButtonBox::rejected,this,&QDialog::reject);
    connect(cleanup_,&QPushButton::clicked,this,[this] { waiting_=true; cleaning_=true; claim_.arm(OperationId::TunCleanupRetry,this); updateActions(); controller_->retryTunCleanup(); });
    connect(interfaces,&QPushButton::clicked,this,&TunDialog::showInterfaces); connect(apply_,&QPushButton::clicked,this,[this] { const auto options=draft(); if (!validTunOptions(options)) return; waiting_=true; applyingOptions_=true; claim_.arm(OperationId::TunSettings,this); updateActions(); controller_->updateTunSettings(options,tunOptionsJson(initial_)); }); connect(c,&AppController::stateChanged,this,&TunDialog::updateActions); connect(this,&QDialog::finished,this,[this] { claim_.disarm(); });
    connect(c,&AppController::operationFinished,this,[this](bool ok,const QString& text,OperationId id) { if (!claim_.onFinished(ok,text,id)) return; if (!waiting_) return; waiting_=false; const bool applied=applyingOptions_,cleaned=cleaning_; applyingOptions_=cleaning_=false; hint_->setText(ok?QString():text); if (ok&&applied) { reloadDraft(); if(!inlineMode_){accept();return;} } else if (ok&&cleaned) { initial_.tunEnabled=controller_->settings().tunEnabled; enabled_->setChecked(initial_.tunEnabled); } inspect(); });
    for (auto* check:{enabled_,strict_,dnsHijack_}) connect(check,&QCheckBox::toggled,this,&TunDialog::updateActions); connect(stack_,&QComboBox::currentIndexChanged,this,&TunDialog::updateActions); connect(mtu_,&QSpinBox::valueChanged,this,&TunDialog::updateActions); connect(routes_,&QPlainTextEdit::textChanged,this,&TunDialog::updateActions);
    connect(servicePanel_,&PrivilegeServicePanel::observed,this,[this](const Result& result) {known_=result.ok;service_=result.data;installed_=service_.value("installed").toBool();updateActions();});
    if(inlineMode_) {
        embedTaskEditor(this,parentWidget());setProperty("inlineSettings",true);setAttribute(Qt::WA_DeleteOnClose,false);setMaximumWidth(QWIDGETSIZE_MAX);setMinimumSize(0,0);setSizePolicy(QSizePolicy::Preferred,QSizePolicy::Maximum);
        layout->setContentsMargins(0,0,0,0);layout->setSpacing(UiTheme::PanelGap);layout->setAlignment(Qt::AlignTop);body->setSizePolicy(QSizePolicy::Preferred,QSizePolicy::Maximum);outer->setAlignment(Qt::AlignTop);outer->insertWidget(0,body);
        buttons->removeButton(buttons->button(QDialogButtonBox::Close));
        for(auto* button:buttons->findChildren<QPushButton*>())if(button->text()=="关闭")button->deleteLater();
        outer->removeWidget(buttons);tunGroup->addWidget(buttons);layout->removeWidget(hint_);tunGroup->addWidget(hint_);
    }
    DialogDraftGuard::protect(this,[this] { return tunOptionsJson(draft())!=tunOptionsJson(initial_)||!normalizeTunRoutes(routes_->toPlainText()).ok; },[this] { return waiting_; }); updateActions();inspect();
}
void TunDialog::reloadDraft() {
    initial_=controller_->settings();enabled_->setChecked(initial_.tunEnabled);stack_->setCurrentIndex(stack_->findData(initial_.tunStack));strict_->setChecked(initial_.tunStrictRoute);mtu_->setValue(initial_.tunMtu);dnsHijack_->setChecked(initial_.tunDnsHijack);routes_->setPlainText(initial_.tunExcludeRoutes.join('\n'));hint_->clear();updateActions();
}
void TunDialog::reject() {
    if(!inlineMode_){TaskDialog::reject();return;}
    retainDraftOnDismiss(this,[this]{auto* advanced=findChild<SettingsDisclosure*>("tunAdvancedSection");return advanced&&advanced->isExpanded()&&advanced->setExpanded(false);});
}
Settings TunDialog::draft() const { auto value=initial_; value.tunEnabled=enabled_->isChecked(); value.tunStack=stack_->currentData().toString(); value.tunStrictRoute=strict_->isChecked(); value.tunMtu=mtu_->value(); value.tunDnsHijack=dnsHijack_->isChecked(); value.tunExcludeRoutes.clear(); for (const auto& route:normalizeTunRoutes(routes_->toPlainText()).data.value("routes").toArray()) value.tunExcludeRoutes.append(route.toString()); return value; }
void TunDialog::inspect() {servicePanel_->inspect();}
void TunDialog::updateActions() {
    const auto& state=controller_->state();
    const auto wireGuard=controller_->tunnelDetail();
    const bool active=wireGuard.active, pendingWireGuard=wireGuard.cleanupPending;
    const bool wireGuardBusy=!wireGuard.phase.isEmpty();
    const bool idle=!state.busy&&!state.exiting&&!state.readOnly&&!waiting_;
    const bool pending=service_.value("session").toObject().value("cleanup_pending").toBool()||(service_.value("recovery_marker").toBool()&&!service_.value("session").toObject().value("active").toBool()); cleanup_->setVisible(pending||state.core==CoreState::Failed);cleanup_->setEnabled(idle&&known_&&installed_&&!state.ready&&(pending||state.core==CoreState::Failed));
    const auto checked=normalizeTunRoutes(routes_->toPlainText()); const auto options=draft(); const bool stale=tunOptionsJson(initial_)!=tunOptionsJson(controller_->settings()); const bool changed=tunOptionsJson(options)!=tunOptionsJson(initial_); validation_->setText(!checked.ok?checked.error:stale?QString("设置已更新；放弃修改可载入新值，当前草稿已保留"):enabled_->isChecked()&&known_&&installed_&&!service_.value("client_core_matches").toBool()?QString("启用需要随包锁定版本，请先在设置恢复随包内核"):QString());
    validation_->setVisible(!validation_->text().isEmpty());
    hint_->setVisible(!hint_->text().isEmpty());
    if(reset_){reset_->setText(stale?"放弃并载入新值":"放弃修改");reset_->setVisible(inlineMode_?(changed||!checked.ok||stale):stale);reset_->setEnabled(idle&&(changed||!checked.ok||stale));}
    if(inlineMode_)if(auto* actions=findChild<QDialogButtonBox*>("tunOptionsActions"))actions->setVisible(changed||!checked.ok||stale||waiting_||!hint_->text().isEmpty());
    const bool canEnableTun=!active&&!pendingWireGuard&&!wireGuardBusy;
    apply_->setEnabled(idle&&!stale&&checked.ok&&changed&&(!options.tunEnabled||(canEnableTun&&known_&&installed_&&service_.value("client_core_matches").toBool()))); enabled_->setEnabled(idle&&canEnableTun&&(installed_||initial_.tunEnabled)); for (auto* widget:QList<QWidget*>{stack_,strict_,mtu_,dnsHijack_,routes_}) widget->setEnabled(idle);
}
void TunDialog::showInterfaces() {
    auto* dialog=new TaskDialog(this); dialog->setAttribute(Qt::WA_DeleteOnClose); dialog->setObjectName("networkInterfacesDialog");dialog->setTaskWindowKind(TaskWindowKind::ListEditor); TaskScrolling::declareEditorOwnsScrolling(dialog); dialog->setWindowTitle("网络接口（只读）"); auto* layout=new QVBoxLayout(dialog); WindowParts::dialogInsets(layout);  auto* info=new QLabel("正在读取本机接口…"); info->setWordWrap(true); info->setTextFormat(Qt::PlainText); layout->addWidget(info); auto* table=WindowParts::table(0,3); table->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel); table->setHorizontalHeaderLabels({"接口","状态","本机地址"}); table->setEditTriggers(QAbstractItemView::NoEditTriggers); table->setShowGrid(false); table->verticalHeader()->hide(); table->horizontalHeader()->setSectionResizeMode(2,QHeaderView::Stretch); layout->addWidget(table,1); auto* buttons=new TaskFooter(QDialogButtonBox::Close); buttons->button(QDialogButtonBox::Close)->setText("关闭"); layout->addWidget(buttons); connect(buttons,&QDialogButtonBox::rejected,dialog,&QDialog::reject); presentTaskDialog(dialog); const QPointer<QDialog> guard(dialog);
    controller_->inspectNetworkInterfaces([guard,info,table](Result result) { if (!guard) return; if (!result.ok) { info->setText(result.error); return; } info->setText("IPv4 出口 · "+result.data.value("route_interface").toString("未知")); info->setToolTip("查询目标："+result.data.value("route_target").toString()+"。仅查询路由，不发送请求；TUN开启时可能为虚拟网卡。"); const auto rows=result.data.value("interfaces").toArray(); table->setRowCount(rows.size()); for (int i=0;i<rows.size();++i) { const auto item=rows[i].toObject(); QStringList addresses; for (const auto& address:item.value("addresses").toArray()) addresses.append(address.toString()); const QStringList cells{item.value("label").toString(),item.value("up").toBool()?QString("已启用"):QString("未启用"),addresses.join("\n")}; for (int col=0;col<cells.size();++col) { auto* cell=new QTableWidgetItem(cells[col]); cell->setToolTip(cells[col]); table->setItem(i,col,cell); } } table->resizeRowsToContents(); });
}
}
