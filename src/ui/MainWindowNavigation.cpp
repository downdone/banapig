// CONTRACT owner=ui layer=ui
// invariant: task identity deduplicates entry and returning restores its original context
// forbidden: discarding drafts during harmless navigation or manufacturing a duplicate editor
// lifecycle: TaskWorkspace owns retained editors and explicit real-loss dismissal
// tests: navigation_contract_tests, flat_workspace_tests
// spec: docs/architecture.md
#include "app/AppController.h"
#include "MainWindow.h"
#include "InlineTaskSection.h"
#include "ViewIds.h"
#include "WebsiteTestsPage.h"
#include "ProxyConnectionsPage.h"
#include "ConnectionOptions.h"
#include "StatusSentence.h"
#include "WindowChrome.h"
#include "TaskWorkspace.h"
#include "DetailsDrawer.h"
#include "DialogDraftGuard.h"
#include "UiDialogs.h"
#include "OutboundDialog.h"
#include "DnsDialog.h"
#include "ProxyProfilesPage.h"
#include "ProfileCollectionTools.h"
#include "TunnelProfilesPage.h"
#include "ProfileCardList.h"
#include "UiTheme.h"
#include "UiIcons.h"
#include "domain/RuleDraft.h"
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
#include <QListView>
#include <QScrollBar>
#include <QPlainTextEdit>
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
#include "SettingsWindow.h"
#include "SettingsTaskWindow.h"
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

