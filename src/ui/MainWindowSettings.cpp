// CONTRACT owner=ui layer=ui
// invariant: one settings draft and root scroll; explicit section anchors survive asynchronous layout only until user moves
// forbidden: copying editor transactions, forcing a stale navigation anchor after manual scrolling
// lifecycle: parent-owned range callback; queued positioning checks current route and last anchored position
// tests: flat_workspace_tests, navigation_contract_tests, settings_inline_ui
// spec: docs/design/settings-information-architecture.md
#include "app/AppController.h"
#include "TaskDialog.h"
#include "TaskWorkspace.h"
#include "TaskSection.h"
#include "SettingsDnsSection.h"
#include "SettingsUpdateSection.h"
#include "SettingsBackupSection.h"
#include "InlineTaskSection.h"
#include "SettingsDisclosure.h"
#include "DnsDialog.h"
#include "MainWindow.h"
#include "MainWindowSettings.h"
#include "BackupDialog.h"
#include "CompactComboBox.h"
#include "CompactSpinBox.h"
#include "CoreUpdateDialog.h"
#include "GeoDataDialog.h"
#include "HotkeysDialog.h"
#include "LocalBackupDialog.h"
#include "ProtocolSettingsDialog.h"
#include "PrototypeUi.h"
#include "ProxyBypassDialog.h"
#include "ProxySwitch.h"
#include "RemoteBackupDialog.h"
#include "SettingRow.h"
#include "SettingsSearch.h"
#include "TunDialog.h"
#include "PrivilegeServicePanel.h"
#include "ContainerBinding.h"
#include "ContainerIds.h"
#include "UiIcons.h"
#include "UiTheme.h"
#include "WidgetStyle.h"
#include "WindowUiFactories.h"
#include <QtWidgets>
#include "ViewIds.h"

