#include <QCoreApplication>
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
#include "common/TranslationScope.h"
#include <QSignalBlocker>
#include <memory>
#include <optional>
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
    setAttribute(Qt::WA_DeleteOnClose);setObjectName("tunDialog");setWindowTitle(QCoreApplication::translate("Tun","Proxy TUN"));
    if(!inlineMode)setTaskWindowKind(TaskWindowKind::Selection);
    TaskScrolling::declareEditorOwnsScrolling(this);
    auto* language=new TranslationScope(this);
    auto* outer=new QVBoxLayout(this);outer->setContentsMargins(0,0,0,0);auto* body=new QWidget;
    auto* layout=new QVBoxLayout(body);layout->setContentsMargins(0,0,0,0);layout->setSpacing(UiTheme::Spacing3);
    QList<TaskSection*> sections;
    const auto group=[layout,inlineMode,&sections,language](const QString& name,const QString& key) {
        auto* section=new TaskSection(name);section->setProperty("taskGroup",key);section->setProperty("settingsCard",inlineMode);
        language->bind(section,[section,key]{section->heading()->setText(key=="service"?QCoreApplication::translate("Tun","Proxy network permissions"):QCoreApplication::translate("Tun","Proxy TUN"));});
        if(inlineMode)layout->addWidget(section);else sections.append(section);return section->body();
    };
    servicePanel_=sharedService;
    if(!servicePanel_) {auto* serviceGroup=group(QCoreApplication::translate("Tun","Proxy network permissions"),"service");servicePanel_=new PrivilegeServicePanel(c,PrivilegeServicePanel::Scope::Proxy);serviceGroup->addWidget(servicePanel_);}

    if(!inlineMode&&!sharedService)servicePanel_->useTaskPresentation();
    auto* tunGroup=group(QCoreApplication::translate("Tun","Proxy TUN"),"mihomo");
    auto* form=inlineMode?nullptr:new FormLayout;auto* routingForm=inlineMode?nullptr:new FormLayout;
    if(form){
        auto* basic=new QWidget;basic->setObjectName("tunBasicFields");basic->setLayout(form);
        auto* routing=new QWidget;routing->setObjectName("tunRoutingFields");routing->setLayout(routingForm);
        tunGroup->addWidget(new TaskColumns(basic,routing));
    }
    const auto addSetting=[inlineMode,form,routingForm](QVBoxLayout* target,const QString& title,const QString& subtitle,QWidget* field,bool stacked,const QString& value,UiIcons::Glyph icon){
        if(inlineMode)WindowParts::settingRow(target,title,subtitle,field,stacked,value,icon);
        else if(stacked){
            // Multiline inputs own a full-width block, not the short-form wrapping budget.
            auto* label=new QLabel(title);label->setObjectName(field->objectName()+"Label");label->setBuddy(field);label->setWordWrap(true);
            UiTheme::applyTextRole(label,UiTheme::TextRole::Body);target->addWidget(label);target->addWidget(field);field->setAccessibleName(title);
        }else {const bool routing=field->objectName()=="tunStrictRoute"||field->objectName()=="tunMtu";(routing?routingForm:form)->addRow(title,field);}
    };
    enabled_=new WindowParts::ProxySwitch;enabled_->setObjectName("tunEnabledDraft");enabled_->setChecked(initial_.tunEnabled);
    addSetting(tunGroup,QCoreApplication::translate("Tun","Enable TUN"),{},enabled_,false,{},UiIcons::Glyph::Layers);
    stack_=new CompactComboBox;stack_->setObjectName("tunStack");stack_->addItem(QCoreApplication::translate("Tun","Mixed"),"mixed");stack_->addItem(QCoreApplication::translate("Tun","System"),"system");stack_->addItem("gVisor","gvisor");stack_->setCurrentIndex(stack_->findData(initial_.tunStack));stack_->setMinimumWidth(UiTheme::SettingFieldWidth);applyFieldWidth(stack_,FieldWidth::Medium);
    addSetting(tunGroup,QCoreApplication::translate("Tun","Network stack"),{},stack_,false,{},UiIcons::Glyph::Sliders);
    strict_=new WindowParts::ProxySwitch;strict_->setObjectName("tunStrictRoute");strict_->setChecked(initial_.tunStrictRoute);strict_->setToolTip(QCoreApplication::translate("Tun","Reduce traffic bypassing the virtual adapter; may affect LAN access or some apps. Off by default."));
    auto* advancedLayout=tunGroup;
    if(inlineMode){
        auto* advanced=new SettingsDisclosure(QCoreApplication::translate("Tun","Advanced options"),UiIcons::Glyph::Sliders);advanced->setObjectName("tunAdvancedSection");
        advanced->toggle()->setObjectName("tunAdvancedToggle");tunGroup->addWidget(advanced);advancedLayout=advanced->body();
    }
    addSetting(advancedLayout,QCoreApplication::translate("Tun","Strict routing"),{},strict_,false,{},UiIcons::Glyph::Route);
    mtu_=new QSpinBox; mtu_->setObjectName("tunMtu"); mtu_->setRange(1280,9000); mtu_->setButtonSymbols(QAbstractSpinBox::NoButtons); mtu_->setValue(initial_.tunMtu); mtu_->setFixedWidth(UiTheme::SettingFieldWidth);
    // P5 单位/建议值：此前 MTU 是一个没有单位的裸数字。后缀给单位，旁边的说明给建议区间，
    // 读屏从可访问名里也能读到单位。
    mtu_->setSuffix(QCoreApplication::translate("Tun"," bytes")); mtu_->setAccessibleName(QCoreApplication::translate("Tun","Interface MTU (bytes)"));
    mtu_->setToolTip(QCoreApplication::translate("Tun","1280–9000 bytes; Ethernet/Wi-Fi usually uses 1500, PPPoE 1492. Try 1420 for nested or long-distance tunnels."));
    addSetting(advancedLayout,"MTU",{},mtu_,false,{},UiIcons::Glyph::Gauge);
    mtu_->setAccessibleName(QCoreApplication::translate("Tun","Interface MTU (bytes)"));
    dnsHijack_=new WindowParts::ProxySwitch;dnsHijack_->setObjectName("tunDnsHijack");dnsHijack_->setChecked(initial_.tunDnsHijack);dnsHijack_->setToolTip(QCoreApplication::translate("Tun","Intercept DNS port 53"));
    addSetting(advancedLayout,QCoreApplication::translate("Tun","Intercept DNS"),{},dnsHijack_,false,{},UiIcons::Glyph::Globe);
    routes_=new QPlainTextEdit(initial_.tunExcludeRoutes.join('\n')); routes_->setObjectName("tunExcludeRoutes"); routes_->setPlaceholderText(QCoreApplication::translate("Tun","One subnet per line\nFor example 192.168.0.0/16")); routes_->setFixedHeight(UiTheme::linesHeight(routes_->font(),3));
    connect(UiTheme::notifier(),&UiTheme::AppearanceNotifier::changed,routes_,[this] { routes_->setFixedHeight(UiTheme::linesHeight(routes_->font(),3)); }); addSetting(advancedLayout,QCoreApplication::translate("Tun","Excluded subnets"),{},routes_,true,{},UiIcons::Glyph::List);
    auto* operations=new QHBoxLayout; auto* interfaces = WindowParts::button(QCoreApplication::translate("Tun","View network interfaces…"),WindowParts::ButtonTier::Quiet); interfaces->setObjectName("inspectNetworkInterfaces"); operations->addWidget(interfaces); cleanup_ = WindowParts::button(QCoreApplication::translate("Tun","Retry cleanup verification")); cleanup_->setObjectName("retryTunCleanup"); operations->addWidget(cleanup_); operations->addStretch(); advancedLayout->addLayout(operations);

    validation_=new QLabel; validation_->setObjectName("tunValidationError"); validation_->setTextFormat(Qt::PlainText); validation_->setWordWrap(true); tunGroup->addWidget(validation_);
    hint_=new QLabel; hint_->setTextFormat(Qt::PlainText); hint_->setWordWrap(true); hint_->setObjectName("secondaryText");UiTheme::applyTextRole(hint_,UiTheme::TextRole::Caption); if(!inlineMode){
        for(auto* section:sections)layout->addWidget(section);
    }
    layout->addWidget(hint_);outer->addWidget(body,1);
    auto* buttons=new TaskFooter(QDialogButtonBox::Close);buttons->setObjectName("tunOptionsActions"); buttons->setActionText(QDialogButtonBox::Close,QCoreApplication::translate("Tun","Cancel")); apply_=buttons->addButton(QCoreApplication::translate("Tun","Confirm and apply"),QDialogButtonBox::AcceptRole); apply_->setObjectName("applyTunOptions"); apply_->setProperty("primary",true); outer->addWidget(buttons);
    reset_=buttons->addButton(QCoreApplication::translate("Tun","Discard changes"),QDialogButtonBox::ResetRole);reset_->setObjectName("discardTunOptions");connect(reset_,&QPushButton::clicked,this,[this]{if(!waiting_)reloadDraft();});
    connect(buttons,&QDialogButtonBox::rejected,this,&QDialog::reject);
    connect(cleanup_,&QPushButton::clicked,this,[this] { waiting_=true; cleaning_=true; claim_.arm(OperationId::TunCleanupRetry,this); updateActions(); controller_->retryTunCleanup(); });
    connect(interfaces,&QPushButton::clicked,this,&TunDialog::showInterfaces); connect(apply_,&QPushButton::clicked,this,[this] { const auto options=draft(); if (!validTunOptions(options)) return; waiting_=true; applyingOptions_=true; claim_.arm(OperationId::TunSettings,this); updateActions(); controller_->updateTunSettings(options,tunOptionsJson(initial_)); }); connect(c,&AppController::stateChanged,this,&TunDialog::updateActions); connect(this,&QDialog::finished,this,[this] { claim_.disarm(); });
    connect(c,&AppController::operationFinished,this,[this](bool ok,const QString& text,OperationId id) { if (!claim_.onFinished(ok,text,id)) return; if (!waiting_) return; waiting_=false; const bool applied=applyingOptions_,cleaned=cleaning_; applyingOptions_=cleaning_=false; hint_->setText(ok?QString():text); if (ok&&applied) { reloadDraft(); if(!inlineMode_){accept();return;} } else if (ok&&cleaned) { initial_.tunEnabled=controller_->settings().tunEnabled; enabled_->setChecked(initial_.tunEnabled); } inspect(); });
    for (auto* check:{enabled_,strict_,dnsHijack_}) connect(check,&QCheckBox::toggled,this,&TunDialog::updateActions); connect(stack_,&QComboBox::currentIndexChanged,this,&TunDialog::updateActions); connect(mtu_,&QSpinBox::valueChanged,this,&TunDialog::updateActions); connect(routes_,&QPlainTextEdit::textChanged,this,&TunDialog::updateActions);
    connect(servicePanel_,&PrivilegeServicePanel::observed,this,[this](const Result& result) {known_=result.ok;service_=result.data;installed_=service_.value("installed").toBool();updateActions();});
    if(inlineMode_) {
        embedTaskEditor(this,parentWidget());setProperty("inlineSettings",true);setAttribute(Qt::WA_DeleteOnClose,false);setMaximumWidth(QWIDGETSIZE_MAX);setMinimumSize(0,0);setSizePolicy(QSizePolicy::Preferred,QSizePolicy::Maximum);
        layout->setContentsMargins(0,0,0,0);UiTheme::bindSpacing(layout,UiTheme::LayoutRhythm::Sections);layout->setAlignment(Qt::AlignTop);body->setSizePolicy(QSizePolicy::Preferred,QSizePolicy::Maximum);outer->setAlignment(Qt::AlignTop);outer->insertWidget(0,body);
        auto* close=buttons->button(QDialogButtonBox::Close);buttons->removeButton(close);close->deleteLater();
        outer->removeWidget(buttons);tunGroup->addWidget(buttons);layout->removeWidget(hint_);tunGroup->addWidget(hint_);
    }
    DialogDraftGuard::protect(this,[this] { return tunOptionsJson(draft())!=tunOptionsJson(initial_)||!normalizeTunRoutes(routes_->toPlainText()).ok; },[this] { return waiting_; }); updateActions();inspect();
    language->bind(this,[this,form,routingForm,interfaces,buttons]{
        setWindowTitle(QCoreApplication::translate("Tun","Proxy TUN"));
        const QList<QPair<QWidget*,QString>> labels{{enabled_,QCoreApplication::translate("Tun","Enable TUN")},{stack_,QCoreApplication::translate("Tun","Network stack")},{strict_,QCoreApplication::translate("Tun","Strict routing")},{mtu_,"MTU"},{dnsHijack_,QCoreApplication::translate("Tun","Intercept DNS")},{routes_,QCoreApplication::translate("Tun","Excluded subnets")}};
        for(const auto& item:labels){if(form){auto* label=qobject_cast<QLabel*>(form->labelForField(item.first));if(!label)label=qobject_cast<QLabel*>(routingForm->labelForField(item.first));if(!label)label=findChild<QLabel*>(item.first->objectName()+"Label");if(label)label->setText(item.second);item.first->setAccessibleName(item.second);}else WindowParts::setSettingRowText(item.first,item.second);}
        {const QSignalBlocker block(stack_);stack_->setItemText(0,QCoreApplication::translate("Tun","Mixed"));stack_->setItemText(1,QCoreApplication::translate("Tun","System"));}
        {const QSignalBlocker block(mtu_);mtu_->setSuffix(QCoreApplication::translate("Tun"," bytes"));}mtu_->setAccessibleName(QCoreApplication::translate("Tun","Interface MTU (bytes)"));
        strict_->setToolTip(QCoreApplication::translate("Tun","Reduce traffic bypassing the virtual adapter; may affect LAN access or some apps. Off by default."));mtu_->setToolTip(QCoreApplication::translate("Tun","1280–9000 bytes; Ethernet/Wi-Fi usually uses 1500, PPPoE 1492. Try 1420 for nested or long-distance tunnels."));
        dnsHijack_->setToolTip(QCoreApplication::translate("Tun","Intercept DNS port 53"));routes_->setPlaceholderText(QCoreApplication::translate("Tun","One subnet per line\nFor example 192.168.0.0/16"));
        if(auto* advanced=findChild<SettingsDisclosure*>("tunAdvancedSection"))advanced->setTitle(QCoreApplication::translate("Tun","Advanced options"));
        interfaces->setText(QCoreApplication::translate("Tun","View network interfaces…"));cleanup_->setText(QCoreApplication::translate("Tun","Retry cleanup verification"));apply_->setText(QCoreApplication::translate("Tun","Confirm and apply"));buttons->setActionText(QDialogButtonBox::Close,QCoreApplication::translate("Tun","Cancel"));updateActions();
    });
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
    const auto checked=normalizeTunRoutes(routes_->toPlainText()); const auto options=draft(); const bool stale=tunOptionsJson(initial_)!=tunOptionsJson(controller_->settings()); const bool changed=tunOptionsJson(options)!=tunOptionsJson(initial_); validation_->setText(!checked.ok?checked.error:stale?QCoreApplication::translate("Tun","Settings changed. Discard your edits to load the new values; your draft is kept."):enabled_->isChecked()&&known_&&installed_&&!service_.value("client_core_matches").toBool()?QCoreApplication::translate("Tun","Restore the bundled core in settings before enabling TUN"):QString());
    validation_->setVisible(!validation_->text().isEmpty());
    hint_->setVisible(!hint_->text().isEmpty());
    if(reset_){reset_->setText(stale?QCoreApplication::translate("Tun","Discard and reload"):QCoreApplication::translate("Tun","Discard changes"));reset_->setVisible(inlineMode_?(changed||!checked.ok||stale):stale);reset_->setEnabled(idle&&(changed||!checked.ok||stale));}
    if(inlineMode_)if(auto* actions=findChild<QDialogButtonBox*>("tunOptionsActions"))actions->setVisible(changed||!checked.ok||stale||waiting_||!hint_->text().isEmpty());
    const bool canEnableTun=!active&&!pendingWireGuard&&!wireGuardBusy;
    apply_->setEnabled(idle&&!stale&&checked.ok&&changed&&(!options.tunEnabled||(canEnableTun&&known_&&installed_&&service_.value("client_core_matches").toBool()))); enabled_->setEnabled(idle&&canEnableTun&&(installed_||initial_.tunEnabled)); for (auto* widget:QList<QWidget*>{stack_,strict_,mtu_,dnsHijack_,routes_}) widget->setEnabled(idle);
}
void TunDialog::showInterfaces() {
    auto* dialog=new TaskDialog(this);dialog->setAttribute(Qt::WA_DeleteOnClose);dialog->setObjectName("networkInterfacesDialog");dialog->setTaskWindowKind(TaskWindowKind::ListEditor);TaskScrolling::declareEditorOwnsScrolling(dialog);
    auto* layout=new QVBoxLayout(dialog);WindowParts::dialogInsets(layout);auto* info=new QLabel;info->setWordWrap(true);info->setTextFormat(Qt::PlainText);layout->addWidget(info);
    auto* table=WindowParts::table(0,3);table->setObjectName("networkInterfacesTable");table->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);table->setEditTriggers(QAbstractItemView::NoEditTriggers);table->setShowGrid(false);table->verticalHeader()->hide();table->horizontalHeader()->setSectionResizeMode(2,QHeaderView::Stretch);layout->addWidget(table,1);
    auto* buttons=new TaskFooter(QDialogButtonBox::Close);layout->addWidget(buttons);connect(buttons,&QDialogButtonBox::rejected,dialog,&QDialog::reject);
    auto observation=std::make_shared<std::optional<Result>>();
    const auto render=[dialog,info,table,buttons,observation]{
        dialog->setWindowTitle(QCoreApplication::translate("Tun","Network interfaces (read-only)"));table->setHorizontalHeaderLabels({QCoreApplication::translate("Tun","Interface"),QCoreApplication::translate("Tun","Status"),QCoreApplication::translate("Tun","Local addresses")});buttons->setActionText(QDialogButtonBox::Close,QCoreApplication::translate("Tun","Close"));
        if(!*observation){info->setText(QCoreApplication::translate("Tun","Reading local interfaces…"));return;}const auto& result=**observation;
        if(!result.ok){info->setText(result.error);return;}
        info->setText(QCoreApplication::translate("Tun","IPv4 egress · %1").arg(result.data.value("route_interface").toString(QCoreApplication::translate("Tun","Unknown"))));
        info->setToolTip(QCoreApplication::translate("Tun","Route lookup target: %1. No request is sent; the interface may be virtual while TUN is enabled.").arg(result.data.value("route_target").toString()));
        for(int row=0;row<table->rowCount();++row)if(auto* state=table->item(row,1)){state->setText(state->data(Qt::UserRole).toBool()?QCoreApplication::translate("Tun","Enabled"):QCoreApplication::translate("Tun","Disabled"));state->setToolTip(state->text());}
    };
    auto* language=new TranslationScope(dialog);language->bind(dialog,render);render();presentTaskDialog(dialog);const QPointer<QDialog> guard(dialog);
    controller_->inspectNetworkInterfaces([guard,table,observation,render](Result result){
        if(!guard)return;*observation=result;
        if(result.ok){const auto rows=result.data.value("interfaces").toArray();table->setRowCount(rows.size());
            for(int row=0;row<rows.size();++row){const auto item=rows[row].toObject();QStringList addresses;for(const auto& address:item.value("addresses").toArray())addresses.append(address.toString());
                const QStringList cells{item.value("label").toString(),QString(),addresses.join('\n')};
                for(int col=0;col<cells.size();++col){auto* cell=new QTableWidgetItem(cells[col]);cell->setToolTip(cells[col]);if(col==1)cell->setData(Qt::UserRole,item.value("up").toBool());table->setItem(row,col,cell);}
            }
        }render();table->resizeRowsToContents();
    });
}
}
