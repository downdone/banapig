// CONTRACT owner=ui layer=ui
// invariant: re-rendering reflects observed state without replacing active user drafts
// forbidden: turning stale observations into commands or clearing unsaved field values
// lifecycle: Controller signals drive read-only rendering and scoped draft refresh
// tests: settings_inline_ui, profile_navigation_ui
// spec: docs/architecture.md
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
#include "FeedbackSync.h"
#include "AlarmDialog.h"
#include "ProfileTaskWindow.h"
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

namespace banapig {
using namespace WindowParts;
void MainWindow::refreshStatusSegments() {
    const auto& state = controller_->state();
    const auto issue=currentAlarmPresentation();
    const bool persistent=issue.visible();
    operationAlarm_->setText(issue.title);
    operationAlarm_->setToolTip(issue.technical);
    operationAlarm_->setVisible(persistent);
    statusAlarmMark_->setVisible(persistent);
    if (persistent) statusAlarmMark_->setPixmap(StatusShape::pixmap(issue.warning?"warning":"error",statusAlarmMark_->devicePixelRatioF()));
    statusAlarmDetails_->setVisible(state.readOnly);
    statusResolve_->setVisible(!state.readOnly&&persistent);
    UiText::set(statusResolve_,"text",issue.target==RecoveryTarget::Updates?localized("Feedback","View maintenance"):localized("Feedback","Resolve"));
    statusAlarm_->setVisible(persistent);
    operationStatus_->setVisible(persistent||!message_->text().isEmpty()||!transientNotice_->isHidden());
}

void MainWindow::showStatusAlarm(bool runtimeOnly) {
    const bool readOnly=controller_->state().readOnly;
    const auto issue=currentAlarmPresentation(runtimeOnly);
    const auto reason=issue.technical;
    if (!issue.visible()) return;
    for(auto* previous:findChildren<ProfileTaskWindow*>("statusAlarmWindow"))if(previous->isVisible()){
        if(previous->workspace()->editor("alarm-details")&&previous->windowTitle()==issue.title&&previous->property("issueTechnical").toString()==reason){previous->raise();previous->activateWindow();return;}
        previous->close();
    }

    auto* host=new ProfileTaskWindow(this,TaskWindowKind::Message);host->setObjectName("statusAlarmWindow");host->setWindowTitle(issue.title);
    host->setProperty("issueTechnical",reason);
    host->workspace()->configure("alarm-details",issue.title,{},[host]{host->close();});
    auto* task=new AlarmDialog(issue,readOnly,host->workspace());
    if (auto* directory=task->directoryButton())
        connect(directory,&QPushButton::clicked,task,[this]{openDirectory(controller_->dataRoot());});
    if (auto* resolve=task->recoveryButton()) {
        connect(resolve,&QPushButton::clicked,task,[this,host,target=issue.target,origin=feedbackOrigin_,consent=feedbackCode_=="PROXY_CONSENT_REQUIRED"]{host->close();QTimer::singleShot(0,this,[this,target,origin,consent]{
            if(target==RecoveryTarget::Updates)openSettingsTask("update");
            else if(target==RecoveryTarget::Proxy){if(consent)requestProxyEnabled(true);else navigate(workspaceRoute(WorkspaceArea::Proxy,WorkspacePage::Run));}
            else if(target==RecoveryTarget::Profiles)navigate(Route{origin.area==WorkspaceArea::Tunnel?ViewIds::TunnelProfiles:ViewIds::ProxyProfiles,kNoCategory,HomeAnchor::Control,-1,origin.area});
            else if(target==RecoveryTarget::Network)openSettingsTask("network");
            else if(target==RecoveryTarget::Component)openSettingsTask("engine");
            else controller_->refresh();
        });});
    }
    host->workspace()->mount(task,"alarm-details",issue.title);host->show();host->raise();host->activateWindow();
}
void MainWindow::updateState() {
    const auto& state = controller_->state();
    if (state.core == CoreState::Starting) model_.clearDelays();
    // 运行细节统一由固定状态栏和诊断入口承载，不塞进首页控制行。
    // 首页状态点的颜色与字形同样交给 QSS：代码只声明状态，不写颜色与字号。
    for (auto* widget : mutations_) widget->setEnabled(!state.busy && !state.exiting && !state.readOnly);
    nodeList_->setEnabled(!state.exiting); nodeCards_->setEnabled(!state.exiting);
    // 连接是用户意图；Controller 在必要时自行启动内核并处理回滚。
    const auto proxyControl=proxyControlView(*controller_);
    proxyEnabled_->setEnabled(proxyControl.enabled);
    { const QSignalBlocker block(proxyEnabled_); proxyEnabled_->setChecked(proxyControl.checked); }
    UiText::set(proxyEnabled_,"toolTip",proxyTakeoverHint(tunnelBlocksProxyTakeover(*controller_)));
    const LocalizedText autoStartTip=!state.autoStartKnown?localized("MainWindowState","System auto-start status could not be confirmed; re-read it before changing")
        :state.autoStartConflict?localized("MainWindowState","The system auto-start entry points to another path; changes will be rejected")
        :state.autoStartEnabled?localized("MainWindowState","Banapig auto-start is currently enabled; changes save immediately")
        :localized("MainWindowState","Banapig auto-start is currently disabled; changes save immediately");
    if (settingsFrame_) UiText::set(autoStart_,"toolTip",autoStartTip);
    refreshStatusSegments();
    // 「最近操作」段不再被 lastError 覆盖：告警有自己的段（P4.1 / N10）。
    if (feedbackError_.isEmpty() && !recentFeedback_ && noticeOperation_ == OperationId::Unspecified && !state.busy) { UiText::set(message_,"text",LocalizedText{}); UiText::set(message_,"toolTip",LocalizedText{}); }
    findChild<QToolButton*>("statusDetails")->setVisible(!message_->text().isEmpty());
    updateActions(); updateCurrentMember(); updateHome(); updateWorkspaceNavigation();
}
void MainWindow::cancelNodeSpeedTest() {
    if (controller_->testingNodes()) controller_->cancelTests();
    if (controller_->homeGroupTestStatus().value("running").toBool()) controller_->cancelHomeGroupTests();
}

void MainWindow::updateActions() {
    // 宿主构造期不派发动作刷新；不依赖其他页面的隐藏控件判断阶段。
    if (!uiReady_) return;
    const auto enable=[this](const char* name, bool on) { if (auto* action=findChild<QAction*>(name)) action->setEnabled(on); else if (auto* button=findChild<QPushButton*>(name)) button->setEnabled(on); };
    {
        auto* statusDetails=findChild<QToolButton*>("statusDetails");
        refreshStatusSegments();
        if (statusDetails) statusDetails->setVisible(!message_->text().isEmpty());
    }
    const auto& state = controller_->state(); const bool idle = !state.busy && !state.exiting && !state.readOnly;
    const auto& profiles=controller_->profiles();
    // 导出脱敏诊断是控制器级全来源快照：代理页与隧道页的两个入口受同一 busy/exiting 门控，
    // 写盘期间不弹保存对话框（P2 复核③）。
    enable("exportDiagnostics", !state.busy&&!state.exiting);
    enable("tunnelExportDiagnostics", !state.busy&&!state.exiting);
    enable("nodePreferences", idle&&!selectedGroup_.isEmpty()&&profilesCombo_->currentData().toString()==state.activeProfile);
    if (auto* objectActions=findChild<QWidget*>("profileObjectActions")) objectActions->setVisible(!selectedProfile().isEmpty());
    if (auto* order=findChild<QToolButton*>("profileOrder")) order->setVisible(profiles.size()>1);
    refreshRulesActions();
    enable("importGeoData", idle); enable("previewActiveConfig", !state.busy && !state.exiting && !state.activeProfile.isEmpty());
    const auto groupTest=controller_->homeGroupTestStatus();
    const bool testingGroup=groupTest.value("running").toBool();
    const bool testingNodes=controller_->testingNodes();
    if (cancelTestAction_) cancelTestAction_->setEnabled(testingNodes||testingGroup);
    {
        const bool empty=filter_.rowCount()==0;
        const bool noMatch=model_.rowCount()>0&&empty;
        const bool shutting=state.core==CoreState::Stopping;
        const bool waiting=state.core==CoreState::Starting || (state.core==CoreState::Running&&!state.ready);
        LocalizedText reason,action;
        if (noMatch) { reason=localized("MainWindowState","No matching nodes"); action=localized("MainWindowState","Clear search"); }
        else if (empty && !state.ready) {
            const auto& directoryError=controller_->nodeDirectory().error;
            reason=shutting?localized("MainWindowState","Proxy is stopping"):waiting?localized("MainWindowState","Proxy is starting node services"):
                state.core==CoreState::Failed?localized("MainWindowState","Proxy is temporarily unavailable"):
                !directoryError.isEmpty()?LocalizedText::literal(directoryError):localized("MainWindowState","Reading saved nodes…");
            if (idle && state.core==CoreState::Failed) action=localized("MainWindowState","View logs");
        } else if (empty && state.ready) {
            reason=localized("MainWindowState","No nodes in the current policy group");
            if (idle) action=localized("MainWindowState","Refresh nodes");
        }
        const auto run = [this,noMatch] {
            if (noMatch) { search_->clear(); return; }
            if (controller_->state().ready) { controller_->refresh(); return; }
            setPage(5);
        };
        UiText::set(nodeEmpty_,"text",reason);
        UiText::set(nodeCardsEmpty_,"text",reason);
        const int emptyHeight=nodeEmpty_->fontMetrics().lineSpacing()*2+(action.render().isEmpty()?20:60);
        if (empty) nodeViews_->setMaximumHeight(emptyHeight);
        else updateNodeCount();
        nodeSection_->findChild<QWidget*>("homeNodeEmptySpace")->setVisible(empty);
        nodeEmpty_->setVisible(!reason.render().isEmpty());
        nodeCardsEmpty_->setVisible(!reason.render().isEmpty());
        setEmptyStateAction(nodeList_,action.render(),run);
        setEmptyStateAction(nodeCards_,action.render(),run);
        if (auto* emptyAction=emptyStateAction(nodeList_)) UiText::set(emptyAction,"text",action);
        if (auto* emptyAction=emptyStateAction(nodeCards_)) UiText::set(emptyAction,"text",action);
    }    const auto findProfile = [this](const QString& id) -> const Profile* { for (const auto& p : controller_->profiles()) if (p.id == id) return &p; return nullptr; };
    const auto* selectedSource = findProfile(profilesCombo_->currentData().toString());
    profilesCombo_->setEnabled(!state.exiting && !state.busy);
    const bool viewingActive = selectedSource && selectedSource->id == state.activeProfile;
    const bool pending=selectedSource && selectedSource->candidate!=selectedSource->active;
    LocalizedText profileTip;
    if (!selectedSource) profileTip=localized("MainWindowState","Add a subscription first");
    else if (viewingActive && pending) profileTip=localized("MainWindowState","In use: %1\nAn update is ready to apply; downloading it does not automatically replace the running version").arg(selectedSource->name);
    else if (viewingActive) profileTip=localized("MainWindowState","In use: %1").arg(selectedSource->name);
    else if (pending) profileTip=localized("MainWindowState","Selected for use: %1\nAn update is ready to apply; downloading it does not automatically replace the running version").arg(selectedSource->name);
    else profileTip=localized("MainWindowState","Selected for use: %1").arg(selectedSource->name);
    UiText::set(profilesCombo_,"toolTip",profileTip);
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
    const bool canTest=idle && !testingNodes && !testingGroup && state.ready && viewingActive && model_.rowCount()>0;
    const bool testingAll=testingGroup&&groupTest.value("group").toString().isEmpty();
    if (auto* all=findChild<QToolButton*>("testAllNodes")) {
        UiText::set(all,"text",testingAll?localized("MainWindowState","Cancel speed test"):localized("ProxyNodes","Test all nodes"));
        UiText::set(all,"toolTip",testingAll
            ?localized("MainWindowState","Speed test %1 / %2 · click to cancel").arg(groupTest.value("completed").toInt()).arg(groupTest.value("total").toInt())
            :localized("ProxyNodes","Test all nodes in the running profile, including filtered-out nodes"));
        all->setEnabled(testingAll||(idle&&!testingNodes&&!testingGroup&&state.ready&&viewingActive&&!controller_->proxies().isEmpty()));
    }
    if (homeGroupTestAction_) homeGroupTestAction_->setEnabled(canTest&&controller_->proxies().value(selectedGroup_).toObject().value("all").isArray());
    if (testSelectedAction_) testSelectedAction_->setEnabled(canTest && hasNode);
    static_cast<NodeCardView*>(nodeCards_)->setTestEnabled(canTest);
    static_cast<NodeRowView*>(nodeList_)->setTestEnabled(canTest);
    // 组测速和单节点测速共用一个可见取消入口，显示各自的进度。
    if (auto* testButton=findChild<QToolButton*>("nodeTestButton")) {
        const bool testing=testingNodes||(testingGroup&&!testingAll);
        const LocalizedText label=testing?localized("MainWindowState","Cancel speed test"):localized("MainWindowState","Speed test");
        UiText::set(testButton,"text",label);
        UiText::set(testButton,"accessibleName",testingNodes?localized("MainWindowState","Cancel the active node speed test"):label);
        testButton->setIcon(UiIcons::icon(testing?UiIcons::Glyph::Close:UiIcons::Glyph::Gauge,
            testing?UiTheme::Error:UiTheme::Secondary));
        testButton->setVisible(testing);
        testButton->setEnabled(testing||(canTest&&hasNode));
        LocalizedText tooltip;
        if (testing) tooltip=localized("MainWindowState","Speed test %1 / %2 · click to cancel")
            .arg(testingGroup?groupTest.value("completed").toInt():testButton->property("probeDone").toInt())
            .arg(testingGroup?groupTest.value("total").toInt():testButton->property("probeTotal").toInt());
        else if (!state.ready) tooltip=localized("MainWindowState","Core is not ready; speed test is unavailable");
        else if (!viewingActive) tooltip=localized("MainWindowState","Switch to the running profile before testing");
        else if (!hasNode) tooltip=localized("MainWindowState","Select a node first");
        else tooltip=localized("MainWindowState","Test the selected node's latency; this does not switch nodes");
        UiText::set(testButton,"toolTip",tooltip);
        if (testButton->property("testing").toBool()!=testing) testButton->setProperty("testing",testing);
    }
    if (auto* update=findChild<QToolButton*>("nodeUpdateProfile")) {
        const auto* active=findProfile(state.activeProfile);
        const bool canUpdate=active && !active->source.isEmpty();
        const bool local=canUpdate && active->sourceType=="file";
        const LocalizedText label=local?localized("MainWindowState","Sync file"):localized("MainWindowState","Update subscription");
        UiText::set(update,"text",label);
        UiText::set(update,"accessibleName",label);
        update->setVisible(canUpdate);
        update->setEnabled(idle && canUpdate);
        LocalizedText tooltip;
        if (!canUpdate) tooltip=localized("MainWindowState","The current profile has no updatable source");
        else if (local) tooltip=localized("MainWindowState","Sync the profile from its original file; review the update on the Profiles page");
        else tooltip=localized("MainWindowState","Download the current subscription update; review and apply it on the Profiles page");
        UiText::set(update,"toolTip",tooltip);
    }
    if (automaticAction_) automaticAction_->setEnabled(idle && state.ready && viewingActive && !group.value("fixed").toString().isEmpty() && QStringList{"URLTest", "Fallback"}.contains(type));
    if (automaticAction_) UiText::set(automaticAction_,"text",group.value("fixed").toString().isEmpty()?localized("MainWindowState","Automatic selection active"):localized("MainWindowState","Restore automatic selection"));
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
    // 页面级反馈（P4.1）：实时回执与缓存重放共用 applyPageFeedback；直接改 hint 会丢掉 tone。
    if (pageFeedback_.size() > 1) {
        const bool show = route_.view == ViewIds::Profiles && !pageFeedback_[1].render().isEmpty();
        applyPageFeedback(1, show ? pageFeedback_[1].render() : QString(), show ? pageFeedbackTone(1) : QString());
    }
    // 首页控制区同理：代理总开关/路由方式/节点切换的失败结论。
    if (!pageFeedback_.isEmpty()) {
        const bool show = !pageFeedback_[0].render().isEmpty();
        applyPageFeedback(0, show ? pageFeedback_[0].render() : QString(), show ? pageFeedbackTone(0) : QString());
    }
    bool hasRecent = false;
    if (const auto* activeProfile = findProfile(state.activeProfile)) for (const auto& value : activeProfile->recentSelections) { const auto pair = value.toObject(); if (pair.value("group").toString() == selectedGroup_ && group.value("all").toArray().contains(pair.value("member"))) hasRecent = true; }
    if (recentNodes_) recentNodes_->setEnabled(idle && state.ready && viewingActive && hasRecent && QStringList{"Selector","URLTest","Fallback"}.contains(type));
    // W3：连接页自己刷新统计/空态/动作；这里只把状态变化转给页面，不再持有连接控件。
    if (proxyConnectionsPage_) proxyConnectionsPage_->syncState();
}
}
