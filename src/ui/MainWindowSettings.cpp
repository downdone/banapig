#include "app/AppController.h"
#include "TaskDialog.h"
#include "TaskWorkspace.h"
#include "MainWindow.h"
#include "MainWindowSettings.h"
#include "BackupDialog.h"
#include "BrandSignature.h"
#include "CompactComboBox.h"
#include "CompactSpinBox.h"
#include "CoreUpdateDialog.h"
#include "AppUpdateDialog.h"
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
#include "UiIcons.h"
#include "UiTheme.h"
#include "WidgetStyle.h"
#include "WindowUiFactories.h"
#include <QtWidgets>
#include <algorithm>
#include "ViewIds.h"

namespace mlash {
using namespace WindowParts;
namespace SettingsCatalog {
const QList<TaskSpec>& tasks() {
    static const QList<TaskSpec> value{
        TaskSpec{QStringLiteral("startup"),QStringLiteral("启动与托盘"),QStringList{"启动时隐藏窗口","启动内核","启动时恢复代理开关","启动页面","托盘单击","链接导入"}},
        TaskSpec{QStringLiteral("network"),QStringLiteral("本地代理"),QStringList{"本地端口","节点延迟测试地址","本地代理地址","代理环境变量"}},
        TaskSpec{QStringLiteral("engine"),QStringLiteral("内核管理"),QStringList{"mihomo 文件","内核更新","日志等级","IPv6","统一延迟","当前运行配置","内核目录"}},
        TaskSpec{QStringLiteral("tools"),QStringLiteral("文件目录"),QStringList{"数据目录","日志目录"}},
        // P2.3：关于/更新合并。版本与许可只读，应用更新并入同一任务；目录入口唯一。
        TaskSpec{QStringLiteral("update"),QStringLiteral("更新与版本"),QStringList{"版本信息","应用更新"}}
    };
    return value;
}
const QList<SearchOnlyRow>& searchOnlyRows() {
    // P2.5：这四行不属于任何任务页，但搜索仍按名称到达对应备份任务页；
    // 目录把四个备份入口合并为「备份与恢复」一行，因此显式登记为搜索专用。
    static const QList<SearchOnlyRow> value{
        SearchOnlyRow{QStringLiteral("本地备份"),QStringLiteral("创建备份"),QStringLiteral("create")},
        SearchOnlyRow{QStringLiteral("恢复与迁移"),QStringLiteral("恢复备份"),QStringLiteral("restore")},
        SearchOnlyRow{QStringLiteral("自动备份与保护"),QStringLiteral("自动备份"),QStringLiteral("plan")},
        SearchOnlyRow{QStringLiteral("WebDAV备份"),QStringLiteral("WebDAV"),QStringLiteral("webdav")}
    };
    return value;
}
bool isTaskField(const QString& name) {
    for (const auto& task:tasks()) if (task.fields.contains(name)) return true;
    return false;
}
bool isSearchOnly(const QString& name) {
    for (const auto& row:searchOnlyRows()) if (row.name==name) return true;
    return false;
}
}
namespace {
const SettingsCatalog::TaskSpec* findSettingsTask(const QString& key) {
    for (const auto& task:SettingsCatalog::tasks()) if (task.key==key) return &task;
    return nullptr;
}
QString settingsTaskForField(const QString& name) {
    for (const auto& task:SettingsCatalog::tasks()) if (task.fields.contains(name)) return task.key;
    return {};
}
}
void MainWindow::selectSettingsCategory(int index) {
    // K8：设置页只有一个滚动面，分类不再是页签，只用来把视野滚到对应分组。
    if (index < 0 || index >= settingsSections_.size() || !settingsScroll_) return;
    settingsPage_->setProperty("settingsCategory", index);
    openSettingsTask(QStringList{"startup","network","engine"}.value(index));
    updateWindowTitle();
}

void MainWindow::ensureSettingsGroupVisible(int index) {
    // ensureWidgetVisible() 会「向下多滚半个视口」：深链到最后一组时目标被推到视口外，
    // 测试与用户都只看到中间那一段。这里按控件的真实几何直接定位：
    // 卡片顶部滚到视口顶部；未超过底部的短卡片保持视口不动。
    if (index < 0 || index >= settingsSections_.size() || !settingsScroll_) return;
    auto* bar = settingsScroll_->verticalScrollBar();
    auto* viewport = settingsScroll_->viewport();
    auto* card = settingsSections_[index];
    const int top = card->mapTo(viewport, QPoint()).y() + bar->value();
    const int target = qBound(0, top, bar->maximum());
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
            else if (next.startupPage == 2) startup = Route{ViewIds::ProxyNodes, kNoCategory, HomeAnchor::Control, -1, WorkspaceArea::Proxy};
            if (const auto key=routeKey(startup); !key.isEmpty()) next.startupRoute=key;
        } next.trayClick=trayClick_->currentData().toString();
    next.appearance=appearance_->currentData().toString(); next.textScale=textScale_->currentData().toInt(); next.windowChrome=windowChrome_->currentData().toString();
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
    // U14 · 设置目录通向具体任务；任务内用紧凑的连续分组行。
    // 「应用网络设置 / 放弃修改」仍固定在组末（ADR 0044 的显式提交）。
    auto* page = new QWidget; page->setObjectName("settingsPage"); page->setAttribute(Qt::WA_StyledBackground, true);
    auto* column = new QVBoxLayout(page); column->setContentsMargins(0, 0, 0, 0); column->setSpacing(8);
    // group() 建一张卡片并把「行容器」交回调用方。
    const auto editorGroup=[&column](const QString& title, const QString& name, QVBoxLayout*& rows) {
        auto* card = new QFrame; card->setObjectName("settingsGroup"); card->setProperty("settingsGroup", name); card->setAccessibleName(title);
        auto* layout = new QVBoxLayout(card); layout->setContentsMargins(UiTheme::Spacing3, UiTheme::Spacing3, UiTheme::Spacing3, UiTheme::Spacing3); layout->setSpacing(UiTheme::Spacing2);
        auto* heading = new QLabel(title); heading->setObjectName("sectionTitle"); layout->addWidget(heading);
        rows = new QVBoxLayout; rows->setContentsMargins(0, 0, 0, 0); rows->setSpacing(0); layout->addLayout(rows);
        column->addWidget(card); return card;
    };
    QVBoxLayout *generalRows = nullptr, *networkRows = nullptr, *coreRows = nullptr;
    auto* generalCard = editorGroup("通用", "general", generalRows);
    auto* networkCard = editorGroup("网络", "network", networkRows);
    auto* coreCard = editorGroup("内核与维护", "core", coreRows);

