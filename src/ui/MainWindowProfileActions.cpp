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
#include "UiTheme.h"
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
    auto* content = menu->addAction("编辑节点与组…");content->setObjectName("profileNodesAction");
    connect(content, &QAction::triggered, this, [this, id] { showProfileDetails(id); });
    auto* edit = menu->addAction(remote ? "编辑来源与更新" : "管理本地文件");edit->setObjectName("profileSourceAction");
    connect(edit, &QAction::triggered, this, [this, id] { openProfileTask(id, "source"); });
    // 代理配置页的能力集含重命名；影子列表保持原菜单，只由调用方显式要求时追加。
    if (includeRename) {
        auto* rename=menu->addAction(QStringLiteral("重命名…"));
        rename->setObjectName("proxyProfileRenameAction");
        const auto& state=controller_->state();
        rename->setEnabled(!state.busy&&!state.readOnly&&!state.exiting);
        connect(rename,&QAction::triggered,this,[this,id] {if(proxyProfilesPage_)proxyProfilesPage_->cards()->beginRename(id);});
    }
    if(id!=controller_->state().activeProfile) {
        auto* use=menu->addAction("使用此配置");use->setObjectName("profileUseAction");
        use->setEnabled(!controller_->state().busy&&!controller_->state().readOnly&&!controller_->state().exiting);
        connect(use,&QAction::triggered,this,[this,id] {controller_->selectProfile(id);});
    }
    if(pending) {
        auto* review=menu->addAction("查看待应用更新…");review->setObjectName("profileCandidateAction");
        connect(review,&QAction::triggered,this,[this,id] {openProfileTask(id,"candidate");});
    }
    menu->addSeparator();
    const QList<QPair<QString,QString>> tasks{{"rules","编辑分流规则…"},{"dns","编辑 DNS…"},{"chain","编辑拨号链…"},{"providers","管理规则源与节点源…"},{"compatibility","检查兼容性…"}};
    for(const auto& task:tasks) {
        auto* action=menu->addAction(task.second);action->setObjectName(task.first=="rules"?"profileRulesAction":task.first=="dns"?"profileDnsAction":task.first=="chain"?"profileChainAction":task.first=="providers"?"profileProvidersAction":"profileCompatibilityAction");
        connect(action,&QAction::triggered,this,[this,id,key=task.first] {openProfileTask(id,key);});
    }
    if (remote) {
        auto* share = menu->addAction("分享配置…");
        connect(share, &QAction::triggered, this, [this, id] {
            selectProfile(id);
            shareProfileScheme();
        });
    }
    menu->addSeparator();
    for(const auto& profile:controller_->profiles())if(profile.id==id&&!profile.source.isEmpty()) {
        auto* update=menu->addAction("检查更新");update->setObjectName("profileUpdateAction");
        update->setEnabled(!controller_->state().busy&&!controller_->state().readOnly&&!controller_->state().exiting);
        connect(update,&QAction::triggered,this,[this,id] {controller_->updateProfile(id);});break;
    }
    const int row=std::distance(controller_->profiles().cbegin(),std::find_if(controller_->profiles().cbegin(),controller_->profiles().cend(),[&](const auto& profile) {return profile.id==id;}));
    for(const auto& direction:{-1,1}) {
        auto* move=menu->addAction(direction<0?"上移":"下移");move->setObjectName(direction<0?"profileMoveUp":"profileMoveDown");
        move->setEnabled(!controller_->state().busy&&!controller_->state().readOnly&&!controller_->state().exiting && row+direction>=0 && row+direction<controller_->profiles().size());
        connect(move,&QAction::triggered,this,[this,id,direction] {controller_->moveProfile(id,direction);});
    }
    menu->addSeparator();
    auto* remove = menu->addAction("删除配置…");
    remove->setObjectName("deleteProfile");
    connect(remove, &QAction::triggered, this, [this, id] {
        if (QMessageBox::question(this, "删除配置", "删除此配置快照？当前配置将先安全停止。",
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
        auto* use=menu->addAction(QStringLiteral("使用此配置"));
        use->setObjectName("tunnelProfileUseAction");
        use->setEnabled(writable&&controller_->selectedWireGuardProfile()!=id);
        use->setToolTip("选择待连接配置，不改变现有会话");
        connect(use,&QAction::triggered,this,[this,id] {controller_->selectWireGuardProfile(id);});
    }
    auto* detail=menu->addAction(QStringLiteral("查看隧道"));
    detail->setObjectName("tunnelProfileDetailAction");
    auto* replace=menu->addAction(QStringLiteral("替换配置文件…"));
    replace->setObjectName("tunnelProfileReplaceAction");
    auto* rename=menu->addAction(QStringLiteral("重命名…"));
    rename->setObjectName("tunnelProfileRenameAction");
    auto* remove=menu->addAction(QStringLiteral("删除配置…"));
    remove->setObjectName("tunnelProfileDeleteAction");
    replace->setEnabled(writable); rename->setEnabled(writable);
    remove->setEnabled(writable&&!tunnelHoldsResources(*controller_));
    connect(detail,&QAction::triggered,this,[this,id] { showWireGuardProfile(id); });
    connect(rename,&QAction::triggered,this,[this,id] {if(tunnelProfilesPage_)tunnelProfilesPage_->cards()->beginRename(id);});
    connect(remove,&QAction::triggered,this,[this,id,name=configuration->name] {
        if (QMessageBox::question(this,"删除 WireGuard 配置","删除配置「"+name+"」以及本地版本？",
            QMessageBox::Yes|QMessageBox::No,QMessageBox::No)==QMessageBox::Yes) controller_->deleteProfile(id);
    });
    connect(replace,&QAction::triggered,this,[this,id] {
        const auto& catalog=controller_->wireGuardProfiles();
        const auto profile=std::find_if(catalog.begin(),catalog.end(),[&](const auto& p) { return p.id==id; });
        if (profile==catalog.end()) return;
        const auto expected=profile->candidate;
        const auto path=QFileDialog::getOpenFileName(this,"选择 WireGuard 配置",{},"WireGuard (*.conf);;所有文件 (*)");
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
    const QHash<QString,QString> titles{{"nodes","节点与组"},{"rules","规则"},{"dns","DNS"},{"chain","拨号链"},{"providers","规则源/节点源"},{"compatibility","兼容性"},{"source","来源与更新"},{"candidate","更新变化"}};
    if(!titles.contains(task))return nullptr;
    auto* host=static_cast<ProfileTaskWindow*>(toolWindows_.show("profile-task-"+task,id,[this,id,task,profile,titles] {
        const auto kind=task=="source"&&profile.sourceType=="url"?TaskWindowKind::Selection:(task=="source"||task=="compatibility")?TaskWindowKind::Form:TaskWindowKind::ListEditor;
        auto* host=new ProfileTaskWindow(this,kind);auto* workspace=host->workspace();
        host->setWindowTitle(titles.value(task)+" · "+profile.name+" · Banapig");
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
            bindContainer(dialog,container);workspace->mount(dialog,task,titles.value(task));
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
    auto* dialog = new TaskDialog(this); dialog->setAttribute(Qt::WA_DeleteOnClose); dialog->setObjectName("profileShareDialog"); dialog->setWindowTitle("分享订阅"); auto* box = new QVBoxLayout(dialog); WindowParts::dialogInsets(box); 
    auto* warning = new QLabel("订阅地址可能含私人令牌。二维码等同于完整地址，请仅向可信设备展示。"); warning->setWordWrap(true); box->addWidget(warning);
    auto* reveal = WindowParts::button("显示私人二维码"); reveal->setObjectName("revealProfileQr"); box->addWidget(reveal);
    auto* image = new QLabel; image->setObjectName("profileQrImage"); image->setAlignment(Qt::AlignCenter); box->addWidget(image);
    connect(reveal, &QPushButton::clicked, dialog, [dialog, reveal, image, source = data.value("source").toString()] {
        const auto bytes = source.toUtf8(); if (bytes.size() > 2048) { image->setText("地址过长，无法生成适合扫描的二维码"); return; }
        try {
            const auto code = qrcodegen::QrCode::encodeText(bytes.constData(), qrcodegen::QrCode::Ecc::MEDIUM);
            const int size = code.getSize(), scale = qMax(2, 320 / (size + 8));
            QImage pixels((size + 8) * scale, (size + 8) * scale, QImage::Format_RGB32); pixels.fill(Qt::white);
            QPainter painter(&pixels); painter.setPen(Qt::NoPen); painter.setBrush(Qt::black);
            for (int y = 0; y < size; ++y) for (int x = 0; x < size; ++x) if (code.getModule(x, y)) painter.drawRect((x + 4) * scale, (y + 4) * scale, scale, scale);
            painter.end(); image->setPixmap(QPixmap::fromImage(pixels)); image->setMinimumSize(pixels.size()); reveal->hide(); dialog->adjustSize();
        } catch (const std::exception&) { image->setText("地址无法编码为二维码"); }
    });
    auto* closeBox=new TaskFooter(QDialogButtonBox::Close);auto* close=closeBox->button(QDialogButtonBox::Close);close->setText("关闭");box->addWidget(closeBox); connect(close, &QPushButton::clicked, dialog, &QDialog::close); presentTask(dialog);
}


void MainWindow::showProfileCompatibility(const QString& id) {
    auto* dialog=new TaskDialog(this); bindContainer(dialog, ContainerIds::ProfileCompatibility); dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setObjectName("profileCompatibilityTask"); dialog->setWindowTitle("配置兼容性"); TaskScrolling::declareEditorOwnsScrolling(dialog);
    auto* content=new QVBoxLayout(dialog); WindowParts::dialogInsets(content); 
    auto* report=new QPlainTextEdit(dialog); report->setObjectName("compatibilityReport");
    report->setReadOnly(true); report->setPlainText("正在检查…"); content->addWidget(report,1);
    auto* closeBox=new TaskFooter(QDialogButtonBox::Close);auto* close=closeBox->button(QDialogButtonBox::Close);close->setText("关闭");content->addWidget(closeBox);
    connect(close,&QPushButton::clicked,dialog,&QDialog::close);
    presentTask(dialog);
    controller_->inspectProfileCompatibility(id,[guard=QPointer<QPlainTextEdit>(report)](Result result) {
        if (!guard) return;
        if (!result.ok) {
            guard->setPlainText(result.error+"\n错误码："+result.data.value("code").toString());
            return;
        }
        QStringList managed;
        for (const auto& value:result.data.value("managed_fields").toArray()) managed.append(value.toString());
        guard->setPlainText("静态兼容检查通过\n\n"+
            (managed.isEmpty()?QString("源配置没有显式设置受控字段。"):
             QString("以下源字段由 Banapig 覆盖或移除：\n")+managed.join('\n'))+
            "\n\n本报告不联网、不改配置；实际可用性仍需内核校验。");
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
    auto* dialog = new TaskDialog(this); bindContainer(dialog, ContainerIds::ProfileSource); dialog->setAttribute(Qt::WA_DeleteOnClose); dialog->setObjectName("profilePolicyDialog"); TaskScrolling::declareEditorOwnsScrolling(dialog); dialog->setWindowTitle("订阅来源与维护"); dialog->setMaximumWidth(profile.sourceType=="url"?UiTheme::TaskContentMaxWidth:UiTheme::TaskFormMaxWidth);
    auto* outer=new QVBoxLayout(dialog);WindowParts::dialogInsets(outer);auto* body=new QWidget;auto* bodyLayout=new QVBoxLayout(body);bodyLayout->setContentsMargins(0,0,0,0);
    auto* sourceSection=new TaskSection("来源与更新");auto* policySection=new TaskSection("下载设置");auto* layout=sourceSection->body();
    bodyLayout->addWidget(new TaskColumns(sourceSection,policySection));outer->addWidget(body,1);
    if(profile.sourceType=="url")dialog->setTaskWindowKind(TaskWindowKind::Selection);else policySection->hide(); const auto expected=controller_->profileMaintenance(id);
    auto* form=new FormLayout; form->setVerticalSpacing(UiTheme::Spacing2); form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow); auto* name=new QLineEdit(profile.name); name->setObjectName("profileEditName"); name->setMaxLength(120); auto* nameLabel=new QLabel("名称"); nameLabel->setMinimumWidth(UiTheme::DrawerLabelMinWidth); form->addRow(nameLabel,name);
    auto* source=new QLineEdit(profile.source); source->setObjectName("profileEditSource"); source->setToolTip("更新仅创建候选版本，应用更新需另行确认"); source->setMaxLength(4096); if (profile.sourceType=="url") source->setEchoMode(QLineEdit::Password); auto* sourceLabel=new QLabel(profile.sourceType=="url"?"订阅地址":"源文件"); sourceLabel->setMinimumWidth(UiTheme::DrawerLabelMinWidth);
    auto* sourceRow=new QWidget;auto* sourceLayout=new QHBoxLayout(sourceRow);sourceLayout->setContentsMargins(0,0,0,0);sourceLayout->setSpacing(UiTheme::Spacing2);sourceLayout->addWidget(source,1);form->addRow(sourceLabel,sourceRow);layout->addLayout(form);
    if (profile.sourceType=="url") { auto* show=WindowParts::button("显示",WindowParts::ButtonTier::Quiet);show->setCheckable(true);show->setAccessibleName("显示私人地址");sourceLayout->addWidget(show);connect(show,&QPushButton::toggled,source,[source,show](bool visible) { source->setEchoMode(visible?QLineEdit::Normal:QLineEdit::Password);show->setText(visible?"隐藏":"显示"); }); }
    else { auto* browse = WindowParts::button("更换源文件…"); layout->addWidget(browse,0,Qt::AlignLeft); connect(browse,&QPushButton::clicked,dialog,[dialog,source] { const auto file=QFileDialog::getOpenFileName(dialog,"选择订阅来源",{},"YAML (*.yaml *.yml)"); if (!file.isEmpty()) source->setText(file); }); }
    auto* automatic = new QCheckBox(profile.sourceType == "url" ? "自动更新" : "本地文件变化时更新候选"); automatic->setObjectName("profileAutoUpdate"); automatic->setChecked(profile.autoUpdate);
    auto* schedule=new QWidget;auto* scheduleRow=new WrapLayout(schedule);scheduleRow->addWidget(automatic);layout->addWidget(schedule);
    const auto allowAutomatic=[automatic,source] { const bool enabled=!source->text().trimmed().isEmpty(); automatic->setEnabled(enabled); if (!enabled) automatic->setChecked(false); automatic->setToolTip(enabled?QString():QString("本地快照没有外部来源；选择源文件后可启用监测")); }; connect(source,&QLineEdit::textChanged,dialog,allowAutomatic); allowAutomatic();
    QSpinBox* hours = nullptr;
    if (profile.sourceType == "url") { hours = new QSpinBox; hours->setButtonSymbols(QAbstractSpinBox::NoButtons); hours->setObjectName("profileUpdateHours"); hours->setAccessibleName("更新周期"); hours->setRange(1, 168); hours->setSuffix(" 小时"); hours->setValue(profile.updateIntervalHours); hours->setEnabled(profile.autoUpdate);applyFieldWidth(hours,FieldWidth::Short);scheduleRow->addWidget(hours); }
    if (hours) connect(automatic, &QCheckBox::toggled, hours, &QSpinBox::setEnabled);
    auto* download = new DownloadPolicyEditor(profile.download); download->setVisible(profile.sourceType=="url");policySection->body()->addWidget(download);
    const auto usage = SubscriptionInfo::summary(profile.subscriptionInfo); auto* info = new QLabel(usage.isEmpty() ? "" : usage + "\n来源快照：" + profile.subscriptionInfo.value("observed_at").toString()); info->setTextFormat(Qt::PlainText); info->setWordWrap(true); info->setVisible(!usage.isEmpty()); layout->addWidget(info);
    const auto stamp=[](const QString& value){const auto time=QDateTime::fromString(value,Qt::ISODate);return time.isValid()?time.toLocalTime().toString("MM-dd HH:mm"):QString("尚无");};
    QString maintenanceText="上次更新："+stamp(profile.updated);if(!profile.updateError.isEmpty())maintenanceText+="\n最近尝试："+stamp(profile.lastUpdateAttempt)+" · "+profile.updateError;if(profile.autoUpdate&&!expected.value("next").toString().isEmpty())maintenanceText+="\n下次更新："+stamp(expected.value("next").toString());
    auto* maintenance=new QLabel(maintenanceText);maintenance->setObjectName("profileMaintenanceSummary");maintenance->setProperty("secondary",true); maintenance->setTextFormat(Qt::PlainText); maintenance->setWordWrap(true); layout->addWidget(maintenance);
    QAction* rollback = nullptr;
    if (!profile.lastGood.isEmpty() && profile.lastGood != profile.active) {
        auto* versions=WindowParts::button("版本操作",WindowParts::ButtonTier::Quiet);auto* menu=new QMenu(versions);versions->setMenu(menu);rollback=menu->addAction("回滚上次良好版本…");
        rollback->setObjectName("rollbackProfile");
        rollback->setToolTip("切换此配置到上次验证成功的版本；当前运行版会经过安全校验与状态回读");
        layout->addWidget(versions, 0, Qt::AlignLeft);
    }
    auto* note = new QLabel; note->setWordWrap(true); note->setObjectName("secondaryText");UiTheme::applyTextRole(note,UiTheme::TextRole::Caption); layout->addWidget(note); layout->addStretch();
    auto* buttons = new TaskFooter(QDialogButtonBox::Save | QDialogButtonBox::Cancel); buttons->button(QDialogButtonBox::Save)->setText("保存"); buttons->button(QDialogButtonBox::Cancel)->setText("取消"); outer->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::rejected, dialog, &QDialog::reject);
    auto saving=std::make_shared<bool>(false);
    auto rolling=std::make_shared<bool>(false);
    const auto dirty=[automatic,hours,download,profile,name,source] {
        return name->text()!=profile.name || source->text()!=profile.source ||
            automatic->isChecked()!=profile.autoUpdate ||
            (hours && hours->value()!=profile.updateIntervalHours) || download->policy().toJson()!=profile.download.toJson();
    };
    DialogDraftGuard::protect(dialog,dirty,[saving,rolling] { return *saving || *rolling; });
    if (rollback) {
        connect(rollback,&QAction::triggered,dialog,[this,dialog,rollback,rolling,id,profile,dirty,note,buttons] {
            const auto& state=controller_->state();
            if (state.busy || state.readOnly || state.exiting) return;
            confirmProfileVersion(dialog,"回滚配置",profile,profile.lastGood,dirty(),
                [this,rollback,rolling,id,profile,note,buttons] {
                    const auto& state=controller_->state();
                    if (state.busy || state.readOnly || state.exiting) {
                        note->setText("当前不能提交回滚，请稍后重试。");
                        return;
                    }
                    *rolling=true;
                    rollback->setEnabled(false);
                    buttons->setEnabled(false);
                    note->setText("正在校验并回滚目标版本…");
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
                note->setText("回滚失败 · "+error+"\n"+runningProfileVersion(*controller_));
            }
        });
    }
    connect(controller_,&AppController::operationFinished,dialog,[dialog,buttons,note,saving](bool ok,const QString& error) { if (!*saving) return; *saving=false; buttons->setEnabled(true); if (ok) dialog->accept(); else note->setText("保存失败，修改已保留 · "+error); });
    connect(buttons, &QDialogButtonBox::accepted, dialog, [this, dialog, id, automatic, hours, download, buttons, saving, name, source, expected, note, interval = profile.updateIntervalHours] { if (!download->policy().valid()) { note->setText("下载设置无效，请检查代理主机、端口或 User-Agent"); return; } *saving=true; buttons->setEnabled(false); controller_->editProfileSource(id,name->text(),source->text(),automatic->isChecked(),hours?hours->value():interval,download->policy(),expected); }); presentTask(dialog);
}

} // namespace banapig
