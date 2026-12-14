#include "TaskFooter.h"
// CONTRACT owner=ui layer=ui
// invariant: one settings draft and root scroll; explicit section anchors survive asynchronous layout only until user moves
// forbidden: copying editor transactions, forcing a stale navigation anchor after manual scrolling
// lifecycle: parent-owned range callback; queued positioning checks current route and last anchored position
// tests: flat_workspace_tests, navigation_contract_tests, settings_inline_ui
// spec: docs/design/settings-information-architecture.md
#include "app/AppController.h"
#include "TaskDialog.h"
#include "RuntimeSettingsDialog.h"
#include "SettingsTaskWindow.h"
#include "SettingsWindow.h"
#include "TaskWorkspace.h"
#include "SettingsGroup.h"
#include "SettingsIcon.h"
#include "ReadingFrame.h"
#include "SettingsDnsSection.h"
#include "SettingsUpdateSection.h"
#include "SettingsBackupSection.h"
#include "InlineTaskSection.h"
#include "SettingsDisclosure.h"
#include "DnsDialog.h"
#include "MainWindow.h"
#include "MainWindowSettings.h"
#include "LanguagePreferenceRow.h"
#include "common/TranslationScope.h"
#include <QCoreApplication>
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
QList<SectionSpec> sections() {
    const QList<SectionSpec> value{
        SectionSpec{QStringLiteral("startup"),QCoreApplication::translate("Settings","Startup and tray"),QStringList{QCoreApplication::translate("Settings","Start at login"),QCoreApplication::translate("Settings","Start minimized"),QCoreApplication::translate("Settings","Restore proxy on startup"),QCoreApplication::translate("Settings","Startup page"),QCoreApplication::translate("Settings","Tray click")}},
        SectionSpec{QStringLiteral("network"),QCoreApplication::translate("Settings","Local proxy"),QStringList{QCoreApplication::translate("Settings","Node latency test URL"),QCoreApplication::translate("Settings","Local proxy address"),QCoreApplication::translate("Settings","Proxy environment variables")}},
        SectionSpec{QStringLiteral("engine"),QCoreApplication::translate("Settings","Core and data"),QStringList{}},
        SectionSpec{QStringLiteral("tools"),QCoreApplication::translate("Settings","Diagnostics and files"),QStringList{}},
        SectionSpec{QStringLiteral("appearance"),QCoreApplication::translate("Settings","Appearance and window"),QStringList{QCoreApplication::translate("Settings","Language"),QCoreApplication::translate("Settings","Appearance"),QCoreApplication::translate("Settings","Text size"),QCoreApplication::translate("Settings","Interface density"),QCoreApplication::translate("Settings","Release UI when closed")}},
    };
    return value;
}
}
void MainWindow::selectSettingsCategory(int index) {
    // K8：设置页只有一个滚动面，分类不再是页签，只用来把视野滚到对应分组。
    if (index < 0 || index >= settingsSections_.size() || !settingsScroll_) return;
    revealSettingsTask(QStringList{"startup","network","engine"}.value(index));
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

void MainWindow::syncSettingsControls() {
    if (!settingsFrame_) return;
    const auto& s = controller_->settings();
    // Programmatic sync must not look like a user edit and resubmit settings.
    settingsSyncing_ = true;
    const auto toggle = [](QCheckBox* box,bool actual) { box->setChecked(actual); };
    toggle(autoStart_,s.autoStart); toggle(silentStart_,s.silentStart); toggle(startCore_,s.startCore); toggle(restoreProxy_,s.restoreProxy); toggle(lightweight_,s.lightweight);
    if (!testUrl_->isModified()) testUrl_->setText(s.testUrl);
    startupPage_->setCurrentIndex(startupPage_->findData(s.startupPage));
    trayClick_->setCurrentIndex(trayClick_->findData(s.trayClick));
    appearance_->setCurrentIndex(appearance_->findData(s.appearance));
    textScale_->setCurrentIndex(textScale_->findData(s.textScale));
    density_->setCurrentIndex(density_->findData(s.uiDensity));
    settingsSyncing_ = false;
}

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
            if (next.startupPage == 0) startup = workspaceRoute(WorkspaceArea::Proxy,WorkspacePage::Run);
            
            if (const auto key=routeKey(startup); !key.isEmpty()) next.startupRoute=key;
        } next.trayClick=trayClick_->currentData().toString();
    next.appearance=appearance_->currentData().toString(); next.textScale=textScale_->currentData().toInt(); next.uiDensity=density_->currentData().toInt();
    const bool unchanged=next.autoStart==current.autoStart&&next.silentStart==current.silentStart&&next.startCore==current.startCore&&next.restoreProxy==current.restoreProxy&&next.lightweight==current.lightweight&&next.startupPage==current.startupPage&&next.trayClick==current.trayClick&&next.appearance==current.appearance&&next.textScale==current.textScale&&next.uiDensity==current.uiDensity&&next.windowChrome==current.windowChrome&&next.testUrl==current.testUrl;
    if (unchanged) return;
    controller_->updateSettings(next);
}

