#include "common/Translation.h"
#include "ui/ProfileTaskWindow.h"
#include "ui/TaskWorkspace.h"
#include "ui/BackupPlanEditor.h"
#include "ui/ProviderPolicyDialog.h"
#include "ui/DownloadPolicyEditor.h"
#include "ui/SettingsDisclosure.h"
#include "ui/FormField.h"
#include "UiTestHelpers.h"
#include "ui/RuntimeSettingsDialog.h"
#include "SettingsTestActions.h"
#include "TestPorts.h"
#include "domain/Validation.h"
#include "app/AppController.h"
#include <QTcpServer>
#include "profile/ProfileStore.h"
#include "common/AtomicFile.h"
#include "ui/MainWindow.h"
#include "ui/GuiHost.h"
#include "ui/UiTheme.h"
#include "ui/WidgetStyle.h"
#include "ui/BackupDialog.h"
#include "ui/LocalBackupDialog.h"
#include "ui/WebsiteTargetsDialog.h"
#include "ui/RuleOverlayDialog.h"
#include "ui/DnsDialog.h"
#include "ui/GeoDataDialog.h"
#include "ui/OutboundDialog.h"
#include "ui/HotkeysDialog.h"
#include <QCheckBox>
#include <QLabel>
#include <QDialogButtonBox>
#include "ui/ProxyEditorDialog.h"
#include "ui/ProxyChainDialog.h"
#include "ui/ProtocolSettingsDialog.h"
#include "ui/ProxyBypassDialog.h"
#include "ui/CoreUpdateDialog.h"
#include "ui/RemoteBackupDialog.h"
#include "MockHttp.h"
#include <QtTest>
#include <QTemporaryDir>
#include <QComboBox>
#include <QToolButton>
#include <QPushButton>
#include <QSpinBox>
#include <QScrollArea>
#include <QScrollBar>
#include <QStyleHints>
#include <QAccessibilityHints>
#include <QTextLayout>
#include <QGlyphRun>
#include <QFontInfo>
#include <QJsonDocument>
#include "platform/GlobalHotkeys.h"
#include "profile/WebDavClient.h"
#include "profile/SubscriptionDownloader.h"
using namespace banapig;
class AppearancePlatform final : public PlatformServices {
public:
    int writes=0; bool failSeal=false;std::optional<Result> sealFailure;int sealCalls=0;
    Result readProxy() override { return {true,{},{{"flags",1},{"server",""},{"bypass",""},{"pac",""}}}; }
    Result writeProxy(const QJsonObject&) override { ++writes; return Result::fail("prohibited"); }
    QJsonObject proxyTarget(int) const override { return {}; }
    bool proxyEnabled(const QJsonObject&) const override { return false; }
    Result autoStart(bool,const QString&) override { ++writes; return Result::fail("prohibited"); }
    Result readAutoStart(const QString&) override { return {true,{},{{"enabled",false}}}; }
    Result seal(const QByteArray& in,QByteArray& out) override {++sealCalls;if(failSeal)return sealFailure?*sealFailure:Result::fail("injected index failure");out=in;return {};}
    Result open(const QByteArray& in,QByteArray& out) override { out=in; return {}; }
    Result secureDirectory(const QString& path) override { return QDir().mkpath(path)?Result{}:Result::fail("mkdir"); }
    Result attachChild(qint64) override { return {}; }
    Result ownsTcpPort(qint64,int) override { return {true,{},{{"owned",true}}}; }
};
class AppearancePrefsTests final : public QObject {
    Q_OBJECT
private slots:
    void initTestCase() { QVERIFY(Translation::instance().setLanguage("zh_CN")); WidgetStyle::install(); }
    void cleanup() { UiTheme::setPreferences("system",100); UiTheme::applyAppearance(Qt::ColorScheme::Light); }
    void draftApplyFailureAndPersistence() {
        QTemporaryDir root; auto platform=std::make_shared<AppearancePlatform>(); AppController c(root.path(),true,nullptr,platform); QSignalSpy initialized(&c,&AppController::initialized),finished(&c,&AppController::operationFinished); c.initialize(); QTRY_COMPARE(initialized.size(),1); MainWindow window(&c); window.show(); window.setPage(6); auto* theme=window.findChild<QComboBox*>("appearancePreference"); auto* scale=window.findChild<QComboBox*>("textScalePreference"); QVERIFY(!window.findChild<QPushButton*>("applySettings"));
        int before=UiTheme::isDark(); theme->setCurrentIndex(theme->findData("dark")); QCOMPARE(UiTheme::isDark(),before); QVERIFY(!window.findChild<QPushButton*>("applySettings")); const auto generation=c.state().generation; QTRY_COMPARE_WITH_TIMEOUT(finished.size(),1,10000); QVERIFY(finished[0][0].toBool()); QTRY_VERIFY_WITH_TIMEOUT(!c.state().busy,10000); scale->setCurrentIndex(scale->findData(110)); QTRY_COMPARE_WITH_TIMEOUT(finished.size(),2,10000); QVERIFY(finished[1][0].toBool()); QCOMPARE(c.settings().appearance,QString("dark")); QCOMPARE(c.settings().textScale,110); QCOMPARE(UiTheme::textScale(),110); if (qApp->styleHints()->accessibility()->contrastPreference()!=Qt::ContrastPreference::HighContrast) QVERIFY(UiTheme::isDark()); QCOMPARE(c.state().generation,generation); ProfileStore store(root.path(),platform); QCOMPARE(store.load().settings.textScale,110);
        // A restart-class edit stays pending and is untouched by later preference commits.
        QVERIFY(banapig::test::openRuntimeSettings(window)); auto* port=window.findChild<QSpinBox*>("mixedPort"); const int draft=port->value()+1; port->setValue(draft); c.updateAppearance("light",120); QTRY_COMPARE(finished.size(),3); QVERIFY(finished[2][0].toBool()); QCOMPARE(port->value(),draft); QCOMPARE(c.settings().mixedPort,draft-1); platform->failSeal=true; c.updateAppearance("dark",90); QTRY_COMPARE(finished.size(),4); QVERIFY(!finished[3][0].toBool()); QCOMPARE(c.settings().appearance,QString("light")); QCOMPARE(UiTheme::textScale(),120); const auto old=Settings::fromJson({}); QCOMPARE(old.appearance,QString("system")); QCOMPARE(old.textScale,100); QVERIFY(!validAppearance("custom",100)); QVERIFY(!validAppearance("dark",500)); QCOMPARE(platform->writes,0);
    }
    void confirmedRuntimeSettingsRebaseAndRetainFailure() {
        const auto restoreLanguage=qScopeGuard([]{Translation::instance().setLanguage("zh_CN");});
        QTemporaryDir root;auto platform=std::make_shared<AppearancePlatform>();
        AppController c(root.path(),true,nullptr,platform);QSignalSpy initialized(&c,&AppController::initialized),finished(&c,&AppController::operationFinished);
        c.initialize();QTRY_COMPARE(initialized.size(),1);
        RuntimeSettingsDialog editor(&c);editor.show();
        auto* log=editor.findChild<QComboBox*>("coreLogLevel");QVERIFY(log);log->setCurrentIndex(log->findData("info"));
        c.updateAppearance("dark",120);QTRY_COMPARE(finished.size(),1);QVERIFY(finished.last()[0].toBool());
        auto* confirm=editor.findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok);QVERIFY(confirm->isEnabled());
        platform->sealFailure=Result::fail(localized("RuleDraft","Invalid target policy"));QSignalSpy receipts(&c,&AppController::operationReceipt);platform->failSeal=true;confirm->click();QVERIFY(!log->isEnabled());QTRY_COMPARE(finished.size(),2);QCOMPARE(receipts.size(),1);const auto failedReceipt=qvariant_cast<Result>(receipts.last()[0]);QVERIFY(!failedReceipt.ok);const int sealCalls=platform->sealCalls;QVERIFY(!finished.last()[0].toBool());
        QVERIFY(editor.isVisible());QCOMPARE(log->currentData().toString(),QString("info"));
        QVERIFY(banapig::test::requireChild<QLabel>( &editor,"runtimeSettingsError")->isVisible());
        const auto path=banapig::test::requireChild<QLineEdit>(&editor,"customCorePath")->text();
        QVERIFY(Translation::instance().setLanguage("en"));QTRY_COMPARE(confirm->text(),QString("Confirm and apply"));
        QCOMPARE(log->currentData().toString(),QString("info"));QCOMPARE(log->currentText(),QString("Info"));
        QCOMPARE(banapig::test::requireChild<QLineEdit>(&editor,"customCorePath")->text(),path);
        QVERIFY(banapig::test::requireChild<QLabel>(&editor,"runtimeSettingsError")->text().startsWith("Could not save:"));QVERIFY(banapig::test::requireChild<QLabel>(&editor,"runtimeSettingsError")->text().contains("Invalid target policy"));QCOMPARE(platform->sealCalls,sealCalls);
        QCOMPARE(finished.size(),2);
        const auto out=qEnvironmentVariable("BANAPIG_UI_SCREENSHOTS");if(!out.isEmpty()){QDir().mkpath(out);QVERIFY(editor.grab().save(out+"/runtime-en-failure.png"));}
        QVERIFY(Translation::instance().setLanguage("zh_CN"));QTRY_COMPARE(confirm->text(),QString("确认并生效"));QVERIFY(banapig::test::requireChild<QLabel>(&editor,"runtimeSettingsError")->text().contains("目标策略"));QCOMPARE(platform->sealCalls,sealCalls);
        banapig::test::deliverReceiptFixture(c,true,"unrelated",OperationId::ProfileUpdate);QVERIFY(editor.isVisible());
        platform->failSeal=false;QSignalSpy accepted(&editor,&QDialog::accepted);confirm->click();
        QTRY_COMPARE(accepted.size(),1);QCOMPARE(c.settings().logLevel,QString("info"));
        QCOMPARE(c.settings().appearance,QString("dark"));QCOMPARE(c.settings().textScale,120);
        ProfileStore store(root.path(),platform);QCOMPARE(store.load().settings.logLevel,QString("info"));QCOMPARE(platform->writes,0);
    }
    void confirmedRuntimeSettingsRejectConflictingObservedChange() {
        const auto restoreLanguage=qScopeGuard([]{Translation::instance().setLanguage("zh_CN");});
        QTemporaryDir root;auto platform=std::make_shared<AppearancePlatform>();AppController c(root.path(),true,nullptr,platform);
        QSignalSpy init(&c,&AppController::initialized),finished(&c,&AppController::operationFinished);c.initialize();QTRY_COMPARE(init.size(),1);
        RuntimeSettingsDialog editor(&c);editor.show();auto* log=editor.findChild<QComboBox*>("coreLogLevel");log->setCurrentIndex(log->findData("info"));
        auto next=c.settings();next.logLevel="error";c.updateSettings(next);QTRY_COMPARE(finished.size(),1);QVERIFY(finished.last()[0].toBool());
        QVERIFY(!editor.findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok)->isEnabled());
        QCOMPARE(log->currentData().toString(),QString("info"));QVERIFY(banapig::test::requireChild<QLabel>( &editor,"runtimeSettingsError")->text().contains("已在其他位置更新"));
        QVERIFY(Translation::instance().setLanguage("en"));QTRY_VERIFY(banapig::test::requireChild<QLabel>(&editor,"runtimeSettingsError")->text().startsWith("Settings changed elsewhere."));
        QVERIFY(!banapig::test::requireChild<QDialogButtonBox>(&editor,"taskFooter")->button(QDialogButtonBox::Ok)->isEnabled());QCOMPARE(log->currentData().toString(),QString("info"));QCOMPARE(finished.size(),1);
        editor.reject();QCOMPARE(c.settings().logLevel,QString("error"));QCOMPARE(platform->writes,0);
    }
    void allPagesAtLimitedTextScales() {
        QTemporaryDir root; auto platform=std::make_shared<AppearancePlatform>(); AppController c(root.path(),true,nullptr,platform); QSignalSpy initialized(&c,&AppController::initialized); c.initialize(); QTRY_COMPARE(initialized.size(),1); MainWindow window(&c); window.show(); const auto output=qEnvironmentVariable("BANAPIG_UI_SCREENSHOTS"); if (!output.isEmpty()) QDir().mkpath(output);
        for (const auto& theme:QStringList{"light","dark"}) for (const int scale:{90,100,110,120}) {
            UiTheme::setPreferences(theme,scale); QCOMPARE(qApp->font().pointSizeF(),double(UiTheme::BodyPoints)*scale/100.0);
            for (const auto size:{QSize(840,560),QSize(1180,810)}) { window.resize(size); for (int page=0;page<8;++page) { window.setPage(page); QCoreApplication::processEvents(); for (auto* scroll:window.findChildren<QScrollArea*>()) if (scroll->isVisible())
                QVERIFY2(scroll->horizontalScrollBar()->maximum()==0,
                         qUtf8Printable(QString("page %1 %2/%3 %4 %5%% horizontal overflow: %6")
                             .arg(page).arg(scroll->objectName(),theme).arg(size.width()).arg(scale)
                             .arg(scroll->horizontalScrollBar()->maximum())));
                if (!output.isEmpty()&&size.width()==840&&(page==0||page==6||page==7)) QVERIFY(window.grab().save(output+QString("/%1-%2-page-%3.png").arg(theme).arg(scale).arg(page))); } }
        }
        UiTheme::applyAppearance(Qt::ColorScheme::Dark,true); QCOMPARE(QApplication::palette().color(QPalette::Window),QColor(UiTheme::Window)); QVERIFY(!UiTheme::styleSheet().contains('@')); QCOMPARE(platform->writes,0);
    }
    void maintenanceFormsUseTaskLayouts() {
        QTemporaryDir root;auto platform=std::make_shared<AppearancePlatform>();AppController controller(root.path(),true,nullptr,platform);
        QSignalSpy initialized(&controller,&AppController::initialized);controller.initialize();QTRY_COMPARE(initialized.size(),1);
        const auto output=qEnvironmentVariable("BANAPIG_UI_SCREENSHOTS");if(!output.isEmpty())QDir().mkpath(output);
        const auto plan=[&](BackupPlanEditor::Kind kind){auto* editor=new BackupPlanEditor(&controller,kind);editor->useConfirmationWindow();return editor;};
        const QList<std::function<TaskDialog*()>> factories={
            [&]{return new RuntimeSettingsDialog(&controller);},
            [&]{return new ProviderPolicyDialog(&controller,"fixture",QJsonObject{{"id","proxy:Remote"},{"name","示例源"}});},
            [&]{return plan(BackupPlanEditor::Kind::Local);},[&]{return plan(BackupPlanEditor::Kind::Remote);}
        };
        for(const auto& theme:QStringList{"light","dark"})for(int scale:{100,120})for(int index=0;index<factories.size();++index){
            UiTheme::setPreferences(theme,scale);auto* editor=factories[index]();
            auto host=std::make_unique<ProfileTaskWindow>(nullptr,editor->taskWindowKind());host->setAttribute(Qt::WA_DeleteOnClose,false);
            host->workspace()->configure("audit",editor->windowTitle(),{},[]{});host->workspace()->mount(editor,"audit",editor->windowTitle());host->show();QTest::qWait(30);
            const auto footerFits=[&]{for(auto* box:editor->findChildren<QDialogButtonBox*>())for(auto* button:box->buttons())if(button->isVisibleTo(host.get()))
                for(auto* ancestor=button->parentWidget();ancestor;ancestor=ancestor->parentWidget()){QTRY_VERIFY2(ancestor->rect().contains(QRect(button->mapTo(ancestor,QPoint()),button->size())),qUtf8Printable(QString("%1 %2 case %3 %4 outside %5").arg(theme).arg(scale).arg(index).arg(button->text(),ancestor->objectName())));if(ancestor==host.get())break;}};
            footerFits();
              // 页脚可达不等于正文完整：每个字段还必须落在所属行内。
              for(auto* field:editor->findChildren<QLineEdit*>())if(field->isVisibleTo(editor)) {
                  auto* row=field->parentWidget();while(row&&row->objectName()!="settingRow")row=row->parentWidget();
                  if(row)QTRY_VERIFY2(row->rect().contains(QRect(field->mapTo(row,QPoint()),field->size())),qUtf8Printable(field->objectName()+" clipped in settingRow"));
              }
            if(index==0){auto* path=editor->findChild<QLineEdit*>("customCorePath");auto* browse=editor->findChild<QPushButton*>("runtimeBrowseCore");QVERIFY(path&&browse);
                QCOMPARE(path->mapTo(editor,path->rect().center()).y(),browse->mapTo(editor,browse->rect().center()).y());
                QVERIFY(editor->findChild<QSpinBox*>("mixedPort")->width()<=qRound(design::ShadowrocketStyle::shortFieldWidth*scale/100.0)+UiTheme::controlHeight());}
            if(index==1){auto* inherit=editor->findChild<QCheckBox*>("inheritProviderDownload");auto* route=editor->findChild<QComboBox*>("downloadRoute");auto* policy=route?dynamic_cast<DownloadPolicyEditor*>(route->parentWidget()):nullptr;QVERIFY(inherit&&policy);QVERIFY(!policy->isVisibleTo(editor));
                QVERIFY(editor->findChild<QSpinBox*>("providerUpdateHours")->width()<=qRound(design::ShadowrocketStyle::shortFieldWidth*scale/100.0)+UiTheme::controlHeight());
                  const int compactHeight=host->height();inherit->setChecked(false);QTest::qWait(30);QVERIFY(policy->isVisibleTo(editor));footerFits();
                  QVERIFY(host->height()>compactHeight);
                if(!output.isEmpty())QVERIFY(host->grab().save(output+QString("/maintenance-layout-%1-%2-%3-override.png").arg(theme).arg(scale).arg(index)));
                inherit->setChecked(true);QTRY_VERIFY(host->height()<=compactHeight);
                if(!output.isEmpty())QVERIFY(host->grab().save(output+QString("/maintenance-layout-%1-%2-%3-collapsed.png").arg(theme).arg(scale).arg(index)));
                  host->resize(host->width(),host->height()+UiTheme::Spacing6);const auto chosen=host->size();
                  inherit->setChecked(false);QTest::qWait(30);QCOMPARE(host->size(),chosen);inherit->setChecked(true);QTest::qWait(30);QCOMPARE(host->size(),chosen);
                  }
            if(index>=2){QVERIFY(!editor->findChild<SettingsDisclosure*>());
                  QVERIFY(editor->findChildren<QWidget*>("settingIcon").isEmpty());
                  auto* password=editor->findChild<QLineEdit*>(index==2?"localBackupPassword":"remoteBackupPassword");
                  auto* confirm=editor->findChild<QLineEdit*>(index==2?"localBackupConfirm":"remoteBackupConfirm");QVERIFY(password&&confirm);
                  QCOMPARE(password->mapTo(editor,QPoint()).x(),confirm->mapTo(editor,QPoint()).x());
                  QVERIFY(password->width()>editor->findChild<QSpinBox*>(index==2?"localBackupHours":"remoteBackupHours")->width());
                  if(index==3)QCOMPARE(password->mapTo(editor,QPoint()).x(),editor->findChild<QLineEdit*>("webDavUrl")->mapTo(editor,QPoint()).x());
                  QVERIFY(editor->findChildren<QScrollArea*>().isEmpty());
                for(const auto& name:QStringList{"runLocalBackup","uploadRemoteBackup","localBackupHistory","remoteBackupHistory"})if(auto* action=editor->findChild<QPushButton*>(name))QVERIFY(action->isHidden());}
            if(!output.isEmpty())QVERIFY(host->grab().save(output+QString("/maintenance-layout-%1-%2-%3.png").arg(theme).arg(scale).arg(index)));
        }
        QCOMPARE(platform->writes,0);
    }
    void addedDialogsFitSmallWindows() {
        QTemporaryDir root; auto platform=std::make_shared<AppearancePlatform>(); ProfileStore store(root.path(),platform); QVERIFY(store.load().result.ok); Settings settings; settings.mixedPort=isolatedListenerPort(); QVERIFY(settings.mixedPort>0); settings.startCore=false; Profile profile; profile.id=newId(); profile.name="视觉测试订阅"; profile.sourceType="file"; const auto prepared=store.prepare(profile,"proxies: [{name: JP Test, type: http, server: 127.0.0.1, port: 1080}]\nproxy-groups: [{name: Test, type: select, proxies: [JP Test]}]\nrules: ['MATCH,Test']\n",settings,19090,QString(64,'a')); QVERIFY(prepared.result.ok); QVERIFY(store.save(settings,{prepared.profile}).ok);
        AppController c(root.path(),true,nullptr,platform); QSignalSpy initialized(&c,&AppController::initialized); c.initialize(); QTRY_COMPARE(initialized.size(),1); MainWindow window(&c); window.resize(840,560); window.show();
        const QList<std::function<QDialog*()>> factories={
            [&] { return new BackupDialog(&c,false,&window); },[&] { return new BackupDialog(&c,true,&window); },
            [&] { return new WebsiteTargetsDialog(&c,&window); },[&] { return new RuleOverlayDialog(&c,profile.id,&window); },
            [&] { return new DnsDialog(&c,profile.id,&window); },[&] { return new GeoDataDialog(&c,&window); },
            [&] { return new OutboundDialog(&c,&window); },[&] { return new HotkeysDialog(&c,&window); },
            [&] { return new ProxyEditorDialog(&c,profile.id,&window); },[&] { return new ProxyChainDialog(&c,profile.id,&window); },
            [&] { return new ProtocolSettingsDialog(&c,&window); },[&] { return new ProxyBypassDialog(&c,&window); },
            [&] { return new CoreUpdateDialog(&c,&window); },[&] { return new RemoteBackupDialog(&c,&window); },[&] { return new LocalBackupDialog(&c,&window); }
        };
        const auto output=qEnvironmentVariable("BANAPIG_UI_SCREENSHOTS"); if (!output.isEmpty()) QDir().mkpath(output);
        QStringList faces;
        if (QGuiApplication::platformName()=="windows") { QTextLayout text(QStringLiteral("设置中文 YouTube"),window.font()); text.beginLayout(); text.createLine(); text.endLayout(); for (const auto& run:text.glyphRuns()) if (run.rawFont().isValid()&&!faces.contains(run.rawFont().familyName())) faces.append(run.rawFont().familyName()); QVERIFY2(faces.contains(QFontInfo(UiTheme::bodyFont()).family(),Qt::CaseInsensitive),qUtf8Printable(faces.join(','))); }
        if (!output.isEmpty()) QVERIFY(writeAtomic(output+"/context.json",QJsonDocument(QJsonObject{{"dpr",window.devicePixelRatioF()},{"platform",QGuiApplication::platformName()},{"font",QFontInfo(window.font()).family()},{"glyph_families",QJsonArray::fromStringList(faces)}}).toJson()).ok);
        for (const auto& theme:QStringList{"light","dark","contrast"}) for (const int scale:{100,120}) {
            UiTheme::setPreferences(theme=="contrast"?"light":theme,scale); if (theme=="contrast") UiTheme::applyAppearance(Qt::ColorScheme::Light,true);
            int index=0;
            for (const auto& create:factories) {
                QPointer<QDialog> dialog=create(); dialog->resize(qMin(dialog->width(),780),qMin(dialog->height(),500)); dialog->show(); QCoreApplication::processEvents();
                // 先验证角色初始化，再主动缩窄，检查真实缩放后的操作区。
                const auto limit=QGuiApplication::primaryScreen()->availableGeometry().size();
                QVERIFY(dialog->width()<=limit.width()&&dialog->height()<=limit.height());
                dialog->resize(780,500);QTest::qWait(30);
                QVERIFY2(dialog->width()<=800&&dialog->height()<=520,qUtf8Printable(QString("%1 %2 %3: %4x%5").arg(dialog->objectName(),theme).arg(scale).arg(dialog->width()).arg(dialog->height())));
                if(dialog->objectName()=="proxyEditorDialog") {
                    auto* list=dialog->findChild<QWidget*>("proxyEditorTabs");auto* note=dialog->findChild<QLabel*>("proxyEditScope");
                    QVERIFY(list&&note);QTRY_VERIFY(list->isVisible());
                    QVERIFY(note->height()<=note->fontMetrics().height()+UiTheme::Spacing2);
                    QVERIFY(list->height()>dialog->height()/2);
                }
                for (auto* button:dialog->findChildren<QPushButton*>()) if (button->isVisible()) QVERIFY2(button->width()>=button->minimumSizeHint().width(),qUtf8Printable(dialog->objectName()+"/"+button->text()+" clipped"));
                for (auto* scroll:dialog->findChildren<QScrollArea*>()) if (scroll->isVisible())
                    QVERIFY2(scroll->horizontalScrollBar()->maximum()==0,
                             qUtf8Printable(QString("%1/%2 %3 %4%% horizontal overflow: %5")
                                 .arg(dialog->objectName(),scroll->objectName(),theme).arg(scale)
                                 .arg(scroll->horizontalScrollBar()->maximum())));
                if (!output.isEmpty()&&scale==120) QVERIFY(dialog->grab().save(output+QString("/%1-dialog-%2-%3.png").arg(theme).arg(index).arg(dialog->objectName())));
                ++index; dialog->reject(); QTRY_VERIFY(dialog.isNull());
            }
        }
        QCOMPARE(platform->writes,0);
    }
    void pureAppearancePreservesLiveWebsiteTest() {
        QTemporaryDir root; MockHttp server; QVERIFY(listenIsolated(server)); server.handler=[](const QByteArray& request) { if (request.startsWith("CONNECT")) { HttpResponse response; response.tunnel=true; return response; } return HttpResponse{204,{},350}; }; auto platform=std::make_shared<AppearancePlatform>(); ProfileStore store(root.path(),platform); QVERIFY(store.load().result.ok); Settings settings; settings.mixedPort=isolatedListenerPort(); QVERIFY(settings.mixedPort>0); settings.startCore=false; settings.corePath=QString(BANAPIG_SOURCE_DIR)+"/cores/mihomo.exe"; QVERIFY(store.save(settings,{}).ok); const auto path=root.path()+"/source.yaml"; QVERIFY(writeAtomic(path,QString("proxies: [{name: n1, type: http, server: 127.0.0.1, port: %1}]\nproxy-groups: [{name: Test, type: select, proxies: [n1]}]\nrules: ['MATCH,DIRECT']\n").arg(server.serverPort()).toUtf8()).ok); AppController c(root.path(),true,nullptr,platform,{{"fixture","Fixture","http://example.test/fixture","F"}}); QSignalSpy initialized(&c,&AppController::initialized),finished(&c,&AppController::operationFinished); c.initialize(); QTRY_COMPARE(initialized.size(),1); c.importFile("Appearance",path); QTRY_COMPARE(finished.size(),1); QVERIFY(finished[0][0].toBool()); c.activateProfile(c.profiles()[0].id); QTRY_COMPARE_WITH_TIMEOUT(finished.size(),2,15000); QVERIFY2(finished[1][0].toBool(),qUtf8Printable(finished[1][1].toString())); MainWindow window(&c); window.show(); window.setPage(7); QTRY_COMPARE(c.websiteNode("n1"),QString("n1")); c.startWebsiteTests("n1","fixture"); QVERIFY(c.websiteTests()->running()); const auto generation=c.state().generation; const auto pid=c.coreProcessId(); auto desired=c.settings(); desired.appearance="dark"; desired.textScale=110; c.updateSettings(desired); QTRY_COMPARE(finished.size(),3); QVERIFY(finished[2][0].toBool()); QCOMPARE(c.state().generation,generation); QCOMPARE(c.coreProcessId(),pid); QCOMPARE(c.websiteTests()->node(),QString("n1")); QTRY_VERIFY_WITH_TIMEOUT(!c.websiteTests()->running(),6000); QCOMPARE(c.websiteTests()->result("fixture").status,WebsiteResult::Responded); QSignalSpy exited(&c,&AppController::exitReady); c.requestExit(); QTRY_COMPARE_WITH_TIMEOUT(exited.size(),1,10000); QCOMPARE(platform->writes,0);
    }
};
QTEST_MAIN(AppearancePrefsTests)
#include "AppearancePrefsTests.moc"