namespace banapig {
using namespace WindowParts;
namespace SettingsCatalog {
const QList<SectionSpec>& sections() {
    static const QList<SectionSpec> value{
        SectionSpec{QStringLiteral("startup"),QStringLiteral("启动与托盘"),QStringList{"登录启动","启动时隐藏窗口","启动时恢复代理开关","启动页面","托盘单击"}},
        SectionSpec{QStringLiteral("network"),QStringLiteral("本地代理"),QStringList{"本地端口","节点延迟测试地址","本地代理地址","代理环境变量"}},
        SectionSpec{QStringLiteral("engine"),QStringLiteral("内核与数据"),QStringList{"mihomo 文件","内核更新","日志等级","IPv6","统一延迟"}},
        SectionSpec{QStringLiteral("tools"),QStringLiteral("诊断与文件"),QStringList{"数据目录","日志目录","内核目录","当前激活配置"}},
        SectionSpec{QStringLiteral("appearance"),QStringLiteral("外观与窗口"),QStringList{"关闭窗口时释放界面"}},
    };
    return value;
}
}
void MainWindow::selectSettingsCategory(int index) {
    // K8：设置页只有一个滚动面，分类不再是页签，只用来把视野滚到对应分组。
    if (index < 0 || index >= settingsSections_.size() || !settingsScroll_) return;
    openSettingsTask(QStringList{"startup","network","engine"}.value(index));
    updateWindowTitle();
}

void MainWindow::ensureSettingsGroupVisible(int index) {
    // ensureWidgetVisible() 会「向下多滚半个视口」：深链到最后一组时目标被推到视口外，
    // 测试与用户都只看到中间那一段。这里按控件的真实几何直接定位：
    // 卡片顶部滚到视口顶部；未超过底部的短卡片保持视口不动。
    if (index < 0 || index >= settingsSections_.size() || !settingsScroll_) return;
    auto* card = settingsSections_[index];
    auto* scroll=settingsScroll_.data();
    for (auto* parent=card->parentWidget();parent;parent=parent->parentWidget()) if (auto* owner=qobject_cast<QScrollArea*>(parent)) { scroll=owner; break; }
    auto* bar = scroll->verticalScrollBar();
    auto* viewport = scroll->viewport();
    const int top = card->mapTo(viewport, QPoint()).y() + bar->value();
    const int target = qBound(0, top, bar->maximum());
    scroll->setProperty("settingsAnchorGroup",index);
    scroll->setProperty("settingsAnchorValue",target);
    bar->setValue(target);
}

// Rows that need a core restart keep an explicit action; they are the only reason the bar appears.
int MainWindow::networkSettingCount() const {
    const auto& s=controller_->settings(); int count=0;
    for (bool changed:{testUrl_->text().trimmed()!=s.testUrl,mixedPort_->value()!=s.mixedPort,logLevel_->currentData().toString()!=s.logLevel,corePath_->text().trimmed()!=s.corePath,ipv6Mode_->currentData().toString()!=s.ipv6Mode,unifiedDelayMode_->currentData().toString()!=s.unifiedDelayMode}) count+=changed;
    return count;
}

bool MainWindow::settingsDirty() const { return networkSettingCount()>0; }

void MainWindow::commitInstantSettings() {
    if (settingsSyncing_) return;
    const auto& current=controller_->settings();
    auto next=current;
    next.autoStart=autoStart_->isChecked(); next.silentStart=silentStart_->isChecked(); next.startCore=startCore_->isChecked();
    next.restoreProxy=restoreProxy_->isChecked(); next.lightweight=lightweight_->isChecked();
    next.startupPage=startupPage_->currentData().toInt();
        // 只在启动页真正变化时写入路由键：否则 unchanged 判断会被新增字段打破，触发多余的一次应用。
        if (next.startupPage != current.startupPage) {
            // 启动页下拉的 0 号是"总览"，旧整数 0 却是首页：显式映射，避免选总览后重启落首页。
            Route startup = fromLegacyPage(next.startupPage);
            if (next.startupPage == 0) startup = Route{ViewIds::Overview};
            
            if (const auto key=routeKey(startup); !key.isEmpty()) next.startupRoute=key;
        } next.trayClick=trayClick_->currentData().toString();
    next.appearance=appearance_->currentData().toString(); next.textScale=textScale_->currentData().toInt();
    const bool unchanged=next.autoStart==current.autoStart&&next.silentStart==current.silentStart&&next.startCore==current.startCore&&next.restoreProxy==current.restoreProxy&&next.lightweight==current.lightweight&&next.startupPage==current.startupPage&&next.trayClick==current.trayClick&&next.appearance==current.appearance&&next.textScale==current.textScale&&next.windowChrome==current.windowChrome&&next.testUrl==current.testUrl;
    if (unchanged) return;
    // Instant preferences must not carry an unrelated pending restart value into the controller.
    next.mixedPort=current.mixedPort; next.logLevel=current.logLevel; next.corePath=current.corePath; next.ipv6Mode=current.ipv6Mode; next.unifiedDelayMode=current.unifiedDelayMode;
    controller_->updateSettings(next);
}

void MainWindow::resetSettingsDraft() { settingsFeedback_.clear(); hasDisplayedSettings_=false; updateProfiles(); updateActions(); }

void MainWindow::applySettings() {
    settingsApplying_=true; settingsFeedback_="正在校验并应用…";
    // Carries whatever instant preferences are already saved plus this explicit network change.
    auto s = controller_->settings(); s.mixedPort = mixedPort_->value(); s.logLevel = logLevel_->currentData().toString(); s.corePath = corePath_->text().trimmed(); s.ipv6Mode=ipv6Mode_->currentData().toString(); s.unifiedDelayMode=unifiedDelayMode_->currentData().toString(); s.testUrl=testUrl_->text().trimmed(); controller_->updateSettings(s);
}
QWidget* MainWindow::settingsPage() {
    // 常用设置直接平铺，复杂维护任务复用同一设置草稿。
    // 「应用网络设置 / 放弃修改」仍固定在组末（ADR 0044 的显式提交）。
    auto* page=new QWidget;page->setObjectName("settingsDirectory");page->setAttribute(Qt::WA_StyledBackground,true);settingsDirectory_=page;
    auto* directory=new QVBoxLayout(page);directory->setContentsMargins(0,0,0,0);directory->setSpacing(UiTheme::PanelGap);
    // group() 建一张卡片并把「行容器」交回调用方。
    const auto editorGroup=[page](const SettingsCatalog::SectionSpec& spec, const QString& name, QVBoxLayout*& rows) {
        const auto& title=spec.title;
        auto* card = new TaskSection(title,page); card->setObjectName("settingsGroup"); card->setProperty("settingsGroup",name);card->setProperty("settingSection",title); card->setAccessibleName(title);
        auto* layout=card->body();
        rows = new QVBoxLayout; rows->setContentsMargins(0, 0, 0, 0); rows->setSpacing(0); layout->addLayout(rows);
        return card;
    };
    const auto& catalog=SettingsCatalog::sections();
    QVBoxLayout *generalRows = nullptr, *networkRows = nullptr, *coreRows = nullptr;
    auto* generalCard = editorGroup(catalog.at(0), "general", generalRows);
    auto* networkCard = editorGroup(catalog.at(1), "network", networkRows);
    auto* coreCard = editorGroup(catalog.at(2), "core", coreRows);

    // —— 通用：外观、启动与托盘、快捷键与导入 ——
    // 外观三项的交互由目录行的选择菜单直接承载（choice()），控件只保留状态；
    // 不再用一个任务里永远打不开的隐藏 settingRow 重复同一事实。
    appearance_=new CompactComboBox(page); appearance_->hide(); appearance_->setObjectName("appearancePreference"); appearance_->addItem("跟随系统","system"); appearance_->addItem("浅色","light"); appearance_->addItem("深色","dark"); appearance_->setMinimumWidth(UiTheme::SettingFieldWidth);
    textScale_=new CompactComboBox(page); textScale_->hide(); textScale_->setObjectName("textScalePreference"); for (const int percent:{90,100,110,120}) textScale_->addItem(QString::number(percent)+"%",percent); textScale_->setMinimumWidth(UiTheme::SettingFieldWidth);
    autoStart_ = new ProxySwitch; autoStart_->setObjectName("autoStart"); silentStart_=new ProxySwitch; silentStart_->setObjectName("silentStart"); startCore_=new ProxySwitch; startCore_->setObjectName("startCore"); restoreProxy_=new ProxySwitch; restoreProxy_->setObjectName("restoreProxy"); lightweight_=new ProxySwitch; lightweight_->setObjectName("lightweightMode");
    for (auto* toggle:{autoStart_,silentStart_,startCore_,restoreProxy_,lightweight_}) toggle->setMinimumWidth(ProxySwitch::TrackWidth + UiTheme::Spacing2);
    settingRow(generalRows,"启动时隐藏窗口","已有订阅时直接进入托盘",silentStart_,false,{},UiIcons::Glyph::Home);
    startCore_->setParent(page); startCore_->hide(); // 进程生命周期由Controller拥有，不作为常规偏好展示。
    settingRow(generalRows,"启动时恢复代理开关","按上次的开关状态恢复，不接管其他程序的代理",restoreProxy_,false,{},UiIcons::Glyph::Refresh);
    lightweight_->setToolTip("托盘打开时重新创建界面；未保存内容会提示确认");
    startupPage_=new CompactComboBox; startupPage_->setObjectName("startupPage"); for (const auto& pair:QList<QPair<QString,int>>{{"总览",0},{"配置",1},{"网站测试",7},{"规则",3},{"连接",4},{"日志",5},{"设置",6}}) startupPage_->addItem(pair.first,pair.second); startupPage_->setMinimumWidth(UiTheme::SettingFieldWidth); settingRow(generalRows,"启动页面","首次打开主界面时显示",startupPage_,false,{},UiIcons::Glyph::Home);
    trayClick_=new CompactComboBox; trayClick_->setObjectName("trayClick"); trayClick_->addItem("显示主窗口","show"); trayClick_->addItem("打开节点页","proxy-page"); trayClick_->addItem("切换系统代理","toggle-proxy"); trayClick_->setMinimumWidth(UiTheme::SettingFieldWidth); trayClick_->setToolTip("切换代理不会自动覆盖外部程序的代理"); settingRow(generalRows,"托盘单击","双击始终显示主界面",trayClick_,false,{},UiIcons::Glyph::List);
    auto* protocol=new InlineTaskSection("链接关联","protocol",[this]{return new ProtocolSettingsDialog(controller_,this,true);},false,generalCard);
    generalRows->addWidget(protocol);
    auto* locationHint=new QLabel; locationHint->setObjectName("startupLocationHint"); locationHint->setWordWrap(true); locationHint->setProperty("secondary",true);
    auto* startupHelp = WindowParts::button("查看启动应用"); startupHelp->setObjectName("openWindowsStartup"); connect(startupHelp,&QPushButton::clicked,this,[] { QDesktopServices::openUrl(QUrl("ms-settings:startupapps")); });
    const auto observeLocation=[this,locationHint,startupHelp] { const auto& state=controller_->state(); locationHint->setText(state.autoStartConflict?"登录启动指向另一目录。请先停用旧启动项，再在此配置；不会自动覆盖旧项。":""); locationHint->setVisible(state.autoStartConflict); startupHelp->setVisible(state.autoStartConflict); startupHelp->setToolTip(QCoreApplication::applicationDirPath()); }; connect(controller_,&AppController::stateChanged,locationHint,observeLocation); observeLocation();

    // —— 网络：TUN、系统代理排除、本地端口、连通测试地址 ——
    // TUN直接平铺，系统代理排除在本地代理分区原区展开。
    mixedPort_ = new CompactSpinBox; mixedPort_->setObjectName("mixedPort"); mixedPort_->setMinimumWidth(UiTheme::SettingFieldWidth); mixedPort_->setButtonSymbols(QAbstractSpinBox::NoButtons); mixedPort_->setToolTip("1024–65535；修改后重新校验和安全重启"); mixedPort_->setRange(1024,65535); settingRow(networkRows,"本地端口","HTTP / SOCKS5 共用，仅本机",mixedPort_,false,{},UiIcons::Glyph::Route);
    testUrl_ = new QLineEdit; testUrl_->setObjectName("connectivityTestUrl"); testUrl_->setToolTip("手动 HTTP 连通测试，5 秒超时，不表示所有目的地址可用"); settingRow(networkRows,"节点延迟测试地址","仅用于手动延迟测试",testUrl_,true,{},UiIcons::Glyph::Gauge);

    // —— 内核与维护：内核路径/更新、高级开关、日志、工具与备份 ——
    auto* coreRow = new QWidget; auto* coreLayout = new QHBoxLayout(coreRow); coreLayout->setContentsMargins(0,0,0,0); coreLayout->setSpacing(UiTheme::Spacing2); corePath_ = new QLineEdit;corePath_->setObjectName("customCorePath"); corePath_->setAccessibleName("mihomo 文件路径"); coreLayout->addWidget(corePath_,1); auto* browse=button("选择…",coreLayout); settingRow(coreRows,"mihomo 文件","应用后校验并安全重启",coreRow,true,{},UiIcons::Glyph::Folder);
    connect(browse, &QPushButton::clicked, this, [this] { const auto path = QFileDialog::getOpenFileName(this, "选择可信 mihomo 文件", {}, "Executable (*.exe);;All files (*)"); if (!path.isEmpty()) corePath_->setText(path); });
    auto* coreUpdate = WindowParts::button("版本与回退…"); coreUpdate->setObjectName("manageCoreUpdate"); settingRow(coreRows,"内核更新","官方稳定版、本地预检与回退",coreUpdate,false,QStringLiteral("未运行"),UiIcons::Glyph::Refresh); connect(coreUpdate,&QPushButton::clicked,this,[this] { showTool("core-update", {}, [this] { return new CoreUpdateDialog(controller_,this); }); });
    logLevel_ = new CompactComboBox; logLevel_->setMinimumWidth(UiTheme::SettingFieldWidth); logLevel_->setObjectName("coreLogLevel"); for (const auto& option:QList<QPair<QString,QString>>{{"警告","warning"},{"信息","info"},{"错误","error"},{"调试","debug"},{"关闭日志","silent"}}) logLevel_->addItem(option.first,option.second); settingRow(coreRows,"日志等级","应用后校验并安全重启",logLevel_,false,{},UiIcons::Glyph::List);
    ipv6Mode_=new CompactComboBox; ipv6Mode_->setObjectName("ipv6Mode"); unifiedDelayMode_=new CompactComboBox; unifiedDelayMode_->setObjectName("unifiedDelayMode");
    for (auto* option:{ipv6Mode_,unifiedDelayMode_}) { option->addItem("跟随订阅","source"); option->addItem("开启","enabled"); option->addItem("关闭","disabled"); }
    ipv6Mode_->setMinimumWidth(UiTheme::SettingFieldWidth); unifiedDelayMode_->setMinimumWidth(UiTheme::SettingFieldWidth); settingRow(coreRows,"IPv6","默认跟随订阅",ipv6Mode_,false,{},UiIcons::Glyph::Globe); settingRow(coreRows,"统一延迟","默认跟随订阅",unifiedDelayMode_,false,{},UiIcons::Glyph::Gauge);
    auto* address = WindowParts::button("复制地址"); settingRow(networkRows,"本地代理地址","复制已应用的 HTTP 代理地址",address,false,{},UiIcons::Glyph::Copy);
    auto* data = WindowParts::button("打开目录"); settingRow(coreRows,"数据目录","订阅快照与加密状态",data,false,{},UiIcons::Glyph::Folder);
    connect(address, &QPushButton::clicked, this, [this] { QApplication::clipboard()->setText(QString("http://127.0.0.1:%1").arg(controller_->settings().mixedPort)); });
    connect(data, &QPushButton::clicked, this, [this] { openDirectory(controller_->dataRoot()); });
    // Commands back the inline controls; there is no hidden menu to open or refresh.
    auto* toolsScope=new QObject(this); auto* environment=new QObject(toolsScope); auto* environmentRow=new QWidget; auto* environmentLayout=new QHBoxLayout(environmentRow); environmentLayout->setContentsMargins(0,0,0,0); auto* format=new CompactComboBox; format->addItems({"PowerShell","CMD","sh"}); environmentLayout->addWidget(format); auto* copyEnvironment=button("复制",environmentLayout); environmentRow->setMinimumWidth(180); settingRow(networkRows,"代理环境变量","仅复制，不自动执行",environmentRow,false,{},UiIcons::Glyph::Copy); connect(copyEnvironment,&QPushButton::clicked,this,[this,format] { findChild<QAction*>("copyProxyEnvironment"+format->currentText())->trigger(); });
    for (const auto& format:QStringList{"PowerShell","CMD","sh"}) { auto* action=new QAction(format,environment); action->setObjectName("copyProxyEnvironment"+format); connect(action,&QAction::triggered,this,[this,format] { const auto http=QString("http://127.0.0.1:%1").arg(controller_->settings().mixedPort), socks=QString("socks5://127.0.0.1:%1").arg(controller_->settings().mixedPort); QStringList lines; for (const auto& pair:QList<QPair<QString,QString>>{{"HTTP_PROXY",http},{"HTTPS_PROXY",http},{"ALL_PROXY",socks},{"NO_PROXY","localhost,127.0.0.1,::1"}}) lines.append(format=="PowerShell"?QString("$env:%1=\"%2\"").arg(pair.first,pair.second):format=="CMD"?QString("set \"%1=%2\"").arg(pair.first,pair.second):QString("export %1='%2'").arg(pair.first,pair.second)); QApplication::clipboard()->setText(lines.join('\n')); }); }
    auto* geo=new QAction("Geo 数据…",toolsScope); geo->setObjectName("importGeoData"); geo->setToolTip("管理默认快照与运行文件，按需下载或本地导入"); connect(geo,&QAction::triggered,this,[this] { showTool("geo", {}, [this] { return new GeoDataDialog(controller_,this); }); });
    auto* preview=new QAction("当前激活配置（脱敏）…",toolsScope); preview->setObjectName("previewActiveConfig"); const auto refreshPreview=[this,preview] { preview->setEnabled(!controller_->settings().activeProfile.isEmpty()); }; connect(controller_,&AppController::stateChanged,preview,refreshPreview); refreshPreview();
    connect(preview,&QAction::triggered,this,[this] { const QPointer<MainWindow> window(this); controller_->previewActiveConfig([window](Result result,QString text) { if (!window || !window->isVisible()) return; if (window->configPreview_) window->configPreview_->close(); auto* dialog=new TaskDialog(window); window->configPreview_=dialog; dialog->setObjectName("configPreview"); dialog->setWindowTitle("当前激活配置（脱敏，只读快照）"); dialog->setAttribute(Qt::WA_DeleteOnClose); dialog->resize(620,420); auto* layout=new QVBoxLayout(dialog); WindowParts::dialogInsets(layout);  auto* content=new QPlainTextEdit(result.ok?text:result.error); content->setReadOnly(true); layout->addWidget(content); auto* buttons=new QDialogButtonBox(QDialogButtonBox::Close); layout->addWidget(buttons); connect(buttons,&QDialogButtonBox::rejected,dialog,&QDialog::reject); window->presentTask(dialog); }); });
    auto* coreDirectory=new QAction("内核目录",toolsScope); connect(coreDirectory,&QAction::triggered,this,[this] { openDirectory(QFileInfo(controller_->settings().corePath).absolutePath()); });
    for (const auto& pair:QList<QPair<QAction*,QString>>{{preview,"当前激活配置"},{coreDirectory,"内核目录"}}) { auto* control = WindowParts::button(pair.first==coreDirectory?"打开目录":"查看…"); connect(control,&QPushButton::clicked,pair.first,&QAction::trigger); connect(pair.first,&QAction::changed,control,[control,action=pair.first] { control->setEnabled(action->isEnabled()); }); settingRow(coreRows,pair.second,pair.first==preview?"脱敏的只读快照":"当前配置的 mihomo 文件位置",control,false,{},pair.first==preview?UiIcons::Glyph::Info:UiIcons::Glyph::Folder); }
    auto* logDirectory = WindowParts::button("打开目录"); connect(logDirectory,&QPushButton::clicked,this,[this] { openDirectory(controller_->dataRoot()+"/logs"); }); settingRow(coreRows,"日志目录","有界运行记录",logDirectory,false,{},UiIcons::Glyph::Folder);

    // 「应用网络设置 / 放弃修改」：只有需要重启内核的改动才会出现，位置固定在组末。
    auto* actions=new QWidget; actions->setObjectName("settingsActions"); auto* actionsLayout=new QHBoxLayout(actions); actionsLayout->setContentsMargins(0,0,0,0); actionsLayout->setSpacing(UiTheme::Spacing2);
    settingsDraftHint_=new QLabel; settingsDraftHint_->setObjectName("settingsDraftHint"); settingsDraftHint_->setProperty("secondary",true); settingsDraftHint_->setProperty("cardState",true); settingsDraftHint_->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred); actionsLayout->addWidget(settingsDraftHint_,1);
    resetSettings_=button("放弃修改",actionsLayout); resetSettings_->setObjectName("discardNetworkSettings"); connect(resetSettings_,&QPushButton::clicked,this,[this] { if (settingsApplying_) return; resetSettingsDraft(); });
    auto* apply=button("应用代理与内核设置",actionsLayout,ButtonTier::Primary); applySettings_=apply; apply->setObjectName("applySettings"); mutations_ += {apply}; connect(apply,&QPushButton::clicked,this,&MainWindow::applySettings);
    actions->hide();

