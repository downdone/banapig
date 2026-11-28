#include "app/AppController.h"
#include "WindowUiFactories.h"
#include "MainWindow.h"
#include "LinkHelpers.h"
#include "StatusSentence.h"
#include "ViewIds.h"
#include "NodeCardView.h"
#include "NodeRowView.h"
#include "StatusShape.h"
#include "SkeletonBlock.h"
#include "ProxyConnectionsPage.h"
#include "TaskDialog.h"
#include <algorithm>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QMimeData>
#include <QDialog>
#include <QDialogButtonBox>
#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QCloseEvent>
#include <QComboBox>
#include <QDateTime>
#include <QDesktopServices>
#include <QFileDialog>
#include <QFormLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QJsonArray>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QTextEdit>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QStackedWidget>
#include <QStatusBar>
#include <QTableView>
#include <QTableWidget>
#include <QVBoxLayout>
#include <QFrame>
#include <QStyle>
#include <QShortcut>
#include <QMenu>
#include <QScrollArea>
#include <QAction>
#include <QScrollBar>
#include <QPainter>
#include <QPainterPath>
#include <QGridLayout>
#include <QTabWidget>
#include <QToolButton>
#include <QTabBar>
#include <QStyledItemDelegate>
#include <QStyleHints>
#include <QStyleOptionButton>
#include <QFocusEvent>
#include <QMouseEvent>
#include <QResizeEvent>
#include <QHelpEvent>
#include <QToolTip>
#include <QKeyEvent>
#include <functional>
#include <algorithm>

namespace mlash {
using namespace WindowParts;
void MainWindow::refreshStatusSegments() {
    const auto& state = controller_->state();
    const bool externalConsent = state.proxy==ProxyState::External && state.lastError.contains(QStringLiteral("需明确允许接管"));
    const bool runtimeAlarm = !state.lastError.isEmpty() && !externalConsent;
    const bool persistent = state.readOnly || runtimeAlarm;
    const auto reason = state.readOnly ? controller_->readOnlyReason() : runtimeAlarm ? state.lastError : QString();
    const auto summary = state.readOnly ? QString("只读保护") : runtimeAlarm ? QString("运行告警") : QString();
    operationAlarm_->setText(summary);
    operationAlarm_->setToolTip(reason);
    operationAlarm_->setVisible(persistent);
    statusAlarmMark_->setVisible(persistent);
    if (persistent) statusAlarmMark_->setPixmap(StatusShape::pixmap(state.readOnly?"warning":"error",statusAlarmMark_->devicePixelRatioF()));
    statusAlarmDetails_->setVisible(state.readOnly);
    statusResolve_->setVisible(!state.readOnly && (runtimeAlarm || !feedbackError_.isEmpty()));
    statusAlarm_->setVisible(persistent || !feedbackError_.isEmpty());
}

void MainWindow::showStatusAlarm() {
    const bool readOnly=controller_->state().readOnly;
    auto reason=operationAlarm_->toolTip();
    if (reason.isEmpty()) reason=readOnly?QString("应用数据无法加载"):feedbackError_;
    if (reason.isEmpty()) return;
    if (auto* previous=qobject_cast<QDialog*>(taskWorkspace()->editor("alarm-details"))) previous->reject();

    auto* task=new TaskDialog(this);
    task->setObjectName("statusAlarmDialog");
    task->setWindowTitle(readOnly?"只读保护":"运行告警");
    task->setAttribute(Qt::WA_DeleteOnClose);
    auto* outer=new QVBoxLayout(task); WindowParts::dialogInsets(outer); 
    auto* panel=new QFrame(task);
    panel->setObjectName("panel");
    panel->setMaximumWidth(600);
    panel->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Preferred);
    outer->addWidget(panel);
    outer->addStretch();
    auto* layout=new QVBoxLayout(panel);
    layout->setContentsMargins(UiTheme::Spacing3,UiTheme::Spacing3,UiTheme::Spacing3,UiTheme::Spacing3);
    layout->setSpacing(UiTheme::InlineGap2);
    if (readOnly) {
        auto* summary=new QLabel("应用数据无法加载，写入已暂停。请先备份数据目录。",panel);
        summary->setWordWrap(true);
        layout->addWidget(summary);
    }
    auto* detail=new QTextEdit(panel);
    detail->setObjectName("statusAlarmReason");
    detail->setAccessibleName("告警原因");
    detail->setPlainText(reason);
    detail->setReadOnly(true);
    detail->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    detail->setFixedHeight(detail->fontMetrics().lineSpacing()*(readOnly?3:5)+12);
    layout->addWidget(detail);
    if (readOnly) {
        auto* guidance=new QLabel("如果数据来自另一 Windows 账户，请在原账户中打开原始数据并导出密码备份。",panel);
        guidance->setProperty("secondary",true);
        guidance->setWordWrap(true);
        layout->addWidget(guidance);
    }