namespace banapig {
using namespace WindowParts;
namespace {
// 侧栏页面槽位：与 MainWindowWorkspaces.cpp 的固定顺序一致（运行/成员/配置/连接/测试/日志）。
// 返回 -1 表示该视图没有对应页面项（影子 Profiles、已退役 Data、全局页面）。
int sidebarPageSlot(const Route& route) {
    switch (route.view) {
    // 2026-11-30：节点区回到代理运行页，代理侧栏只有「运行」一项（成员槽只属于隧道）；
    // 旧 Home@Nodes 锚点仅用于读取旧键，不改变高亮槽位。
    case ViewIds::Home: return 0;
    case ViewIds::ProxyProfiles: return 2;
    case ViewIds::ProxyConnections: return 3;
    case ViewIds::ProxyTests: return 4;
    case ViewIds::ProxyLogs: return 5;
    case ViewIds::Tunnel: return 0;
    case ViewIds::TunnelPeers: return 0;
    case ViewIds::TunnelProfiles: return 2;
    case ViewIds::TunnelLogs: return 5;
    default: return -1;
    }
}
} // namespace
MainWindow::NavHighlight MainWindow::activeNavigation(const Route& route) const {
    // 唯一派生：一个路由只点亮一个维度——要么一级列表项，要么工作区（区域+页面）。
    // area != Global：工作区组承载选中，一级列表不亮。
    if (route.area!=WorkspaceArea::Global) {
        if (const int page=sidebarPageSlot(route); page>=0) return {-1,int(route.area),page};
        // 影子页（旧键 view:profiles@proxy/@tunnel）与不可路由页没有独立入口：不点亮任何项，
        // 否则「配置影子」会误点亮工作区里的运行页。
        return {-1,-1,-1};
    }
    switch (route.view) {
    // 归一化后 Home@Global 只来自旧入口/冒烟清单；兜底视作「代理工作区 · 运行」。
    case ViewIds::Home:   return {-1,int(WorkspaceArea::Proxy),int(WorkspacePage::Run)};
    case ViewIds::Rules:  return {ViewIds::Rules,-1,-1};
    case ViewIds::Settings: return {ViewIds::Settings,-1,-1};
    default:              return {ViewIds::Overview,-1,-1};
    }
}
void MainWindow::showTransientNotice(const QString& text, int milliseconds) {
    if (!transientNotice_ || text.isEmpty()) return;
    const quint64 generation = ++transientGeneration_;
    transientNotice_->setText(text);
    transientNotice_->setToolTip(text);
    transientNotice_->setAccessibleDescription(text);
    transientNotice_->show();
    // 代次保证「新提示覆盖旧提示」时旧定时器不会把新内容清掉；不新增常驻 QTimer。
    QTimer::singleShot(milliseconds > 0 ? milliseconds : 0, this, [this, generation] {
        if (generation != transientGeneration_ || !transientNotice_) return;
        transientNotice_->clear();
        transientNotice_->hide();
    });
}
QWidget* MainWindow::firstInteractiveIn(QWidget* page) const {
    if (!page) return nullptr;
    for (auto* candidate : page->findChildren<QWidget*>()) {
        if (!candidate || candidate->focusPolicy() == Qt::NoFocus) continue;
        if (!candidate->isVisibleTo(page) || !candidate->isEnabled()) continue;
        // 滚动条/视图内部控件不是页面入口；它们由滚动容器自己管理焦点。
        if (qobject_cast<QScrollBar*>(candidate)) continue;
        return candidate;
    }
    return page;
}
void MainWindow::focusFirstPageControl() {
    auto* page = pages_ ? pages_->currentWidget() : nullptr;
    if (!page) return;
    auto* target = firstInteractiveIn(page);
    if (!target) return;
    if (target->focusPolicy() == Qt::NoFocus) target->setFocusPolicy(Qt::StrongFocus);
    if (target != focusWidget()) target->setFocus(Qt::OtherFocusReason);
}
void MainWindow::restoreFocusSource() {
    QPointer<QWidget> source = workspaceFocusSource_;
    workspaceFocusSource_.clear();
    if (!source) source = navigationFocusSource_;
    if (source && isAncestorOf(source) && source->isVisible() && source->isEnabled()) {
        source->setFocus(Qt::OtherFocusReason);
        return;
    }
    focusFirstPageControl();
}
void MainWindow::syncSectionNavigation(const Route& route) {
    const auto highlight=activeNavigation(route);
    { const QSignalBlocker block(navigation_);
      int current=-1;
      for (int i=0;i<navigation_->count();++i) {
          auto* item=navigation_->item(i);
          const auto label=ViewIds::title(item->data(Qt::UserRole).toInt());
          item->setText(label); item->setToolTip(label);
          const bool active=item->data(Qt::UserRole).toInt()==highlight.listView;
          item->setData(ActiveNavigationRole,active);
          if (active) current=i;
      }
      if (current<0) navigation_->clearSelection();
      navigation_->setCurrentRow(current); }
    // 设置齿轮是列表项的快捷方式：两者的选中态永远同步。
    settingsNav_->setChecked(highlight.listView==ViewIds::Settings);
    if (route.area!=WorkspaceArea::Global) {
        workspace_.area=route.area;
        // A category selection is local to its task, including after a lightweight window rebuild.
        if (highlight.page==0) workspace_.homeArea=route.area;
        if (highlight.page==2) workspace_.profilesArea=route.area;
        if (highlight.page==5) workspace_.logsArea=route.area;
        workspace_.routes[route.area==WorkspaceArea::Tunnel?1:0]=route;
    }
    updateWorkspaceNavigation();
    updateTopbar();
    updateWindowTitle();
}
void MainWindow::changeEvent(QEvent* event) {
    QMainWindow::changeEvent(event);
    if(event->type()!=QEvent::LanguageChange||!uiReady_)return;
    // Locale changes only presentation; preserve routes, drafts and connection intent.
    const auto settings=ViewIds::title(ViewIds::Settings);
    settingsNav_->setText(settings); settingsNav_->setAccessibleName(settings); settingsNav_->setToolTip(settings);
    navigation_->setAccessibleName(QCoreApplication::translate("Navigation","Page navigation"));
    updateSidebar(); syncSectionNavigation(route_);
    // Repaint retained feedback only; updateState can clear delays and routing can restart timers.
    for(int page=0;page<pageFeedback_.size();++page)applyPageFeedback(page,pageFeedback_.at(page).render(),pageFeedbackTone(page));
    refreshStatusSegments();
}
// 视图 ID 与页面栈下标一一对应。
int MainWindow::stackIndex(int view) { return view==ViewIds::TunnelProfiles?ViewIds::ProxyProfiles:view; }
void MainWindow::navigate(Route route) {
    if (route.view==ViewIds::Settings&&settingsWindowOpen()) {
        openSettingsWindow();
        return;
    }
    // 旧编号只允许出现在 setPage()/GuiHost 这类整数入口，那里已经过 fromLegacyPage()。
    // 这里不能再按 view==2 猜测「首页节点」：K 版起 2 是规则视图，按数字归一化会把规则页吞掉。
    // 路由归一化：Home@Global 是旧入口/旧 routeKey 的遗留形态，统一按代理工作区解释，
    // 否则高亮会落在「运行」而实际内容滚在节点区（见复核 R1）。
    if (route.view == ViewIds::Home && route.area == WorkspaceArea::Global) route.area = WorkspaceArea::Proxy;
    // P2.4：旧键 view:profiles 是别名（值等同 ProxyProfiles）；带隧道上下文时归一化到隧道配置页。
    if (route.view == ViewIds::ProxyProfiles && route.area == WorkspaceArea::Tunnel) route.view = ViewIds::TunnelProfiles;
    // W3：工作区独立页自身隐含区域；无后缀的 Route{ProxyConnections} 等按视图补全，
    // 与 routeFromKey 的归一化保持同一条规则（否则高亮会落到「总览」）。
    if (route.area == WorkspaceArea::Global) {
        const bool proxyView = route.view==ViewIds::ProxyProfiles
            || route.view==ViewIds::ProxyConnections || route.view==ViewIds::ProxyTests || route.view==ViewIds::ProxyLogs;
        const bool tunnelView = route.view==ViewIds::TunnelPeers || route.view==ViewIds::TunnelProfiles || route.view==ViewIds::TunnelLogs;
        if (proxyView) route.area = WorkspaceArea::Proxy;
        if (tunnelView) route.area = WorkspaceArea::Tunnel;
    }
    if (route.view==ViewIds::Tunnel && route.anchor==HomeAnchor::Nodes) {
        route.view=ViewIds::TunnelPeers; route.anchor=HomeAnchor::Control;
    }
    if (!isRoutableView(route)) return;
    // 当前选中项已经表达位置；重复进入保持静默，不重放页面副作用。
    if (route == route_ && contentStack_ && contentStack_->currentIndex() == 0 && isVisible()) {
        settingsNav_->setChecked(route_.view==ViewIds::Settings);
        updateWorkspaceNavigation();
        return;
    }
    if (route.view != route_.view) {
        // Daymark's safe navigation keeps a draft in its owning task. Only an
        // in-flight write blocks navigation; switching sections never discards.
        if ((route_.view==ViewIds::ProxyProfiles||route_.view==ViewIds::TunnelProfiles) && proxyProfilesPage_ && DialogDraftGuard::hasPending(proxyProfilesPage_)) {
            showTransientNotice(QCoreApplication::translate("Navigation","Import in progress; please wait")); syncSectionNavigation(route_); return;
        }
        if (route_.view==ViewIds::Settings && settingsDirectory_ && DialogDraftGuard::hasPending(settingsDirectory_)) {
            showTransientNotice(QCoreApplication::translate("Navigation","Submission in progress; please wait"));syncSectionNavigation(route_);return;
        }
        if (contentStack_ && contentStack_->currentIndex() != 0) {
            if (auto* workspace = qobject_cast<TaskWorkspace*>(contentStack_->currentWidget())) {
                if (DialogDraftGuard::hasPending(workspace)) {
                    workspace->note(QCoreApplication::translate("TaskWorkspace","A submission is still in progress. Wait before switching pages."));
                    showTransientNotice(QCoreApplication::translate("Navigation","Submission in progress; please wait"));
                    syncSectionNavigation(route_); return;
                }
                if (DialogDraftGuard::hasDrafts(workspace)) suspendedWorkspaces_[route_.view] = workspace;
            }
        }
        if (auto* workspace=workspaces_.value(ViewIds::Profiles); workspace && workspace->isVisible() && workspace->context().startsWith("profile:")) {
            if (DialogDraftGuard::hasPending(workspace)) {
                workspace->note(QCoreApplication::translate("TaskWorkspace","A submission is still in progress. Wait before switching pages."));
                showTransientNotice(QCoreApplication::translate("Navigation","Submission in progress; please wait"));
                syncSectionNavigation(route_); return;
            }
            if (DialogDraftGuard::hasDrafts(workspace)) suspendedWorkspaces_[ViewIds::Profiles]=workspace;
            else suspendedWorkspaces_.remove(ViewIds::Profiles);
            workspace->hide();
        }
    }
    if (route!=route_) {
        if (homeRouteRow_) for (auto* menu:homeRouteRow_->findChildren<QMenu*>("routeModeMenu")) menu->close();
        if (auto* table=proxyConnectionsPage_?proxyConnectionsPage_->table():nullptr) for (auto* menu:table->findChildren<QMenu*>("connectionContextMenu")) menu->close();
        if (auto* filters=findChild<QWidget*>("nodeFilterPopup")) filters->close();
        if (auto* columns=findChild<QWidget*>("connectionColumnsPopup")) columns->close();
    }
    if (contentStack_) contentStack_->setCurrentIndex(0);
    // Returning from another section resumes the profile object. The explicit
    // “返回配置” control is the only normal path back to the profile list.
    if (route.view!=route_.view) if (auto* drawer=qobject_cast<DetailsDrawer*>(detailsDrawer_.data())) drawer->closeDrawer();
    // 设置分类只在调用方显式给出时应用；kNoCategory 表示沿用当前分类。
    // K8 起分类不再是页签：域内只把视野滚到对应分组，窗口标题仍带分类名。
    if (route.view == ViewIds::Settings) {
        // kNoCategory 表示「沿用当前分类」：路由里留下的是实际生效的分类，
        // 否则同一视图内的下一次导航会把视野拨回顶部，标题也会丢掉分类名。
        if (route.category >= 0 && route.category < settingsSections_.size()) {
            selectSettingsCategory(route.category);
            // 分组都在同一个滚动面里，几何要等这一轮布局结束才有效：
            // 离屏时同步读到的卡片偏移是旧布局（顶边 0），滚完再定位一次。
            const int category = route.category;
            QTimer::singleShot(0, this, [this, category] { ensureSettingsGroupVisible(category); });
        }
    }
    // W3：数据页页签已退役，路由不再携带 tab；连接/测试/日志各是一个视图。
    route_ = route;
    updateWorkspacePage();

    // 离开连接页时关闭详情抽屉；采样/日志流的收尾由页面生命周期对象负责。
    if (route.view != ViewIds::ProxyConnections && connectionDetail_) connectionDetail_->close();
    if (groupEditor_) groupEditor_->setVisible(route.view == ViewIds::Home &&
        groupEditor_->property("profileId").toString() == profilesCombo_->currentData().toString() &&
        groupEditor_->property("groupName").toString() == selectedGroup_);
    if (route.view != ViewIds::Settings && configPreview_) configPreview_->close();
    if (outboundDialog_) outboundDialog_->close();
    pages_->setCurrentIndex(stackIndex(route.view));
    if (auto* workspace = suspendedWorkspaces_.value(route.view).data()) {
        if (DialogDraftGuard::hasDrafts(workspace)) showWorkspace(workspace);
        else suspendedWorkspaces_.remove(route.view);
    }
    syncSectionNavigation(route);
    // 页面副作用集中在各页对象的 onEnter/onLeave（S1），这里只按顺序触发。
    pageRouter_.go(route);
    // I6：键盘用户切换页面后不再需要穿过剩余侧栏——焦点直接落到页面首个可交互控件。
    if (isVisible()) {
        if (auto* focused = QApplication::focusWidget(); focused && focused != this && pages_ && !pages_->isAncestorOf(focused)) navigationFocusSource_ = focused;
        focusFirstPageControl();
    }
}
QWidget* MainWindow::showTool(const QString& tool, const QString& objectKey, const std::function<QWidget*()>& factory) {
    if(objectKey.isEmpty()) for(auto* section:findChildren<InlineTaskSection*>()) if(section->property("inlineTool").toString()==tool) {
        if (route_.view!=ViewIds::Settings) openSettingsWindow();
        auto* editor=section->revealEditor();
        if(auto* scroll=findChild<QScrollArea*>("settingsDirectoryScroll"))scroll->ensureWidgetVisible(section);
        if(editor)editor->setFocus(Qt::OtherFocusReason);return editor;
    }
    if(tool=="tun") if(auto* editor=findChild<QWidget*>("tunDialog");editor&&editor->property("inlineSettings").toBool()) {
        if (route_.view!=ViewIds::Settings) openSettingsWindow();
        if(auto* scroll=findChild<QScrollArea*>("settingsDirectoryScroll"))scroll->ensureWidgetVisible(editor);editor->setFocus(Qt::OtherFocusReason);return editor;
    }
    if(tool=="dns") for(auto* editor:findChildren<DnsDialog*>()) if(editor->property("dnsProfileId").toString()==objectKey) {
        for(auto* parent=editor->parentWidget();parent;parent=parent->parentWidget()) if(auto* workspace=qobject_cast<TaskWorkspace*>(parent)) {
            if(workspace->reveal(editor)){if(workspace->property("dedicatedWindow").toBool()){workspace->window()->show();workspace->window()->raise();}else showWorkspace(workspace);return editor;} break;
        }
    }
    const QHash<QString,QString> profileTasks{{"dns","dns"},{"proxy-editor","nodes"},{"proxy-chain","chain"}};
    if(profileTasks.contains(tool)&&!objectKey.isEmpty())return openProfileTask(objectKey,profileTasks.value(tool));
    // 唯一入口（S2）：同一「工具+对象」第二次打开时 raise 已有窗口，不再新建。
    // 单例工具把 objectKey 留空。
    auto* workspace=taskWorkspace();
    if (!workspace->creating()) {
        if (route_.view==ViewIds::Settings&&(tool=="backup"||tool=="local-backup"||tool=="remote-backup")) {
            const auto task=tool=="backup"?objectKey:tool=="local-backup"?QString("local-history"):QString("remote-history");
            openBackupTask(task); return taskWorkspace()->editor("backup:"+task);
        }

    }
    if (route_.view==ViewIds::Settings&&!workspace->creating()) workspace=taskWorkspaceFor(tool);
    const auto key=tool+":"+objectKey;
    if (auto* existing=workspace->editor(key)) { workspace->select(key); showWorkspace(workspace); return existing; }
    auto* widget=toolWindows_.show(tool,objectKey,factory);
    if (auto* dialog=qobject_cast<QDialog*>(widget)) presentTask(dialog,key);
    return widget;
}
void MainWindow::setPage(int index) { navigate(fromLegacyPage(index)); }
Route MainWindow::currentRoute() const { return route_; }
void MainWindow::applyHomeAnchor(HomeAnchor anchor) {
    // 2026-11-30：代理节点区回到运行页，Home@Nodes 只是旧键读取形态（Route 侧已归一化为
    // Control），运行页是单一屏幕，不再需要按锚点滚动。保留入口以维持 PageServices 契约。
    Q_UNUSED(anchor)
}
void MainWindow::showOutboundDiagnostics() {
    const auto makeDialog=[this] { outboundDialog_=new OutboundDialog(controller_,this); return outboundDialog_.data(); };
    if (settingsWindowOpen()) {
        openSettingsEditor(settingsEditorOwner(),"outbound",QCoreApplication::translate("Settings","Diagnostics"),makeDialog);
    } else {
        showTool("outbound",{},makeDialog);
    }
}
TaskWorkspace* MainWindow::taskWorkspace() {
    const int domain=route_.view==ViewIds::Rules?ViewIds::Profiles:route_.view;
    if (auto* workspace=workspaces_.value(domain)) return workspace;
    return taskWorkspaceFor("default");
}
TaskWorkspace* MainWindow::taskWorkspaceFor(const QString& family) {
    const int domain=route_.view==ViewIds::Rules?ViewIds::Profiles:route_.view;
    const auto key=QString::number(domain)+":"+family;
    if (auto* workspace=taskFamilies_.value(key)) { workspaces_[domain]=workspace; return workspace; }
    auto* workspace=new TaskWorkspace; workspaces_[domain]=workspace; taskFamilies_[key]=workspace; contentStack_->addWidget(workspace);
    workspace->configure(domain==ViewIds::Settings?QString("settings"):QString("section-%1").arg(domain),ViewIds::titleMessage(domain),{},[this] { returnFromWorkspace(); });
    workspace->requested=[this,workspace] { showWorkspace(workspace); };
    return workspace;
}
void MainWindow::showWorkspace(TaskWorkspace* workspace) {
    if (auto* drawer=qobject_cast<DetailsDrawer*>(detailsDrawer_.data())) drawer->closeDrawer();
    if (contentStack_->currentWidget()!=workspace) {
        // I8：进入任务前记住来源控件；关任务（Esc/返回）时焦点回到原处。
        if (auto* focused = QApplication::focusWidget(); focused && focused != this && isAncestorOf(focused) && !workspace->isAncestorOf(focused))
            workspaceFocusSource_ = focused;
    }
    if (contentStack_->indexOf(workspace)<0) {
        workspace->hide(); workspace->setProperty("profileInspector",false);
        workspace->style()->unpolish(workspace); workspace->style()->polish(workspace);
        contentStack_->addWidget(workspace);
    }
    contentStack_->setCurrentWidget(workspace);
    // I8：任务接管内容区后焦点也进入任务，Esc 返回才可用；落在首个可交互控件（返回钮/编辑器）。
    if (!workspace->isAncestorOf(QApplication::focusWidget())) {
        if (auto* target=firstInteractiveIn(workspace)) {
            if (target->focusPolicy()==Qt::NoFocus) target->setFocusPolicy(Qt::StrongFocus);
            target->setFocus(Qt::OtherFocusReason);
        }
    }
    refreshTimer_.stop(); controller_->setHomeVisible(false); controller_->setRulesVisible(false);
    controller_->setConnectionsVisible(false); controller_->setDiagnosticsVisible(false); websitePage_->setActive(false);
}
void MainWindow::returnFromWorkspace() {
    if (outboundDialog_) outboundDialog_->close();
    suspendedWorkspaces_.remove(route_.view);
    const auto* profileWorkspace = workspaces_.value(route_.view);
    const bool returningProfile = proxyProfilesPage_ && contentStack_ && !profileDetailId_.isEmpty() &&
        profileWorkspace && profileWorkspace->context().startsWith("profile:");
    contentStack_->setCurrentIndex(0); pageRouter_.go(route_);
    if (returningProfile) {
        // 回到开任务前的列表位置与焦点：代理配置页 / 隧道配置页各自持有滚动与选择。
        auto* page = route_.view==ViewIds::TunnelProfiles && tunnelProfilesPage_
            ? static_cast<QWidget*>(tunnelProfilesPage_) : static_cast<QWidget*>(proxyProfilesPage_);
        const int position = profileListReturnScroll_;
        QTimer::singleShot(0, this, [page, position] {
            if (!page || !page->isVisible()) return;
            if (auto* proxy = qobject_cast<ProxyProfilesPage*>(page)) { proxy->restoreScroll(position); proxy->cards()->view()->setFocus(Qt::OtherFocusReason); }
            else if (auto* tunnel = qobject_cast<TunnelProfilesPage*>(page)) { tunnel->restoreScroll(position); tunnel->cards()->view()->setFocus(Qt::OtherFocusReason); }
        });
    } else {
        // 非配置文件任务：焦点回到打开它之前的控件（找不到则回到页面首控件）。
        restoreFocusSource();
    }
}
void MainWindow::presentTask(QDialog* editor,const QString& key,const QString& title) {
    for(auto* parent=editor->parentWidget();parent;parent=parent->parentWidget())if(auto* host=qobject_cast<TaskWorkspace*>(parent)){host->mount(editor,key,title);return;}
    if(presentingProfileTask_){presentingProfileTask_->mount(editor,key,title);return;}
    auto* workspace=taskWorkspace();
    workspace->mount(editor,key,title);
}
bool MainWindow::confirmDiscardEdits() {
    if (DialogDraftGuard::hasPending(this)) {
        // I5：窗口关闭与托盘退出共用这里；在途写入不是静默拒绝。
        showTransientNotice(QCoreApplication::translate("Navigation","Submission in progress; please wait"));
        return false;
    }
    if (!DialogDraftGuard::hasDrafts(this)) return true;
    return UiDialogs::confirm(this,localized("DraftGuard","Unsaved changes"),localized("DraftGuard","Continuing will discard unsaved changes on the main page and in open editors. Continue?"));
}
void MainWindow::closeEvent(QCloseEvent* event) {
    if (controller_->state().exiting) { event->accept(); return; }
    if (!trayAvailable_) { event->ignore(); if (confirmDiscardEdits()) controller_->requestExit(); return; }
    if (!controller_->settings().lightweight) { event->ignore(); if (settingsWindowOpen()) settingsWindow_->reject(); hide(); return; }
    if (!confirmDiscardEdits()) { event->ignore(); return; }
    emit guiReleaseRequested(); event->accept();
}
int MainWindow::page() const { return toLegacyPage(route_); }
void MainWindow::updateTopbar() {
    // 顶栏只表达「现在在哪 + 现在什么状态」，与侧栏状态条共用同一句状态结论。
    if (!topbarTitle_) return;
    const auto& state = controller_->state();
    const auto facts = statusFacts(state, controller_->settings(), activeProfileName(), controller_->linkStates());
    const auto sentence = statusSentence(facts);
    // 强调色与短状态词都来自状态句的单一推导，不再在此重复判断。
    const auto dotState = sentence.accent;
    const QString status = shortStatus(facts);
    // 配置页已经有带来源选择的“导入…”行；顶栏 + 只作首页快捷入口。
    // With no configuration the Home empty state is the sole import action.
    if(auto* tools=findChild<ProfileCollectionTools*>())tools->setVisible((route_.view==ViewIds::ProxyProfiles||route_.view==ViewIds::TunnelProfiles) && contentStack_->currentIndex()==0);
    const bool configActions=false; // 导入只在配置集合页，避免运行页重复入口。
    if (auto* button=findChild<QToolButton*>("toolbarAdd")) { button->setVisible(configActions); button->setIcon(UiIcons::icon(UiIcons::Glyph::Plus,UiTheme::Brand)); }
    const auto scopedTitle=workspaceTitle(route_);
    // P2.1：规则页是独立只读视图（不再是「配置」的附属页），标题与副标题直接说明其只读性。
    const int slot=activeNavigation(route_).page;
    const auto taskTitle=slot==0&&route_.view!=ViewIds::TunnelPeers?QCoreApplication::translate("Navigation","Connections"):
        slot==2?QCoreApplication::translate("Navigation","Profiles"):
        slot==3?QCoreApplication::translate("Navigation","Active connections"):
        slot==5?QCoreApplication::translate("Navigation","Logs"):QString();
    const auto title=!taskTitle.isEmpty()?taskTitle:!scopedTitle.isEmpty()?scopedTitle:ViewIds::title(route_.view);
    const auto subtitle=route_.view==ViewIds::Rules?QCoreApplication::translate("Navigation","Active core rules (read-only)"):ViewIds::subtitle(route_.view);
    WindowParts::updateTopbar(this,title,subtitle,status,dotState);
    QString tone="blue";
    switch (route_.view) {
    case ViewIds::ProxyProfiles: case ViewIds::TunnelProfiles: case ViewIds::Tunnel: case ViewIds::TunnelPeers: case ViewIds::Rules: tone="purple"; break;
    case ViewIds::ProxyConnections: tone="orange"; break;
    case ViewIds::ProxyTests: tone="pink"; break;
    case ViewIds::ProxyLogs: case ViewIds::TunnelLogs: case ViewIds::Settings: tone="gray"; break;
    default: break;
    }
    if (topbarTitle_->property("headingTone").toString()!=tone) {
        topbarTitle_->setProperty("headingTone",tone);
        topbarTitle_->style()->unpolish(topbarTitle_); topbarTitle_->style()->polish(topbarTitle_);
    }
    if (topbarStatusText_) topbarStatusText_->setToolTip(sentence.line1);
}
void MainWindow::updateWindowTitle() {
    // 路由使用分组身份，不依赖标题标签位于卡内或卡外。
    const QString category = route_.view == ViewIds::Settings && route_.category >= 0 && route_.category < settingsSections_.size()
        ? settingsSections_[route_.category]->property("settingSection").toString() : QString();
    const QString title = routeTitle(route_, category);
    if (windowTitle() != title) setWindowTitle(title);
}
int MainWindow::memberView() const { return nodeViews_ && nodeViews_->currentIndex() == 1 ? 1 : 0; }
void MainWindow::showEvent(QShowEvent* event) {
    if (route_.view == ViewIds::Rules) refreshRuleMirror();
    QMainWindow::showEvent(event);
    // 构造期页面栈停留在索引 0、route_ 可能已是别处（GuiHost 在构造后立刻 navigate）；
    // 这里只补齐栈位置与可见性，页签/侧栏/订阅标记已由 navigate 处理过。
    if (const int target = stackIndex(route_.view); target != pages_->currentIndex()) pages_->setCurrentIndex(target);
    updateTopbar();
    if (contentStack_&&contentStack_->currentIndex()!=0) return;
    // 副作用由页面对象承担；同视图重入也经路由。
    pageRouter_.go(route_);
}
void MainWindow::hideEvent(QHideEvent* event) {
    homeOutboundSnapshot_={}; updateHomeOutbound();
    if (proxyConnectionsPage_) proxyConnectionsPage_->flushPreferences();
    if (outboundDialog_) outboundDialog_->close();
    // 页面副作用统一由页对象承担；这里只做窗口级的收尾（连接书签在 connectionsPageLeft 里记录）。
    pageRouter_.leave();
    controller_->setHomeVisible(false); websitePage_->setActive(false);
    if (connectionDetail_) connectionDetail_->close(); if (configPreview_) configPreview_->close();
    refreshTimer_.stop(); controller_->setRulesVisible(false);
    controller_->setDiagnosticsVisible(false); controller_->setConnectionsVisible(false);
    QMainWindow::hideEvent(event);
}
}
