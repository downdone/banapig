#include <QDialogButtonBox>
#include <QScrollArea>
#include <QScrollBar>
#include <atomic>
#include "ui/StatusSentence.h"
#include "UiTestHelpers.h"
#include "TestPorts.h"
#include "domain/Validation.h"
#include <QTcpServer>
#include "app/AppController.h"
#include "domain/ConfigBuilder.h"
#include "domain/RuleDraft.h"
#include "common/Translation.h"
#include "ui/RuleBuilderPanel.h"
#include <QComboBox>
#include "profile/ProfileStore.h"
#include "common/AtomicFile.h"
#include "ui/RuleOverlayDialog.h"
#include "ui/MainWindow.h"
#include "ui/UiTheme.h"
#include "ui/WidgetStyle.h"
#include <QtTest>
#include <QTemporaryDir>
#include <QJsonDocument>
#include <QTableWidget>
#include <QTabWidget>
#include <QPushButton>
#include <QLineEdit>
#include <QSplitter>
#include <QScopeGuard>
#include <QLabel>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QListView>
#include <QListWidget>
#include <QMenu>
#include <QAction>
#include <QToolButton>
#include <QStackedWidget>
#include <QDateTime>
#include "ui/Route.h"
#include "ui/SettingsSearch.h"
#include "ui/ProfileCardWidget.h"
#include "ui/ViewIds.h"
#include <yaml-cpp/yaml.h>
#include "platform/GlobalHotkeys.h"
#include "profile/WebDavClient.h"
#include "profile/SubscriptionDownloader.h"

using namespace banapig;
class RulesPlatform final : public PlatformServices {
public:
    int writes=0; bool failSeal=false;
    std::atomic<int> serviceReads{0},protocolReads{0};
    Result tunServiceInfo(bool=false) override {++serviceReads;return {true,{},{{"installed",true},{"running",true},{"core_matches",true},{"wireguard",true},{"version","test"}}};}
    Result readUrlProtocol(const QString&) override {++protocolReads;return {true,{},{{"enabled",false},{"conflict",false}}};}
    Result readProxy() override { return {true,{},{{"flags",1},{"server",""},{"bypass",""},{"pac",""}}}; }
    Result writeProxy(const QJsonObject&) override { ++writes; return Result::fail("proxy write prohibited"); }
    QJsonObject proxyTarget(int) const override { return {}; }
    bool proxyEnabled(const QJsonObject&) const override { return false; }
    Result autoStart(bool,const QString&) override { ++writes; return Result::fail("Run write prohibited"); }
    Result readAutoStart(const QString&) override { return {true,{},{{"enabled",false}}}; }
    Result seal(const QByteArray& bytes,QByteArray& out) override { if (failSeal) return Result::fail("injected save failure"); out="sealed:"+bytes.toBase64(); return {}; }
    Result open(const QByteArray& bytes,QByteArray& out) override { if (!bytes.startsWith("sealed:")) return Result::fail("bad index"); out=QByteArray::fromBase64(bytes.mid(7)); return {}; }
    Result secureDirectory(const QString& path) override { return QDir().mkpath(path)?Result{}:Result::fail("mkdir"); }
    Result attachChild(qint64) override { return {}; }
    Result ownsTcpPort(qint64,int) override { return {true,{},{{"owned",true}}}; }
};
// P2.1：规则页只保留内核实际规则只读视图；编辑统一到订阅卡右键 -> RuleOverlayDialog。
    struct ReadOnlySeed {
        std::shared_ptr<RulesPlatform> platform=std::make_shared<RulesPlatform>();
        std::unique_ptr<ProfileStore> store;
        Profile profile;
        bool ok=false;
        ReadOnlySeed(const QString& root,const QByteArray& yaml,const Settings& base,const QString& name,const QStringList& custom={},const QStringList& append={}) {
            store=std::make_unique<ProfileStore>(root,platform); if (!store->load().result.ok) return;
            Profile seed; seed.id=newId(); seed.sourceType="file"; seed.name=name;
            auto prepared=store->prepare(seed,yaml,base,19090,QString(64,'a')); if (!prepared.result.ok) return;
            seed=prepared.profile; seed.active=seed.candidate; seed.customRules=custom; seed.appendRules=append;
            auto settings=base; settings.activeProfile=seed.id;
            if (!store->save(settings,{seed}).ok) return;
            profile=seed; ok=true;
        }
    };
    static void writeKernelRules(AppController& controller) {
        auto& rows=const_cast<QJsonArray&>(controller.activeRules());
        rows=QJsonArray{QJsonObject{{"type","DomainSuffix"},{"payload","example.test"},{"proxy","DIRECT"}},
                        QJsonObject{{"type","Match"},{"payload",""},{"proxy","REJECT"}}};
        emit controller.rulesChanged();
    }