    auto* buttons=new QDialogButtonBox(QDialogButtonBox::Close,panel);
    buttons->button(QDialogButtonBox::Close)->setText("完成");
    auto* copy=buttons->addButton("复制原因",QDialogButtonBox::ActionRole);
    connect(copy,&QPushButton::clicked,task,[reason] { QApplication::clipboard()->setText(reason); });
    if (readOnly) {
        auto* directory=buttons->addButton("打开数据目录",QDialogButtonBox::ActionRole);
        directory->setObjectName("openReadOnlyDataDirectory");
        connect(directory,&QPushButton::clicked,task,[this] { openDirectory(controller_->dataRoot()); });
    }
    connect(buttons,&QDialogButtonBox::rejected,task,&QDialog::reject);
    layout->addWidget(buttons);
    presentTask(task,"alarm-details");
}
void MainWindow::updateState() {
    const auto& state = controller_->state();
    if (state.core == CoreState::Starting) model_.clearDelays();
    // 运行细节统一由固定状态栏和诊断入口承载，不塞进首页控制行。
    QString title = state.ready ? "内核运行中" : state.core==CoreState::Running ? "正在确认内核" : "内核已停止";
    if (state.core == CoreState::Starting) title = "正在启动内核…";
    if (state.core == CoreState::Failed) title = "内核启动或运行失败";
    if (state.core==CoreState::Stopping) title="正在停止内核…";
    // 首页状态点的颜色与字形同样交给 QSS：代码只声明状态，不写颜色与字号。
    for (auto* widget : mutations_) widget->setEnabled(!state.busy && !state.exiting && !state.readOnly);
    nodeList_->setEnabled(!state.exiting); nodeCards_->setEnabled(!state.exiting);
    // 连接是用户意图；Controller 在必要时自行启动内核并处理回滚。
    const bool activeProfileExists=std::any_of(controller_->profiles().cbegin(),controller_->profiles().cend(),
        [&state](const Profile& profile) { return profile.id==state.activeProfile; });
    const auto tunnelLink=controller_->tunnelLink();
    const bool wireGuardOwnsRoutes=tunnelLink && (tunnelLink->owns(OwnsTun)||
        tunnelLink->owns(OwnsRouteLease)||tunnelLink->session==LinkSession::Starting);
    proxyEnabled_->setEnabled(!wireGuardOwnsRoutes && !state.busy && !state.exiting && !state.readOnly
        && (activeProfileExists || state.proxy==ProxyState::Owned || state.tunObserved));
    { const QSignalBlocker block(proxyEnabled_); proxyEnabled_->setChecked(state.proxy == ProxyState::Owned || state.tunObserved); }
    proxyEnabled_->setToolTip(wireGuardOwnsRoutes ? "隧道运行期间使用本地代理" :
        "代理总开关：接管系统代理（必要时先启动内核）；只影响遵循系统代理设置的应用。外部代理/PAC 需要确认接管。");
    autoStart_->setToolTip(!state.autoStartKnown ? "系统自启状态无法确认；应用设置时重新读取" : state.autoStartConflict ? "系统自启项指向其他路径，修改会被拒绝" : state.autoStartEnabled ? "系统当前已启用 Mlash 自启；勾选修改后点击应用" : "系统当前未启用 Mlash 自启；勾选修改后点击应用");
    refreshStatusSegments();
    // 「最近操作」段不再被 lastError 覆盖：告警有自己的段（P4.1 / N10）。
    if (feedbackError_.isEmpty() && !recentFeedback_ && noticeOperation_ == OperationId::Unspecified && !state.busy) { message_->clear(); message_->setToolTip({}); }
    findChild<QToolButton*>("statusDetails")->setVisible(!message_->text().isEmpty());
    updateActions(); updateCurrentMember(); updateHome(); updateWorkspaceNavigation();
}
void MainWindow::updateActions() {
    // updateActions 依赖所有页面的控件：页面全部构造完成（updateState 的首次调用）之后才可能
    // 有意义地被调用。构造期任何提前刷新都在这里被挡住，避免半构造状态下的空指针。
    if (!saveRules_ || !rulesEditor_ || !nodeList_ || !proxyConnectionsPage_) return;
    // 构造期 updateState() 会调用这里，而订阅/设置页此时可能还没建出来：所有查找都判空，
    // 让「哪些控件存在」不成为初始化顺序的隐含依赖（H3 删掉表格视图后暴露过一次空指针崩溃）。
    const auto enable=[this](const char* name, bool on) { if (auto* action=findChild<QAction*>(name)) action->setEnabled(on); else if (auto* button=findChild<QPushButton*>(name)) button->setEnabled(on); };
    {
        auto* statusDetails=findChild<QToolButton*>("statusDetails");
        if (statusDetails) statusDetails->setVisible(!message_->text().isEmpty());
    }
    const auto& state = controller_->state(); const bool idle = !state.busy && !state.exiting && !state.readOnly;
    const auto& profiles=controller_->profiles();
    // 导出脱敏诊断是控制器级全来源快照：代理页与隧道页的两个入口受同一 busy/exiting 门控，
    // 写盘期间不弹保存对话框（P2 复核③）。
    enable("exportDiagnostics", !state.busy&&!state.exiting);
    enable("tunnelExportDiagnostics", !state.busy&&!state.exiting);
    enable("nodePreferences", idle&&!selectedGroup_.isEmpty()&&profilesCombo_->currentData().toString()==state.activeProfile);
    enable("ruleProviders", !state.busy&&!state.exiting&&!rulesProfiles_->currentData().toString().isEmpty());
    if (auto* objectActions=findChild<QWidget*>("profileObjectActions")) objectActions->setVisible(!selectedProfile().isEmpty());
    if (auto* order=findChild<QToolButton*>("profileOrder")) order->setVisible(profiles.size()>1);
    const auto draftError=ruleDraftError();
if (saveRules_)     saveRules_->setEnabled(idle && !rulesProfiles_->currentData().toString().isEmpty() && rulesDirty_ && draftError.isEmpty());
    saveRules_->setToolTip(!draftError.isEmpty()?draftError:rulesDirty_?"校验并保存所选订阅的规则":"规则没有未保存修改");
    enable("resetCustomRules", !rulesSaving_ && !state.exiting && rulesDirty_);
    rulesEditor_->setReadOnly(rulesSaving_ || state.readOnly || rulesProfiles_->currentData().toString().isEmpty());
    const bool ruleDraftAvailable=!rulesProfiles_->currentData().toString().isEmpty() && !rulesSaving_ && !state.exiting && !state.readOnly;
    auto* quickRules=findChild<QTableWidget*>("customRulesList"); if (!quickRules) return; quickRules->setEnabled(!rulesSaving_ && !state.exiting);
    const int quickRow=quickRules->currentRow(); const bool canEditQuick=!rulesEditor_->isReadOnly()&&!rulesSaving_;
    if (auto* control=findChild<QPushButton*>("removeQuickRule")) control->setEnabled(canEditQuick&&quickRow>=0);
    if (auto* control=findChild<QPushButton*>("moveQuickRuleUp")) control->setEnabled(canEditQuick&&quickRow>0);
    if (auto* control=findChild<QPushButton*>("moveQuickRuleDown")) control->setEnabled(canEditQuick&&quickRow>=0&&quickRow+1<quickRules->rowCount());
if (rulesProfiles_)     rulesProfiles_->setEnabled(!rulesSaving_ && !state.exiting && rulesProfiles_->count()>0);
    if (auto* control=findChild<QComboBox*>("ruleType")) control->setEnabled(ruleDraftAvailable); ruleTarget_->setEnabled(ruleDraftAvailable); enable("addCustomRule", ruleDraftAvailable);
    enable("advancedRules", ruleDraftAvailable && !state.busy);
    if (auto* match=findChild<QLineEdit*>("ruleMatch")) match->setEnabled(ruleDraftAvailable && findChild<QComboBox*>("ruleType")->currentData().toString()!="MATCH");
    const bool actualRules=rulesTabs_->currentIndex()==1;
    if (rulesProfiles_) rulesProfiles_->setVisible(!actualRules); if (auto* label=findChild<QLabel*>("rulesProfileLabel")) label->setVisible(!actualRules); if (auto* providers=findChild<QPushButton*>("ruleProviders")) providers->setVisible(!actualRules);
    auto* runtimeContext=findChild<QLabel*>("rulesRuntimeContext"); runtimeContext->setVisible(actualRules); QString runtimeName; for (const auto& profile:controller_->profiles()) if (profile.id==state.activeProfile) runtimeName=profile.name;
    runtimeContext->setText(runtimeName.isEmpty()?QString("没有正在运行的订阅"):"当前运行："+runtimeName); runtimeContext->setToolTip(runtimeContext->text());
    if (auto* next=findChild<QPushButton*>("rulesNextStep")) { next->setVisible(actualRules?!state.ready:rulesProfiles_->count()==0); next->setText(actualRules?"前往首页启动":"前往订阅"); }
        // 内核实际规则的五种可见结论彼此区分：未就绪 / 读取中 / 读取失败 / 无匹配 / 已就绪但为零。
    {
        auto* runtimeEmpty = findChild<QLabel*>("rulesRuntimeEmpty");
        const auto& rulesError = controller_->rulesError();
        QString text;
        if (!state.ready) text = QString("内核未就绪");
        else if (!rulesError.isEmpty()) text = QString("读取内核规则失败：") + rulesError;
        else if (!controller_->rulesLoaded()) text = QString("正在读取内核规则…");
        else if (rulesFilter_.rowCount() > 0) text = QString();
        else if (controller_->activeRules().isEmpty()) text = QString("内核已就绪，当前没有规则");
        else text = QString("没有匹配的内核规则") + QChar(10) + QString("请调整检索条件");
        // 读取中不只是一句文字：在表格视口里放三行骨架块，让「即将出现内容」与
        // 「读到了但没有」在形状上就不一样（V1）。其余四种结论仍用文字。
        const bool loading = state.ready && rulesError.isEmpty() && !controller_->rulesLoaded();
        if (auto* table = findChild<QTableView*>("activeRulesTable")) {
            if (!rulesSkeleton_) {
                rulesSkeleton_ = new SkeletonBlock(3, table->viewport());
                rulesSkeleton_->setObjectName("rulesSkeleton");
                rulesSkeleton_->setGeometry(16, 12, qMax(120, table->viewport()->width() - 32), rulesSkeleton_->height());
            }
            rulesSkeleton_->setGeometry(16, 12, qMax(120, table->viewport()->width() - 32), rulesSkeleton_->height());
if (rulesSkeleton_)             rulesSkeleton_->setVisible(loading);
        }
        runtimeEmpty->setVisible(!text.isEmpty()); runtimeEmpty->setText(text);
        const bool failed = !rulesError.isEmpty() && state.ready;
        setEmptyStateAction(findChild<QTableView*>("activeRulesTable"), failed ? QString("重试") : rulesFilter_.rowCount() == 0 ? QString("清除检索") : QString(),
                            [this, failed] { if (failed) controller_->refreshRules(); else if (auto* search = findChild<QLineEdit*>("activeRulesSearch")) search->clear(); });
    }
    auto* quickEmpty=quickRules->findChild<QLabel*>("emptyState"); quickEmpty->setText(rulesProfiles_->count()==0?"请先添加或选择订阅":"还没有优先规则\n在上方添加，或打开完整规则编辑");
    const int networkChanges=networkSettingCount();
    if (applySettings_) { applySettings_->setEnabled(idle && networkChanges>0); }
    if (applySettings_) { const bool urlOnly=networkChanges==1&&testUrl_->text().trimmed()!=controller_->settings().testUrl; applySettings_->setText(urlOnly?QString("保存设置"):QString("保存并重启")); }
    if (resetSettings_) { resetSettings_->setEnabled(!state.exiting && networkChanges>0); }
    // K8：动作条整体按需出现——没有重启类改动时不留一条空带（原型设置页没有常驻底栏）。
    if (auto* bar=findChild<QWidget*>("settingsActions")) bar->setVisible(settingsTask_=="network"||settingsTask_=="core"||networkChanges>0||!settingsFeedback_.isEmpty()||settingsApplying_);
    if (settingsDraftHint_) settingsDraftHint_->setText(settingsApplying_?"正在校验并应用…":!settingsFeedback_.isEmpty()?settingsFeedback_:networkChanges>0?QString("有 %1 项未保存的网络设置").arg(networkChanges):QString()); settingsDraftHint_->setToolTip(settingsDraftHint_->text());
    enable("importGeoData", idle); enable("previewActiveConfig", !state.busy && !state.exiting && !state.activeProfile.isEmpty());
    if (cancelTestAction_) cancelTestAction_->setEnabled(controller_->testingNodes());
    {
        const bool empty=filter_.rowCount()==0;
        const bool noMatch=model_.rowCount()>0&&empty;
        const bool shutting=state.core==CoreState::Stopping;
        const bool waiting=state.core==CoreState::Starting || (state.core==CoreState::Running&&!state.ready);
        const bool dedicatedNodes=route_.area==WorkspaceArea::Proxy&&route_.anchor==HomeAnchor::Nodes;
        const bool homeCanStart=!dedicatedNodes&&(route_.area==WorkspaceArea::Proxy || !controller_->wireGuardProfiles().isEmpty())&&!controller_->settings().tunEnabled;
        QString reason,action;
        if (noMatch) { reason="没有匹配的节点"; action="清除搜索"; }
        else if (empty && !state.ready) {
            reason=shutting?"代理正在停止":waiting?"代理正在启动节点服务":
                state.core==CoreState::Failed?"代理启动或运行失败":"启动本地代理后即可浏览节点";
            if (idle&&!homeCanStart&&!waiting&&!shutting&&!state.activeProfile.isEmpty())
                action=controller_->settings().tunEnabled?"开启接管":"启动代理";
        } else if (empty && state.ready) {
            reason="当前策略组暂无节点";
            if (idle) action="刷新节点";
        }
        const auto run = [this,noMatch] {
            if (noMatch) { search_->clear(); return; }
            if (controller_->state().ready) { controller_->refresh(); return; }
            if (!controller_->settings().tunEnabled) controller_->startCore(false);
            else {
                proxyEnabled_->setFocus(Qt::ShortcutFocusReason);
                proxyEnabled_->click();
            }
        };
        nodeEmpty_->setText(reason);
        nodeCardsEmpty_->setText(reason);
        const int emptyHeight=nodeEmpty_->fontMetrics().lineSpacing()*2+(action.isEmpty()?20:60);
        nodeViews_->setMaximumHeight(empty?emptyHeight:QWIDGETSIZE_MAX);
        nodeSection_->findChild<QWidget*>("homeNodeEmptySpace")->setVisible(empty);
        nodeEmpty_->setVisible(!reason.isEmpty());
        nodeCardsEmpty_->setVisible(!reason.isEmpty());
        setEmptyStateAction(nodeList_,action,run);
        setEmptyStateAction(nodeCards_,action,run);
    }    const auto findProfile = [this](const QString& id) -> const Profile* { for (const auto& p : controller_->profiles()) if (p.id == id) return &p; return nullptr; };
    const auto* selectedSource = findProfile(profilesCombo_->currentData().toString());
    profilesCombo_->setEnabled(!state.exiting && !state.busy);
    const bool viewingActive = selectedSource && selectedSource->id == state.activeProfile;
    const bool pending=selectedSource && selectedSource->candidate!=selectedSource->active;
    profilesCombo_->setToolTip(selectedSource ? (viewingActive ? QString("正在使用：") : QString("选中即使用：")) + selectedSource->name + (pending ? QString("\n有更新待应用；更新下载不会自动替换当前运行版本") : QString()) : QString("先添加订阅"));
if (nodeList_)     nodeList_->setEnabled(!state.exiting); nodeCards_->setEnabled(!state.exiting);
    // 代理总开关（ADR 0048）：文案必须带动词与结果，执行中给出进行时；失败不在开关上虚报成功。
    // 内核启停不再是首页主控件，它只出现在「更多运行信息」与托盘。
    const auto group = controller_->proxies().value(selectedGroup_).toObject(); const auto type = group.value("type").toString();
    // 「选中了哪个成员」取决于当前显示的视图：行列表看 NodeRowModel 的成员行（组头不算），
    // 卡片视图看过滤模型的当前项。两者共用同一套动作启用条件。
    const auto selectedName = memberView() == 1
        ? nodeCards_->currentIndex().data(Qt::UserRole).toString()
        : (nodeList_->currentIndex().isValid() ? nodeRows_->memberAt(nodeList_->currentIndex().row()) : QString());
    const bool hasNode = !selectedName.isEmpty();
    if (backGroup_) { backGroup_->setVisible(!groupHistory_.isEmpty()); backGroup_->setEnabled(!state.exiting && viewingActive); }
    // 行列表里选中的是子策略组时才能进入；顶层成员没有下一层。
    if (enterGroup_) { const bool groupSelected=!selectedName.isEmpty() && controller_->proxies().value(selectedName).toObject().value("all").isArray(); enterGroup_->setVisible(groupSelected); enterGroup_->setEnabled(state.ready && viewingActive && groupSelected && !state.exiting); }
    // 提交条已取消（ADR 0048）：手动组单击/Enter 即生效，自动组行内不提供切换。
    const bool canTest=idle && state.ready && viewingActive && model_.rowCount()>0;
    if (testSelectedAction_) testSelectedAction_->setEnabled(canTest && hasNode);
    static_cast<NodeCardView*>(nodeCards_)->setTestEnabled(canTest);
    static_cast<NodeRowView*>(nodeList_)->setTestEnabled(canTest);
    // P3-A：节点工具条的可见测速/取消入口与进行中状态。同一个按钮按状态换语义，
    // 取消不再只藏在「更多 › 测速操作」两层菜单里；测速中按钮始终可用（可取消）。
    if (auto* testButton=findChild<QToolButton*>("nodeTestButton")) {
        const bool testing=controller_->testingNodes();
        const QString label=testing?QString("取消测速"):QString("测速");
        if (testButton->text()!=label) testButton->setText(label);
        testButton->setAccessibleName(testing?QString("取消进行中的节点测速"):label);
        testButton->setIcon(UiIcons::icon(testing?UiIcons::Glyph::Close:UiIcons::Glyph::Gauge,
            testing?UiTheme::Error:UiTheme::Secondary));
        testButton->setEnabled(testing||(canTest&&hasNode));
        testButton->setToolTip(testing?QString("取消进行中的测速；已写入的延迟结果保留")
            : !state.ready?QString("内核未就绪，暂不能测速")
            : !viewingActive?QString("先切到正在运行的订阅再测速")
            : !hasNode?QString("先选择一个节点")
            : QString("测试所选节点的延迟；不会切换节点"));
        if (testButton->property("testing").toBool()!=testing) testButton->setProperty("testing",testing);
    }
    if (auto* update=findChild<QToolButton*>("nodeUpdateProfile")) {
        const auto* active=findProfile(state.activeProfile);
        const bool canUpdate=active && !active->source.isEmpty();
        const bool local=canUpdate && active->sourceType=="file";
        update->setText(local?"同步文件":"更新订阅");
        update->setAccessibleName(update->text());
        update->setEnabled(idle && canUpdate);
        update->setToolTip(!canUpdate?"当前配置没有可更新的来源":
            local?"从原文件同步配置，更新后可在配置页查看":"下载当前订阅的更新，在配置页查看和应用");
    }
    if (automaticAction_) automaticAction_->setEnabled(idle && state.ready && viewingActive && !group.value("fixed").toString().isEmpty() && QStringList{"URLTest", "Fallback"}.contains(type)); automaticAction_->setText(group.value("fixed").toString().isEmpty()?"自动选择中":"恢复自动选择");
    if (automaticAction_) automaticAction_->setVisible(QStringList{"URLTest", "Fallback"}.contains(type));
    if (locateAction_) locateAction_->setEnabled(state.ready && viewingActive && !group.value("now").toString().isEmpty());
    const auto* profile = findProfile(selectedProfile()); const bool single=selectedProfileIds().size()<=1; const bool valid = idle && profile && single;
    const bool current=profile && profile->id==state.activeProfile, newVersion=profile && profile->candidate!=profile->active;
    enable("profileChanges", profile && !state.exiting); enable("profilePolicyButton", valid); enable("profileManage", profile&&!state.exiting);
    enable("activateProfile", valid && (!current || newVersion || !state.ready));
    enable("reloadActiveProfile", valid && current && !newVersion);
    enable("rollbackProfile", valid && profile && !profile->lastGood.isEmpty());
    enable("renameProfile", valid);
    enable("deleteProfile", valid);
    enable("profileUpdatePolicy", valid);
    if (auto* action = findChild<QAction*>("replaceProfileSource")) action->setEnabled(valid && profile->sourceType == "file");
    updateProfileBatchAction();
    // 页面级反馈（P4.1）：订阅页最近一次更新/激活/批量更新的结论。空串表示没有待说明的结果。
    if (auto* hint = findChild<QLabel*>("proxyProfileImportHint"); hint && pageFeedback_.size() > 1) {
        const bool show = route_.view == ViewIds::Profiles && !pageFeedback_[1].isEmpty();
        if (hint->isVisible() != show) hint->setVisible(show);
        if (show && hint->text() != pageFeedback_[1]) hint->setText(pageFeedback_[1]);
    }
    // 首页控制区同理：代理总开关/路由方式/节点切换的失败结论。
    if (homeControlHint_) {
        const bool show = !pageFeedback_.isEmpty() && !pageFeedback_[0].isEmpty();
if (homeControlHint_)         homeControlHint_->setVisible(show);
        if (show && homeControlHint_->text() != pageFeedback_[0]) { homeControlHint_->setText(pageFeedback_[0]); homeControlHint_->setToolTip(pageFeedback_[0]); }
    }
    bool hasRecent = false;
    if (const auto* activeProfile = findProfile(state.activeProfile)) for (const auto& value : activeProfile->recentSelections) { const auto pair = value.toObject(); if (pair.value("group").toString() == selectedGroup_ && group.value("all").toArray().contains(pair.value("member"))) hasRecent = true; }
    if (recentNodes_) recentNodes_->setEnabled(idle && state.ready && viewingActive && hasRecent && QStringList{"Selector","URLTest","Fallback"}.contains(type));
    // W3：连接页自己刷新统计/空态/动作；这里只把状态变化转给页面，不再持有连接控件。
    if (proxyConnectionsPage_) proxyConnectionsPage_->syncState();
}
}
