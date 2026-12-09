#include "FormLayout.h"
#include "TaskSection.h"
#include "TaskColumns.h"
#include "TaskFooter.h"
// CONTRACT owner=ui layer=ui
// invariant: profile actions bind the selected object and expected candidate version
// forbidden: silently applying a newly downloaded version or logging source subscriptions
// lifecycle: Controller commands own preparation and commit; UI retains object context
// tests: subscription_cards_ui, profile_import_ui
// spec: docs/architecture.md
#include <QAbstractItemView>
#include "app/AppController.h"
#include "TaskDialog.h"
#include "TaskWorkspace.h"
#include "ProfileTaskWindow.h"
#include <QScopedValueRollback>
#include "MainWindow.h"
#include "ProfileCardList.h"
#include "FormField.h"
#include "WrapLayout.h"
#include <QDateTime>
#include "LinkHelpers.h"
#include "ContainerBinding.h"
#include "ContainerIds.h"
#include "CompactComboBox.h"
#include "DnsDialog.h"
#include "DialogDraftGuard.h"
#include "DownloadPolicyEditor.h"
#include "ImportDialog.h"
#include "ProfileChangesDialog.h"
#include "ProfileCardWidget.h"
#include "ProxyProfilesPage.h"
#include "TunnelProfilesPage.h"
#include "ProvidersDialog.h"
#include "PrototypeUi.h"
#include "ProxyChainDialog.h"
#include "ProxyEditorDialog.h"
#include "RuleOverlayDialog.h"
#include "UiIcons.h"
#include "UiText.h"
#include "UiTheme.h"
#include "common/TranslationScope.h"
#include "WidgetStyle.h"
#include "ViewIds.h"
#include "WindowUiFactories.h"
#include "profile/SubscriptionInfo.h"
#include "qrcodegen.hpp"
#include <QtWidgets>
#include "MenuSection.h"
#include "ProfileRowModel.h"
#include <QFileInfo>
#include <QUrl>
#include "profile/NodeLinks.h"
#include <algorithm>