class RulesTests : public QObject {
    Q_OBJECT
    const QByteArray source="proxies: []\nproxy-groups: [{name: Test, type: select, proxies: [DIRECT, REJECT]}]\nrule-providers: {sites: {type: inline, behavior: domain, payload: [example.test]}}\nrules: [\"DOMAIN,source.test,DIRECT\", \"MATCH,Test\"]\n";
    Settings settings() const { static const int isolatedPort=isolatedListenerPort(); Settings settings; settings.mixedPort=isolatedPort; settings.startCore=false; settings.corePath=QString(BANAPIG_SOURCE_DIR)+"/cores/mihomo.exe"; return settings; }
private slots:
    void initTestCase() { QVERIFY(Translation::instance().setLanguage("zh_CN"));WidgetStyle::install(); UiTheme::install(); }
    void settingsLanguagePreservesDraftAndReindexesSearch() {
        const auto restore=qScopeGuard([]{Translation::instance().setLanguage("zh_CN");});
        QTemporaryDir data;auto platform=std::make_shared<RulesPlatform>();ProfileStore store(data.path(),platform);QVERIFY(store.load().result.ok);auto base=settings();base.language="zh_CN";QVERIFY(store.save(base,{}).ok);
        AppController controller(data.path(),true,nullptr,platform);QSignalSpy initialized(&controller,&AppController::initialized),finished(&controller,&AppController::operationFinished);
        controller.initialize(false);QTRY_COMPARE(initialized.size(),1);QVERIFY(Translation::instance().setLanguage("zh_CN"));MainWindow window(&controller);window.resize(1040,720);window.show();window.navigate(Route{ViewIds::Settings});
        auto* field=banapig::test::requireChild<QLineEdit>(&window,"connectivityTestUrl");auto* search=banapig::test::requireChild<QLineEdit>(&window,"settingsSearch");auto* startup=banapig::test::requireChild<QComboBox>(&window,"startupPage");
        auto* protocol=banapig::test::requireChild<QLabel>(&window,"urlProtocolStatus");auto* service=banapig::test::requireChild<QLabel>(&window,"tunServiceStatus");
        QTRY_COMPARE(protocol->text(),QString("未关联"));QTRY_COMPARE(service->text(),QString("网络权限服务已就绪"));
        const int reads=platform->serviceReads.load(),protocolReads=platform->protocolReads.load(),operations=finished.size();const auto selected=startup->currentData();
        field->setText("https://draft.example.test/generate_204");field->setModified(true);search->setText("language");
        QVERIFY(Translation::instance().setLanguage("en"));
        auto* results=banapig::test::requireChild<QListWidget>(&window,"settingsInlineResults");
        QTRY_VERIFY(results->count()>0&&results->item(0)->text().contains("Language"));
        QCOMPARE(search->text(),QString("language"));QCOMPARE(field->text(),QString("https://draft.example.test/generate_204"));QCOMPARE(startup->currentData(),selected);
        QTRY_COMPARE(startup->itemText(0),QString("Home"));QTRY_COMPARE(protocol->text(),QString("Not associated"));QTRY_COMPARE(service->text(),QString("Network permission service is ready"));
        emit controller.applicationUpdateAvailable("9.9.0");auto* status=banapig::test::requireChild<QLabel>(&window,"appUpdateStatus");QCOMPARE(status->text(),QString("Found v9.9.0"));
        search->clear();const auto out=qEnvironmentVariable("BANAPIG_UI_SCREENSHOTS");
        const auto screenshot=[&](const QString& tag){
            if(out.isEmpty())return;QDir().mkpath(out);auto* scroll=banapig::test::requireChild<QScrollArea>(&window,"settingsDirectoryScroll");
            scroll->verticalScrollBar()->setValue(0);QCoreApplication::processEvents();QVERIFY(window.grab().save(out+"/settings-"+tag+".png"));
            QCOMPARE(scroll->horizontalScrollBar()->maximum(),0);
            scroll->verticalScrollBar()->setValue(scroll->verticalScrollBar()->maximum());QCoreApplication::processEvents();QVERIFY(window.grab().save(out+"/settings-"+tag+"-bottom.png"));
            scroll->verticalScrollBar()->setValue(0);
        };
        screenshot("en");
        window.resize(840,600);UiTheme::setPreferences("dark",120);QCoreApplication::processEvents();screenshot("en-dark-narrow");
        UiTheme::setPreferences("light",100);window.resize(1040,720);
        QVERIFY(Translation::instance().setLanguage("zh_CN"));QTRY_COMPARE(status->text(),QString("发现 v9.9.0"));QTRY_COMPARE(startup->itemText(0),QString("首页"));
        QCOMPARE(field->text(),QString("https://draft.example.test/generate_204"));QCOMPARE(startup->currentData(),selected);QCOMPARE(finished.size(),operations);
        QCOMPARE(platform->serviceReads.load(),reads);QCOMPARE(platform->protocolReads.load(),protocolReads);QCOMPARE(platform->writes,0);
        screenshot("zh");
    }
    void languageMenuCommitsStableCodesAfterSuccessfulSave() {
        QTemporaryDir data;auto platform=std::make_shared<RulesPlatform>();ProfileStore store(data.path(),platform);QVERIFY(store.load().result.ok);auto base=settings();QVERIFY(store.save(base,{}).ok);
        AppController controller(data.path(),true,nullptr,platform);QSignalSpy initialized(&controller,&AppController::initialized),finished(&controller,&AppController::operationFinished);
        connect(&controller,&AppController::stateChanged,&controller,[&controller]{Translation::instance().setLanguage(controller.settings().language);});
        controller.initialize(false);QTRY_COMPARE(initialized.size(),1);MainWindow window(&controller);window.resize(1040,720);window.show();window.navigate(Route{ViewIds::Settings});
        auto* row=banapig::test::requireChild<QPushButton>(&window,"settingsLanguageRow");QVERIFY(row->isEnabled());
        const auto choose=[&](const QString& code){row->click();auto* menu=row->findChild<QMenu*>("languagePreferenceMenu");QVERIFY(menu);QAction* selected=nullptr;for(auto* action:menu->actions())if(action->data().toString()==code)selected=action;QVERIFY(selected);selected->trigger();menu->close();QCoreApplication::sendPostedEvents(nullptr,QEvent::DeferredDelete);};
        choose("en");QTRY_COMPARE(finished.size(),1);QVERIFY(finished.last()[0].toBool());QCOMPARE(controller.settings().language,QString("en"));QTRY_COMPARE(row->property("settingsDirectoryTitle").toString(),QString("Language"));
        QTRY_COMPARE(banapig::test::requireChild<QToolButton>(&window,"sidebarSettings")->text(),QString("Settings"));
        QCOMPARE(window.currentRoute().view,int(ViewIds::Settings));
        window.navigate(workspaceRoute(WorkspaceArea::Proxy,WorkspacePage::Run));
        QCOMPARE(banapig::test::requireChild<QToolButton>(&window,"proxyWorkspaceChoice")->text(),QString("Proxy"));
        QCOMPARE(banapig::test::requireChild<QToolButton>(&window,"workspaceRun")->text(),QString("Connections"));
        QCOMPARE(workspaceTitle(Route{ViewIds::Home,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Proxy}),QString("Proxy / Run"));
        const auto out=qEnvironmentVariable("BANAPIG_UI_SCREENSHOTS");if(!out.isEmpty())QVERIFY(window.grab().save(out+"/navigation-en.png"));
        window.navigate(Route{ViewIds::Settings});
        platform->failSeal=true;choose("zh_CN");QTRY_COMPARE(finished.size(),2);QVERIFY(!finished.last()[0].toBool());QCOMPARE(controller.settings().language,QString("en"));QCOMPARE(Translation::instance().language(),QString("en"));
        platform->failSeal=false;choose("zh_CN");QTRY_COMPARE(finished.size(),3);QVERIFY(finished.last()[0].toBool());QCOMPARE(store.load().settings.language,QString("zh_CN"));QTRY_COMPARE(row->property("settingsDirectoryTitle").toString(),QString("语言"));QCOMPARE(platform->writes,0);
    }
    void processMatchersUseLocalizedLabelsAndStablePayloads() {
        auto& languages=Translation::instance();QVERIFY(languages.setLanguage("zh_CN"));
        RuleBuilderPanel panel;panel.show();
        const QString expression=QStringLiteral("(?i)^chrome.*\\.exe$");
        for(const auto& code:QStringList{"PROCESS-NAME","PROCESS-NAME-WILDCARD","PROCESS-NAME-REGEX","PROCESS-PATH","PROCESS-PATH-WILDCARD","PROCESS-PATH-REGEX"}){
            QVERIFY(RuleDraft::types().contains(code));const int index=panel.type->findData(code);QVERIFY(index>=0);panel.type->setCurrentIndex(index);
            QVERIFY(panel.type->currentText().contains("进程"));
            const auto rule=RuleDraft::compose({panel.type->currentData().toString(),expression,"DIRECT",{}});
            QVERIFY(rule.startsWith(code+','));QVERIFY(RuleDraft::check({rule},{"DIRECT"},{},true).ok);
        }
        panel.type->setCurrentIndex(panel.type->findData("PROCESS-NAME-REGEX"));panel.value->setText(expression);
        const auto out=qEnvironmentVariable("BANAPIG_UI_SCREENSHOTS");if(!out.isEmpty()){QDir().mkpath(out);QVERIFY(panel.grab().save(out+"/rule-builder-zh.png"));}
        QVERIFY(languages.setLanguage("en"));QCoreApplication::processEvents();
        QCOMPARE(panel.type->currentData().toString(),QString("PROCESS-NAME-REGEX"));QCOMPARE(panel.value->text(),expression);
        QVERIFY(panel.type->currentText().contains("(regex)"));
        QDialogButtonBox standardButtons(QDialogButtonBox::Save|QDialogButtonBox::Cancel);
        QCOMPARE(standardButtons.button(QDialogButtonBox::Save)->text(),QString("Save"));
        QCOMPARE(standardButtons.button(QDialogButtonBox::Cancel)->text(),QString("Cancel"));
        StatusFacts facts;facts.proxy=ProxyState::Owned;facts.profileName="User profile";
        QCOMPARE(shortStatus(facts),QString("On"));QCOMPARE(statusSentence(facts).line2,facts.profileName);
        QCOMPARE(statusSentence(facts).accent,QString("secondary"));
        if(!out.isEmpty())QVERIFY(panel.grab().save(out+"/rule-builder-en.png"));
        QVERIFY(languages.setLanguage("zh_CN"));
    }
    void ruleEntryAndExistingRulesStayInOneWorkspace() {
        const auto restoreLanguage=qScopeGuard([]{Translation::instance().setLanguage("zh_CN");});
        QTemporaryDir data; auto platform=std::make_shared<RulesPlatform>(); ProfileStore store(data.path(),platform);
        QVERIFY(store.load().result.ok); Profile profile; profile.id=newId(); profile.sourceType="file"; profile.name="Rule workspace";
        const auto prepared=store.prepare(profile,source,settings(),19090,QString(64,'a'));
        QVERIFY(prepared.result.ok); profile=prepared.profile; QVERIFY(store.save(settings(),{profile}).ok);
        AppController controller(data.path(),true,nullptr,platform);
        QSignalSpy initialized(&controller,&AppController::initialized),finished(&controller,&AppController::operationFinished);
        controller.initialize(); QTRY_COMPARE(initialized.size(),1);
        QPointer<RuleOverlayDialog> dialog=new RuleOverlayDialog(&controller,profile.id); dialog->show();
        auto* split=dialog->findChild<QSplitter*>("ruleEditorSplit"); QVERIFY(split);
        QVERIFY(split->findChild<QWidget*>("ruleBuilder")); QVERIFY(split->findChild<QWidget*>("ruleResultsPanel"));
        auto* sourceTable=dialog->findChild<QTableWidget*>("sourceRulesTable"); QTRY_COMPARE(sourceTable->rowCount(),2);
        auto* value=dialog->findChild<QLineEdit*>("newRuleValue"); auto* search=dialog->findChild<QLineEdit*>("ruleSearch");
        auto* prepend=dialog->findChild<QTableWidget*>("prependRulesTable"); auto* append=dialog->findChild<QTableWidget*>("appendRulesTable");
        QVERIFY(value && search && prepend && append);
        auto* scope=dialog->findChild<QComboBox*>("ruleScope"); QVERIFY(scope); QCOMPARE(scope->count(),4);
        QVERIFY(!dialog->findChild<QTabWidget*>("ruleOverlayTabs"));
        const auto restore=qScopeGuard([]{UiTheme::setPreferences("system",100);});
        for (int scale:{100,120}) {
            UiTheme::setPreferences("light",scale);
            for (int width:{960,760}) {
                dialog->resize(width,560); QCoreApplication::processEvents();
                auto* builder=dialog->findChild<QWidget*>("ruleBuilder");
                auto* results=dialog->findChild<QWidget*>("ruleResultsPanel");
                QVERIFY(results->width()*2>=builder->width()*3);
                QVERIFY(results->x()-builder->geometry().right()<=UiTheme::Spacing3);
                auto* first=dialog->findChild<QPushButton*>("addPrependRule");
                auto* last=dialog->findChild<QPushButton*>("addAppendRule");
                QCOMPARE(first->height(),last->height());
                QCOMPARE(first->mapTo(dialog,QPoint()).y(),last->mapTo(dialog,QPoint()).y());
                QVERIFY(!first->geometry().intersects(last->geometry()));
                QCOMPARE(scope->height(),search->height());
                QVERIFY(prepend->viewport()->height()>=UiTheme::TableRow*6);
                for (auto* ancestor=prepend->parentWidget();ancestor;ancestor=ancestor->parentWidget()) QVERIFY(ancestor->objectName()!="taskScroll");
                const auto shots=qEnvironmentVariable("BANAPIG_UI_SCREENSHOTS");
                if(!shots.isEmpty()){QDir().mkpath(shots);dialog->grab().save(shots+QString("/d07-rules-%1-%2.png").arg(scale).arg(width));}
            }
        }
        value->setText("first.example"); dialog->findChild<QPushButton*>("addPrependRule")->click();
        QCOMPARE(prepend->rowCount(),1); QCOMPARE(prepend->item(0,1)->text(),QString("first.example"));
        value->setText("last.example"); dialog->findChild<QPushButton*>("addAppendRule")->click();
        QCOMPARE(append->rowCount(),1); QCOMPARE(append->item(0,1)->text(),QString("last.example"));
        search->setText("missing.example"); QVERIFY(append->isRowHidden(0));
        value->setText("draft.example");
        const int selectedScope=scope->currentIndex();
        QVERIFY(Translation::instance().setLanguage("en")); QCoreApplication::processEvents();
        QCOMPARE(scope->currentIndex(),selectedScope); QCOMPARE(scope->itemText(0),QString("Prepend rules"));
        QCOMPARE(value->text(),QString("draft.example")); QCOMPARE(search->text(),QString("missing.example"));
        QCOMPARE(prepend->item(0,1)->text(),QString("first.example")); QCOMPARE(append->item(0,1)->text(),QString("last.example"));
        QCOMPARE(prepend->horizontalHeaderItem(0)->text(),QString("Type"));
        QCOMPARE(dialog->findChild<QPushButton*>("saveRuleOverlay")->text(),QString("Save rules"));
        QVERIFY(Translation::instance().setLanguage("zh_CN")); QCoreApplication::processEvents();
        QCOMPARE(scope->itemText(0),QString::fromUtf8("前置规则"));
        value->clear();
        search->clear(); QVERIFY(!append->isRowHidden(0));
        QVERIFY(dialog->findChild<QPushButton*>("saveRuleOverlay")->isEnabled());
        dialog->reject(); QTRY_VERIFY(dialog.isNull()); QCOMPARE(finished.size(),0);
        QCOMPARE(store.load().profiles[0].customRules.size(),0);
        QCOMPARE(store.load().profiles[0].appendRules.size(),0);
        QCOMPARE(platform->writes,0);
    }
    void rulesPageIsReadOnlyAndPointsAtTheOverlay() {
        QTemporaryDir data; ReadOnlySeed seed(data.path(),source,settings(),"Readonly",
            {"DOMAIN-SUFFIX,old.example,DIRECT"},{"DOMAIN,tail.example,DIRECT"});
        QVERIFY(seed.ok);
        AppController controller(data.path(),true,nullptr,seed.platform);
        QSignalSpy initialized(&controller,&AppController::initialized); controller.initialize(); QTRY_COMPARE(initialized.size(),1);
        MainWindow window(&controller); window.resize(1000,700); window.show(); window.setPage(3); QCoreApplication::processEvents();
        QCOMPARE(window.currentRoute().view,int(ViewIds::Rules));
        QVERIFY(banapig::test::requireChild<QWidget>(&window,"rulesReadOnlySurface")->isVisible());
        auto* tabs=window.findChild<QTabWidget*>("rulesTabs"); QVERIFY(tabs);
        QCOMPARE(tabs->count(),2); QCOMPARE(tabs->tabText(1),QString("内核实际规则")); QCOMPARE(tabs->currentIndex(),1);
        QVERIFY(window.findChild<QTableView*>("activeRulesTable"));
        // 页内没有第二个编辑/提交面。
        QVERIFY(!window.findChild<QPushButton*>("saveCustomRules"));
        QVERIFY(!window.findChild<QPlainTextEdit*>("customRulesEditor"));
        QVERIFY(!window.findChild<QPushButton*>("addCustomRule"));
        QVERIFY(!window.findChild<QPushButton*>("advancedRules"));
        QVERIFY(!window.findChild<QPushButton*>("resetCustomRules"));
        QVERIFY(!window.findChild<QToolButton*>("ruleTextMode"));
        QVERIFY(!window.findChild<QLabel*>("rulesEditHint"));
        // 来源页签是只读镜像，不改订阅规则。
        tabs->setCurrentIndex(0); QCoreApplication::processEvents();
        auto* mirror=window.findChild<QTableWidget*>("customRulesList"); QVERIFY(mirror);
        QTRY_COMPARE(mirror->rowCount(),2);
        QCOMPARE(mirror->item(0,0)->text(),QString("前置")); QCOMPARE(mirror->item(0,1)->text(),RuleDraft::label("DOMAIN-SUFFIX"));
        QCOMPARE(mirror->item(0,2)->text(),QString("old.example"));
        QCOMPARE(mirror->item(1,0)->text(),QString("追加"));
        QCOMPARE(mirror->editTriggers(),QAbstractItemView::NoEditTriggers);
        QCOMPARE(controller.profiles()[0].customRules,QStringList{"DOMAIN-SUFFIX,old.example,DIRECT"});
        QCOMPARE(seed.platform->writes,0);
    }
    void profileCardRuleEntryIsTheOnlyOverlayEntry() {
        QTemporaryDir data; ReadOnlySeed seed(data.path(),source,settings(),"Card entry"); QVERIFY(seed.ok);
        AppController controller(data.path(),true,nullptr,seed.platform);
        QSignalSpy initialized(&controller,&AppController::initialized); controller.initialize(); QTRY_COMPARE(initialized.size(),1);
        MainWindow window(&controller); window.resize(1000,700); window.show();
        window.navigate(Route{ViewIds::ProxyProfiles,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Proxy}); QCoreApplication::processEvents();
        auto* list=window.findChild<QListView*>("proxyProfileList"); QVERIFY(list); QTRY_COMPARE(list->model()->rowCount(),1);
        auto* card=qobject_cast<ProfileCardWidget*>(list->indexWidget(list->model()->index(0,0))); QVERIFY(card);
        QTest::mouseClick(card->button(ProfileCardWidget::Action::Menu),Qt::LeftButton);
        auto* menu=window.findChild<QMenu*>("profileContextMenu"); QTRY_VERIFY(menu&&menu->isVisible());
        auto* action=menu->findChild<QAction*>("profileRulesAction"); QVERIFY2(action,"订阅右键必须有唯一的规则编辑入口");
        QCOMPARE(action->text(),QString("编辑分流规则…"));
        menu->hide(); action->trigger();
        QPointer<RuleOverlayDialog> dialog=window.findChild<RuleOverlayDialog*>("ruleOverlayDialog");
        QTRY_VERIFY(dialog&&dialog->isVisible());
        QVERIFY(dialog->findChild<QPushButton*>("saveRuleOverlay"));
        QTRY_VERIFY(dialog->findChild<QPushButton*>("addOverlayRule")->isEnabled());
        dialog->reject(); QTRY_VERIFY(dialog.isNull());
        QCOMPARE(seed.platform->writes,0);
    }
    void viewRulesKeyAndSettingsSearchLandOnReadOnlyPage() {
        QTemporaryDir data; ReadOnlySeed seed(data.path(),source,settings(),"Legacy key"); QVERIFY(seed.ok);
        AppController controller(data.path(),true,nullptr,seed.platform);
        QSignalSpy initialized(&controller,&AppController::initialized); controller.initialize(); QTRY_COMPARE(initialized.size(),1);
        MainWindow window(&controller); window.resize(1000,700); window.show();
        const auto legacy=routeFromKey(QStringLiteral("view:rules")); QVERIFY(legacy.has_value()); QCOMPARE(int(legacy->view),int(ViewIds::Rules));
        window.navigate(*legacy); QCoreApplication::processEvents();
        QCOMPARE(window.currentRoute().view,int(ViewIds::Rules));
        QVERIFY(banapig::test::requireChild<QWidget>(&window,"rulesReadOnlySurface")->isVisible());
        // 启动页旧整数 3（规则）落到同一只读页。
        window.setPage(3); QCOMPARE(window.currentRoute().view,int(ViewIds::Rules));
        // 设置搜索「规则」也落只读页，不打开编辑覆盖层。
        window.navigate(Route{ViewIds::Settings}); QCoreApplication::processEvents();
        auto* search=window.findChild<QLineEdit*>("settingsSearch"); QVERIFY(search);
        QVERIFY(search->isVisible());
        window.activateWindow(); QApplication::setActiveWindow(&window);
        search->setFocus(); QTRY_VERIFY(search->hasFocus());
        search->setText("规则");
        auto* results=window.findChild<QListWidget*>("settingsInlineResults"); QVERIFY(results);
        QTRY_VERIFY(results->isVisible() && results->count()>0);
        int rulesRow=-1, editRow=-1;
        for (int row=0;row<results->count();++row) {
            const auto title=results->item(row)->text();
            if (title.contains("内核实际规则（只读）")) rulesRow=row;
            if (title.startsWith("代理配置 › 自定义规则")) editRow=row;
        }
        QVERIFY2(rulesRow>=0,"设置搜索必须提供明确的只读运行规则入口");
        QVERIFY2(editRow>=0&&editRow!=rulesRow,"配置规则编辑与运行规则诊断必须分开");
        QTest::mouseClick(results->viewport(),Qt::LeftButton,{},results->visualItemRect(results->item(rulesRow)).center());
        QTRY_COMPARE(int(window.currentRoute().view),int(ViewIds::Rules));
        QVERIFY(!window.findChild<RuleOverlayDialog*>());
        QVERIFY(banapig::test::requireChild<QWidget>(&window,"rulesReadOnlySurface")->isVisible());
    }
    void readOnlyPageShowsKernelSourceAndUpdatedAt() {
        QTemporaryDir data; ReadOnlySeed seed(data.path(),source,settings(),"Kernel source"); QVERIFY(seed.ok);
        AppController controller(data.path(),true,nullptr,seed.platform);
        QSignalSpy initialized(&controller,&AppController::initialized); controller.initialize(); QTRY_COMPARE(initialized.size(),1);
        MainWindow window(&controller); window.resize(1000,700); window.show(); window.setPage(3); QCoreApplication::processEvents();
        writeKernelRules(controller);
        auto* table=window.findChild<QTableView*>("activeRulesTable"); QVERIFY(table); QTRY_COMPARE(table->model()->rowCount(),2);
        auto* source=window.findChild<QLabel*>("rulesSourceCaption"); QVERIFY(source);
        QVERIFY(source->text().contains("内核 API")); QVERIFY(source->text().contains(seed.profile.name));
        auto* updated=window.findChild<QLabel*>("rulesUpdatedAt"); QVERIFY(updated);
        QTRY_VERIFY(updated->text().startsWith("读取时间："));
        QVERIFY(!updated->text().contains("尚未读取"));
        auto* search=window.findChild<QLineEdit*>("activeRulesSearch"); QVERIFY(search);
        search->setText("example.test"); QCOMPARE(table->model()->rowCount(),1);
        search->clear(); QCOMPARE(table->model()->rowCount(),2);
        // 离开内核页签即取消订阅并清空快照（页面不保留第二份规则状态）。
        auto* tabs=window.findChild<QTabWidget*>("rulesTabs"); QVERIFY(tabs); tabs->setCurrentIndex(0); QCoreApplication::processEvents();
        QVERIFY(controller.activeRules().isEmpty());
    }
    void sharedDraftChecksAndStaleEditors() {
        const QSet<QString> targets{"DIRECT","Test"},providers{"sites"};
        for (const auto& rule:QStringList{"MATCH,DIRECT","DOMAIN,example.test,Test","IP-CIDR,10.0.0.0/8,DIRECT,no-resolve","RULE-SET,sites,Test"}) { QCOMPARE(RuleDraft::compose(RuleDraft::fields(rule)),rule); QVERIFY(RuleDraft::check({rule},targets,providers).ok); }
        auto result=RuleDraft::check({"DOMAIN,example.test,DIRECT,no-resolve"},targets,providers); QVERIFY(!result.ok); QCOMPARE(result.data.value("code").toString(),QString("RULE_OPTION")); QCOMPARE(result.data.value("column").toInt(),3);
        result=RuleDraft::check({"MATCH,DIRECT","RULE-SET,missing,Test"},targets,providers); QCOMPARE(result.data.value("row").toInt(),2); QCOMPARE(result.data.value("column").toInt(),1); QCOMPARE(result.data.value("code").toString(),QString("RULE_SET_REFERENCE"));
        result=RuleDraft::check({"DOMAIN,PRIVATE_DOMAIN,Missing"},targets,providers); QVERIFY(!result.ok); QCOMPARE(result.data.value("column").toInt(),2); QVERIFY(!result.error.contains("PRIVATE_DOMAIN")); const auto built=ConfigBuilder::build(source,settings(),19090,QString(64,'a'),{"DOMAIN,PRIVATE_DOMAIN,Missing"}); QCOMPARE(built.result.data.value("code"),result.data.value("code")); QCOMPARE(built.result.data.value("path"),result.data.value("path"));
        QTemporaryDir data; auto platform=std::make_shared<RulesPlatform>(); ProfileStore store(data.path(),platform); QVERIFY(store.load().result.ok); Profile profile; profile.id=newId(); profile.sourceType="file"; profile.name="Concurrent"; const auto prepared=store.prepare(profile,source,settings(),19090,QString(64,'a')); QVERIFY(prepared.result.ok); profile=prepared.profile; QVERIFY(store.save(settings(),{profile}).ok);
        AppController controller(data.path(),true,nullptr,platform); QSignalSpy init(&controller,&AppController::initialized),finished(&controller,&AppController::operationFinished); controller.initialize(); QTRY_COMPARE(init.size(),1);
        QPointer<RuleOverlayDialog> first=new RuleOverlayDialog(&controller,profile.id),second=new RuleOverlayDialog(&controller,profile.id); first->show(); second->show(); QTRY_COMPARE(first->findChild<QTableWidget*>("sourceRulesTable")->rowCount(),2); QTRY_COMPARE(second->findChild<QTableWidget*>("sourceRulesTable")->rowCount(),2);
        first->findChild<QPushButton*>("addOverlayRule")->click(); second->findChild<QPushButton*>("addOverlayRule")->click(); auto* table=second->findChild<QTableWidget*>("prependRulesTable"); table->editItem(table->item(0,0)); QTRY_VERIFY(table->findChild<QComboBox*>("ruleCellEditor")); auto* editor=table->findChild<QComboBox*>("ruleCellEditor"); QCOMPARE(editor->currentData().toString(),QString("DOMAIN-SUFFIX")); QCOMPARE(editor->currentText(),RuleDraft::label("DOMAIN-SUFFIX")); QTest::keyClick(editor,Qt::Key_Return);
        first->findChild<QPushButton*>("saveRuleOverlay")->click(); QTRY_COMPARE_WITH_TIMEOUT(finished.size(),1,15000); QVERIFY(finished.last()[0].toBool()); QTRY_VERIFY(first.isNull()); table->item(0,1)->setText("unsaved.test"); second->findChild<QPushButton*>("saveRuleOverlay")->click(); QCOMPARE(finished.size(),2); QVERIFY(!finished.last()[0].toBool()); QVERIFY(second); QVERIFY(finished.last()[1].toString().contains("其他窗口")); QVERIFY(second->findChild<QLabel*>("ruleOverlayHint")->text().contains("其他窗口")); QCOMPARE(table->item(0,1)->text(),QString("unsaved.test")); QCOMPARE(store.load().profiles[0].customRules,QStringList{"DOMAIN-SUFFIX,example.com,DIRECT"});
        const auto output=qEnvironmentVariable("BANAPIG_UI_SCREENSHOTS"); if (!output.isEmpty()) { QVERIFY(QDir().mkpath(output)); QCoreApplication::processEvents(); QVERIFY(second->grab().save(output+"/rule-stale-draft.png")); } second->reject(); QCOMPARE(platform->writes,0);
    }
    void overlayOrderReferenceAndPersistence() {
        const auto built=ConfigBuilder::build(source,settings(),19090,QString(64,'a'),{"RULE-SET,sites,Test"},{"DOMAIN-SUFFIX,tail.test,REJECT"},{"MATCH,Test"}); QVERIFY2(built.result.ok,qUtf8Printable(built.result.error)); const auto config=YAML::Load(built.yaml.toStdString()); QCOMPARE(config["rules"].size(),size_t(3)); QCOMPARE(config["rules"][0].as<std::string>(),std::string("RULE-SET,sites,Test")); QCOMPARE(config["rules"][1].as<std::string>(),std::string("DOMAIN,source.test,DIRECT")); QCOMPARE(config["rules"][2].as<std::string>(),std::string("DOMAIN-SUFFIX,tail.test,REJECT")); QCOMPARE(built.result.data.value("rule_count").toInt(),3);
        auto bad=ConfigBuilder::build(source,settings(),19090,QString(64,'a'),{"RULE-SET,missing,DIRECT"}); QVERIFY(!bad.result.ok); QCOMPARE(bad.result.data.value("code").toString(),QString("RULE_SET_REFERENCE")); QVERIFY(!ConfigBuilder::build(source,settings(),19090,QString(64,'a'),{}, {"DOMAIN,x,Missing"}).result.ok);
        QTemporaryDir data; auto platform=std::make_shared<RulesPlatform>(); ProfileStore store(data.path(),platform); QVERIFY(store.load().result.ok); Profile profile; profile.id=newId(); profile.sourceType="file"; profile.name="Rules"; profile.customRules={"RULE-SET,sites,Test"}; profile.appendRules={"DOMAIN,tail.test,DIRECT"}; profile.disabledRules={"MATCH,Test"}; auto prepared=store.prepare(profile,source,settings(),19090,QString(64,'a')); QVERIFY(prepared.result.ok); QVERIFY(store.save(settings(),{prepared.profile}).ok); const auto loaded=store.load(); QVERIFY(loaded.result.ok); QCOMPARE(loaded.profiles[0].appendRules,profile.appendRules); QCOMPARE(loaded.profiles[0].disabledRules,profile.disabledRules); QByteArray bytes; QVERIFY(readFile(store.versionRoot(profile.id,prepared.version)+"/source.yaml",bytes).ok); QCOMPARE(bytes,source);
        auto older=profile.toJson(); older.remove("append_rules"); older.remove("disabled_rules"); QVERIFY(Profile::fromJson(older).appendRules.isEmpty()); QVERIFY(Profile::fromJson(older).disabledRules.isEmpty());
    }
    void liveReadbackAndPendingCandidateProtection() {
        QTemporaryDir data; auto platform=std::make_shared<RulesPlatform>(); ProfileStore store(data.path(),platform); QVERIFY(store.load().result.ok); Profile profile; profile.id=newId(); profile.sourceType="file"; profile.name="Live"; auto prepared=store.prepare(profile,source,settings(),19090,QString(64,'a')); QVERIFY(prepared.result.ok); QVERIFY(store.save(settings(),{prepared.profile}).ok);
        AppController controller(data.path(),true,nullptr,platform); QSignalSpy initialized(&controller,&AppController::initialized),finished(&controller,&AppController::operationFinished); controller.initialize(); QTRY_COMPARE(initialized.size(),1); controller.activateProfile(profile.id); QTRY_COMPARE_WITH_TIMEOUT(finished.size(),1,15000); QVERIFY2(finished[0][0].toBool(),qUtf8Printable(finished[0][1].toString())); QVERIFY(controller.state().ready);
        const auto nextSource=source+"# pending source remains independent\n"; const auto file=data.path()+"/pending.yaml"; QVERIFY(writeAtomic(file,nextSource).ok); controller.importFile("",file,profile.id); QTRY_COMPARE_WITH_TIMEOUT(finished.size(),2,15000); QVERIFY(finished[1][0].toBool()); const auto pending=controller.profiles()[0].candidate; QVERIFY(pending!=controller.profiles()[0].active);
        controller.updateRuleOverlay(profile.id,{"DOMAIN,prefix.test,REJECT"},{"DOMAIN-SUFFIX,tail.test,DIRECT"},{"MATCH,Test"}); QTRY_COMPARE_WITH_TIMEOUT(finished.size(),3,15000); QVERIFY2(finished[2][0].toBool(),qUtf8Printable(finished[2][1].toString())); QVERIFY(controller.state().ready); QCOMPARE(controller.profiles()[0].candidate,pending); controller.setRulesVisible(true); controller.refreshRules(); QTRY_COMPARE(controller.activeRules().size(),3); QCOMPARE(controller.activeRules()[0].toObject().value("proxy").toString(),QString("REJECT")); QCOMPARE(controller.activeRules()[2].toObject().value("type").toString(),QString("DomainSuffix"));
        QByteArray candidate; QVERIFY(readFile(store.versionRoot(profile.id,pending)+"/source.yaml",candidate).ok); QCOMPARE(candidate,nextSource); QByteArray index; QVERIFY(readFile(data.path()+"/state.dat",index).ok); const auto pid=controller.coreProcessId(); controller.updateRuleOverlay(profile.id,{}, {"DOMAIN,bad.test,Missing"},{}); QTRY_COMPARE_WITH_TIMEOUT(finished.size(),4,15000); QVERIFY(!finished[3][0].toBool()); QCOMPARE(controller.coreProcessId(),pid); QByteArray after; QVERIFY(readFile(data.path()+"/state.dat",after).ok); QCOMPARE(after,index);
        QSignalSpy exited(&controller,&AppController::exitReady); controller.requestExit(); QTRY_COMPARE_WITH_TIMEOUT(exited.size(),1,10000); QCOMPARE(platform->writes,0);
    }
    void structuredDraftFailureAndSave() {
        QTemporaryDir data; auto platform=std::make_shared<RulesPlatform>(); ProfileStore store(data.path(),platform); QVERIFY(store.load().result.ok); Profile profile; profile.id=newId(); profile.sourceType="file"; profile.name="Draft"; auto prepared=store.prepare(profile,source,settings(),19090,QString(64,'a')); QVERIFY(prepared.result.ok); QVERIFY(store.save(settings(),{prepared.profile}).ok);
        AppController controller(data.path(),true,nullptr,platform); QSignalSpy initialized(&controller,&AppController::initialized),finished(&controller,&AppController::operationFinished); controller.initialize(); QTRY_COMPARE(initialized.size(),1);
        QPointer<RuleOverlayDialog> dialog=new RuleOverlayDialog(&controller,profile.id); dialog->show(); auto* original=dialog->findChild<QTableWidget*>("sourceRulesTable"); QTRY_COMPARE(original->rowCount(),2); auto* save=dialog->findChild<QPushButton*>("saveRuleOverlay"); QVERIFY(!save->isEnabled()); original->item(0,0)->setCheckState(Qt::Unchecked); QVERIFY(save->isEnabled()); dialog->findChild<QPushButton*>("addOverlayRule")->click(); auto* table=dialog->findChild<QTableWidget*>("prependRulesTable"); QCOMPARE(table->rowCount(),1); table->item(0,2)->setText("Missing"); QVERIFY(!save->isEnabled()); QCOMPARE(finished.size(),0); QCOMPARE(table->item(0,2)->text(),QString("Missing")); QVERIFY(dialog->findChild<QLabel*>("ruleOverlayHint")->text().contains("目标")); QVERIFY(!table->item(0,2)->toolTip().isEmpty()); table->item(0,2)->setText("DIRECT"); QVERIFY(save->isEnabled()); platform->failSeal=true; save->click(); QTRY_COMPARE(finished.size(),1); QVERIFY(!finished[0][0].toBool()); QVERIFY(dialog); QCOMPARE(table->item(0,2)->text(),QString("DIRECT")); QVERIFY(dialog->findChild<QLabel*>("ruleOverlayHint")->text().contains("injected")); platform->failSeal=false; save->click(); QTRY_VERIFY_WITH_TIMEOUT(dialog.isNull(),15000); QTRY_COMPARE(finished.size(),2); QVERIFY(finished[1][0].toBool()); QCOMPARE(controller.profiles()[0].customRules.size(),1); QCOMPARE(controller.profiles()[0].disabledRules,QStringList{"DOMAIN,source.test,DIRECT"}); QVERIFY(!controller.state().ready);
        dialog=new RuleOverlayDialog(&controller,profile.id); dialog->show(); QTRY_COMPARE(dialog->findChild<QTableWidget*>("sourceRulesTable")->rowCount(),2); QVERIFY(!dialog->findChild<QPushButton*>("saveRuleOverlay")->isEnabled()); dialog->findChild<QComboBox*>("ruleScope")->setCurrentIndex(2); dialog->findChild<QPushButton*>("addOverlayRule")->click(); dialog->reject(); QTRY_VERIFY(dialog.isNull()); QCOMPARE(finished.size(),2); QVERIFY(controller.profiles()[0].appendRules.isEmpty()); QCOMPARE(platform->writes,0);
    }
};
QTEST_MAIN(RulesTests)
#include "RulesTests.moc"