    // 搜索属于设置页本身，不是另一张“全部设置”编辑页。
    auto* locator=new SettingsSearch(page); locator->setObjectName("settingsLocator");
    connect(locator,&SettingsSearch::pageRequested,this,&MainWindow::setPage);
    connect(locator,&SettingsSearch::routeRequested,this,&MainWindow::navigate);
    locator->addRoute("代理配置 › 来源与更新","订阅 URL provider 来源 更新 用量 subscription",1);
    locator->addRoute("代理配置 › 上游代理链","上游 拨号 链 chain",1);
    locator->addRoute("节点 › 选择节点与策略组","代理 节点 策略组 proxy node",workspaceRoute(WorkspaceArea::Proxy,WorkspacePage::Members));
    // K1：规则是独立视图（视图 ID 2）；这里的 2 过去被当成旧编号的「首页节点」。
    locator->addRoute("代理配置 › 自定义规则与规则集","自定义规则 分流规则 编辑规则 前置 追加 屏蔽 规则集 rulesets",1);
    locator->addRoute("诊断 › 内核实际规则（只读）","内核实际规则 运行规则 实际匹配 rules",Route{ViewIds::Rules});
    // W3：数据页退役，搜索入口直接落到三个独立页（区域后缀由 Route 明示）。
    locator->addRoute("连接 › 实时连接与进程","连接 进程 规则 流量 connection process",Route{ViewIds::ProxyConnections,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Proxy});
    locator->addRoute("网站测试 › 响应延迟","网站 测速 目标 YouTube ChatGPT Google",Route{ViewIds::ProxyTests,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Proxy});
    locator->addRoute("日志 › 筛选与诊断","日志 错误 诊断 脱敏 导出 log",Route{ViewIds::ProxyLogs,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Proxy});
    settingsSections_={generalCard,networkCard,coreCard};
    // Preference rows commit immediately; only core-restart rows wait for the explicit action bar.
    const QList<QComboBox*> instantCombos{startupPage_,trayClick_,appearance_,textScale_};
    for (auto* toggle:{autoStart_,silentStart_,startCore_,restoreProxy_,lightweight_}) connect(toggle,&QCheckBox::toggled,this,&MainWindow::commitInstantSettings);
    for (auto* combo:instantCombos) connect(combo,&QComboBox::currentIndexChanged,this,&MainWindow::commitInstantSettings);