#include "ImportSource.h"
namespace banapig {
using namespace WindowParts;
using ui::bindContainer;

void MainWindow::showProfileMenu(const QString& id, const QPoint& globalPoint, bool includeRename) {
    if (id.isEmpty()) return;
    const auto& tunnels=controller_->wireGuardProfiles();
    const auto configuration=std::find_if(tunnels.begin(),tunnels.end(),[&](const auto& item) { return item.id==id; });
    if (configuration!=tunnels.end()) {
        // 隧道配置仍走隧道页的菜单；代理配置页的菜单不含 WireGuard 条目，这里只是防御。
        auto* menu=new QMenu(this);
        addTunnelProfileMenuActions(menu,id,false);
        connect(menu,&QMenu::aboutToHide,menu,&QObject::deleteLater);
        WidgetStyle::popupMenu(menu,globalPoint);
        return;
    }
    bool remote = false;
    bool pending = false;
    for (const auto& profile : controller_->profiles()) if (profile.id == id) {
        remote = profile.sourceType == "url";
        pending = !profile.active.isEmpty() && !profile.candidate.isEmpty() && profile.active!=profile.candidate;
        break;
    }
    auto* menu = profileContextMenu_;
    if (!menu) return;
    menu->clear();
    menu->setProperty("contextProfileId", id);
    menu->setProperty("profileKind", remote ? "remote" : "local");
    auto* content = UiText::action(menu,localized("ProfileActions","Edit nodes and groups…"));content->setObjectName("profileNodesAction");
    connect(content, &QAction::triggered, this, [this, id] { showProfileDetails(id); });
    auto* edit = UiText::action(menu,remote?localized("ProfileActions","Edit source and updates"):localized("ProfileActions","Manage local file"));edit->setObjectName("profileSourceAction");
    connect(edit, &QAction::triggered, this, [this, id] { openProfileTask(id, "source"); });
    // 代理配置页的能力集含重命名；影子列表保持原菜单，只由调用方显式要求时追加。
    if (includeRename) {
        auto* rename=UiText::action(menu,localized("ProfileActions","Rename…"));
        rename->setObjectName("proxyProfileRenameAction");
        const auto& state=controller_->state();
        rename->setEnabled(!state.busy&&!state.readOnly&&!state.exiting);
        connect(rename,&QAction::triggered,this,[this,id] {if(proxyProfilesPage_)proxyProfilesPage_->cards()->beginRename(id);});
    }
    if(id!=controller_->state().activeProfile) {
        auto* use=UiText::action(menu,localized("ProfileActions","Use this profile"));use->setObjectName("profileUseAction");
        use->setEnabled(!controller_->state().busy&&!controller_->state().readOnly&&!controller_->state().exiting);
        connect(use,&QAction::triggered,this,[this,id] {controller_->selectProfile(id);});
    }
    if(pending) {
        auto* review=UiText::action(menu,localized("ProfileActions","Review pending update…"));review->setObjectName("profileCandidateAction");
        connect(review,&QAction::triggered,this,[this,id] {openProfileTask(id,"candidate");});
    }
    menu->addSeparator();
    const QList<QPair<QString,LocalizedText>> tasks{{"rules",localized("ProfileActions","Edit routing rules…")},{"dns",localized("ProfileActions","Edit DNS…")},{"chain",localized("ProfileActions","Edit dialing chain…")},{"providers",localized("ProfileActions","Manage rule and node providers…")},{"compatibility",localized("ProfileActions","Check compatibility…")}};
    for(const auto& task:tasks) {
        auto* action=UiText::action(menu,task.second);action->setObjectName(task.first=="rules"?"profileRulesAction":task.first=="dns"?"profileDnsAction":task.first=="chain"?"profileChainAction":task.first=="providers"?"profileProvidersAction":"profileCompatibilityAction");
        connect(action,&QAction::triggered,this,[this,id,key=task.first] {openProfileTask(id,key);});
    }
    if (remote) {
        auto* share = UiText::action(menu,localized("ProfileActions","Share profile…"));
        connect(share, &QAction::triggered, this, [this, id] {
            selectProfile(id);
            shareProfileScheme();
        });
    }
    menu->addSeparator();
    for(const auto& profile:controller_->profiles())if(profile.id==id&&!profile.source.isEmpty()) {
        auto* update=UiText::action(menu,localized("ProfileActions","Check for updates"));update->setObjectName("profileUpdateAction");
        update->setEnabled(!controller_->state().busy&&!controller_->state().readOnly&&!controller_->state().exiting);
        connect(update,&QAction::triggered,this,[this,id] {controller_->updateProfile(id);});break;
    }
    const int row=std::distance(controller_->profiles().cbegin(),std::find_if(controller_->profiles().cbegin(),controller_->profiles().cend(),[&](const auto& profile) {return profile.id==id;}));
    for(const auto& direction:{-1,1}) {
        auto* move=UiText::action(menu,direction<0?localized("ProfileActions","Move up"):localized("ProfileActions","Move down"));move->setObjectName(direction<0?"profileMoveUp":"profileMoveDown");
        move->setEnabled(!controller_->state().busy&&!controller_->state().readOnly&&!controller_->state().exiting && row+direction>=0 && row+direction<controller_->profiles().size());
        connect(move,&QAction::triggered,this,[this,id,direction] {controller_->moveProfile(id,direction);});
    }
    menu->addSeparator();
    auto* remove = UiText::action(menu,localized("ProfileActions","Delete profile…"));
    remove->setObjectName("deleteProfile");
    connect(remove, &QAction::triggered, this, [this, id] {
        if (QMessageBox::question(this, localized("ProfileActions","Delete profile").render(),
                                  localized("ProfileActions","Delete this profile snapshot? The current profile will be stopped safely first.").render(),
                                  QMessageBox::Yes | QMessageBox::No, QMessageBox::No) == QMessageBox::Yes)
            controller_->deleteProfile(id);
    });
    WidgetStyle::popupMenu(menu, globalPoint);
}

// WireGuard 右键条目只在这里生成一次：影子列表与隧道配置页共用同一组文案与校验。
void MainWindow::addTunnelProfileMenuActions(QMenu* menu,const QString& id,bool includeUse) {
    const auto& tunnels=controller_->wireGuardProfiles();
    const auto configuration=std::find_if(tunnels.begin(),tunnels.end(),[&](const auto& item) { return item.id==id; });
    if (configuration==tunnels.end()) return;
    const auto& state=controller_->state();
    const bool writable=!state.busy&&!state.readOnly&&!state.exiting;
    if (includeUse) {
        auto* use=UiText::action(menu,localized("ProfileActions","Use this profile"));
        use->setObjectName("tunnelProfileUseAction");
        use->setEnabled(writable&&controller_->selectedWireGuardProfile()!=id);
        UiText::set(use,"toolTip",localized("ProfileActions","Choose the profile to connect; the current session is unchanged"));
        connect(use,&QAction::triggered,this,[this,id] {controller_->selectWireGuardProfile(id);});
    }
    auto* detail=UiText::action(menu,localized("ProfileActions","View tunnel"));
    detail->setObjectName("tunnelProfileDetailAction");
    auto* replace=UiText::action(menu,localized("ProfileActions","Replace configuration file…"));
    replace->setObjectName("tunnelProfileReplaceAction");
    auto* rename=UiText::action(menu,localized("ProfileActions","Rename…"));
    rename->setObjectName("tunnelProfileRenameAction");
    auto* remove=UiText::action(menu,localized("ProfileActions","Delete profile…"));
    remove->setObjectName("tunnelProfileDeleteAction");
    replace->setEnabled(writable); rename->setEnabled(writable);
    remove->setEnabled(writable&&!tunnelHoldsResources(*controller_));
    connect(detail,&QAction::triggered,this,[this,id] { showWireGuardProfile(id); });
    connect(rename,&QAction::triggered,this,[this,id] {if(tunnelProfilesPage_)tunnelProfilesPage_->cards()->beginRename(id);});
    connect(remove,&QAction::triggered,this,[this,id,name=configuration->name] {
        if (QMessageBox::question(this,localized("ProfileActions","Delete WireGuard configuration").render(),
            localized("ProfileActions","Delete configuration \"%1\" and its local versions?").arg(name).render(),
            QMessageBox::Yes|QMessageBox::No,QMessageBox::No)==QMessageBox::Yes) controller_->deleteProfile(id);
    });
    connect(replace,&QAction::triggered,this,[this,id] {
        const auto& catalog=controller_->wireGuardProfiles();
        const auto profile=std::find_if(catalog.begin(),catalog.end(),[&](const auto& p) { return p.id==id; });
        if (profile==catalog.end()) return;
        const auto expected=profile->candidate;
        const auto path=QFileDialog::getOpenFileName(this,localized("ProfileActions","Choose WireGuard configuration").render(),{},localized("ProfileActions","WireGuard (*.conf);;All files (*)").render());
        if (!path.isEmpty()) reviewWireGuardImport(path,{},nullptr,id,expected);
    });
}

void MainWindow::showTunnelProfileMenu(const QString& id,const QPoint& globalPoint) {
    const auto& tunnels=controller_->wireGuardProfiles();
    if (std::none_of(tunnels.begin(),tunnels.end(),[&](const auto& item) { return item.id==id; })) return;
    auto* menu=new QMenu(this);
    menu->setObjectName("tunnelProfileContextMenu");
    addTunnelProfileMenuActions(menu,id,true);
    connect(menu,&QMenu::aboutToHide,menu,&QObject::deleteLater);
    WidgetStyle::popupMenu(menu,globalPoint);
}

QWidget* MainWindow::openProfileTask(const QString& id, const QString& task) {
    const auto& tunnels=controller_->wireGuardProfiles();
    if (std::any_of(tunnels.begin(),tunnels.end(),[&](const auto& item) { return item.id==id; })) {
        showWireGuardProfile(id,task=="candidate"?2:0);return nullptr;
    }
    Profile profile;
    bool found=false;for(const auto& item:controller_->profiles())if(item.id==id){profile=item;found=true;break;}
    if(!found)return nullptr;
    const QHash<QString,LocalizedText> titles{{"nodes",localized("ProfileActions","Nodes and groups")},{"rules",localized("ProfileActions","Rules")},{"dns",localized("ProfileActions","DNS")},{"chain",localized("ProfileActions","Dialing chain")},{"providers",localized("ProfileActions","Rule and node providers")},{"compatibility",localized("ProfileActions","Compatibility")},{"source",localized("ProfileActions","Source and updates")},{"candidate",localized("ProfileActions","Update changes")}};
    if(!titles.contains(task))return nullptr;
    auto* host=static_cast<ProfileTaskWindow*>(toolWindows_.show("profile-task-"+task,id,[this,id,task,profile,titles] {
        const auto kind=task=="source"&&profile.sourceType=="url"?TaskWindowKind::Selection:(task=="source"||task=="compatibility")?TaskWindowKind::Form:TaskWindowKind::ListEditor;
        auto* host=new ProfileTaskWindow(this,kind);auto* workspace=host->workspace();
        UiText::set(host,"windowTitle",localized("ProfileActions","%1 · %2 · Banapig").arg(titles.value(task)).arg(profile.name));
        workspace->configure("profile:"+id+":"+task,profile.name,{},[host]{host->close();});
        QScopedValueRollback<TaskWorkspace*> scope(presentingProfileTask_,workspace);
        selectProfile(id);
        if(task=="source")editProfilePolicy();
        else if(task=="providers")showProviders(id);
        else if(task=="compatibility")showProfileCompatibility(id);
        else {
            QDialog* dialog=nullptr;const char* container=nullptr;
            if(task=="nodes"){dialog=new ProxyEditorDialog(controller_,id,this);container=ContainerIds::ProfileNodes;}
            else if(task=="rules"){dialog=new RuleOverlayDialog(controller_,id,this);container=ContainerIds::ProfileRules;}
            else if(task=="dns"){dialog=new DnsDialog(controller_,id,this);container=ContainerIds::ProfileDns;}
            else if(task=="chain"){dialog=new ProxyChainDialog(controller_,id,this);container=ContainerIds::ProfileChain;}
            else {dialog=new ProfileChangesDialog(controller_,id,this);container=ContainerIds::ProfileVersions;}
            bindContainer(dialog,container);workspace->mount(dialog,task,titles.value(task).render());
        }
        return host;
    }));
    host->show();host->raise();host->activateWindow();
    if(task=="providers")if(auto* providers=dynamic_cast<ProvidersDialog*>(host->findChild<QDialog*>("providersDialog")))providers->setScope({});
    return host->workspace()->findChild<QDialog*>();
}
bool MainWindow::canOpenProfile(const QString& id) {
    for (const auto& profile : controller_->profiles()) if (profile.id == id) return true;
    return false;
}
void MainWindow::showProfileDetails(const QString& id) {
    if (!canOpenProfile(id)) return;
    openProfileTask(id, "nodes");
}
// 分享订阅二维码（P14）：地址可能含私人令牌，先给警告，再按需显示。
// 从右键菜单和行详情抽屉的「更多操作」共用。
void MainWindow::shareProfileScheme() {
    const auto data = controller_->profileMaintenance(selectedProfile()); if (data.value("source_type") != "url") return;
    auto* dialog = new TaskDialog(this); dialog->setAttribute(Qt::WA_DeleteOnClose); dialog->setObjectName("profileShareDialog"); UiText::set(dialog,"windowTitle",localized("ProfileActions","Share subscription")); auto* box = new QVBoxLayout(dialog); WindowParts::dialogInsets(box); 
    auto* warning = UiText::label(localized("ProfileActions","The subscription address may contain a private token. The QR code equals the full address; show it only to trusted devices."), dialog); warning->setWordWrap(true); box->addWidget(warning);
    auto* reveal = WindowParts::button(localized("ProfileActions","Show private QR code")); reveal->setObjectName("revealProfileQr"); box->addWidget(reveal);
    auto* image = new QLabel; image->setObjectName("profileQrImage"); image->setAlignment(Qt::AlignCenter); box->addWidget(image);
    connect(reveal, &QPushButton::clicked, dialog, [dialog, reveal, image, source = data.value("source").toString()] {
        const auto bytes = source.toUtf8(); if (bytes.size() > 2048) { UiText::set(image,"text",localized("ProfileActions","The address is too long for a scannable QR code")); return; }
        try {
            const auto code = qrcodegen::QrCode::encodeText(bytes.constData(), qrcodegen::QrCode::Ecc::MEDIUM);
            const int size = code.getSize(), scale = qMax(2, 320 / (size + 8));
            QImage pixels((size + 8) * scale, (size + 8) * scale, QImage::Format_RGB32); pixels.fill(Qt::white);
            QPainter painter(&pixels); painter.setPen(Qt::NoPen); painter.setBrush(Qt::black);
            for (int y = 0; y < size; ++y) for (int x = 0; x < size; ++x) if (code.getModule(x, y)) painter.drawRect((x + 4) * scale, (y + 4) * scale, scale, scale);
            painter.end(); image->setPixmap(QPixmap::fromImage(pixels)); image->setMinimumSize(pixels.size()); reveal->hide(); dialog->adjustSize();
        } catch (const std::exception&) { UiText::set(image,"text",localized("ProfileActions","The address could not be encoded as a QR code")); }
    });
    auto* closeBox=new TaskFooter(QDialogButtonBox::Close);closeBox->setActionText(QDialogButtonBox::Close,localized("ProfileActions","Close"));box->addWidget(closeBox); connect(closeBox, &QDialogButtonBox::rejected, dialog, &QDialog::close); presentTask(dialog);
}


void MainWindow::showProfileCompatibility(const QString& id) {
    auto* dialog=new TaskDialog(this); bindContainer(dialog, ContainerIds::ProfileCompatibility); dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setObjectName("profileCompatibilityTask"); UiText::set(dialog,"windowTitle",localized("ProfileActions","Profile compatibility")); TaskScrolling::declareEditorOwnsScrolling(dialog);
    auto* content=new QVBoxLayout(dialog); WindowParts::dialogInsets(content); 
    auto* report=new QPlainTextEdit(dialog); report->setObjectName("compatibilityReport");
    report->setReadOnly(true); content->addWidget(report,1);
    auto* closeBox=new TaskFooter(QDialogButtonBox::Close);closeBox->setActionText(QDialogButtonBox::Close,localized("ProfileActions","Close"));content->addWidget(closeBox);
    connect(closeBox,&QDialogButtonBox::rejected,dialog,&QDialog::close);
    // The report is a projection of the original Result: re-render cached facts on locale changes.
    struct ReportState {
        enum class Phase { Checking, Failed, Passed } phase = Phase::Checking;
        LocalizedText error;
        QString code;
        QStringList managed;
    };
    auto state=std::make_shared<ReportState>();
    const auto render=[report,state] {
        switch (state->phase) {
        case ReportState::Phase::Checking: report->setPlainText(localized("ProfileActions","Checking…").render()); break;
        case ReportState::Phase::Failed:
            report->setPlainText(state->code.isEmpty() ? state->error.render()
                : localized("ProfileActions","%1\nError code: %2").arg(state->error).arg(state->code).render());
            break;
        case ReportState::Phase::Passed: {
            const auto detail=state->managed.isEmpty()
                ? localized("ProfileActions","The source configuration does not set any managed fields.")
                : localized("ProfileActions","The following source fields are overridden or removed by Banapig:\n%1").arg(LocalizedText::literal(state->managed.join('\n')));
            report->setPlainText(localized("ProfileActions","Static compatibility check passed\n\n%1\n\nThis report does not use the network or change the configuration; actual usability still requires core validation.").arg(detail).render());
            break;
        }
        }
    };
    render();
    auto* language=new TranslationScope(dialog); language->bind(dialog,render);
    presentTask(dialog);
    controller_->inspectProfileCompatibility(id,[guard=QPointer<QPlainTextEdit>(report),state,render](Result result) {
        if (!guard) return;
        if (!result.ok) {
            state->phase=ReportState::Phase::Failed;
            state->error=result.errorMessage();
            state->code=result.data.value("code").toString();
        } else {
            state->phase=ReportState::Phase::Passed;
            state->managed.clear();
            for (const auto& value:result.data.value("managed_fields").toArray()) state->managed.append(value.toString());
        }
        render();
    });
}

void MainWindow::showProviders(const QString& id,const QString& kind) {
    if(id.isEmpty())return;
    if(!presentingProfileTask_){if(auto* providers=dynamic_cast<ProvidersDialog*>(openProfileTask(id,"providers")))providers->setScope(kind);return;}
    auto* dialog=new ProvidersDialog(controller_,id,kind,this);bindContainer(dialog,ContainerIds::ProfileProviders);presentTask(dialog);
}

void MainWindow::editProfilePolicy() {
    const auto id = selectedProfile(); Profile profile; bool found = false;
    for (const auto& p : controller_->profiles()) if (p.id == id) { profile = p; found = true; break; }
    if (!found || controller_->state().busy) return;
    auto* dialog = new TaskDialog(this); bindContainer(dialog, ContainerIds::ProfileSource); dialog->setAttribute(Qt::WA_DeleteOnClose); dialog->setObjectName("profilePolicyDialog"); TaskScrolling::declareEditorOwnsScrolling(dialog); UiText::set(dialog,"windowTitle",localized("ProfileActions","Subscription source and maintenance")); dialog->setMaximumWidth(profile.sourceType=="url"?UiTheme::TaskContentMaxWidth:UiTheme::TaskFormMaxWidth);
    auto* outer=new QVBoxLayout(dialog);WindowParts::dialogInsets(outer);auto* body=new QWidget;auto* bodyLayout=new QVBoxLayout(body);bodyLayout->setContentsMargins(0,0,0,0);
    auto* sourceSection=new TaskSection(localized("ProfileActions","Source and updates"));auto* policySection=new TaskSection(localized("ProfileActions","Download settings"));auto* layout=sourceSection->body();
    bodyLayout->addWidget(new TaskColumns(sourceSection,policySection));outer->addWidget(body,1);
    if(profile.sourceType=="url")dialog->setTaskWindowKind(TaskWindowKind::Selection);else policySection->hide(); const auto expected=controller_->profileMaintenance(id);
    auto* form=new FormLayout; form->setVerticalSpacing(UiTheme::Spacing2); form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow); auto* name=new QLineEdit(profile.name); name->setObjectName("profileEditName"); name->setMaxLength(120); form->addRow(localized("ProfileActions","Name"),name);
    auto* source=new QLineEdit(profile.source); source->setObjectName("profileEditSource"); UiText::set(source,"toolTip",localized("ProfileActions","Updating only creates a candidate; applying an update needs separate confirmation")); source->setMaxLength(4096); if (profile.sourceType=="url") source->setEchoMode(QLineEdit::Password);
    auto* sourceRow=new QWidget;auto* sourceLayout=new QHBoxLayout(sourceRow);sourceLayout->setContentsMargins(0,0,0,0);sourceLayout->setSpacing(UiTheme::Spacing2);sourceLayout->addWidget(source,1);form->addRow(profile.sourceType=="url"?localized("ProfileActions","Subscription address"):localized("ProfileActions","Source file"),sourceRow);layout->addLayout(form);
    if (profile.sourceType=="url") { auto* show=WindowParts::button(localized("ProfileActions","Show"),WindowParts::ButtonTier::Quiet);show->setCheckable(true);UiText::set(show,"accessibleName",localized("ProfileActions","Show private address"));sourceLayout->addWidget(show);connect(show,&QPushButton::toggled,source,[source,show](bool visible) { source->setEchoMode(visible?QLineEdit::Normal:QLineEdit::Password);UiText::set(show,"text",visible?localized("ProfileActions","Hide"):localized("ProfileActions","Show")); }); }
    else { auto* browse = WindowParts::button(localized("ProfileActions","Change source file…")); layout->addWidget(browse,0,Qt::AlignLeft); connect(browse,&QPushButton::clicked,dialog,[dialog,source] { const auto file=QFileDialog::getOpenFileName(dialog,localized("ProfileActions","Choose subscription source").render(),{},localized("ProfileActions","YAML (*.yaml *.yml)").render()); if (!file.isEmpty()) source->setText(file); }); }
    auto* automatic = new QCheckBox; UiText::set(automatic,"text",profile.sourceType=="url"?localized("ProfileActions","Update automatically"):localized("ProfileActions","Update the candidate when the local file changes")); automatic->setObjectName("profileAutoUpdate"); automatic->setChecked(profile.autoUpdate);
    auto* schedule=new QWidget;auto* scheduleRow=new WrapLayout(schedule);scheduleRow->addWidget(automatic);layout->addWidget(schedule);
    const auto allowAutomatic=[automatic,source] { const bool enabled=!source->text().trimmed().isEmpty(); automatic->setEnabled(enabled); if (!enabled) automatic->setChecked(false); UiText::set(automatic,"toolTip",enabled?LocalizedText{}:localized("ProfileActions","A local snapshot has no external source; choose a source file to enable monitoring")); }; connect(source,&QLineEdit::textChanged,dialog,allowAutomatic); allowAutomatic();
    QSpinBox* hours = nullptr;
    if (profile.sourceType == "url") { hours = new QSpinBox; hours->setButtonSymbols(QAbstractSpinBox::NoButtons); hours->setObjectName("profileUpdateHours"); UiText::set(hours,"accessibleName",localized("ProfileActions","Update interval")); hours->setRange(1, 168); UiText::set(hours,"suffix",localized("ProfileActions"," hours")); hours->setValue(profile.updateIntervalHours); hours->setEnabled(profile.autoUpdate);applyFieldWidth(hours,FieldWidth::Short);scheduleRow->addWidget(hours); }
    if (hours) connect(automatic, &QCheckBox::toggled, hours, &QSpinBox::setEnabled);
    auto* download = new DownloadPolicyEditor(profile.download); download->setVisible(profile.sourceType=="url");policySection->body()->addWidget(download);
    const auto observedAt=profile.subscriptionInfo.value("observed_at").toString();
    auto* info = new QLabel; info->setTextFormat(Qt::PlainText); info->setWordWrap(true); layout->addWidget(info);
    // 用量摘要由原快照纯重算：语言切换只重绘，不读配置、不触发网络。
    const auto refreshInfo=[info,profile,observedAt] {
        const auto usage=SubscriptionInfo::summary(profile.subscriptionInfo);
        info->setVisible(!usage.isEmpty());
        UiText::set(info,"text",usage.isEmpty()?LocalizedText{}:localized("ProfileActions","%1\nSource snapshot: %2").arg(LocalizedText::literal(usage)).arg(observedAt));
    }; refreshInfo();
    const auto stamp=[](const QString& value){const auto time=QDateTime::fromString(value,Qt::ISODate);return time.isValid()?LocalizedText::literal(time.toLocalTime().toString("MM-dd HH:mm")):localized("ProfileActions","Not yet");};
    const auto maintenanceMessage=[&] {
        auto text=localized("ProfileActions","Last update: %1").arg(stamp(profile.updated));
        if(!profile.updateError.isEmpty())text=localized("ProfileActions","%1\nLast attempt: %2 · %3").arg(text).arg(stamp(profile.lastUpdateAttempt)).arg(profile.updateError);
        if(profile.autoUpdate&&!expected.value("next").toString().isEmpty())text=localized("ProfileActions","%1\nNext update: %2").arg(text).arg(stamp(expected.value("next").toString()));
        return text;
    };
    auto* maintenance=new QLabel;maintenance->setObjectName("profileMaintenanceSummary");maintenance->setProperty("secondary",true); maintenance->setTextFormat(Qt::PlainText); maintenance->setWordWrap(true); layout->addWidget(maintenance); UiText::set(maintenance,"text",maintenanceMessage());
    QAction* rollback = nullptr;
    if (!profile.lastGood.isEmpty() && profile.lastGood != profile.active) {
        auto* versions=WindowParts::button(localized("ProfileActions","Version actions"),WindowParts::ButtonTier::Quiet);auto* menu=new QMenu(versions);versions->setMenu(menu);rollback=UiText::action(menu,localized("ProfileActions","Roll back to last known good…"));
        rollback->setObjectName("rollbackProfile");
        UiText::set(rollback,"toolTip",localized("ProfileActions","Switch this profile to the last verified version; the running version will pass safety checks and state read-back"));
        layout->addWidget(versions, 0, Qt::AlignLeft);
    }
    auto* note = new QLabel; note->setWordWrap(true); note->setObjectName("secondaryText");UiTheme::applyTextRole(note,UiTheme::TextRole::Caption); layout->addWidget(note); layout->addStretch();
    auto* buttons = new TaskFooter(QDialogButtonBox::Save | QDialogButtonBox::Cancel); buttons->setActionText(QDialogButtonBox::Save,localized("ProfileActions","Save")); buttons->setActionText(QDialogButtonBox::Cancel,localized("ProfileActions","Cancel")); outer->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::rejected, dialog, &QDialog::reject);
    auto saving=std::make_shared<bool>(false);
    auto rolling=std::make_shared<bool>(false);
    const auto dirty=[automatic,hours,download,profile,name,source] {
        return name->text()!=profile.name || source->text()!=profile.source ||
            automatic->isChecked()!=profile.autoUpdate ||
            (hours && hours->value()!=profile.updateIntervalHours) || download->policy().toJson()!=profile.download.toJson();
    };
    DialogDraftGuard::protect(dialog,dirty,[saving,rolling] { return *saving || *rolling; });
    auto* language=new TranslationScope(dialog); language->bind(info,refreshInfo);
    if (rollback) {
        connect(rollback,&QAction::triggered,dialog,[this,dialog,rollback,rolling,id,profile,dirty,note,buttons] {
            const auto& state=controller_->state();
            if (state.busy || state.readOnly || state.exiting) return;
            confirmProfileVersion(dialog,localized("ProfileActions","Roll back profile"),profile,profile.lastGood,dirty(),
                [this,rollback,rolling,id,profile,note,buttons] {
                    const auto& state=controller_->state();
                    if (state.busy || state.readOnly || state.exiting) {
                        UiText::set(note,"text",localized("ProfileActions","Cannot submit a rollback now; try again later."));
                        return;
                    }
                    *rolling=true;
                    rollback->setEnabled(false);
                    buttons->setEnabled(false);
                    UiText::set(note,"text",localized("ProfileActions","Validating and rolling back the target version…"));
                    controller_->activateProfile(id,true,profile.lastGood);
                });
        });
        connect(controller_,&AppController::operationFinished,dialog,[this,dialog,rollback,rolling,note,buttons](bool ok,const QString& error,OperationId operation) {
            if (!*rolling || operation!=OperationId::ProfileActivate) return;
            *rolling=false;
            if (ok) dialog->accept();
            else {
                rollback->setEnabled(true);
                buttons->setEnabled(true);
                UiText::set(note,"text",localized("ProfileActions","Rollback failed · %1\n%2").arg(error).arg(runningProfileVersionMessage(*controller_)));
            }
        });
    }
    connect(controller_,&AppController::operationFinished,dialog,[dialog,buttons,note,saving](bool ok,const QString& error) { if (!*saving) return; *saving=false; buttons->setEnabled(true); if (ok) dialog->accept(); else UiText::set(note,"text",localized("ProfileActions","Save failed; changes are kept · %1").arg(error)); });
    connect(buttons, &QDialogButtonBox::accepted, dialog, [this, dialog, id, automatic, hours, download, buttons, saving, name, source, expected, note, interval = profile.updateIntervalHours] { if (!download->policy().valid()) { UiText::set(note,"text",localized("ProfileActions","Invalid download settings; check the proxy host, port or User-Agent")); return; } *saving=true; buttons->setEnabled(false); controller_->editProfileSource(id,name->text(),source->text(),automatic->isChecked(),hours?hours->value():interval,download->policy(),expected); }); presentTask(dialog);
}

} // namespace banapig
