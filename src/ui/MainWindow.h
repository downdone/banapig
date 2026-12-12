#pragma once
#include "domain/Types.h"
#include "domain/LocalizedText.h"
#include "ProxyTableModel.h"
#include "ProfileRowModel.h"
#include "ActivityTableModel.h"
#include "Route.h"
#include "PageServices.h"
#include "PageLifecycle.h"
#include "ToolWindowRegistry.h"
#include <QModelIndex>
#include <QMainWindow>
#include <QSortFilterProxyModel>
#include <QPointer>
#include <QTimer>

class QListWidget; class QStackedWidget; class QComboBox; class QLabel; class QCheckBox;
class QListView;
class QTableView; class QTableWidget; class QLineEdit; class QPlainTextEdit; class QSpinBox; class QPushButton;
class QAction; class QTabWidget; class QMenu; class QDialog;
class QToolButton; class QStatusBar;
class QTabBar; class QHBoxLayout; class QBoxLayout; class QScrollArea;
class QDragEnterEvent; class QDropEvent;
namespace banapig { class SettingsWindow; class SidebarTraffic; class AppController; class WebsiteTestsPage; class ImportDialog; class NodeRowModel; class ProfileRowModel; }
namespace banapig { class ConnectionOptions; }
namespace banapig {
// 抽屉组件只在使用它的实现文件中包含完整定义。
namespace WindowParts { class DetailsDrawer; }
class TaskWorkspace;
class ProxyProfilesPage;
class TunnelProfilesPage;
class ProxyConnectionsPage;
class ProxyTestsPage;
class ProxyLogsPage;
class TunnelLogsPage;
class LogPanel;
struct AlarmPresentation;
class MainWindow : public QMainWindow, public PageServices {
    Q_OBJECT
public:
    explicit MainWindow(AppController* controller, QWidget* parent = nullptr);
    ~MainWindow() override;
    void setTrayAvailable(bool available) { trayAvailable_ = available; }
    // 唯一切换入口。setPage(int) 是保留的历史入口，等价于 navigate(fromLegacyPage(index))。
    void navigate(Route route);
    Route currentRoute() const;
    void openSettingsTask(const QString& task);
    void openSettingsWindow();
    void setPage(int index);
    // 返回「入口 ID」供侧栏/页签回显（首页 Control=0、Nodes=2），由 toLegacyPage(route_) 计算；
    // currentRoute() 才是权威，page() 只是 UI 回显。
    int page() const;
    int memberView() const;
    void setMemberView(int mode);
    bool confirmDiscardEdits();
    // 状态栏短提示（I3/I4/I5 与轻量重开共用）：独立于「最近操作」段，不覆盖操作结论。
    // milliseconds<=0 表示在本轮事件循环结束后清除（用于「首帧后清除」的恢复提示）。
    void showTransientNotice(const QString& text, int milliseconds = 2000);
    void presentTask(QDialog* editor, const QString& key={}, const QString& title={});
    QJsonObject nodeBookmark() const;
    void restoreNodeBookmark(const QJsonObject& value);
    WorkspaceBookmark workspaceBookmark() const;
    void restoreWorkspaceBookmark(const WorkspaceBookmark& value);
signals:
    void guiReleaseRequested();
    void displayRouteChanged();
protected:
    void closeEvent(QCloseEvent* event) override;
    void changeEvent(QEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void showEvent(QShowEvent* event) override;
    void hideEvent(QHideEvent* event) override;
    void dragEnterEvent(QDragEnterEvent* event) override;
    void dropEvent(QDropEvent* event) override;
private:
    QJsonObject nodeView_; // Read-only presentation snapshot, never an API observation.

    QWidget* homePage(); QWidget* nodeSection(); QWidget* settingsPage(); QWidget* rulesPage();
    // 两个工作区配置页。旧键 view:profiles 只是别名，解析后归一化到这两页之一。
    QWidget* proxyProfilesPage(); QWidget* tunnelProfilesPage();
    QWidget* overviewPage(); QWidget* tunnelPage();
    QWidget* workspaceNavigation();
    QWidget* workspaceViewSelector(QWidget* parent);
    QWidget* workspaceCategorySelector(QWidget* parent);
    QWidget* sidebarTraffic(QWidget* parent);
    SidebarTraffic* sidebarTraffic_ = nullptr;
    QWidget* accessCheckPanel(QWidget* parent);
    void openWebsiteAccessChecks();
    void openTrafficDetails();
    void updateWorkspaceNavigation();
    void resizeWorkspaceNavigation();
    void updateWorkspacePage();
    void invokeTunnelAction(QWidget* anchor);
    // K6：数据页顶部的「复制诊断摘要」；只拼可公开的计数与状态词。
    void applyAppearance();
    void updateSidebar();
    void updateRulesProfiles(); void refreshRuleMirror() override;
    void rebuildRuleList(); void updateConnections();
    void updateHome() override;
    void updateHomeOutbound(bool capture=false);
    void showOutboundDiagnostics();
    QPointer<QDialog> outboundDialog_;
    void updateState(); void updateProfiles(); void updateProxies(); void updateGroup();
    QString selectedProfile() const;
    void presentImport(ImportDialog* dialog);
    void addUrl(); void openAdvancedImport();
    void reviewWireGuardImport(const QString& path,QByteArray pasted={},QDialog* sourceEditor=nullptr,
                               const QString& id = {}, const QString& expected = {});
    void pasteWireGuard(const QString& id = {});
    void showWireGuardProfile(const QString& id, int tab = 0);
    void openWireGuardService();
    // 选中态的唯一派生：路由 → 一级列表项 / 工作区（区域 + 页面）。
    // listView=-1 表示不点亮一级列表；area=-1 表示不点亮工作区分段与链接。
    struct NavHighlight { int listView = -1; int area = -1; int page = -1; };
    NavHighlight activeNavigation(const Route& route) const;
    void syncSectionNavigation(const Route& route);
    void updateTopbar();
    // 视图进入/离开的副作用实现（由 PageLifecycle 转调）。
    // PageServices：页面对象的宿主接口（实现见 MainWindowPageServices.cpp）。
    bool hostVisible() const override;
    void setHomeVisible(bool visible) override;
    void setRulesVisible(bool visible) override;
    void refreshCore() override;
    void refreshRules() override;
    void startHomeTimer(int intervalMs) override;
    void stopHomeTimer() override;
    int rulesTabIndex() const override;
    // W3：数据页四页的进入/离开契约。
    void connectionsPageEntered() override;
    void connectionsPageLeft() override;
    void testsPageEntered(const QString& group) override;
    void testsPageLeft() override;
    void logsPageEntered(WorkspaceArea area) override;
    void logsPageLeft(WorkspaceArea area) override;
    QString selectedGroup() const override;
    LogPanel* logPanelFor(WorkspaceArea area) const;
    // 当前路由是否落在该工作区的日志页（用于逐行日志的增量追加）。
    bool onLogsPage(WorkspaceArea area) const;
    void updateWindowTitle();
    // I6：导航成功后把焦点送到页面首个可交互控件；记录来源控件供任务返回时恢复。
    QWidget* firstInteractiveIn(QWidget* page) const;
    void focusFirstPageControl();
    void restoreFocusSource();
    QPointer<QWidget> navigationFocusSource_;
    QPointer<QWidget> workspaceFocusSource_;
    // 页面生命周期（S1）：副作用写在各页对象的 onEnter/onLeave 里，
    // navigate() 只负责顺序，不再逐视图加分支。
    PageRouter pageRouter_;
    // 工具窗口（S2）：按「工具+对象」复用并 raise，杜绝同一对象开出两个窗口。
    ToolWindowRegistry toolWindows_;
    QStackedWidget* contentStack_=nullptr;
    QHash<int,TaskWorkspace*> workspaces_;
    QHash<int,QPointer<TaskWorkspace>> suspendedWorkspaces_;
    QHash<QString,TaskWorkspace*> taskFamilies_;
    TaskWorkspace* taskWorkspace();
    TaskWorkspace* taskWorkspaceFor(const QString& family);
    void showWorkspace(TaskWorkspace* workspace);
    void returnFromWorkspace();
    void openBackupTask(const QString& task);
    TaskWorkspace* presentingProfileTask_ = nullptr;
    QWidget* openProfileTask(const QString& id,const QString& task);
    // 打开工具窗口的唯一次入口；对象键为空表示单例工具。
    QWidget* showTool(const QString& tool, const QString& objectKey, const std::function<QWidget*()>& factory);
    static int stackIndex(int view);
    QString activeProfileName() const;
    void applyHomeAnchor(HomeAnchor anchor) override;
    void updateActions() override; void updateCurrentMember(); void chooseSelectedNode(); void selectNodeInHome(const QModelIndex& index); void selectNodeInHomeFromCards(const QModelIndex& index); void commitMemberSelection(const QString& name); void locateCurrentNode();
    void showNodeDetails(const QString& name);   // 行尾信息按钮：只读说明 + 手动组的切换入口
    // Subscription cards retain one ordered model; actions pin the profile ID.
    void selectProfile(const QString& id);
    bool canOpenProfile(const QString& id);
    void showProfileDetails(const QString& id);
    void shareProfileScheme();
    void showProfileMenu(const QString& id, const QPoint& globalPoint, bool includeRename = false);
    // 隧道配置页的右键菜单：WireGuard 条目，另加「使用此配置」。
    void showTunnelProfileMenu(const QString& id, const QPoint& globalPoint);
    void addTunnelProfileMenuActions(QMenu* menu,const QString& id,bool includeUse);
    void openProfileSetup();
    void updateProfileGrid();
    QStringList selectedProfileIds() const;
    void updateNodeCount();                      // 标题行的成员计数
    void editProfilePolicy();
    void editNodePreferences();
    void applyNodeFilters();
    void importPayload(const QString& input);
    struct ProfileBatchScope {
        QStringList ids;
        int skipped = 0;
        bool selected = false;
    };
    ProfileBatchScope profileBatchScope() const;
    void updateProfileBatchAction();
    void showProfileBatch();
    void showProviders(const QString& id, const QString& kind = {});
    void showProfileCompatibility(const QString& id);
    void rebuildRecentMenu();
    void connectionDetails(bool copy=false);
    void prefillConnectionRule(const QJsonObject& suggestion);
    void commitInstantSettings();
    void refreshRulesActions();
    void selectSettingsCategory(int index);
    // 把第 index 组滚进视口（滚到组顶），「视野定位」与窗口标题共用同一处几何计算。
    void ensureSettingsGroupVisible(int index);
    QWidget* settingsDirectory_ = nullptr;
    QWidget* settingsFrame_ = nullptr;
    QWidget* settingsSlot_ = nullptr;
    SettingsWindow* settingsWindow_ = nullptr;
    bool settingsWindowOpen() const;
    QWidget* settingsEditorOwner();
    void revealSettingsTask(const QString& task);
    QString profileDetailId_;
    int profileListReturnScroll_ = 0;
    void selectGroup(QString group, bool nested = false); void enterSelectedGroup();
    QString selectedVisibleNode() const;
    AppController* controller_;
    bool trayAvailable_ = false, updating_ = false;
    QListWidget* navigation_;
    QWidget* workspaceSelector_ = nullptr;
    QTabBar* workspaceCategories_ = nullptr;
    // 工作区页面项固定六个槽位：运行 / 成员 / 配置 / 连接 / 测试 / 日志。
    // 代理工作区渲染五项（运行/代理配置/连接/网站测试/日志，成员槽不渲染：节点信息在运行页内）；
    // 隧道工作区渲染三项（运行/隧道配置/日志），Peer为二级任务。槽位固定，切区不重排位置。
    std::array<QToolButton*,6> workspacePages_{};
    WorkspaceBookmark workspace_;
    QScrollArea* tunnelScroll_ = nullptr;
    QWidget* tunnelControl_ = nullptr;
    QWidget* legacyTunnelHome_ = nullptr;
    QWidget* localProxyHome_ = nullptr;
    QWidget* localProxyDivider_ = nullptr;
    QWidget* proxyRunFields_ = nullptr;
    QToolButton* settingsNav_ = nullptr;
    bool sidebarCollapsed_ = false;
    QStackedWidget* pages_;
    // K1：内容区首行的固定顶栏（72px）。标题/副标题随路由变化，右侧是状态胶囊与两个图标钮。
    QLabel* topbarTitle_ = nullptr;
    QLabel* topbarSubtitle_ = nullptr;
    QLabel* topbarDot_ = nullptr;
    QLabel* topbarStatusText_ = nullptr;
    // K6：数据页的四个页签在 W3 随 Data 视图退役；侧栏改为工作区页面项。
    // K3：节点详情的右侧抽屉。
    QPointer<QWidget> detailsDrawer_;
    Route route_;
    QPointer<QWidget> homeScroll_;  // 首页唯一滚动容器，供锚点滚动使用
    QStackedWidget* proxyPages_ = nullptr;
    QWidget* homeNodeHost_ = nullptr;
    QPointer<QWidget> nodeSection_;
    WebsiteTestsPage* websitePage_;
    // W3：数据页拆分的四个独立页面（页序 = 视图号）。
    ProxyConnectionsPage* proxyConnectionsPage_ = nullptr;
    ProxyTestsPage* proxyTestsPage_ = nullptr;
    ProxyLogsPage* proxyLogsPage_ = nullptr;
    TunnelLogsPage* tunnelLogsPage_ = nullptr;
    QStatusBar* operationStatus_;
    QLabel* operationNotice_ = nullptr;   // 状态栏「最近操作」段：跨页操作结果
    // 「瞬时提示」段：导航/提交/恢复的短句，2s 或首帧后自动清除，不打断操作消息。
    QLabel* transientNotice_ = nullptr;
    // 用代次取代常驻 QTimer：同一格被新提示覆盖时旧定时器自然失效（见 showTransientNotice）。
    quint64 transientGeneration_ = 0;
    QWidget* statusAlarm_ = nullptr;
    QLabel* statusAlarmMark_ = nullptr;
    QLabel* operationAlarm_ = nullptr;
    QToolButton* statusAlarmDetails_ = nullptr;
    QToolButton* statusResolve_ = nullptr;
    // 页面级提示：操作结果按 OperationId 落到所属页面，不写全局状态栏（P4.1 反馈路由）。
    void routeOperationFeedback(const Result& receipt, OperationId id);
    void requestProxyEnabled(bool enabled);
    // tone 取 ""（中性）/ "success" / "error"；文案与 tone 一起缓存，切回该页时重放。
    void setPageFeedback(int page, LocalizedText source, const QString& tone = QString());
    // 只渲染、不写缓存：实时回执与缓存重放共用这一处，重放不再绕过页面的 setFeedback。
    void applyPageFeedback(int page, const QString& text, const QString& tone);
    QString pageFeedbackTone(int page) const;
    void refreshStatusSegments();
    AlarmPresentation currentAlarmPresentation(bool runtimeOnly=false) const;
    void showStatusAlarm(bool runtimeOnly=false);
    QVector<LocalizedText> pageFeedback_;   // 按页面序号缓存，切回该页时可见
    // Parallel tone cache for owned feedback.
    QStringList pageFeedbackTone_;
    QHash<int, LocalizedText> pageRecoveryHints_;
    OperationId noticeOperation_ = OperationId::Unspecified;
    QLabel *proxyProfileHint_;
    QComboBox* profilesCombo_;
    QLabel *message_, *groupHint_;
    QLabel *homeCurrentNode_ = nullptr, *homeTakeoverStatus_ = nullptr;
    // 节点区标题行（H3 / 原型 01）：标题、计数、分组说明。
    QLabel *nodeHeadingTitle_ = nullptr, *nodeCount_ = nullptr;
    // 构造顺序敏感：这些指针在页面构造里赋值，updateActions 会在构造中调用，
    // 所以未赋值时必须是 nullptr 而不是堆垃圾（H3 曾因漏初始化 cancelTestAction_ 崩溃）。
    QAction *coreAction_ = nullptr, *testSelectedAction_ = nullptr, *cancelTestAction_ = nullptr;
    // 节点区的动作都收在「更多」溢出菜单里（ui-layered-design.md:622）。
    QAction *automaticAction_ = nullptr, *locateAction_ = nullptr, *recentNodes_ = nullptr,
        *backGroup_ = nullptr, *enterGroup_ = nullptr, *memberSort_ = nullptr;
    QPushButton *coreButton_ = nullptr, *cancelTestButton_ = nullptr;
    QLabel* nodeGroupHint_ = nullptr;            // 节点区：选中策略组的选路说明
    // 首页控制区（H1）：三行的标签与动作，文案由 updateHome 统一写入。
    QLabel* homeRouteValue_ = nullptr;           // 第 2 行：当前路由方式
    QPushButton* homeRouteRow_ = nullptr;        // 第 2 行：整行点击弹出路由方式浮层
    QToolButton* homeCoreToggle_ = nullptr;      // 抽屉：内核单独启停
    QLabel* homeRuntimeHead_ = nullptr;          // 抽屉：内核 / 接管 / 运行版本明细
    QPointer<QWidget> rulesSkeleton_;            // 内核实际规则读取中的骨架占位
    QPushButton* homeConnectivityButton_ = nullptr;
    QLabel *nodeEmpty_ = nullptr;
    QMenu* recentMenu_;
    QCheckBox *proxyEnabled_;   // 首页行尾的代理总开关（ADR 0048）
    QString selectedGroup_;
    QStringList groupHistory_;
    QPointer<QDialog> groupEditor_;
    QJsonObject revealedNodeFilters_;
    QListView* nodeList_ = nullptr;
    NodeRowModel* nodeRows_ = nullptr;   // 行列表模型（H3），由 nodeSection() 创建，父对象是窗口
    QListView* nodeCards_;
    QStackedWidget* nodeViews_;
    QMenu* groupMenu_ = nullptr;          // 「更多 › 策略组」：浏览另一个策略组（不改节点）
    QLabel* nodeCardsEmpty_;
    ProxyTableModel model_;
    NodeFilter filter_;
    QComboBox *nodeRegion_=nullptr,*nodeProtocol_=nullptr,*nodeHealth_=nullptr,*nodeMaximum_=nullptr;
    QCheckBox* nodeFavoritesOnly_=nullptr;
    // One visible list per workspace: 代理配置页的卡片视图同时供窗口级键盘焦点与尺寸事件使用。
    QListView* profiles_ = nullptr;
    QPointer<ImportDialog> profileImport_;
    QMenu* profileContextMenu_ = nullptr;
    ProxyProfilesPage* proxyProfilesPage_ = nullptr;
    TunnelProfilesPage* tunnelProfilesPage_ = nullptr;
    QPointer<QWidget> profileDrawer_;
    QAction* importFilesAction_ = nullptr;   // 标题行「导入文件」
    QAction* updateAllAction_ = nullptr;     // 标题行「更新全部」
    QAction* addProfileAction_ = nullptr;    // 标题行「添加订阅」
    QLineEdit *search_, *testUrl_;
    // 数据页日志控件已由各工作区页面的 LogPanel 接管（W3）；这里不再保留单例引用。
    QCheckBox *autoStart_, *silentStart_, *startCore_, *restoreProxy_, *lightweight_;
    QVector<QWidget*> mutations_;
    QTimer refreshTimer_;
    QTimer feedbackTimer_;
    bool recentFeedback_ = false;
    QString feedbackError_;
    LocalizedText feedbackErrorText_;
    QString classifiedCode_, feedbackCode_;
    QString acknowledgedError_;
    quint64 acknowledgedGeneration_=0;
    int feedbackOwnerPage_ = -1;
    Route operationOrigin_, feedbackOrigin_;
    OperationId operationOriginId_=OperationId::Unspecified;
    // 结构化失败的恢复提示，只进状态栏 hint，不改变可见文案。
    LocalizedText statusCategoryHint_;
    ActivityTableModel rulesModel_{false, this};
    QSortFilterProxyModel rulesFilter_{this};
    QTabWidget* rulesTabs_;
    QComboBox* rulesProfiles_ = nullptr;
    QComboBox *startupPage_, *trayClick_;
    QComboBox *appearance_,*textScale_;
    QWidget* chromeDragArea_ = nullptr;
    QWidget* chromeTrailing_ = nullptr;
    QWidget* chromeControls_ = nullptr;
    bool integratedChrome_ = false;
    void applyWindowChrome();
    bool eventFilter(QObject* watched, QEvent* event) override;
    bool event(QEvent* event) override;
    bool nativeEvent(const QByteArray& eventType, void* message, qintptr* result) override;
    QComboBox *homeProbeInterval_;
    QLabel* homeProbeResult_;
    QLabel* homeOutboundSummary_ = nullptr;
    QJsonObject homeOutboundSnapshot_;
    quint64 homeOutboundGeneration_=0;
    bool homeOutboundReady_=false;
    QList<QWidget*> settingsSections_;
    QPointer<QScrollArea> settingsScroll_;
    bool settingsSyncing_ = false;
    // 连接详情与节点详情共用右侧抽屉：这里存已打开的抽屉，供离开页面/退出时关闭。
    QPointer<QWidget> connectionDetail_;
    bool connectionDetailsCloseConnected_ = false;
    QPointer<QDialog> configPreview_;
    bool uiReady_ = false;
    QString rulesSourceProfile_;
};
}