    for (auto* combo:{logLevel_,ipv6Mode_,unifiedDelayMode_}) connect(combo,&QComboBox::currentIndexChanged,this,&MainWindow::updateActions);
    connect(mixedPort_,&QSpinBox::valueChanged,this,&MainWindow::updateActions); connect(corePath_,&QLineEdit::textChanged,this,&MainWindow::updateActions); connect(testUrl_,&QLineEdit::textChanged,this,&MainWindow::updateActions);
    using namespace PrototypeUi; using G=UiIcons::Glyph;
    const auto directoryGroup=[](QVBoxLayout* page,const QString& title) {
        auto* card=new TaskSection(title); card->setObjectName("prototypeGroup"); card->setProperty("settingSection",title);
        auto* rows=new QVBoxLayout; rows->setContentsMargins(0,0,0,0); rows->setSpacing(0);
        card->body()->addLayout(rows); page->addWidget(card); return rows;
    };
    auto* appearanceRows=directoryGroup(directory,catalog.at(4).title);
    const auto choice=[this](QVBoxLayout* rows,const QString& name,const QString& title,G glyph,QComboBox* combo) {
        auto* item=row(rows,name,title,glyph,combo->currentText());
        item->setValue(combo->currentText());
        connect(combo,&QComboBox::currentIndexChanged,item,[item,combo] { item->setValue(combo->currentText()); });
        connect(item,&QPushButton::clicked,this,[item,combo] {
            auto* menu=new QMenu(item);
            menu->setObjectName("settingsChoiceMenu");
            connect(menu,&QMenu::aboutToHide,menu,&QObject::deleteLater);
            for (int i=0;i<combo->count();++i) {
                auto* action=menu->addAction(combo->itemText(i));
                action->setCheckable(true);
                action->setChecked(i==combo->currentIndex());
                QObject::connect(action,&QAction::triggered,combo,[combo,i] { combo->setCurrentIndex(i); });
            }
            WidgetStyle::popupMenu(menu,item->trailingMenuAnchor(),true);
        });
        return item;
    };
    auto* appearanceRow=choice(appearanceRows,"settingsAppearanceRow","外观",G::Moon,appearance_);
    auto* textSizeRow=choice(appearanceRows,"settingsTextSizeRow","文字大小",G::Sliders,textScale_);
    auto* hotkeyCard=new TaskSection("快捷键");hotkeyCard->setObjectName("settingsHotkeysSection");ui::bindContainer(hotkeyCard,ContainerIds::SettingsHotkeys);
    auto* keys=new InlineTaskSection("编辑快捷键","hotkeys",[this]{return new HotkeysDialog(controller_,this,true);},true,hotkeyCard);
    keys->setObjectName("settingsHotkeysEditor");
    const auto refreshKeys=[this,keys] {keys->setSummary(!controller_->hotkeyError().isEmpty()?QString("注册失败"):controller_->activeHotkeys().isEmpty()?QString("未设置"):QString("已启用 %1 项").arg(controller_->activeHotkeys().size()));};
    connect(controller_,&AppController::stateChanged,keys,refreshKeys);refreshKeys();
    hotkeyCard->body()->addWidget(keys);
    const auto toggleRow=[](QVBoxLayout* rows,const QString& title,G glyph,QCheckBox* toggle) {
        WindowParts::settingRow(rows,title,{},toggle,false,{},glyph);return rows->itemAt(rows->count()-1)->widget();
    };
    auto* lightweightRow=toggleRow(appearanceRows,"关闭窗口时释放界面",G::Layers,lightweight_);
    lightweightRow->setProperty("last",true);textSizeRow->setProperty("lastRow",false);
    // 登录启动与其余启动开关同属一个分区，避免另建一张应用行为目录卡。
    auto* autostartRow=toggleRow(generalRows,"登录启动",G::Rocket,autoStart_);
    generalRows->insertWidget(0,autostartRow);
    generalRows->addWidget(locationHint);generalRows->addWidget(startupHelp,0,Qt::AlignLeft);
    directory->addWidget(generalCard);directory->addWidget(hotkeyCard);
    directory->addWidget(networkCard);
    auto* bypassRow=new InlineTaskSection("系统代理排除","bypass",[this]{return new ProxyBypassDialog(controller_,this,true);},true,networkCard);
    bypassRow->setObjectName("settingsBypassSection");bypassRow->findChild<SettingsDisclosure*>()->toggle()->setObjectName("settingsBypassRow");networkRows->addWidget(bypassRow);
    const auto refreshBypassSummary=[this,bypassRow]{bypassRow->setSummary(QString("%1 项").arg(controller_->settings().proxyBypass.split(';',Qt::SkipEmptyParts).size()));};
    connect(controller_,&AppController::stateChanged,bypassRow,refreshBypassSummary);refreshBypassSummary();
    auto* serviceSection=new TaskSection("网络权限服务");serviceSection->setObjectName("settingsNetworkServiceSection");serviceSection->setProperty("settingsCard",true);ui::bindContainer(serviceSection,ContainerIds::SettingsNetworkService);
    auto* servicePanel=new PrivilegeServicePanel(controller_,PrivilegeServicePanel::Scope::Shared,serviceSection);serviceSection->body()->addWidget(servicePanel);
    auto* tunEditor=new TunDialog(controller_,settingsDirectory_,true,servicePanel);ui::bindContainer(tunEditor,ContainerIds::SettingsTun);directory->addWidget(tunEditor);
    auto* dnsSection=new SettingsDnsSection(controller_); ui::bindContainer(dnsSection,ContainerIds::SettingsDns);directory->addWidget(dnsSection);
    connect(dnsSection,&SettingsDnsSection::editRequested,this,[this](const QString& id) { if(route_.view==ViewIds::Settings) showTool("dns",id,[this,id] { return new DnsDialog(controller_,id,this); }); });
    connect(dnsSection,&SettingsDnsSection::importRequested,this,&MainWindow::addUrl);
    directory->addWidget(serviceSection);servicePanel->inspect();
    auto* backupSection=new SettingsBackupSection(controller_);ui::bindContainer(backupSection,ContainerIds::SettingsBackup);
    directory->addWidget(backupSection);connect(backupSection,&SettingsBackupSection::taskRequested,this,&MainWindow::openBackupTask);
    auto* geoRow=row(coreRows,"settingsGeoRow","Geo 数据",G::Globe,"文件与来源");
    geoRow->setValue("文件与来源");
    connect(geoRow,&QPushButton::clicked,geo,&QAction::trigger);
    connect(geo,&QAction::changed,geoRow,[geoRow,geo] { geoRow->setEnabled(geo->isEnabled()); }); geoRow->setEnabled(geo->isEnabled());
    directory->addWidget(coreCard);
    auto* filesCard=new TaskSection(catalog.at(3).title);filesCard->setObjectName("settingsFilesSection");filesCard->setProperty("settingSection","诊断与文件");ui::bindContainer(filesCard,ContainerIds::SettingsTools);
    directory->addWidget(filesCard);auto* fileRows=new QVBoxLayout;fileRows->setContentsMargins(0,0,0,0);fileRows->setSpacing(0);filesCard->body()->addLayout(fileRows);
    const auto moveRow=[coreRows](const QString& name,QVBoxLayout* target) {
        for(int i=0;i<coreRows->count();++i)if(auto* item=coreRows->itemAt(i)->widget();item&&item->property("settingSearchName")==name){
            coreRows->removeWidget(item);target->addWidget(item);item->show();return item;
        }return static_cast<QWidget*>(nullptr);
    };
    for(const auto& name:QStringList{"数据目录","日志目录","内核目录","当前激活配置"})moveRow(name,fileRows);
    auto* customPath=new SettingsDisclosure("自定义内核路径",G::Folder,coreCard);customPath->setObjectName("settingsCorePathDisclosure");
    moveRow("mihomo 文件",customPath->body());coreRows->insertWidget(0,customPath);
    const auto syncPath=[this,customPath]{customPath->setSummary(corePath_->text().trimmed()!=controller_->settings().corePath?QString("未保存"):controller_->settings().corePath);};
    connect(corePath_,&QLineEdit::textChanged,customPath,syncPath);connect(controller_,&AppController::stateChanged,customPath,syncPath);syncPath();
    auto* diagnostics=row(fileRows,"settingsDiagnosticsRow","诊断",G::Gauge,{},"出口 IP、地区与 ASN（只读）"); connect(diagnostics,&QPushButton::clicked,this,&MainWindow::showOutboundDiagnostics);
    auto* updateSection=new SettingsUpdateSection(controller_);ui::bindContainer(updateSection,ContainerIds::SettingsAbout);
    directory->insertWidget(directory->indexOf(filesCard),updateSection);
    // Navigation rows retain their section context; ordinary switches use the shared form renderer.
    for (auto* action:settingsDirectory_->findChildren<QPushButton*>()) {
        if (!action->property("prototypeRow").toBool()) continue;
        if (action->layout()) action->layout()->setContentsMargins(0,UiTheme::Spacing1,0,UiTheme::Spacing1);
        auto* holder=action->parentWidget();
        const auto section=holder?holder->property("settingSection").toString():QString();
        const auto title=action->accessibleName();
        if (!section.isEmpty()) action->setAccessibleName(section+" › "+title);
        if (action->accessibleDescription().isEmpty()) action->setAccessibleDescription(section.isEmpty()?title:section+" › "+title);
        action->setProperty("settingsDirectorySection",section);
        action->setProperty("settingsDirectoryTitle",title);
    }
    for(auto* item:settingsDirectory_->findChildren<QWidget*>("settingRow"))item->setProperty("settingsEntry","inline");
    directory->addStretch(1);
    auto* directoryScroll=new QScrollArea; directoryScroll->setObjectName("settingsDirectoryScroll"); directoryScroll->setFrameShape(QFrame::NoFrame); directoryScroll->setWidgetResizable(true); directoryScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff); directoryScroll->setWidget(settingsDirectory_);
    connect(directoryScroll->verticalScrollBar(),&QScrollBar::rangeChanged,directoryScroll,[this,directoryScroll](int,int maximum) {
        const auto anchor=directoryScroll->property("settingsAnchorGroup");if(!anchor.isValid())return;
        const int index=anchor.toInt(),last=directoryScroll->property("settingsAnchorValue").toInt();
        if(route_.view!=ViewIds::Settings||route_.category!=index||directoryScroll->verticalScrollBar()->value()!=qBound(0,last,maximum)) {
            directoryScroll->setProperty("settingsAnchorGroup",QVariant());return;
        }
        QTimer::singleShot(0,directoryScroll,[this,directoryScroll,index] {
            if(route_.view!=ViewIds::Settings||route_.category!=index||!directoryScroll->property("settingsAnchorGroup").isValid())return;
            auto* bar=directoryScroll->verticalScrollBar();
            if(bar->value()!=qBound(0,directoryScroll->property("settingsAnchorValue").toInt(),bar->maximum())){directoryScroll->setProperty("settingsAnchorGroup",QVariant());return;}
            ensureSettingsGroupVisible(index);
        });
    });
    settingsScroll_=directoryScroll;
    // The grouped directory owns search. Choosing a result can open its task.
    auto* root=new QWidget; root->setObjectName("settingsRoot"); auto* rootLayout=new QVBoxLayout(root); rootLayout->setContentsMargins(0,0,0,0); rootLayout->setSpacing(0);
    auto* searchStrip=new QWidget; searchStrip->setObjectName("settingsSearchStrip"); auto* stripLayout=new QHBoxLayout(searchStrip); stripLayout->setContentsMargins(0,0,UiTheme::Spacing2,UiTheme::Spacing1); stripLayout->setSpacing(0);
    stripLayout->addWidget(locator,1); rootLayout->addWidget(searchStrip);
    auto* resultsBody=new QWidget(root);
    auto* resultsLayout=new QVBoxLayout(resultsBody);
    resultsLayout->setContentsMargins(UiTheme::Spacing4,UiTheme::Spacing1,UiTheme::Spacing4,UiTheme::Spacing3);
    locator->installResults(resultsBody,directoryScroll);
    auto* results=resultsBody->findChild<QListWidget*>();
    resultsLayout->addWidget(results);
    resultsLayout->addStretch(1);
    resultsBody->setSizePolicy(QSizePolicy::Preferred,QSizePolicy::Ignored);
    rootLayout->addWidget(resultsBody,1);
    auto* findShortcut=new QShortcut(QKeySequence::Find,root); findShortcut->setContext(Qt::WidgetWithChildrenShortcut);
    connect(findShortcut,&QShortcut::activated,locator,[locator] {
        if (auto* input=locator->findChild<QLineEdit*>("settingsSearch"); input && input->isVisible()) {
            input->setFocus(Qt::ShortcutFocusReason);
            input->selectAll();
        }
    });
    // P2.5：这些交互只由目录行承载，不再保留永远打不开的隐藏 settingRow；
    // 搜索仍按原名称定位到同一个目录行，因此可达性与目录入口一致。
    locator->addAnchor("常用 › 外观","外观 主题 明暗 跟随系统 appearance light dark",appearanceRow);
    locator->addAnchor("常用 › 文字大小","文字大小 字号 缩放 120% text scale",textSizeRow);
    locator->addAnchor("应用行为 › 全局快捷键","全局快捷键 快捷键 唤起 hotkey hotkeys",keys);
    locator->addAnchor("备份与恢复 › 本地计划","本地备份 自动备份 变更前 快照 计划 保留 密码",backupSection->findChild<QWidget*>("settingsLocalBackupPlan"));
    locator->addAnchor("备份与恢复 › WebDAV","WebDAV 远端 备份 定时 连接 计划",backupSection->findChild<QWidget*>("settingsRemoteBackupPlan"));
    locator->addAnchor("备份与恢复 › 恢复文件","恢复与迁移 从文件恢复 导入备份",backupSection->findChild<QPushButton*>("restoreBackupFile"));
    locator->addAnchor("网络权限服务","代理 TUN WireGuard 权限 服务 安装 修复 清理",serviceSection);
    locator->addAnchor("网络能力 › TUN 虚拟网卡","TUN 虚拟网卡 代理接管 tun",tunEditor);
    locator->addAnchor("代理 DNS","DNS DNS覆盖 上游DNS 域名解析",dnsSection);
    locator->addAnchor("网络能力 › 系统代理排除","系统代理排除 主机 IP 本地地址 bypass",bypassRow);
    locator->addAnchor("维护与数据 › IP 与域名分类库","IP 与域名分类库 Geo 数据 快照 来源 geo",geoRow);
    locator->addAnchor("维护与数据 › 更新与版本","更新 版本 版本信息 应用更新 关于 检查更新 version about update",updateSection);
    locator->addAnchor("应用行为 › 登录启动","登录启动 开机 随 Windows 启动",autostartRow);
    locator->addAnchor("应用行为 › 关闭窗口时释放界面","关闭窗口时释放界面 轻量模式 托盘",lightweightRow);
    connect(locator,&SettingsSearch::anchorRequested,root,[this,directoryScroll](QWidget* anchor) {
        if (!anchor || settingsApplying_) return;
        if (route_.view!=ViewIds::Settings) navigate(Route{ViewIds::Settings});
        if (route_.view!=ViewIds::Settings) return;
        if (settingsDirectory_->isAncestorOf(anchor)) {
            if(auto* section=qobject_cast<InlineTaskSection*>(anchor))section->revealEditor();
            for(auto* owner=anchor->parentWidget();owner;owner=owner->parentWidget())if(auto* disclosure=qobject_cast<SettingsDisclosure*>(owner))disclosure->setExpanded(true);
            directoryScroll->ensureWidgetVisible(anchor,8,12);
            return;
        }
    });
    rootLayout->addWidget(directoryScroll,1); rootLayout->addWidget(actions);
    return root;
}
void MainWindow::openBackupTask(const QString& task) {
    if(task=="plan"||task=="webdav") {
        if(auto* section=findChild<InlineTaskSection*>(task=="plan"?"settingsLocalBackupPlan":"settingsRemoteBackupPlan")){
            section->revealEditor();if(auto* scroll=findChild<QScrollArea*>("settingsDirectoryScroll"))scroll->ensureWidgetVisible(section);
        }return;
    }
    auto* workspace=taskWorkspaceFor("backup");
    const QList<TaskWorkspace::Task> tasks{
        {"backup:create","创建备份",[this] { showTool("backup","create",[this] { return new BackupDialog(controller_,false,this); }); }},
        {"backup:restore","恢复备份",[this] { showTool("backup","restore",[this] { return new BackupDialog(controller_,true,this); }); }},
        {"backup:local-history","本地快照历史",[this] { showTool("local-backup",{},[this] { return new LocalBackupDialog(controller_,this); }); }},
        {"backup:remote-history","WebDAV历史",[this] { showTool("remote-backup",{},[this] { return new RemoteBackupDialog(controller_,this); }); }}
    };
    if (workspace->configure("settings","备份与恢复",tasks,[this] { returnFromWorkspace(); })) workspace->select("backup:"+task);
}
void MainWindow::openSettingsTask(const QString& task) {
    if (!settingsScroll_ || settingsApplying_) return;
    navigate(Route{ViewIds::Settings});if(route_.view!=ViewIds::Settings)return;
    if (task=="backup") { openBackupTask("create"); return; }
    if(task=="tools") {
        if(auto* card=findChild<QWidget*>("settingsFilesSection"))if(auto* scroll=findChild<QScrollArea*>("settingsDirectoryScroll"))scroll->ensureWidgetVisible(card);
        updateActions();return;
    }
    if (task=="startup" || task=="network" || task=="engine") {
        ensureSettingsGroupVisible(task=="startup"?0:task=="network"?1:2);
        updateActions(); return;
    }
    if(task=="update") {
        if(auto* section=findChild<QWidget*>("settingsUpdateSection"))if(auto* scroll=findChild<QScrollArea*>("settingsDirectoryScroll"))scroll->ensureWidgetVisible(section);
        updateActions();return;
    }
}

}