    // —— 通用：外观、启动与托盘、快捷键与导入 ——
    // 外观三项的交互由目录行的选择菜单直接承载（choice()），控件只保留状态；
    // 不再用一个任务里永远打不开的隐藏 settingRow 重复同一事实。
    appearance_=new CompactComboBox(page); appearance_->setObjectName("appearancePreference"); appearance_->addItem("跟随系统","system"); appearance_->addItem("浅色","light"); appearance_->addItem("深色","dark"); appearance_->setMinimumWidth(UiTheme::SettingFieldWidth);
    textScale_=new CompactComboBox(page); textScale_->setObjectName("textScalePreference"); for (const int percent:{90,100,110,120}) textScale_->addItem(QString::number(percent)+"%",percent); textScale_->setMinimumWidth(UiTheme::SettingFieldWidth);
    windowChrome_=new CompactComboBox(page); windowChrome_->setObjectName("windowChromePreference"); windowChrome_->addItem("系统标题栏","native"); windowChrome_->addItem("应用内标题栏","integrated"); windowChrome_->setMinimumWidth(UiTheme::SettingFieldWidth);
    autoStart_ = new ProxySwitch; autoStart_->setObjectName("autoStart"); silentStart_=new ProxySwitch; silentStart_->setObjectName("silentStart"); startCore_=new ProxySwitch; startCore_->setObjectName("startCore"); restoreProxy_=new ProxySwitch; restoreProxy_->setObjectName("restoreProxy"); lightweight_=new ProxySwitch; lightweight_->setObjectName("lightweightMode");
    for (auto* toggle:{autoStart_,silentStart_,startCore_,restoreProxy_,lightweight_}) toggle->setMinimumWidth(ProxySwitch::TrackWidth + UiTheme::Spacing2);
    settingRow(generalRows,"启动时隐藏窗口","已有订阅时直接进入托盘",silentStart_,false,{},UiIcons::Glyph::Home);
    settingRow(generalRows,"启动内核","自动运行上次使用的订阅",startCore_,false,{},UiIcons::Glyph::Play);
    settingRow(generalRows,"启动时恢复代理开关","按上次的开关状态恢复，不接管其他程序的代理",restoreProxy_,false,{},UiIcons::Glyph::Refresh);
    lightweight_->setToolTip("托盘打开时重新创建界面；未保存内容会提示确认");
    startupPage_=new CompactComboBox; startupPage_->setObjectName("startupPage"); for (const auto& pair:QList<QPair<QString,int>>{{"总览",0},{"配置",1},{"节点",2},{"网站测试",7},{"规则",3},{"连接",4},{"日志",5},{"设置",6}}) startupPage_->addItem(pair.first,pair.second); startupPage_->setMinimumWidth(UiTheme::SettingFieldWidth); settingRow(generalRows,"启动页面","首次打开主界面时显示",startupPage_,false,{},UiIcons::Glyph::Home);
    trayClick_=new CompactComboBox; trayClick_->setObjectName("trayClick"); trayClick_->addItem("显示主窗口","show"); trayClick_->addItem("打开节点页","proxy-page"); trayClick_->addItem("切换系统代理","toggle-proxy"); trayClick_->setMinimumWidth(UiTheme::SettingFieldWidth); trayClick_->setToolTip("切换代理不会自动覆盖外部程序的代理"); settingRow(generalRows,"托盘单击","双击始终显示主界面",trayClick_,false,{},UiIcons::Glyph::List);
    auto* protocol = WindowParts::button("管理…"); protocol->setObjectName("configureUrlProtocol"); settingRow(generalRows,"链接导入","mlash协议与订阅确认",protocol,false,{},UiIcons::Glyph::Globe); connect(protocol,&QPushButton::clicked,this,[this] { showTool("protocol", {}, [this] { return new ProtocolSettingsDialog(controller_,this); }); });
    auto* locationHint=new QLabel; locationHint->setObjectName("startupLocationHint"); locationHint->setWordWrap(true); locationHint->setProperty("secondary",true);
    auto* startupHelp = WindowParts::button("查看启动应用"); startupHelp->setObjectName("openWindowsStartup"); connect(startupHelp,&QPushButton::clicked,this,[] { QDesktopServices::openUrl(QUrl("ms-settings:startupapps")); });
    const auto observeLocation=[this,locationHint,startupHelp] { const auto& state=controller_->state(); locationHint->setText(state.autoStartConflict?"登录启动指向另一目录。请先停用旧启动项，再在此配置；不会自动覆盖旧项。":""); locationHint->setVisible(state.autoStartConflict); startupHelp->setVisible(state.autoStartConflict); startupHelp->setToolTip(QCoreApplication::applicationDirPath()); }; connect(controller_,&AppController::stateChanged,locationHint,observeLocation); observeLocation();