QWidget* MainWindow::settingsPage() {
    // 常用设置直接平铺，复杂维护任务复用同一设置草稿。
    auto* page=new QWidget;auto* language=new TranslationScope(page);page->setObjectName("settingsDirectory");page->setAttribute(Qt::WA_StyledBackground,true);settingsDirectory_=page;
    auto* directory=new QVBoxLayout(page);
    directory->setContentsMargins(0,0,0,0);
    const auto applyDirectorySpacing=[directory] { directory->setSpacing(UiTheme::densitySpacing().sections); };
    connect(UiTheme::notifier(),&UiTheme::AppearanceNotifier::changed,page,applyDirectorySpacing);
    applyDirectorySpacing();
    // group() 建一张卡片并把「行容器」交回调用方。
    const auto editorGroup=[page](const SettingsCatalog::SectionSpec& spec, const QString& name, QVBoxLayout*& rows) {
        const auto& title=spec.title;
        auto* card = new SettingsGroup(title,page); card->setObjectName("settingsGroup"); card->setProperty("settingsGroup",name);card->setProperty("settingSection",title); card->setAccessibleName(title);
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
    appearance_=new CompactComboBox(page); appearance_->hide(); appearance_->setObjectName("appearancePreference"); appearance_->addItem(QCoreApplication::translate("Settings","Follow system"),"system"); appearance_->addItem(QCoreApplication::translate("Settings","Light"),"light"); appearance_->addItem(QCoreApplication::translate("Settings","Dark"),"dark"); appearance_->setMinimumWidth(UiTheme::SettingFieldWidth);
    density_=new CompactComboBox(page);
    density_->hide();
    density_->setObjectName("uiDensityPreference");
    const auto densityLabels=[] {
        return QStringList{QCoreApplication::translate("Settings","Compact"),
                           QCoreApplication::translate("Settings","Standard"),
                           QCoreApplication::translate("Settings","Spacious")};
    };
    const auto initialDensityLabels=densityLabels();
    for (int i=0;i<initialDensityLabels.size();++i) density_->addItem(initialDensityLabels.at(i),i-1);
    density_->setCurrentIndex(density_->findData(controller_->settings().uiDensity));
    textScale_=new CompactComboBox(page); textScale_->hide(); textScale_->setObjectName("textScalePreference"); for (const int percent:{90,100,110,120}) textScale_->addItem(QString::number(percent)+"%",percent); textScale_->setMinimumWidth(UiTheme::SettingFieldWidth);
    autoStart_ = new ProxySwitch; autoStart_->setObjectName("autoStart"); silentStart_=new ProxySwitch; silentStart_->setObjectName("silentStart"); startCore_=new ProxySwitch; startCore_->setObjectName("startCore"); restoreProxy_=new ProxySwitch; restoreProxy_->setObjectName("restoreProxy"); lightweight_=new ProxySwitch; lightweight_->setObjectName("lightweightMode");
    for (auto* toggle:{autoStart_,silentStart_,startCore_,restoreProxy_,lightweight_}) toggle->setMinimumWidth(ProxySwitch::TrackWidth + UiTheme::Spacing2);
    settingRow(generalRows,QCoreApplication::translate("Settings","Start minimized"),QCoreApplication::translate("Settings","Open in the tray when a profile is available"),silentStart_,false,{},UiIcons::Glyph::Home);
    startCore_->setParent(page); startCore_->hide(); // 进程生命周期由Controller拥有，不作为常规偏好展示。
    restoreProxy_->setProperty("settingsExplain",true);
    settingRow(generalRows,QCoreApplication::translate("Settings","Restore proxy on startup"),QCoreApplication::translate("Settings","Restore the previous switch state without replacing another application's proxy"),restoreProxy_,false,{},UiIcons::Glyph::Refresh);
    lightweight_->setToolTip(QCoreApplication::translate("Settings","Recreate the UI when opened from the tray; confirm before discarding unsaved changes"));
    startupPage_=new CompactComboBox; startupPage_->setObjectName("startupPage"); for (const auto& pair:QList<QPair<QString,int>>{{QCoreApplication::translate("Navigation","Home"),0},{QCoreApplication::translate("Settings","Profiles"),1},{QCoreApplication::translate("Settings","Website tests"),7},{QCoreApplication::translate("Settings","Rules"),3},{QCoreApplication::translate("Settings","Connections"),4},{QCoreApplication::translate("Settings","Logs"),5},{QCoreApplication::translate("Settings","Settings"),6}}) startupPage_->addItem(pair.first,pair.second); startupPage_->setMinimumWidth(UiTheme::SettingFieldWidth); settingRow(generalRows,QCoreApplication::translate("Settings","Startup page"),QCoreApplication::translate("Settings","Page shown when opening the main window"),startupPage_,false,{},UiIcons::Glyph::Home);
    trayClick_=new CompactComboBox; trayClick_->setObjectName("trayClick"); trayClick_->addItem(QCoreApplication::translate("Settings","Show window"),"show"); trayClick_->addItem(QCoreApplication::translate("Settings","Open nodes"),"proxy-page"); trayClick_->addItem(QCoreApplication::translate("Settings","Toggle proxy"),"toggle-proxy"); trayClick_->setMinimumWidth(UiTheme::SettingFieldWidth); trayClick_->setToolTip(QCoreApplication::translate("Settings","Switching will not replace another application's proxy without confirmation")); settingRow(generalRows,QCoreApplication::translate("Settings","Tray click"),QCoreApplication::translate("Settings","Double-click always shows the main window"),trayClick_,false,{},UiIcons::Glyph::List);
    auto* protocol=new InlineTaskSection(QCoreApplication::translate("Settings","Link association"),"protocol",[this]{return new ProtocolSettingsDialog(controller_,this,true);},false,generalCard);
    generalRows->addWidget(protocol);
    auto* locationHint=new QLabel; locationHint->setObjectName("startupLocationHint"); locationHint->setWordWrap(true); locationHint->setProperty("secondary",true);
    auto* startupHelp = WindowParts::button(QCoreApplication::translate("Settings","Open startup apps")); startupHelp->setObjectName("openWindowsStartup"); connect(startupHelp,&QPushButton::clicked,this,[] { QDesktopServices::openUrl(QUrl("ms-settings:startupapps")); });
    const auto observeLocation=[this,locationHint,startupHelp] { const auto& state=controller_->state(); locationHint->setText(state.autoStartConflict?QCoreApplication::translate("Settings","Startup points to another folder. Disable the old startup entry before enabling this copy."):""); locationHint->setVisible(state.autoStartConflict); startupHelp->setVisible(state.autoStartConflict); startupHelp->setToolTip(QCoreApplication::applicationDirPath()); }; connect(controller_,&AppController::stateChanged,locationHint,observeLocation); observeLocation();

    // —— 网络：TUN、系统代理排除、本地端口、连通测试地址 ——
    // TUN直接平铺，系统代理排除在本地代理分区原区展开。
    auto* runtimeRow=PrototypeUi::row(networkRows,"settingsRuntimeRow",QCoreApplication::translate("Settings","Proxy runtime settings"),UiIcons::Glyph::Route);
    connect(runtimeRow,&QPushButton::clicked,this,[this]{openSettingsEditor(settingsEditorOwner(),"runtime-settings",QCoreApplication::translate("Settings","Proxy runtime settings"),[this]{return new RuntimeSettingsDialog(controller_,this);});});
    const auto runtimeValue=[this,runtimeRow]{runtimeRow->setValue(QCoreApplication::translate("Settings","Port %1").arg(controller_->settings().mixedPort));runtimeRow->setToolTip(QCoreApplication::translate("Settings","Port, core file, logging, IPv6 and unified delay"));};
    connect(controller_,&AppController::stateChanged,runtimeRow,runtimeValue);runtimeValue();
    testUrl_=new QLineEdit;testUrl_->setObjectName("connectivityTestUrl");testUrl_->setToolTip(QCoreApplication::translate("Settings","Save the test URL when editing finishes"));settingRow(networkRows,QCoreApplication::translate("Settings","Node latency test URL"),{},testUrl_,true,{},UiIcons::Glyph::Gauge);
    connect(testUrl_,&QLineEdit::editingFinished,this,[this]{if(settingsSyncing_||testUrl_->text().trimmed()==controller_->settings().testUrl)return;auto next=controller_->settings();next.testUrl=testUrl_->text().trimmed();testUrl_->setModified(true);controller_->updateSettings(next);});
    auto* coreUpdate=PrototypeUi::row(coreRows,"manageCoreUpdate",QCoreApplication::translate("Settings","Core version"),UiIcons::Glyph::Refresh);
    coreUpdate->setProperty("settingSearchName",QCoreApplication::translate("Settings","Core version"));
    const auto coreValue=[this,coreUpdate]{const auto& state=controller_->state();coreUpdate->setValue(state.ready&&!state.coreVersion.isEmpty()?state.coreVersion:QCoreApplication::translate("Settings","Not running"));coreUpdate->setToolTip(QCoreApplication::translate("Settings","View, import and switch core versions"));};
    connect(controller_,&AppController::stateChanged,coreUpdate,coreValue);coreValue();
    connect(coreUpdate,&QPushButton::clicked,this,[this]{openSettingsEditor(settingsEditorOwner(),"core-update",QCoreApplication::translate("Settings","Core manager"),[this]{return new CoreUpdateDialog(controller_,this);});});
    auto* address = WindowParts::button(QCoreApplication::translate("Settings","Copy address")); settingRow(networkRows,QCoreApplication::translate("Settings","Local proxy address"),QCoreApplication::translate("Settings","Copy the active HTTP proxy address"),address,false,{},UiIcons::Glyph::Copy);
    auto* data=PrototypeUi::row(coreRows,"settingsDataDirectory",QCoreApplication::translate("Settings","Data folder"),UiIcons::Glyph::Folder,QCoreApplication::translate("Settings","Open"));data->setProperty("settingSearchName",QCoreApplication::translate("Settings","Data folder"));
    connect(address, &QPushButton::clicked, this, [this] { QApplication::clipboard()->setText(QString("http://127.0.0.1:%1").arg(controller_->settings().mixedPort)); });
    connect(data, &QPushButton::clicked, this, [this] { openDirectory(controller_->dataRoot()); });
    // Commands back the inline controls; there is no hidden menu to open or refresh.
    auto* toolsScope=new QObject(this); auto* environment=new QObject(toolsScope); auto* environmentRow=new QWidget; auto* environmentLayout=new QHBoxLayout(environmentRow); environmentLayout->setContentsMargins(0,0,0,0); auto* format=new CompactComboBox; format->addItems({"PowerShell","CMD","sh"}); environmentLayout->addWidget(format); auto* copyEnvironment=button(QCoreApplication::translate("Settings","Copy"),environmentLayout); environmentRow->setMinimumWidth(180); settingRow(networkRows,QCoreApplication::translate("Settings","Proxy environment variables"),QCoreApplication::translate("Settings","Copy only; do not execute"),environmentRow,false,{},UiIcons::Glyph::Copy); connect(copyEnvironment,&QPushButton::clicked,this,[this,format] { findChild<QAction*>("copyProxyEnvironment"+format->currentText())->trigger(); });
    for (const auto& format:QStringList{"PowerShell","CMD","sh"}) { auto* action=new QAction(format,environment); action->setObjectName("copyProxyEnvironment"+format); connect(action,&QAction::triggered,this,[this,format] { const auto http=QString("http://127.0.0.1:%1").arg(controller_->settings().mixedPort), socks=QString("socks5://127.0.0.1:%1").arg(controller_->settings().mixedPort); QStringList lines; for (const auto& pair:QList<QPair<QString,QString>>{{"HTTP_PROXY",http},{"HTTPS_PROXY",http},{"ALL_PROXY",socks},{"NO_PROXY","localhost,127.0.0.1,::1"}}) lines.append(format=="PowerShell"?QString("$env:%1=\"%2\"").arg(pair.first,pair.second):format=="CMD"?QString("set \"%1=%2\"").arg(pair.first,pair.second):QString("export %1='%2'").arg(pair.first,pair.second)); QApplication::clipboard()->setText(lines.join('\n')); }); }
    auto* geo=new QAction(QCoreApplication::translate("Settings","Geo data…"),toolsScope); geo->setObjectName("importGeoData"); geo->setToolTip(QCoreApplication::translate("Settings","Manage default snapshots and runtime files; download or import when needed")); connect(geo,&QAction::triggered,this,[this] {
        if (settingsWindowOpen())
            openSettingsEditor(settingsEditorOwner(),"geo",QCoreApplication::translate("Settings","Geo data"),[this]{return new GeoDataDialog(controller_,this);});
        else showTool("geo", {}, [this] { return new GeoDataDialog(controller_,this); });
    });
    auto* preview=new QAction(QCoreApplication::translate("Settings","Active configuration (redacted)…"),toolsScope); preview->setObjectName("previewActiveConfig"); const auto refreshPreview=[this,preview] { preview->setEnabled(!controller_->settings().activeProfile.isEmpty()); }; connect(controller_,&AppController::stateChanged,preview,refreshPreview); refreshPreview();
    connect(preview,&QAction::triggered,this,[this] { const QPointer<MainWindow> window(this); const bool settingsTarget=settingsWindowOpen()&&settingsWindow_->isActiveWindow(); controller_->previewActiveConfig([window,settingsTarget](Result result,QString text) { if (!window || (settingsTarget?!window->settingsWindowOpen():!window->isVisible())) return; if (window->configPreview_) window->configPreview_->close(); auto* dialog=new TaskDialog(window); window->configPreview_=dialog; dialog->setObjectName("configPreview");dialog->setTaskWindowKind(TaskWindowKind::TextEditor); dialog->setWindowTitle(QCoreApplication::translate("Settings","Active configuration (redacted snapshot)")); dialog->setAttribute(Qt::WA_DeleteOnClose); auto* layout=new QVBoxLayout(dialog); WindowParts::dialogInsets(layout);  auto* content=new QPlainTextEdit(result.ok?text:result.error); content->setReadOnly(true); layout->addWidget(content); auto* buttons=new TaskFooter(QDialogButtonBox::Close); layout->addWidget(buttons); connect(buttons,&QDialogButtonBox::rejected,dialog,&QDialog::reject); if(settingsTarget) openSettingsEditor(window->settingsEditorOwner(),"active-config",dialog->windowTitle(),[dialog]{return dialog;}); else window->presentTask(dialog); }); });
    auto* coreDirectory=new QAction(QCoreApplication::translate("Settings","Core folder"),toolsScope); connect(coreDirectory,&QAction::triggered,this,[this] { openDirectory(QFileInfo(controller_->settings().corePath).absolutePath()); });
    for(const auto& pair:QList<QPair<QAction*,QString>>{{preview,QCoreApplication::translate("Settings","Active configuration")},{coreDirectory,QCoreApplication::translate("Settings","Core folder")}}){
        auto* control=PrototypeUi::row(coreRows,pair.first==coreDirectory?"settingsCoreDirectory":"settingsActiveConfig",pair.second,pair.first==preview?UiIcons::Glyph::Info:UiIcons::Glyph::Folder,pair.first==preview?QCoreApplication::translate("Settings","View"):QCoreApplication::translate("Settings","Open"));control->setProperty("settingSearchName",pair.second);
        connect(control,&QPushButton::clicked,pair.first,&QAction::trigger);connect(pair.first,&QAction::changed,control,[control,action=pair.first]{control->setEnabled(action->isEnabled());});control->setEnabled(pair.first->isEnabled());
    }
    auto* logDirectory=PrototypeUi::row(coreRows,"settingsLogDirectory",QCoreApplication::translate("Settings","Log folder"),UiIcons::Glyph::Folder,QCoreApplication::translate("Settings","Open"));logDirectory->setProperty("settingSearchName",QCoreApplication::translate("Settings","Log folder"));
    connect(logDirectory,&QPushButton::clicked,this,[this]{openDirectory(controller_->dataRoot()+"/logs");});

    // 搜索属于设置页本身，不是另一张“全部设置”编辑页。
    auto* locator=new SettingsSearch(page); locator->setObjectName("settingsLocator");
    const auto goToResult=[this](const Route& route) {
        if (settingsWindowOpen()) settingsWindow_->reject();
        navigate(route);
    };
    connect(locator,&SettingsSearch::pageRequested,this,[goToResult](int page){goToResult(fromLegacyPage(page));});
    connect(locator,&SettingsSearch::routeRequested,this,goToResult);
    settingsSections_={generalCard,networkCard,coreCard};
    // Preference rows commit immediately; only core-restart rows wait for the explicit action bar.
    const QList<QComboBox*> instantCombos{startupPage_,trayClick_,appearance_,textScale_,density_};
    for(auto* combo:instantCombos)combo->setSizeAdjustPolicy(QComboBox::AdjustToContents);
    for (auto* toggle:{autoStart_,silentStart_,startCore_,restoreProxy_,lightweight_}) connect(toggle,&QCheckBox::toggled,this,&MainWindow::commitInstantSettings);
    for (auto* combo:instantCombos) connect(combo,&QComboBox::currentIndexChanged,this,&MainWindow::commitInstantSettings);

    using namespace PrototypeUi; using G=UiIcons::Glyph;
    const auto directoryGroup=[](QVBoxLayout* page,const QString& title) {
        auto* card=new SettingsGroup(title); card->setObjectName("prototypeGroup"); card->setProperty("settingSection",title);
        auto* rows=new QVBoxLayout; rows->setContentsMargins(0,0,0,0); rows->setSpacing(0);
        card->body()->addLayout(rows); page->addWidget(card); return rows;
    };
    auto* appearanceRows=directoryGroup(directory,catalog.at(4).title);
    auto* languagePreference=LanguagePreferenceRow::create(appearanceRows,[this]{const auto& state=controller_->state();return LanguagePreferenceState{controller_->settings().language,!state.busy&&!state.readOnly&&!state.exiting};},[this](const QString& language){auto next=controller_->settings();next.language=language;controller_->updateSettings(next);});
    connect(controller_,&AppController::stateChanged,languagePreference,&LanguagePreferenceRow::refresh);
    const auto choice=[this](QVBoxLayout* rows,const QString& name,const QString& title,G glyph,QComboBox* combo) {
        auto* item=row(rows,name,title,glyph,combo->currentText());item->setProperty("settingsEntry","inline");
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
    auto* appearanceRow=choice(appearanceRows,"settingsAppearanceRow",QCoreApplication::translate("Settings","Appearance"),G::Moon,appearance_);
    auto* textSizeRow=choice(appearanceRows,"settingsTextSizeRow",QCoreApplication::translate("Settings","Text size"),G::Sliders,textScale_);
    auto* densityRow=choice(appearanceRows,"settingsDensityRow",QCoreApplication::translate("Settings","Interface density"),G::Layers,density_);
    const auto syncDensity=[this,densityRow] {
        const QSignalBlocker block(density_);
        density_->setCurrentIndex(density_->findData(controller_->settings().uiDensity));
        densityRow->setValue(density_->currentText());
        const auto& state=controller_->state();
        densityRow->setEnabled(!state.busy&&!state.exiting&&!state.readOnly);
    };
    connect(controller_,&AppController::stateChanged,densityRow,syncDensity);
    auto* hotkeyCard=new SettingsGroup;hotkeyCard->setAccessibleName(QCoreApplication::translate("Settings","Hotkeys"));hotkeyCard->setProperty("settingSection",QCoreApplication::translate("Settings","Hotkeys"));hotkeyCard->setObjectName("settingsHotkeysSection");ui::bindContainer(hotkeyCard,ContainerIds::SettingsHotkeys);
    auto* keys=PrototypeUi::row(hotkeyCard->body(),"settingsHotkeysRow",QCoreApplication::translate("Settings","Hotkeys"),G::Settings);
    connect(keys,&QPushButton::clicked,this,[this]{openSettingsEditor(settingsEditorOwner(),"hotkeys",QCoreApplication::translate("Settings","Hotkeys"),[this]{return new HotkeysDialog(controller_,this);});});
    const auto refreshKeys=[this,keys]{keys->setValue(QCoreApplication::translate("Settings","Items: %1").arg(controller_->activeHotkeys().size()));};
    connect(controller_,&AppController::stateChanged,keys,refreshKeys);refreshKeys();
    const auto toggleRow=[](QVBoxLayout* rows,const QString& title,G glyph,QCheckBox* toggle) {
        WindowParts::settingRow(rows,title,{},toggle,false,{},glyph);return rows->itemAt(rows->count()-1)->widget();
    };
    auto* lightweightRow=toggleRow(appearanceRows,QCoreApplication::translate("Settings","Release UI when closed"),G::Layers,lightweight_);
    lightweightRow->setProperty("last",true);textSizeRow->setProperty("lastRow",false);
    // 登录启动与其余启动开关同属一个分区，避免另建一张应用行为目录卡。
    auto* autostartRow=toggleRow(generalRows,QCoreApplication::translate("Settings","Start at login"),G::Rocket,autoStart_);
    generalRows->insertWidget(0,autostartRow);
    generalRows->addWidget(locationHint);generalRows->addWidget(startupHelp,0,Qt::AlignLeft);
    directory->addWidget(generalCard);directory->addWidget(hotkeyCard);
    directory->addWidget(networkCard);
    auto* bypassRow=PrototypeUi::row(networkRows,"settingsBypassSection",QCoreApplication::translate("Settings","System proxy exclusions"),G::Globe);
    connect(bypassRow,&QPushButton::clicked,this,[this]{openSettingsEditor(settingsEditorOwner(),"bypass",QCoreApplication::translate("Settings","System proxy exclusions"),[this]{return new ProxyBypassDialog(controller_,this);});});
    const auto refreshBypassSummary=[this,bypassRow]{bypassRow->setValue(QCoreApplication::translate("Settings","Items: %1").arg(controller_->settings().proxyBypass.split(';',Qt::SkipEmptyParts).size()));};
    connect(controller_,&AppController::stateChanged,bypassRow,refreshBypassSummary);refreshBypassSummary();
    auto* serviceSection=new SettingsGroup(QCoreApplication::translate("Settings","Network permission service"));serviceSection->setObjectName("settingsNetworkServiceSection");serviceSection->setProperty("settingsCard",true);ui::bindContainer(serviceSection,ContainerIds::SettingsNetworkService);
    auto* servicePanel=new PrivilegeServicePanel(controller_,PrivilegeServicePanel::Scope::Shared,serviceSection);serviceSection->body()->addWidget(servicePanel);
    auto* tunSection=new SettingsGroup;tunSection->setAccessibleName(QCoreApplication::translate("Settings","Proxy TUN"));tunSection->setProperty("settingSection",QCoreApplication::translate("Settings","Proxy TUN"));tunSection->setObjectName("settingsTunSection");auto* tunEditor=PrototypeUi::row(tunSection->body(),"settingsTunRow",QCoreApplication::translate("Settings","Proxy TUN"),G::Layers);
    ui::bindContainer(tunSection,ContainerIds::SettingsTun);directory->addWidget(tunSection);
    connect(tunEditor,&QPushButton::clicked,this,[this]{openSettingsEditor(settingsEditorOwner(),"tun",QCoreApplication::translate("Settings","Proxy TUN"),[this]{return new TunDialog(controller_,this);});});
    const auto syncTun=[this,tunEditor]{tunEditor->setValue(controller_->settings().tunEnabled?QCoreApplication::translate("Settings","Enabled"):QCoreApplication::translate("Settings","Disabled"));};connect(controller_,&AppController::stateChanged,tunEditor,syncTun);syncTun();
    auto* dnsSection=new SettingsDnsSection(controller_); ui::bindContainer(dnsSection,ContainerIds::SettingsDns);directory->addWidget(dnsSection);
    connect(dnsSection,&SettingsDnsSection::editRequested,this,[this](const QString& id) { if(settingsWindowOpen()||route_.view==ViewIds::Settings) showTool("dns",id,[this,id] { return new DnsDialog(controller_,id,this); }); });
    connect(dnsSection,&SettingsDnsSection::importRequested,this,&MainWindow::addUrl);
    directory->addWidget(serviceSection);servicePanel->inspect();
    auto* backupSection=new SettingsBackupSection(controller_);ui::bindContainer(backupSection,ContainerIds::SettingsBackup);
    directory->addWidget(backupSection);connect(backupSection,&SettingsBackupSection::taskRequested,this,&MainWindow::openBackupTask);
    auto* geoRow=row(coreRows,"settingsGeoRow",QCoreApplication::translate("Settings","Geo data"),G::Globe,QCoreApplication::translate("Settings","Files and sources"));
    geoRow->setValue(QCoreApplication::translate("Settings","Files and sources"));
    connect(geoRow,&QPushButton::clicked,geo,&QAction::trigger);
    connect(geo,&QAction::changed,geoRow,[geoRow,geo] { geoRow->setEnabled(geo->isEnabled()); }); geoRow->setEnabled(geo->isEnabled());
    directory->addWidget(coreCard);
    auto* filesCard=new SettingsGroup(catalog.at(3).title);filesCard->setObjectName("settingsFilesSection");filesCard->setProperty("settingSection",QCoreApplication::translate("Settings","Diagnostics and files"));ui::bindContainer(filesCard,ContainerIds::SettingsTools);
    directory->addWidget(filesCard);auto* fileRows=new QVBoxLayout;fileRows->setContentsMargins(0,0,0,0);fileRows->setSpacing(0);filesCard->body()->addLayout(fileRows);
    const auto moveRow=[coreRows](const QString& name,QVBoxLayout* target) {
        for(int i=0;i<coreRows->count();++i)if(auto* item=coreRows->itemAt(i)->widget();item&&item->objectName()==name){
            coreRows->removeWidget(item);target->addWidget(item);item->show();return item;
        }return static_cast<QWidget*>(nullptr);
    };
    for(const auto& name:QStringList{"settingsDataDirectory","settingsLogDirectory","settingsCoreDirectory","settingsActiveConfig"})moveRow(name,fileRows);
    auto* diagnostics=row(fileRows,"settingsDiagnosticsRow",QCoreApplication::translate("Settings","Diagnostics"),G::Gauge,{},QCoreApplication::translate("Settings","Exit IP, region and ASN (read-only)")); connect(diagnostics,&QPushButton::clicked,this,&MainWindow::showOutboundDiagnostics);
    auto* updateSection=new SettingsUpdateSection(controller_);ui::bindContainer(updateSection,ContainerIds::SettingsAbout);
    directory->insertWidget(directory->indexOf(filesCard),updateSection);
    // Navigation rows retain their section context; ordinary switches use the shared form renderer.
    const auto syncDirectoryContext=[this]{
    for (auto* action:settingsDirectory_->findChildren<QPushButton*>()) {
        if (!action->property("prototypeRow").toBool()) continue;
        auto* holder=action->parentWidget();
        const auto* group=SettingsGroup::owner(holder);
        const auto section=group?group->property("settingSection").toString():QString();
        const auto title=action->findChild<QLabel*>("directoryTitle")->text();
        action->setAccessibleName(section.isEmpty()||section==title?title:section+" › "+title);
        if (action->accessibleDescription().isEmpty()) action->setAccessibleDescription(section.isEmpty()||section==title?title:section+" › "+title);
        action->setProperty("settingsDirectorySection",section);
        action->setProperty("settingsDirectoryTitle",title);
    }
    for(auto* item:settingsDirectory_->findChildren<QWidget*>())if(!item->property("settingSearchName").toString().isEmpty()&&item->property("settingsEntry").toString().isEmpty())item->setProperty("settingsEntry","inline");
    };syncDirectoryContext();
    // Functional identity owns the tone: the same folder/refresh glyph is not a category.
    using Tone=UiIcons::BadgeTone;
    struct Category { const char* key;G glyph;Tone tone; };
    const Category categories[]{
        {"settingsAppearanceRow",G::Moon,Tone::Violet},{"settingsTextSizeRow",G::TextSize,Tone::Violet},
        {"lightweightMode",G::Window,Tone::Neutral},{"autoStart",G::Rocket,Tone::Neutral},
        {"silentStart",G::WindowHidden,Tone::Neutral},{"restoreProxy",G::Refresh,Tone::Neutral},
        {"startupPage",G::Home,Tone::Neutral},{"trayClick",G::Tray,Tone::Neutral},{"settingsHotkeysRow",G::Keyboard,Tone::Neutral},
        {"protocolAssociation",G::Link,Tone::Blue},{"settingsRuntimeRow",G::Route,Tone::Blue},
        {"connectivityTestUrl",G::Gauge,Tone::Blue},{"settingsBypassSection",G::Globe,Tone::Blue},
        {"settingsTunRow",G::Layers,Tone::Blue},{"settingsLocalBackupPlan",G::Archive,Tone::Teal},{"settingsRemoteBackupPlan",G::Cloud,Tone::Teal},
        {"manageCoreUpdate",G::Chip,Tone::Violet},{"settingsGeoRow",G::Globe,Tone::Blue},
        {"settingsDataDirectory",G::Folder,Tone::Neutral},{"settingsLogDirectory",G::Folder,Tone::Neutral},{"settingsCoreDirectory",G::Folder,Tone::Neutral},
        {"settingsActiveConfig",G::Info,Tone::Neutral},{"settingsDiagnosticsRow",G::Gauge,Tone::Blue}};
    for(auto* label:settingsDirectory_->findChildren<QLabel*>("settingIcon"))if(auto* icon=dynamic_cast<SettingsIcon*>(label)){
        icon->useDirectorySlot();auto* row=icon->parentWidget();
        const auto key=row->property("prototypeRow").toBool()?row->objectName():row->property("settingKey").toString();
        for(const auto& category:categories)if(key==QString::fromLatin1(category.key)){icon->setCategory(category.glyph,category.tone);break;}
    }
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
    auto* searchStrip=new QWidget; searchStrip->setObjectName("settingsSearchStrip"); auto* stripLayout=new QHBoxLayout(searchStrip); stripLayout->setSpacing(0);
    const auto applySearchSpacing=[stripLayout] { stripLayout->setContentsMargins(0,0,0,UiTheme::densitySpacing().rowGap); };
    applySearchSpacing();
    connect(UiTheme::notifier(),&UiTheme::AppearanceNotifier::changed,searchStrip,applySearchSpacing);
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
    connect(locator,&SettingsSearch::anchorRequested,root,[this,directoryScroll](QWidget* anchor) {
        if (!anchor) return;
        if (!settingsWindowOpen()&&route_.view!=ViewIds::Settings) return;
        if (settingsDirectory_->isAncestorOf(anchor)) {
            if (settingsWindowOpen()) settingsWindow_->selectSection(anchor);
            if(auto* section=qobject_cast<InlineTaskSection*>(anchor))section->revealEditor();
            for(auto* owner=anchor->parentWidget();owner;owner=owner->parentWidget())if(auto* disclosure=qobject_cast<SettingsDisclosure*>(owner))disclosure->setExpanded(true);
            directoryScroll->ensureWidgetVisible(anchor,8,12);
            return;
        }
    });
    rootLayout->addWidget(directoryScroll,1);
    // The one scroll/catalog instance stays intact; only its reading width is bounded.
    auto* frame=new ReadingFrame(root,design::ShadowrocketStyle::settingsContentMaximumWidth);frame->setObjectName("settingsReadingFrame");
    language->bind(page,[=,this]{
        const auto catalog=SettingsCatalog::sections();generalCard->setTitle(catalog.at(0).title);networkCard->setTitle(catalog.at(1).title);coreCard->setTitle(catalog.at(2).title);filesCard->setTitle(catalog.at(3).title);
        SettingsGroup::owner(appearanceRow)->setTitle(catalog.at(4).title);hotkeyCard->setTitle(QCoreApplication::translate("Settings","Hotkeys"));tunSection->setTitle(QCoreApplication::translate("Settings","Proxy TUN"));serviceSection->setTitle(QCoreApplication::translate("Settings","Network permission service"));
        // Labels may change; stable itemData and the selected value must never emit a settings command.
        {const QSignalBlocker block(appearance_);const QStringList labels{QCoreApplication::translate("Settings","Follow system"),QCoreApplication::translate("Settings","Light"),QCoreApplication::translate("Settings","Dark")};for(int i=0;i<labels.size();++i)appearance_->setItemText(i,labels[i]);}
        {const QSignalBlocker block(startupPage_);const QStringList labels{QCoreApplication::translate("Navigation","Home"),QCoreApplication::translate("Settings","Profiles"),QCoreApplication::translate("Settings","Website tests"),QCoreApplication::translate("Settings","Rules"),QCoreApplication::translate("Settings","Connections"),QCoreApplication::translate("Settings","Logs"),QCoreApplication::translate("Settings","Settings")};for(int i=0;i<labels.size();++i)startupPage_->setItemText(i,labels[i]);}
        {const QSignalBlocker block(trayClick_);const QStringList labels{QCoreApplication::translate("Settings","Show window"),QCoreApplication::translate("Settings","Open nodes"),QCoreApplication::translate("Settings","Toggle proxy")};for(int i=0;i<labels.size();++i)trayClick_->setItemText(i,labels[i]);}
        setSettingRowText(silentStart_,QCoreApplication::translate("Settings","Start minimized"),QCoreApplication::translate("Settings","Open in the tray when a profile is available"));
        setSettingRowText(restoreProxy_,QCoreApplication::translate("Settings","Restore proxy on startup"),QCoreApplication::translate("Settings","Restore the previous switch state without replacing another application's proxy"));
        setSettingRowText(lightweight_,QCoreApplication::translate("Settings","Release UI when closed"));setSettingRowText(autoStart_,QCoreApplication::translate("Settings","Start at login"));
        setSettingRowText(startupPage_,QCoreApplication::translate("Settings","Startup page"),QCoreApplication::translate("Settings","Page shown when opening the main window"));setSettingRowText(trayClick_,QCoreApplication::translate("Settings","Tray click"),QCoreApplication::translate("Settings","Double-click always shows the main window"));
        setSettingRowText(testUrl_,QCoreApplication::translate("Settings","Node latency test URL"));setSettingRowText(address,QCoreApplication::translate("Settings","Local proxy address"),QCoreApplication::translate("Settings","Copy the active HTTP proxy address"));setSettingRowText(environmentRow,QCoreApplication::translate("Settings","Proxy environment variables"),QCoreApplication::translate("Settings","Copy only; do not execute"));
        lightweight_->setToolTip(QCoreApplication::translate("Settings","Recreate the UI when opened from the tray; confirm before discarding unsaved changes"));trayClick_->setToolTip(QCoreApplication::translate("Settings","Switching will not replace another application's proxy without confirmation"));testUrl_->setToolTip(QCoreApplication::translate("Settings","Save the test URL when editing finishes"));
        appearanceRow->setTitle(QCoreApplication::translate("Settings","Appearance"));appearanceRow->setValue(appearance_->currentText());textSizeRow->setTitle(QCoreApplication::translate("Settings","Text size"));textSizeRow->setValue(textScale_->currentText());
        {const QSignalBlocker block(density_);const auto labels=densityLabels();for(int i=0;i<labels.size();++i)density_->setItemText(i,labels.at(i));}
        densityRow->setTitle(QCoreApplication::translate("Settings","Interface density"));
        densityRow->setValue(density_->currentText());
        runtimeRow->setTitle(QCoreApplication::translate("Settings","Proxy runtime settings"));keys->setTitle(QCoreApplication::translate("Settings","Hotkeys"));bypassRow->setTitle(QCoreApplication::translate("Settings","System proxy exclusions"));tunEditor->setTitle(QCoreApplication::translate("Settings","Proxy TUN"));
        coreUpdate->setTitle(QCoreApplication::translate("Settings","Core version"));coreUpdate->setProperty("settingSearchName",QCoreApplication::translate("Settings","Core version"));
        data->setTitle(QCoreApplication::translate("Settings","Data folder"));data->setProperty("settingSearchName",QCoreApplication::translate("Settings","Data folder"));data->setValue(QCoreApplication::translate("Settings","Open"));
        logDirectory->setTitle(QCoreApplication::translate("Settings","Log folder"));logDirectory->setProperty("settingSearchName",QCoreApplication::translate("Settings","Log folder"));logDirectory->setValue(QCoreApplication::translate("Settings","Open"));
        for(const auto& item:QList<QPair<QString,QString>>{{"settingsCoreDirectory",QCoreApplication::translate("Settings","Core folder")},{"settingsActiveConfig",QCoreApplication::translate("Settings","Active configuration")}}){auto* row=dynamic_cast<PrototypeUi::ActionRow*>(page->findChild<QPushButton*>(item.first));row->setTitle(item.second);row->setProperty("settingSearchName",item.second);row->setValue(item.first=="settingsActiveConfig"?QCoreApplication::translate("Settings","View"):QCoreApplication::translate("Settings","Open"));}
        geoRow->setTitle(QCoreApplication::translate("Settings","Geo data"));geoRow->setValue(QCoreApplication::translate("Settings","Files and sources"));diagnostics->setTitle(QCoreApplication::translate("Settings","Diagnostics"));diagnostics->setSubtitle(QCoreApplication::translate("Settings","Exit IP, region and ASN (read-only)"));
        address->setText(QCoreApplication::translate("Settings","Copy address"));copyEnvironment->setText(QCoreApplication::translate("Settings","Copy"));startupHelp->setText(QCoreApplication::translate("Settings","Open startup apps"));
        geo->setText(QCoreApplication::translate("Settings","Geo data…"));geo->setToolTip(QCoreApplication::translate("Settings","Manage default snapshots and runtime files; download or import when needed"));preview->setText(QCoreApplication::translate("Settings","Active configuration (redacted)…"));coreDirectory->setText(QCoreApplication::translate("Settings","Core folder"));
        runtimeValue();coreValue();refreshKeys();refreshBypassSummary();syncTun();observeLocation();
        // Recompute the directory prefixes synchronously after every title above;
        // the queued locator pass below still covers child scopes that refresh later.
        syncDirectoryContext();
    });
    const auto refreshSearch=[=,this]{
        locator->resetCatalog();
    locator->addAnchor(QCoreApplication::translate("Settings","Runtime settings"),QCoreApplication::translate("Settings","port log level IPv6 unified delay mihomo file custom core path"),runtimeRow);
    locator->addRoute(QCoreApplication::translate("Settings","Proxy profiles › Sources and updates"),QCoreApplication::translate("Settings","subscription URL provider source update usage"),1);
    locator->addRoute(QCoreApplication::translate("Settings","Proxy profiles › Upstream proxy chain"),QCoreApplication::translate("Settings","upstream dialer chain"),1);
    locator->addRoute(QCoreApplication::translate("Settings","Nodes › Nodes and policy groups"),QCoreApplication::translate("Settings","proxy node policy group"),workspaceRoute(WorkspaceArea::Proxy,WorkspacePage::Members));
    // K1：规则是独立视图（视图 ID 2）；这里的 2 过去被当成旧编号的「首页节点」。
    locator->addRoute(QCoreApplication::translate("Settings","Proxy profiles › Custom rules and rule sets"),QCoreApplication::translate("Settings","custom routing rules edit prepend append disable rule sets"),1);
    locator->addRoute(QCoreApplication::translate("Settings","Diagnostics › Active core rules (read-only)"),QCoreApplication::translate("Settings","active core rules runtime matching"),Route{ViewIds::Rules});
    // W3：数据页退役，搜索入口直接落到三个独立页（区域后缀由 Route 明示）。
    locator->addRoute(QCoreApplication::translate("Settings","Connections › Live connections and processes"),QCoreApplication::translate("Settings","connection process rule traffic"),Route{ViewIds::ProxyConnections,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Proxy});
    locator->addRoute(QCoreApplication::translate("Settings","Website tests › Response time"),QCoreApplication::translate("Settings","website latency target YouTube ChatGPT Google"),Route{ViewIds::ProxyTests,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Proxy});
    locator->addRoute(QCoreApplication::translate("Settings","Logs › Filtering and diagnostics"),QCoreApplication::translate("Settings","log error diagnostics redacted export"),Route{ViewIds::ProxyLogs,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Proxy});
    locator->addAnchor(QCoreApplication::translate("Settings","Appearance"),QCoreApplication::translate("Settings","appearance theme light dark follow system"),appearanceRow);
    locator->addAnchor(QCoreApplication::translate("Settings","Interface density"),QString(),densityRow);
    locator->addAnchor(QCoreApplication::translate("Settings","Text size"),QCoreApplication::translate("Settings","text font size scale 120%"),textSizeRow);
    locator->addAnchor(QCoreApplication::translate("Settings","Hotkeys"),QCoreApplication::translate("Settings","global hotkeys show window"),keys);
    locator->addAnchor(QCoreApplication::translate("Settings","Local snapshots"),QCoreApplication::translate("Settings","local backup automatic before change snapshot plan retention password"),backupSection->findChild<QWidget*>("settingsLocalBackupPlan"));
    locator->addAnchor(QCoreApplication::translate("Settings","WebDAV"),QCoreApplication::translate("Settings","WebDAV remote backup scheduled connection plan"),backupSection->findChild<QWidget*>("settingsRemoteBackupPlan"));
    locator->addAnchor(QCoreApplication::translate("Settings","Restore from file…"),QCoreApplication::translate("Settings","restore migration import backup file"),backupSection->findChild<QPushButton*>("restoreBackupFile"));
    locator->addAnchor(QCoreApplication::translate("Settings","Network permission service"),QCoreApplication::translate("Settings","proxy TUN WireGuard permission service install repair cleanup"),serviceSection);
    locator->addAnchor(QCoreApplication::translate("Settings","Proxy TUN"),QCoreApplication::translate("Settings","TUN adapter proxy takeover"),tunEditor);
    locator->addAnchor(QCoreApplication::translate("Settings","Proxy DNS"),QCoreApplication::translate("Settings","DNS override upstream name resolution"),dnsSection);
    locator->addAnchor(QCoreApplication::translate("Settings","System proxy exclusions"),QCoreApplication::translate("Settings","system proxy exclusions host IP local address bypass"),bypassRow);
    locator->addAnchor(QCoreApplication::translate("Settings","Geo data"),QCoreApplication::translate("Settings","IP domain database Geo data snapshot source"),geoRow);
    locator->addAnchor(QCoreApplication::translate("Settings","Updates and version"),QCoreApplication::translate("Settings","update version application about check updates"),updateSection);
    locator->addAnchor(QCoreApplication::translate("Settings","Start at login"),QCoreApplication::translate("Settings","login boot start with Windows"),autostartRow);
    locator->addAnchor(QCoreApplication::translate("Settings","Release UI when closed"),QCoreApplication::translate("Settings","release UI close lightweight tray"),lightweightRow);
    };refreshSearch();
    // Run after child scopes so section and search metadata see the final language.
    language->bind(locator,[locator,refreshSearch,syncDirectoryContext]{QMetaObject::invokeMethod(locator,[refreshSearch,syncDirectoryContext]{syncDirectoryContext();refreshSearch();},Qt::QueuedConnection);});
    return frame;
}
void MainWindow::openBackupTask(const QString& task) {
    if(task=="plan"||task=="webdav") {
        if(auto* section=findChild<QPushButton*>(task=="plan"?"settingsLocalBackupPlan":"settingsRemoteBackupPlan"))section->click();
        return;

    }
    if (settingsWindowOpen()) {
        const auto create=task=="local-history"?std::function<QDialog*()>([this]{return new LocalBackupDialog(controller_,this);}):
            task=="remote-history"?std::function<QDialog*()>([this]{return new RemoteBackupDialog(controller_,this);}):
            std::function<QDialog*()>([this,task]{return new BackupDialog(controller_,task=="restore",this);});
        const QString title=task=="local-history"?QCoreApplication::translate("Settings","Local snapshot history"):
            task=="remote-history"?QCoreApplication::translate("Settings","WebDAV history"):
            task=="restore"?QCoreApplication::translate("Settings","Restore backup"):QCoreApplication::translate("Settings","Create backup");
        openSettingsEditor(settingsEditorOwner(),"backup:"+task,title,create);
        return;
    }
    auto* workspace=taskWorkspaceFor("backup");
    const QList<TaskWorkspace::Task> tasks{
        {"backup:create",QCoreApplication::translate("Settings","Create backup"),[this] { showTool("backup","create",[this] { return new BackupDialog(controller_,false,this); }); }},
        {"backup:restore",QCoreApplication::translate("Settings","Restore backup"),[this] { showTool("backup","restore",[this] { return new BackupDialog(controller_,true,this); }); }},
        {"backup:local-history",QCoreApplication::translate("Settings","Local snapshot history"),[this] { showTool("local-backup",{},[this] { return new LocalBackupDialog(controller_,this); }); }},
        {"backup:remote-history",QCoreApplication::translate("Settings","WebDAV history"),[this] { showTool("remote-backup",{},[this] { return new RemoteBackupDialog(controller_,this); }); }}
    };
    if (workspace->configure("settings",QCoreApplication::translate("Settings","Backup and restore"),tasks,[this] { returnFromWorkspace(); })) workspace->select("backup:"+task);
}
bool MainWindow::settingsWindowOpen() const { return settingsWindow_&&settingsWindow_->isVisible(); }

QWidget* MainWindow::settingsEditorOwner() {
    return settingsWindowOpen()?static_cast<QWidget*>(settingsWindow_):this;
}

void MainWindow::openSettingsWindow() {
    ensureSettingsPage();
    if (!settingsWindow_) {
        using G=UiIcons::Glyph;
        const QList<SettingsWindow::Section> sections{
            {SettingsGroup::owner(findChild<QWidget*>("settingsAppearanceRow")),localized("Settings","Appearance"),G::Moon,true},
            {settingsSections_.at(0),localized("Settings","General"),G::Rocket,false,{findChild<QWidget*>("settingsHotkeysSection")}},
            {settingsSections_.at(1),localized("Settings","Network"),G::Globe,false,
                {findChild<QWidget*>("settingsTunSection"),findChild<QWidget*>("settingsDnsSection"),findChild<QWidget*>("settingsNetworkServiceSection")}},
            {findChild<QWidget*>("settingsBackupSection"),localized("Settings","Backup and restore"),G::Archive},
            {findChild<QWidget*>("settingsUpdateSection"),localized("Settings","About"),G::Refresh},
            {settingsSections_.at(2),localized("Settings","Advanced"),G::Chip,false,{findChild<QWidget*>("settingsFilesSection")}},
        };
        settingsWindow_=new SettingsWindow(this,sections);
        settingsWindow_->selectSection(sections.first().target);
        settingsWindow_->sectionSelected=[this](QWidget*) {
            if (auto* query=settingsWindow_->findChild<QLineEdit*>("settingsSearch")) query->clear();
            settingsScroll_->verticalScrollBar()->setValue(0);
        };
        connect(settingsWindow_,&QDialog::finished,this,[this] {
            if (pages_->indexOf(settingsSlot_)<0) return;
            // Replace the empty slot first so every other view retains its original stack index.
            pages_->insertWidget(ViewIds::Settings,settingsFrame_);
            pages_->removeWidget(settingsSlot_);
            settingsWindow_->restoreDirectory();
            if (isVisible()) {
                activateWindow();
                restoreFocusSource();
            }
        });
    }
    if (!settingsWindow_->isVisible()) {
        if (route_.view==ViewIds::Settings) navigate(workspaceRoute(WorkspaceArea::Proxy,WorkspacePage::Run));
        if (auto* focused=QApplication::focusWidget(); focused&&isAncestorOf(focused)) navigationFocusSource_=focused;
        pages_->insertWidget(ViewIds::Settings,settingsSlot_);
        pages_->removeWidget(settingsFrame_);
        settingsWindow_->mount(static_cast<ReadingFrame*>(settingsFrame_));
        settingsWindow_->show();
        settingsScroll_->verticalScrollBar()->setValue(0);
    }
    settingsNav_->setChecked(false);
    settingsWindow_->raise();
    settingsWindow_->activateWindow();
}

void MainWindow::openSettingsTask(const QString& task) {
    openSettingsWindow();
    if (!task.isEmpty()&&settingsWindowOpen())
        if (auto* query=settingsWindow_->findChild<QLineEdit*>("settingsSearch")) query->clear();
    revealSettingsTask(task);
}

void MainWindow::revealSettingsTask(const QString& task) {
    if (!settingsScroll_) return;
    const auto reveal=[this](QWidget* target) {
        if (!target) return;
        if (settingsWindowOpen()) settingsWindow_->selectSection(target);
        settingsScroll_->ensureWidgetVisible(target);
    };
    if (task=="backup") { openBackupTask("create"); return; }
    if (task=="service") {
        reveal(findChild<QWidget*>("settingsNetworkServiceSection"));
        return;
    }
    if(task=="tools") {
        reveal(findChild<QWidget*>("settingsFilesSection"));
        updateActions();return;
    }
    if (task=="startup" || task=="network" || task=="engine") {
        const int index=task=="startup"?0:task=="network"?1:2;
        if (settingsWindowOpen()) reveal(settingsSections_.at(index));
        else ensureSettingsGroupVisible(index);
        updateActions(); return;
    }
    if (task=="tun") {
        if (auto* row=findChild<QPushButton*>("settingsTunRow")) {
            reveal(row);
            row->setFocus(Qt::OtherFocusReason);
        }
        return;
    }
    if(task=="update") {
        reveal(findChild<QWidget*>("settingsUpdateSection"));
        updateActions();return;
    }
}

}
