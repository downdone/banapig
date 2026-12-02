#include <QtTest>
#include "app/AppController.h"
#include "domain/Validation.h"
#include "platform/GlobalHotkeys.h"
#include "profile/WebDavClient.h"
#include "profile/ProfileStore.h"
#include "ui/SettingsDnsSection.h"
#include "ui/MainWindow.h"
#include "ui/DnsDialog.h"
#include "ui/ViewIds.h"
#include "ui/Route.h"
#include "ui/WidgetStyle.h"
#include "ui/UiTheme.h"
#include <QComboBox>
#include <QDialog>
#include <QLabel>
#include <QPushButton>
#include <QStackedWidget>
#include <QTemporaryDir>
#include <QScrollArea>
#include <QPlainTextEdit>
using namespace banapig;
class SettingsDnsTests final : public QObject {
    Q_OBJECT
    static void shot(QWidget* widget,const QString& name) {
        const auto path=qEnvironmentVariable("BANAPIG_UI_SCREENSHOTS");if(path.isEmpty())return;
        QVERIFY(QDir().mkpath(path));QVERIFY(widget->grab().save(path+"/"+name+".png"));
    }
private slots:
    void initTestCase() {WidgetStyle::install();UiTheme::install();}
    void selectionIsExplicitAndRemovedObjectsDoNotRetarget() {
        QTemporaryDir dir;AppController controller(dir.path(),true);QSignalSpy init(&controller,&AppController::initialized);controller.initialize();QTRY_COMPARE(init.size(),1);
        Profile first;first.id=newId();first.name="配置甲";Profile second;second.id=newId();second.name="配置乙";second.dnsOverrideEnabled=true;
        auto& profiles=const_cast<QVector<Profile>&>(controller.profiles());profiles={first,second};
        SettingsDnsSection section(&controller);section.show();auto* combo=section.findChild<QComboBox*>("settingsDnsProfile");auto* edit=section.findChild<QPushButton*>("settingsDnsRow");
        QCOMPARE(section.selectedProfile(),QString());QVERIFY(!edit->isEnabled());
        QSignalSpy requests(&section,&SettingsDnsSection::editRequested);combo->setCurrentIndex(combo->findData(second.id));edit->click();QCOMPARE(requests.size(),1);QCOMPARE(requests.first().first().toString(),second.id);QCOMPARE(section.findChild<QLabel*>("settingsDnsSummary")->text(),QString("自定义 DNS 覆盖"));
        profiles={first};controller.profilesChanged();QCOMPARE(section.selectedProfile(),QString());QVERIFY(!edit->isEnabled());
        profiles.clear();controller.profilesChanged();QVERIFY(section.findChild<QPushButton*>("settingsDnsImport")->isVisible());QVERIFY(!combo->isVisible());QVERIFY(!edit->isVisible());
        QSignalSpy imports(&section,&SettingsDnsSection::importRequested);section.findChild<QPushButton*>("settingsDnsImport")->click();QCOMPARE(imports.size(),1);
    }
    void activeProfileAndEditingKeepSettingsContext() {
        QTemporaryDir dir;auto platform=createPlatformServices();ProfileStore store(dir.path(),platform);QVERIFY(store.load().result.ok);
        Settings settings;settings.startCore=false;settings.desiredProxy=false;
        Profile profile;profile.id=newId();profile.name="DNS 对象";profile.sourceType="file";
        const auto prepared=store.prepare(profile,"dns: {enable: true, nameserver: ['https://dns.example.test/dns-query']}\nrules: ['MATCH,DIRECT']\n",settings,19090,QString(64,'x'));QVERIFY(prepared.result.ok);profile=prepared.profile;QVERIFY(store.save(settings,{profile}).ok);
        AppController controller(dir.path(),true,nullptr,platform);QSignalSpy init(&controller,&AppController::initialized);controller.initialize();QTRY_COMPARE(init.size(),1);const_cast<AppState&>(controller.state()).activeProfile=profile.id;
        MainWindow window(&controller);window.show();window.navigate(Route{ViewIds::Settings});auto* section=window.findChild<SettingsDnsSection*>();QVERIFY(section);QCOMPARE(section->selectedProfile(),profile.id);
        auto* scroll=window.findChild<QScrollArea*>("settingsDirectoryScroll");scroll->ensureWidgetVisible(section);QCoreApplication::processEvents();shot(&window,"dns-target");
        // A DNS editor already opened by another entry must be revealed, never reparented or duplicated.
        auto* original=new DnsDialog(&controller,profile.id,&window);window.presentTask(original,"dns-fixture");
        for(auto* item:window.findChildren<QPushButton*>("taskBack"))if(item->isVisible()){item->click();break;}
        auto* edit=section->findChild<QPushButton*>("settingsDnsRow");QVERIFY(edit->isEnabled());edit->click();QCOMPARE(window.page(),6);
        QPointer<QDialog> editor=window.findChild<QDialog*>("dnsDialog");QVERIFY(editor&&editor->isVisible());QVERIFY(!editor->isWindow());QVERIFY(editor->windowTitle().contains(profile.name));
        QTRY_VERIFY(!editor->findChild<QLabel*>("dnsHint")->text().contains("正在读取"));
        auto* inherited=editor->findChild<QPlainTextEdit*>("inheritedDnsPreview");QVERIFY(inherited&&inherited->isVisible()&&inherited->isReadOnly());QVERIFY(inherited->toPlainText().contains("dns.example.test"));shot(&window,"dns-editor");
        QPushButton* back=nullptr;for(auto* item:window.findChildren<QPushButton*>("taskBack"))if(item->isVisible())back=item;QVERIFY(back);back->click();QTRY_VERIFY(section->isVisible());QCOMPARE(window.page(),6);QCOMPARE(section->selectedProfile(),profile.id);
        edit->click();QCOMPARE(window.findChildren<QDialog*>("dnsDialog").size(),1);QCOMPARE(window.findChild<QDialog*>("dnsDialog"),editor.data());
    }
};
int runSettingsDnsTests(int argc,char** argv) {SettingsDnsTests test;QTEST_SET_MAIN_SOURCE_PATH return QTest::qExec(&test,argc,argv);}
#include "SettingsDnsTests.moc"