    // —— 网络：TUN、系统代理排除、本地端口、连通测试地址 ——
    // TUN 与系统代理排除的“管理/编辑”入口由目录行直接承载，隐藏的任务行删除。
    mixedPort_ = new CompactSpinBox; mixedPort_->setObjectName("mixedPort"); mixedPort_->setMinimumWidth(UiTheme::SettingFieldWidth); mixedPort_->setButtonSymbols(QAbstractSpinBox::NoButtons); mixedPort_->setToolTip("1024–65535；修改后重新校验和安全重启"); mixedPort_->setRange(1024,65535); settingRow(networkRows,"本地端口","HTTP / SOCKS5 共用，仅本机",mixedPort_,false,{},UiIcons::Glyph::Route);
    testUrl_ = new QLineEdit; testUrl_->setObjectName("connectivityTestUrl"); testUrl_->setToolTip("手动 HTTP 连通测试，5 秒超时，不表示所有目的地址可用"); settingRow(networkRows,"节点延迟测试地址","仅用于手动延迟测试",testUrl_,true,{},UiIcons::Glyph::Gauge);

    // —— 内核与维护：内核路径/更新、高级开关、日志、工具与备份 ——
    auto* coreRow = new QWidget; auto* coreLayout = new QHBoxLayout(coreRow); coreLayout->setContentsMargins(0,0,0,0); coreLayout->setSpacing(UiTheme::Spacing2); corePath_ = new QLineEdit; corePath_->setAccessibleName("mihomo 文件路径"); coreLayout->addWidget(corePath_,1); auto* browse=button("选择…",coreLayout); settingRow(coreRows,"mihomo 文件","应用后校验并安全重启",coreRow,true,{},UiIcons::Glyph::Folder);
    connect(browse, &QPushButton::clicked, this, [this] { const auto path = QFileDialog::getOpenFileName(this, "选择可信 mihomo 文件", {}, "Executable (*.exe);;All files (*)"); if (!path.isEmpty()) corePath_->setText(path); });
    auto* coreUpdate = WindowParts::button("管理…"); coreUpdate->setObjectName("manageCoreUpdate"); settingRow(coreRows,"内核更新","官方稳定版、本地预检与回退",coreUpdate,false,QStringLiteral("当前内核路径可在下方查看"),UiIcons::Glyph::Refresh); connect(coreUpdate,&QPushButton::clicked,this,[this] { showTool("core-update", {}, [this] { return new CoreUpdateDialog(controller_,this); }); });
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
    for (const auto& pair:QList<QPair<QAction*,QString>>{{preview,"当前运行配置"},{coreDirectory,"内核目录"}}) { auto* control = WindowParts::button(pair.first==coreDirectory?"打开目录":"查看…"); connect(control,&QPushButton::clicked,pair.first,&QAction::trigger); connect(pair.first,&QAction::changed,control,[control,action=pair.first] { control->setEnabled(action->isEnabled()); }); settingRow(coreRows,pair.second,pair.first==preview?"脱敏的只读快照":"当前配置的 mihomo 文件位置",control,false,{},pair.first==preview?UiIcons::Glyph::Info:UiIcons::Glyph::Folder); }
    auto* logDirectory = WindowParts::button("打开目录"); connect(logDirectory,&QPushButton::clicked,this,[this] { openDirectory(controller_->dataRoot()+"/logs"); }); settingRow(coreRows,"日志目录","有界运行记录",logDirectory,false,{},UiIcons::Glyph::Folder);
    // P2.5：备份四行只作搜索入口，不再各持一份隐藏的重复命令；
    // 点击搜索结果会打开「备份与恢复」任务里的对应页（见 searchOnlyRows()）。
    const auto searchOnlyRow=[coreRows](const QString& name,const QString& description) {
        auto* hint=new QLabel("在「备份与恢复」任务中打开"); hint->setProperty("secondary",true); hint->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);
        settingRow(coreRows,name,description,hint,false,{},UiIcons::Glyph::Folder);
    };
    searchOnlyRow("本地备份","加密保存订阅、规则和偏好");
    searchOnlyRow("恢复与迁移","先预览，保留现有订阅");
    searchOnlyRow("自动备份与保护","本地计划、变更前快照和保留策略");
    searchOnlyRow("WebDAV备份","加密远端版本与可选定时");

    // 每张卡片的最后一行不画分隔线。
    for (auto* rows:{generalRows,networkRows,coreRows}) if (auto* last=rows->itemAt(rows->count()-1)->widget()) last->setProperty("last",true);
    column->addStretch(1);

    // 「应用网络设置 / 放弃修改」：只有需要重启内核的改动才会出现，位置固定在组末。
    auto* actions=new QWidget; actions->setObjectName("settingsActions"); auto* actionsLayout=new QHBoxLayout(actions); actionsLayout->setContentsMargins(0,0,0,0); actionsLayout->setSpacing(UiTheme::Spacing2);
    settingsDraftHint_=new QLabel; settingsDraftHint_->setObjectName("settingsDraftHint"); settingsDraftHint_->setProperty("secondary",true); settingsDraftHint_->setProperty("cardState",true); settingsDraftHint_->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred); actionsLayout->addWidget(settingsDraftHint_,1);
    resetSettings_=button("取消",actionsLayout); resetSettings_->setObjectName("discardNetworkSettings"); connect(resetSettings_,&QPushButton::clicked,this,[this] { resetSettingsDraft(); returnToSettingsDirectory(); });
    auto* apply=button("保存并重启",actionsLayout,ButtonTier::Primary); applySettings_=apply; apply->setObjectName("applySettings"); mutations_ += {apply}; connect(apply,&QPushButton::clicked,this,&MainWindow::applySettings);
    actions->hide();

    auto* scroll = new QScrollArea; scroll->setObjectName("settingsScroll"); scroll->setWidgetResizable(true); scroll->setFrameShape(QFrame::NoFrame); scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto* canvas=new QWidget; canvas->setObjectName("settingsCanvas"); auto* centering=new QHBoxLayout(canvas); centering->setContentsMargins(0,0,0,0); centering->addWidget(page,1,Qt::AlignTop); scroll->setWidget(canvas);
    auto* surface=new QWidget; surface->setObjectName("settingsSurface"); auto* outer=new QVBoxLayout(surface); outer->setContentsMargins(0,0,0,0); outer->setSpacing(8);
    // 搜索属于设置页本身，不是另一张“全部设置”编辑页。
    auto* locator=new SettingsSearch(page); locator->setObjectName("settingsLocator"); locator->setMaximumWidth(320);
    connect(locator,&SettingsSearch::pageRequested,this,&MainWindow::setPage);
    connect(locator,&SettingsSearch::routeRequested,this,&MainWindow::navigate);
    locator->addRoute("订阅 › 来源与更新","订阅 URL provider 来源 更新 用量 subscription",1);
    locator->addRoute("订阅 › DNS 与上游代理链","DNS DNS覆盖 上游 拨号 链 chain",1);
    locator->addRoute("节点 › 选择节点与策略组","代理 节点 策略组 proxy node",workspaceRoute(WorkspaceArea::Proxy,WorkspacePage::Members));
    // K1：规则是独立视图（视图 ID 2）；这里的 2 过去被当成旧编号的「首页节点」。
    locator->addRoute("规则 › 自定义规则与规则集","规则 域名 自定义 规则集 DOMAIN rules",Route{ViewIds::Rules});
    // W3：数据页退役，搜索入口直接落到三个独立页（区域后缀由 Route 明示）。
    locator->addRoute("连接 › 实时连接与进程","连接 进程 规则 流量 connection process",Route{ViewIds::ProxyConnections,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Proxy});
    locator->addRoute("网站测试 › 响应延迟","网站 测速 目标 YouTube ChatGPT Google",Route{ViewIds::ProxyTests,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Proxy});
    locator->addRoute("日志 › 筛选与诊断","日志 错误 诊断 脱敏 导出 log",Route{ViewIds::ProxyLogs,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Proxy});
    outer->addWidget(scroll,1); outer->addWidget(actions);
    settingsSections_={generalCard,networkCard,coreCard}; settingsScroll_=scroll; settingsPage_=page;
    // Preference rows commit immediately; only core-restart rows wait for the explicit action bar.
    const QList<QComboBox*> instantCombos{startupPage_,trayClick_,appearance_,textScale_,windowChrome_};
    for (auto* toggle:{autoStart_,silentStart_,startCore_,restoreProxy_,lightweight_}) connect(toggle,&QCheckBox::toggled,this,&MainWindow::commitInstantSettings);
    for (auto* combo:instantCombos) connect(combo,&QComboBox::currentIndexChanged,this,&MainWindow::commitInstantSettings);

    for (auto* combo:{logLevel_,ipv6Mode_,unifiedDelayMode_}) connect(combo,&QComboBox::currentIndexChanged,this,&MainWindow::updateActions);
    connect(mixedPort_,&QSpinBox::valueChanged,this,&MainWindow::updateActions); connect(corePath_,&QLineEdit::textChanged,this,&MainWindow::updateActions); connect(testUrl_,&QLineEdit::textChanged,this,&MainWindow::updateActions);
    settingsStack_=new QStackedWidget; settingsStack_->setObjectName("settingsTaskStack");
    settingsDirectory_=new QWidget; settingsDirectory_->setObjectName("settingsDirectory"); auto* directory=new QVBoxLayout(settingsDirectory_); directory->setContentsMargins(0,0,0,0); directory->setSpacing(UiTheme::PanelGap);
    using namespace PrototypeUi; using G=UiIcons::Glyph;
    auto* appearanceRows=group(directory,"常用");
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
    auto* windowChromeRow=choice(appearanceRows,"settingsWindowChromeRow","窗口标题栏",G::Layers,windowChrome_);
    const auto taskRow=[this](QVBoxLayout* rows,const QString& name,const QString& title,G glyph,const QString& task,const QString& value=QString()) {
        auto* item=row(rows,name,title,glyph,value); connect(item,&QPushButton::clicked,this,[this,task] { openSettingsTask(task); }); return item;
    };
    auto* general=group(directory,"通用"); auto* startupRow=taskRow(general,"settingsStartupRow","启动与托盘",G::Home,"startup",QString("启动页：%1").arg(startupPage_->currentText()));
    startupRow->setValue(QString("启动页：%1").arg(startupPage_->currentText()));
    connect(startupPage_,&QComboBox::currentIndexChanged,startupRow,[startupRow,startupPage=startupPage_] { startupRow->setValue(QString("启动页：%1").arg(startupPage->currentText())); });
    auto* keys=row(general,"settingsHotkeysRow","快捷键",G::Settings); connect(keys,&QPushButton::clicked,this,[this] { showTool("hotkeys", {}, [this] { return new HotkeysDialog(controller_,this); }); });
    // 目录行映射快捷键的注册结果（F32）：失败/未注册/已启用都要可核对。
    const auto refreshHotkeysRow=[this,keys] {
        const auto count=controller_->activeHotkeys().size();
        keys->setValue(!controller_->hotkeyError().isEmpty()?QString("注册失败")
            :count>0?QString("%1 项已启用").arg(count):QString("未注册"));
    };
    connect(controller_,&AppController::stateChanged,keys,refreshHotkeysRow); refreshHotkeysRow();
    const auto toggleRow=[&](const QString& name,const QString& title,G glyph,QCheckBox* toggle) { auto* item=row(general,name,title,glyph); item->setFocusPolicy(Qt::NoFocus); item->setTrailingControl(toggle); connect(item,&QPushButton::clicked,toggle,[toggle] { toggle->click(); }); return item; };
    auto* lightweightRow=toggleRow("settingsLightweightRow","关闭窗口时释放界面",G::Layers,lightweight_);
    auto* autostartRow=toggleRow("settingsAutostartRow","登录启动",G::Rocket,autoStart_);
    general->addWidget(locationHint);
    general->addWidget(startupHelp,0,Qt::AlignLeft);
    auto* network=group(directory,"连接与网络"); auto* local=taskRow(network,"settingsNetworkRow","本地代理",G::Route,"network",QString("端口 %1").arg(controller_->settings().mixedPort));
    local->setValue(QString("端口 %1").arg(controller_->settings().mixedPort));
    connect(controller_,&AppController::stateChanged,local,[this,local] { local->setValue(QString("端口 %1").arg(controller_->settings().mixedPort)); });
    auto* tunRow=row(network,"settingsTunRow","TUN 虚拟网卡",G::Layers); connect(tunRow,&QPushButton::clicked,this,[this] { showTool("tun", {}, [this] { return new TunDialog(controller_,this); }); });
    connect(controller_,&AppController::stateChanged,tunRow,[this,tunRow] { tunRow->setValue(controller_->state().tunObserved?"已启用":"未启用"); }); tunRow->setValue(controller_->state().tunObserved?"已启用":"未启用");
    auto* bypassRow=row(network,"settingsBypassRow","系统代理排除",G::Globe); connect(bypassRow,&QPushButton::clicked,this,[this] { showTool("bypass",{},[this] { return new ProxyBypassDialog(controller_,this); }); });
    auto* dnsRow=row(network,"settingsDnsRow","DNS 设置",G::Globe,{},"当前使用的配置"); dnsRow->setValue("当前使用的配置"); connect(dnsRow,&QPushButton::clicked,this,[this] { const auto id=controller_->state().activeProfile; navigate(Route{ViewIds::Profiles}); if (route_.view!=ViewIds::Profiles || id.isEmpty()) return; showProfileDetails(id); openProfileTask(id,"dns"); });
    auto* maintain=group(directory,"维护与数据"); taskRow(maintain,"settingsCoreRow","内核管理",G::Layers,"engine");
    auto* backupTask=row(maintain,"settingsBackupRow","备份与恢复",G::Folder);
    const auto refreshBackupRow=[this,backupTask] {
        const auto& s=controller_->settings(); const bool local=s.localBackup.value("enabled").toBool(), remote=s.remoteBackup.value("enabled").toBool();
        backupTask->setValue(local&&remote?"本地与远端定时":local?"本地定时":remote?"远端定时":"未启用定时备份");
    };
    connect(controller_,&AppController::stateChanged,backupTask,refreshBackupRow); refreshBackupRow();
    connect(backupTask,&QPushButton::clicked,this,[this] { openBackupTask("create"); });
    auto* geoRow=row(maintain,"settingsGeoRow","Geo 数据",G::Globe,"默认快照");
    geoRow->setValue("默认快照");
    connect(geoRow,&QPushButton::clicked,geo,&QAction::trigger);
    connect(geo,&QAction::changed,geoRow,[geoRow,geo] { geoRow->setEnabled(geo->isEnabled()); }); geoRow->setEnabled(geo->isEnabled());
    auto* diagnostics=row(maintain,"settingsDiagnosticsRow","诊断",G::Gauge,{},"出口 IP、地区与 ASN（只读）"); connect(diagnostics,&QPushButton::clicked,this,&MainWindow::showOutboundDiagnostics);
    auto* toolsRow=row(maintain,"settingsToolsRow","文件目录",G::Folder,{},"数据、日志与内核目录");
    connect(toolsRow,&QPushButton::clicked,this,[this] { openSettingsTask("tools"); });
    // P2.3：关于/更新合并后的唯一入口。版本事实由 MLASH_VERSION 一处提供。
    auto* updateRow=row(maintain,"settingsUpdateRow","更新与版本",G::Refresh,MLASH_VERSION);
    updateRow->setValue(MLASH_VERSION);
    connect(updateRow,&QPushButton::clicked,this,[this] { openSettingsTask("update"); });
    // P2.5：目录行统一带可读名称与状态说明；每个隐藏 settingRow 的归属在这里收口。
    for (auto* action:settingsDirectory_->findChildren<QPushButton*>()) {
        if (!action->property("prototypeRow").toBool()) continue;
        auto* holder=action->parentWidget();
        const auto section=holder?holder->property("settingSection").toString():QString();
        const auto title=action->accessibleName();
        if (!section.isEmpty()) action->setAccessibleName(section+" › "+title);
        if (action->accessibleDescription().isEmpty()) action->setAccessibleDescription(section.isEmpty()?title:section+" › "+title);
        action->setProperty("settingsDirectorySection",section);
        action->setProperty("settingsDirectoryTitle",title);
    }
    for (auto* row:page->findChildren<QWidget*>("settingRow")) {
        const auto name=row->property("settingSearchName").toString();
        const bool searchOnly=SettingsCatalog::isSearchOnly(name);
        row->setProperty("settingsEntry",searchOnly?"search":"task");
        if (searchOnly) { row->setAccessibleName(name); for (const auto& entry:SettingsCatalog::searchOnlyRows()) if (entry.name==name) row->setAccessibleDescription("搜索直达：「"+entry.title+"」任务"); }
    }
    directory->addStretch(1);
    auto* directoryScroll=new QScrollArea; directoryScroll->setObjectName("settingsDirectoryScroll"); directoryScroll->setFrameShape(QFrame::NoFrame); directoryScroll->setWidgetResizable(true); directoryScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff); directoryScroll->setWidget(settingsDirectory_);
    settingsStack_->addWidget(directoryScroll); settingsStack_->addWidget(surface);
    // Reuse the original single edit session; only its presentation moves behind directory tasks.
    auto* taskHeader=new QHBoxLayout;
    taskHeader->setSpacing(8);
    auto* backButton=new QPushButton("←");
    backButton->setObjectName("settingsBack");
    backButton->setProperty("taskBack",true);
    backButton->setAccessibleName("返回设置");
    backButton->setToolTip("返回设置");
    taskHeader->addWidget(backButton);
    settingsTaskTitle_=new QLabel;
    settingsTaskTitle_->setObjectName("taskTitle");
    taskHeader->addWidget(settingsTaskTitle_,1);
    outer->insertLayout(0,taskHeader);
    connect(backButton,&QPushButton::clicked,this,&MainWindow::returnToSettingsDirectory);
    // The grouped directory owns search. Choosing a result can open its task.
    auto* root=new QWidget; root->setObjectName("settingsRoot"); auto* rootLayout=new QVBoxLayout(root); rootLayout->setContentsMargins(0,0,0,0); rootLayout->setSpacing(0);
    auto* searchStrip=new QWidget; searchStrip->setObjectName("settingsSearchStrip"); auto* stripLayout=new QHBoxLayout(searchStrip); stripLayout->setContentsMargins(0,0,UiTheme::Spacing2,UiTheme::Spacing1); stripLayout->setSpacing(0);
    stripLayout->addWidget(locator,0,Qt::AlignRight); rootLayout->addWidget(searchStrip);
    auto* resultsBody=new QWidget(root);
    auto* resultsLayout=new QVBoxLayout(resultsBody);
    resultsLayout->setContentsMargins(16,4,16,12);
    locator->installResults(resultsBody,settingsStack_);
    auto* results=resultsBody->findChild<QListWidget*>();
    resultsLayout->addWidget(results);
    resultsLayout->addStretch(1);
    resultsBody->setSizePolicy(QSizePolicy::Preferred,QSizePolicy::Ignored);
    rootLayout->addWidget(resultsBody,1);
    connect(settingsStack_,&QStackedWidget::currentChanged,searchStrip,[searchStrip](int index) {
        searchStrip->setVisible(index==0);
        if (auto* layout=searchStrip->parentWidget()->layout()) layout->activate();
    });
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
    locator->addAnchor("常用 › 窗口标题栏","窗口标题栏 标题栏 系统 应用内 native integrated",windowChromeRow);
    locator->addAnchor("通用 › 全局快捷键","全局快捷键 快捷键 唤起 hotkey hotkeys",keys);
    locator->addAnchor("连接与网络 › TUN 虚拟网卡","TUN 虚拟网卡 代理接管 分流隧道 权限服务 tun",tunRow);
    locator->addAnchor("连接与网络 › 系统代理排除","系统代理排除 主机 IP 本地地址 bypass",bypassRow);
    locator->addAnchor("维护与数据 › IP 与域名分类库","IP 与域名分类库 Geo 数据 快照 来源 geo",geoRow);
    locator->addAnchor("维护与数据 › 更新与版本","更新 版本 版本信息 应用更新 关于 检查更新 version about update",updateRow);
    locator->addAnchor("通用 › 登录启动","登录启动 开机 随 Windows 启动",autostartRow);
    locator->addAnchor("通用 › 关闭窗口时释放界面","关闭窗口时释放界面 轻量模式 托盘",lightweightRow);
    connect(locator,&SettingsSearch::anchorRequested,root,[this,directoryScroll](QWidget* anchor) {
        if (!anchor || settingsApplying_) return;
        if (route_.view!=ViewIds::Settings) navigate(Route{ViewIds::Settings});
        if (route_.view!=ViewIds::Settings) return;
        if (settingsDirectory_->isAncestorOf(anchor)) {
            if (settingsStack_->currentIndex()!=0) {
                if (settingsDirty()) { message_->setText("当前设置有未保存修改，请先应用或放弃后再定位其他设置"); return; }
                settingsTask_.clear(); settingsStack_->setCurrentIndex(0);
            }
            directoryScroll->ensureWidgetVisible(anchor,8,12);
            return;
        }
        if (!settingsPage_->isAncestorOf(anchor)) return;
        const auto name=anchor->property("settingSearchName").toString();
        const auto backupTab=SettingsCatalog::isSearchOnly(name)
            ? std::find_if(SettingsCatalog::searchOnlyRows().cbegin(),SettingsCatalog::searchOnlyRows().cend(),
                           [&name](const SettingsCatalog::SearchOnlyRow& row) { return row.name==name; })->backupTab
            : QString();
        const auto task=settingsTaskForField(name);
        if (task.isEmpty() && backupTab.isEmpty()) return;
        if (!settingsTask_.isEmpty() && settingsTask_!=task && settingsDirty()) { message_->setText("当前设置有未保存修改，请先应用或放弃后再定位其他设置"); return; }
        if (!backupTab.isEmpty()) { openBackupTask(backupTab); return; }
        if (settingsTask_!=task || settingsStack_->currentIndex()!=1) openSettingsTask(task);
        if (settingsTask_!=task || !anchor->isVisible()) return;
        settingsScroll_->ensureWidgetVisible(anchor,8,12);
    });
    settingsStack_->setCurrentIndex(0);
    rootLayout->addWidget(settingsStack_,1);
    return root;
}
void MainWindow::openBackupTask(const QString& task) {
    auto* workspace=taskWorkspaceFor("backup");
    const QList<TaskWorkspace::Task> tasks{
        {"backup:create","创建备份",[this] { showTool("backup","create",[this] { return new BackupDialog(controller_,false,this); }); }},
        {"backup:restore","恢复备份",[this] { showTool("backup","restore",[this] { return new BackupDialog(controller_,true,this); }); }},
        {"backup:plan","自动备份",[this] { showTool("local-backup",{},[this] { return new LocalBackupDialog(controller_,this); }); }},
        {"backup:webdav","WebDAV",[this] { showTool("remote-backup",{},[this] { return new RemoteBackupDialog(controller_,this); }); }}
    };
    if (workspace->configure("settings","备份与恢复",tasks,[this] { returnFromWorkspace(); })) workspace->select("backup:"+task);
}
void MainWindow::openSettingsTask(const QString& task) {
    if (!settingsStack_) return;
    if (task=="backup") { openBackupTask("create"); return; }
    if (!settingsTask_.isEmpty()&&settingsTask_!=task&&settingsDirty()) {
        if (QMessageBox::question(this,"未保存的修改","放弃尚未应用的网络设置，进入其他设置？",QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes) return;
        resetSettingsDraft();
    }
    // P2.3：更新与版本是合并后的单一任务。它不与编辑面共用行过滤，
    // 因此单独成页并懒创建；目录里的三个编辑卡片数量与分类深链保持不变。
    if (task=="update") {
        auto* updatePage=settingsStack_->findChild<QWidget*>("settingsUpdatePage");
        if (!updatePage) {
            updatePage=new QWidget(settingsStack_); updatePage->setObjectName("settingsUpdatePage");
            auto* outer=new QVBoxLayout(updatePage); outer->setContentsMargins(0,0,0,0); outer->setSpacing(8);
            auto* card=new QFrame; card->setObjectName("settingsGroup"); card->setProperty("settingsGroup","update"); card->setAccessibleName("更新与版本");
            auto* cardLayout=new QVBoxLayout(card); cardLayout->setContentsMargins(UiTheme::Spacing3,UiTheme::Spacing3,UiTheme::Spacing3,UiTheme::Spacing3); cardLayout->setSpacing(UiTheme::Spacing2);
            auto* heading=new QLabel("更新与版本"); heading->setObjectName("sectionTitle"); cardLayout->addWidget(heading);
            auto* rows=new QVBoxLayout; rows->setContentsMargins(0,0,0,0); rows->setSpacing(0); cardLayout->addLayout(rows);
            auto* aboutBlock=new QWidget(card);
            // 合并后的只读“关于”内容块。状态矩阵沿用 aboutTask 选择器定位它，版本与许可只读。
            aboutBlock->setObjectName("aboutTask");
            auto* aboutLayout=new QVBoxLayout(aboutBlock); aboutLayout->setContentsMargins(0,0,0,0); aboutLayout->setSpacing(UiTheme::Spacing2);
            aboutLayout->addWidget(makeBrandSignature(aboutBlock,40,"aboutBrand"));
            auto* aboutVersion=new QLabel(QStringLiteral("版本 " MLASH_VERSION " · Qt " QT_VERSION_STR "\nGPL-3.0-or-later · 代理与隧道客户端；第三方许可见发行包 licenses/README.md"),aboutBlock);
            aboutVersion->setObjectName("aboutVersion"); aboutVersion->setProperty("secondary",true); aboutVersion->setTextFormat(Qt::PlainText);
            aboutVersion->setWordWrap(true); aboutVersion->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred); aboutVersion->setAccessibleName("应用版本与许可");
            aboutLayout->addWidget(aboutVersion);
            settingRow(rows,"版本信息","应用版本、运行环境与许可（只读）",aboutBlock,true,{},UiIcons::Glyph::Info);
            auto* updatePanel=new AppUpdateDialog(controller_,this);
            // 更新面板并入设置任务，不再作为独立工具窗打开，也不再重复版本行。
            updatePanel->setWindowFlags(Qt::Widget);
            settingRow(rows,"应用更新","检查、下载并验证候选包；当前运行版本不会被替换",updatePanel,true,{},UiIcons::Glyph::Refresh);
            for (auto* item:card->findChildren<QWidget*>("settingRow")) item->setProperty("settingsEntry","task");
            if (auto* last=rows->itemAt(rows->count()-1)->widget()) last->setProperty("last",true);
            auto* canvas=new QWidget; canvas->setObjectName("settingsUpdateCanvas"); auto* centering=new QHBoxLayout(canvas); centering->setContentsMargins(0,0,0,0); centering->addWidget(card,1,Qt::AlignTop);
            auto* scroll=new QScrollArea; scroll->setObjectName("settingsUpdateScroll"); scroll->setWidgetResizable(true); scroll->setFrameShape(QFrame::NoFrame); scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff); scroll->setWidget(canvas);
            outer->addWidget(scroll,1);
            settingsStack_->addWidget(updatePage);
        }
        settingsTask_=task; settingsTaskTitle_->setText("更新与版本"); settingsStack_->setCurrentWidget(updatePage); updateActions();
        return;
    }
    const auto* spec=findSettingsTask(task);
    if (!spec) return;
    for (auto* card:settingsSections_) {
        int count=0;
        for (auto* item:card->findChildren<QWidget*>("settingRow")) {
            const auto name=item->property("settingSearchName").toString(); const bool show=spec->fields.contains(name);
            item->setVisible(show); if (show) ++count;
        }
        card->setVisible(count>0);
        if (auto* title=card->findChild<QLabel*>("sectionTitle")) title->hide();
    }
    settingsTask_=task;
    settingsTaskTitle_->setText(spec->title); settingsStack_->setCurrentIndex(1); settingsScroll_->verticalScrollBar()->setValue(0); updateActions();
}
void MainWindow::returnToSettingsDirectory() {
    if (settingsApplying_) return;
    if (settingsDirty()) {
        if (QMessageBox::question(this,"未保存的修改","放弃尚未应用的网络设置并返回？",QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes) return;
        resetSettingsDraft();
    }
    settingsTask_.clear(); settingsStack_->setCurrentIndex(0); route_.category=-1; updateWindowTitle();
}

}