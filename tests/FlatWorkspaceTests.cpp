#include "app/AppController.h"
#include "domain/Validation.h"
#include "ui/MainWindow.h"
#include "ui/MainWindowSettings.h"
#include "ui/SettingsDisclosure.h"
#include "ui/PrivilegeServicePanel.h"
#include "ui/TunDialog.h"
#include "ui/InlineTaskSection.h"
#include "ui/FeedbackSync.h"
#include "UiTestHelpers.h"
#include "ui/NodeRowDelegate.h"
#include "ui/NodeRowModel.h"
#include "ui/NodeRowView.h"
#include "ui/ProfileCardWidget.h"
#include "ui/TaskWorkspace.h"
#include "ui/ProfileTaskWindow.h"
#include "ui/TaskDialog.h"
#include "ui/YamlFormEditor.h"
#include "ui/DialogDraftGuard.h"
#include "ui/ViewIds.h"
#include "ui/ImportDialog.h"
#include "ui/CoreUpdateDialog.h"
#include "ui/GeoDataDialog.h"
#include "ui/TaskEmbedding.h"
#include <QDialogButtonBox>
#include "ui/ProxyBypassDialog.h"
#include "ui/BackupDialog.h"
#include "ui/LocalBackupDialog.h"
#include "ui/BackupPlanEditor.h"
#include "ui/RemoteBackupDialog.h"
#include "ui/HotkeysDialog.h"
#include "ui/DnsDialog.h"
#include "ui/OutboundDialog.h"
#include "app/OutboundDiagnostics.h"
#include "ui/UiTheme.h"
#include "profile/ProfileStore.h"
#include "common/AtomicFile.h"
#include <QtTest>
#include <QTemporaryDir>
#include <QStackedWidget>
#include <QToolButton>
#include <QPushButton>
#include <QPlainTextEdit>
#include <QLineEdit>
#include <QListView>
#include <QListWidget>
#include <QLabel>
#include <QDialogButtonBox>
#include <QTabBar>
#include <QTabWidget>
#include <QCheckBox>
#include <QMessageBox>
#include <QMenu>
#include <QScrollArea>
#include <QScrollBar>
#include <QSpinBox>
#include <QVBoxLayout>
#include <QStandardItemModel>
#include <QTableWidget>
#include <QSet>
#include "platform/GlobalHotkeys.h"
#include "profile/WebDavClient.h"
#include "profile/SubscriptionDownloader.h"
using namespace banapig;
class DismissTestHost final:public QWidget,public TaskDismissHost {
public:
    explicit DismissTestHost(bool value,QWidget* parent=nullptr):QWidget(parent),handled(value){}
    bool handled;int calls=0;
    bool handleTaskDismiss()override{++calls;return handled;}
};
class WorkspacePlatform final:public PlatformServices {
public:
    bool networkServiceFixture=false;int writes=0;
    Result tunServiceInfo(bool=false)override{return networkServiceFixture?Result{true,{},{{"installed",true},{"running",true},{"core_matches",true},{"client_core_matches",true},{"wireguard",true}}}:Result::fail("此平台不支持网络权限服务");}
    Result readProxy() override { return {true,{},{{"flags",1},{"server",""},{"bypass",""},{"pac",""}}}; }
    Result writeProxy(const QJsonObject&) override { ++writes;return Result::fail("prohibited"); }
    QJsonObject proxyTarget(int) const override { return {}; }
    bool proxyEnabled(const QJsonObject&) const override { return false; }
    Result autoStart(bool,const QString&) override { ++writes;return Result::fail("prohibited"); }
    Result readAutoStart(const QString&) override { return {true,{},{{"enabled",false}}}; }
    Result seal(const QByteArray& bytes,QByteArray& out) override { out=bytes; return {}; }
    Result open(const QByteArray& bytes,QByteArray& out) override { out=bytes; return {}; }
    Result secureDirectory(const QString& path) override { return QDir().mkpath(path)?Result{}:Result::fail("mkdir"); }
    Result attachChild(qint64) override { return Result::fail("prohibited"); }
    Result ownsTcpPort(qint64,int) override { return Result::fail("prohibited"); }
};
class FlatWorkspaceTests final:public QObject {
    Q_OBJECT
    static void answer(QMessageBox::StandardButton button) { QTimer::singleShot(0,[button] { if (auto* box=qobject_cast<QMessageBox*>(QApplication::activeModalWidget())) box->button(button)->click(); }); }
    static void snapshot(QWidget* widget,const QString& name) { const auto out=qEnvironmentVariable("BANAPIG_UI_SCREENSHOTS"); if (!out.isEmpty()) { QDir().mkpath(out); QVERIFY(widget->grab().save(out+"/u12-"+name+".png")); } }
private slots:
    void embeddingHidesOnlyOwnedCloseAndKeepsLateApply() {
        QWidget host;auto* layout=new QVBoxLayout(&host);auto* editor=new TaskDialog;
        auto* body=new QVBoxLayout(editor);auto* box=new QDialogButtonBox(QDialogButtonBox::Close|QDialogButtonBox::Apply|QDialogButtonBox::Cancel);body->addWidget(box);
        auto* apply=box->button(QDialogButtonBox::Apply);apply->hide();
        auto* nested=new QDialog(editor);auto* nestedLayout=new QVBoxLayout(nested);auto* nestedBox=new QDialogButtonBox(QDialogButtonBox::Close);nestedLayout->addWidget(nestedBox);
        embedTaskEditor(editor,&host);layout->addWidget(editor);host.show();editor->show();QCoreApplication::processEvents();
        QVERIFY(box->button(QDialogButtonBox::Close)->isHidden());QVERIFY(box->button(QDialogButtonBox::Cancel)->isVisible());
        QVERIFY(!nestedBox->button(QDialogButtonBox::Close)->isHidden());apply->show();QVERIFY(apply->isVisible());
        auto* readOnly=new TaskDialog;auto* readOnlyLayout=new QVBoxLayout(readOnly);auto* closeOnly=new QDialogButtonBox(QDialogButtonBox::Close);readOnlyLayout->addWidget(closeOnly);
        embedTaskEditor(readOnly,&host);layout->addWidget(readOnly);QVERIFY(closeOnly->isHidden());
    }
    void geoTaskUsesOneSurfaceAndReturnsToSettings() {
        QTemporaryDir root;auto platform=std::make_shared<WorkspacePlatform>();AppController controller(root.path(),true,nullptr,platform);
        QSignalSpy initialized(&controller,&AppController::initialized);controller.initialize();QTRY_COMPARE(initialized.size(),1);
        MainWindow window(&controller);window.resize(940,760);window.show();window.setPage(6);
        auto* entry=window.findChild<QPushButton*>("settingsGeoRow");QVERIFY(entry);entry->click();
        auto* task=window.findChild<GeoDataDialog*>();QVERIFY(task&&task->isVisible()&&!task->isWindow());
        auto* surface=task->findChild<QWidget*>("taskSection");QVERIFY(surface);QTRY_VERIFY(surface->mapTo(task,QPoint()).y()<=UiTheme::Spacing5);
        auto* hint=task->findChild<QLabel*>("geoDataHint");QTRY_VERIFY(hint->text().contains("尚无"));
        QVERIFY(banapig::test::requireChild<QTableWidget>(task,"geoDataTable")->isHidden());
        for(const auto& theme:{QString("light"),QString("dark")}) {
            UiTheme::setPreferences(theme,120);window.resize(840,620);QCoreApplication::processEvents();
            for(auto* scroll:window.findChildren<QScrollArea*>())if(scroll->isVisible())QCOMPARE(scroll->horizontalScrollBar()->maximum(),0);
            snapshot(&window,"geo-task-"+theme);
        }
        for(auto* back:window.findChildren<QPushButton*>("taskBack"))if(back->isVisible()){back->click();break;}
        QVERIFY(banapig::test::requireChild<QScrollArea>(&window,"settingsDirectoryScroll")->isVisible());QCOMPARE(platform->writes,0);
    }
    void rootCoreFieldsPathAndFilesKeepOneDraft() {
        QTemporaryDir root;auto platform=std::make_shared<WorkspacePlatform>();AppController controller(root.path(),true,nullptr,platform);
        QSignalSpy init(&controller,&AppController::initialized);controller.initialize();QTRY_COMPARE(init.size(),1);
        MainWindow window(&controller);window.resize(940,700);window.show();window.setPage(6);
        auto* directory=window.findChild<QWidget*>("settingsDirectory");
        QWidget* coreSection=nullptr;
        for(auto* group:directory->findChildren<QWidget*>("settingsGroup"))if(group->property("settingsGroup")=="core")coreSection=group;
        QVERIFY(coreSection);
        auto* version=coreSection->findChild<QLabel*>("settingValue");QVERIFY(version);
        QTRY_VERIFY(version->isVisible());QCOMPARE(version->text(),QString("未运行"));
        QTRY_VERIFY(version->width()>=version->fontMetrics().horizontalAdvance(version->text()));
        auto* filesSection=banapig::test::requireChild<QWidget>(&window,"settingsFilesSection");
        for(auto* item:directory->findChildren<QWidget*>("settingRow"))
            if(item->property("settingSearchName")=="当前激活配置")QVERIFY(filesSection->isAncestorOf(item)&&!coreSection->isAncestorOf(item));
        auto* log=banapig::test::requireChild<QComboBox>(&window,"coreLogLevel");
        auto* ipv6=banapig::test::requireChild<QComboBox>(&window,"ipv6Mode");
        auto* delay=banapig::test::requireChild<QComboBox>(&window,"unifiedDelayMode");
        for(auto* field:{log,ipv6,delay})QVERIFY(directory->isAncestorOf(field)&&field->isVisible());
        QVERIFY(!window.findChild<QPushButton*>("settingsCoreRow"));QVERIFY(!window.findChild<QPushButton*>("settingsToolsRow"));
        auto* path=banapig::test::requireChild<QLineEdit>(&window,"customCorePath");
        auto* disclosure=window.findChild<SettingsDisclosure*>("settingsCorePathDisclosure");QVERIFY(disclosure);
        QVERIFY(!disclosure->isExpanded());QVERIFY(!path->isVisible());
        const auto saved=controller.settings().corePath;const auto generation=controller.state().generation;
        disclosure->toggle()->click();path->setText("draft-core-path");disclosure->toggle()->click();
        QVERIFY(!disclosure->isExpanded());QCOMPARE(path->text(),QString("draft-core-path"));
        window.setPage(0);window.setPage(6);QCOMPARE(window.findChild<QLineEdit*>("customCorePath"),path);
        auto* search=window.findChild<QLineEdit*>("settingsSearch");search->setText("mihomo 文件");QTest::keyClick(search,Qt::Key_Return);
        QTRY_VERIFY(disclosure->isExpanded());QVERIFY(path->isVisible());QCOMPARE(path->text(),QString("draft-core-path"));
        QVERIFY(banapig::test::requireChild<QScrollArea>(&window,"settingsDirectoryScroll")->isVisible());
        QCOMPARE(controller.settings().corePath,saved);QCOMPARE(controller.state().generation,generation);
        banapig::test::requireChild<QPushButton>(&window,"discardNetworkSettings")->click();QCOMPARE(path->text(),saved);
        search->clear();
        auto* scroll=window.findChild<QScrollArea*>("settingsDirectoryScroll");
        for(const auto& theme:{QString("light"),QString("dark")}) {
            UiTheme::setPreferences(theme,120);window.resize(840,620);scroll->ensureWidgetVisible(disclosure);
            QCoreApplication::processEvents();QCOMPARE(scroll->horizontalScrollBar()->maximum(),0);
            snapshot(&window,"settings-core-root-"+theme);
        }
        UiTheme::setPreferences("light",100);
        window.navigate(Route{ViewIds::Settings,2});QCoreApplication::processEvents();
        const int previousMaximum=scroll->verticalScrollBar()->maximum();
        scroll->verticalScrollBar()->setValue(0);window.resize(840,760);
        QTRY_VERIFY(scroll->verticalScrollBar()->maximum()!=previousMaximum);
        QTRY_VERIFY(!scroll->property("settingsAnchorGroup").isValid());
        QCOMPARE(scroll->verticalScrollBar()->value(),0);
    }

    void rootBackupPlansOwnDraftsAndHistoriesHaveNoForms() {
        QTemporaryDir root;auto platform=std::make_shared<WorkspacePlatform>();AppController c(root.path(),true,nullptr,platform);
        QSignalSpy init(&c,&AppController::initialized);c.initialize();QTRY_COMPARE(init.size(),1);
        MainWindow window(&c);window.resize(940,760);window.show();window.setPage(6);
        auto* section=banapig::test::requireChild<QWidget>(&window,"settingsBackupSection");
        auto* local=section->findChild<BackupPlanEditor*>("localBackupPlan");auto* remote=section->findChild<BackupPlanEditor*>("remoteBackupPlan");
        QVERIFY(local&&remote);QCOMPARE(section->findChildren<BackupPlanEditor*>().size(),2);QVERIFY(!local->isWindow()&&!remote->isWindow());
        QVERIFY(local->findChildren<QScrollArea*>().isEmpty());QVERIFY(remote->findChildren<QScrollArea*>().isEmpty());
        auto* password=local->findChild<QLineEdit*>("localBackupPassword");password->setText("retained-local-draft");
        banapig::test::requireChild<QLineEdit>(local,"localBackupConfirm")->setText(password->text());
        banapig::test::requireChild<QPushButton>(local,"localBackupHistory")->click();
        auto* history=window.findChild<LocalBackupDialog*>();QVERIFY(history&&history->isVisible());QVERIFY(!history->isWindow());QVERIFY(!history->findChild<QLineEdit*>());
        for(auto* back:window.findChildren<QPushButton*>("taskBack"))if(back->isVisible()){back->click();break;}
        QCOMPARE(section->findChild<BackupPlanEditor*>("localBackupPlan"),local);QCOMPARE(password->text(),QString("retained-local-draft"));
        banapig::test::requireChild<QPushButton>(remote,"remoteBackupHistory")->click();
        auto* remoteHistory=window.findChild<RemoteBackupDialog*>();QVERIFY(remoteHistory&&remoteHistory->isVisible());QVERIFY(!remoteHistory->findChild<QLineEdit*>());
        for(auto* back:window.findChildren<QPushButton*>("taskBack"))if(back->isVisible()){back->click();break;}
        banapig::test::requireChild<QPushButton>(local,"discardBackupPlan")->click();QCOMPARE(password->text(),QString());
        auto* scroll=window.findChild<QScrollArea*>("settingsDirectoryScroll");
        for(const auto& theme:{QString("light"),QString("dark")}) {
            UiTheme::setPreferences(theme,120);window.resize(840,620);QCoreApplication::processEvents();
            const auto alignTop=[scroll](QWidget* target){scroll->verticalScrollBar()->setValue(target->mapTo(scroll->widget(),QPoint()).y());QCoreApplication::processEvents();};
            alignTop(section);QCOMPARE(scroll->horizontalScrollBar()->maximum(),0);snapshot(&window,"settings-backup-plans-"+theme);
            banapig::test::requireChild<SettingsDisclosure>(local,"settingsDisclosure")->setExpanded(true);alignTop(local);
            QCOMPARE(scroll->horizontalScrollBar()->maximum(),0);snapshot(&window,"settings-backup-local-"+theme);
            banapig::test::requireChild<SettingsDisclosure>(local,"settingsDisclosure")->setExpanded(false);
            banapig::test::requireChild<SettingsDisclosure>(remote,"settingsDisclosure")->setExpanded(true);
            QTRY_VERIFY(local->height()<=local->sizeHint().height()+UiTheme::Spacing3);alignTop(remote);
            QCOMPARE(scroll->horizontalScrollBar()->maximum(),0);snapshot(&window,"settings-backup-remote-"+theme);
            banapig::test::requireChild<SettingsDisclosure>(remote,"settingsDisclosure")->setExpanded(false);
        }
        UiTheme::setPreferences("light",100);
        QVERIFY(!window.findChild<QPushButton*>("settingsBackupRow"));
    }
    void rootHotkeysAndAssociationStayInTheirSections() {
        QTemporaryDir root;auto platform=std::make_shared<WorkspacePlatform>();
        AppController controller(root.path(),true,nullptr,platform);QSignalSpy init(&controller,&AppController::initialized);
        controller.initialize();QTRY_COMPARE(init.size(),1);
        MainWindow window(&controller);window.resize(940,760);window.show();window.setPage(6);
        auto* card=banapig::test::requireChild<QWidget>(&window,"settingsHotkeysSection");
        auto* section=card->findChild<InlineTaskSection*>("settingsHotkeysEditor");QVERIFY(section);
        QVERIFY(!section->editor());auto* disclosure=section->findChild<SettingsDisclosure*>();QVERIFY(disclosure&&!disclosure->isExpanded());
        auto* initialScroll=window.findChild<QScrollArea*>("settingsDirectoryScroll");initialScroll->ensureWidgetVisible(card);QCoreApplication::processEvents();snapshot(&window,"settings-hotkeys-collapsed");
        auto* editor=qobject_cast<HotkeysDialog*>(section->revealEditor());QVERIFY(editor);QVERIFY(!editor->isWindow());
        QCOMPARE(editor->findChildren<QLineEdit*>().size(),7);QVERIFY(!editor->findChild<QScrollArea*>());
        auto* input=editor->findChild<QLineEdit*>("showWindowHotkey");input->setText("Ctrl+Alt+K");
        auto* scroll=window.findChild<QScrollArea*>("settingsDirectoryScroll");scroll->ensureWidgetVisible(card);
        QCoreApplication::processEvents();
        const int column=input->mapTo(editor,QPoint()).x();
        for(auto* field:editor->findChildren<QLineEdit*>())QCOMPARE(field->mapTo(editor,QPoint()).x(),column);
        QCOMPARE(banapig::test::requireChild<QPushButton>(editor,"saveHotkeys")->text(),QString("应用快捷键"));
        snapshot(&window,"settings-hotkeys-inline");
        input->setFocus();QTest::keyClick(input,Qt::Key_Escape);
        QVERIFY(!QApplication::activeModalWidget());QCOMPARE(input->text(),QString("Ctrl+Alt+K"));
        QVERIFY(!disclosure->isExpanded());QCOMPARE(section->revealEditor(),editor);
        window.setPage(0);window.setPage(6);QCOMPARE(card->findChild<HotkeysDialog*>(),editor);
        QCOMPARE(input->text(),QString("Ctrl+Alt+K"));banapig::test::requireChild<QPushButton>(editor,"discardHotkeys")->click();
        QCOMPARE(input->text(),QString());QVERIFY(!banapig::test::requireChild<QDialogButtonBox>(editor,"hotkeyActions")->isVisible());
        auto* protocol=banapig::test::requireChild<QWidget>(&window,"protocolSettingsDialog");
        QVERIFY(!protocol->isWindow());QVERIFY(protocol->property("inlineOptions").toBool());
        QWidget* startup=nullptr;for(auto* widget:window.findChildren<QWidget*>("settingsGroup"))if(widget->property("settingsGroup")=="general")startup=widget;
        QVERIFY(startup&&startup->isAncestorOf(protocol));
        scroll->ensureWidgetVisible(startup);QCoreApplication::processEvents();snapshot(&window,"settings-startup-inline");
        QVERIFY(!window.findChild<QPushButton*>("configureUrlProtocol"));QVERIFY(!window.findChild<QPushButton*>("settingsHotkeysRow"));
    }

    void inlineBypassObservedUpdatesRefreshOnlyCleanDrafts() {
        QTemporaryDir root;auto platform=std::make_shared<WorkspacePlatform>();AppController controller(root.path(),true,nullptr,platform);
        QSignalSpy init(&controller,&AppController::initialized);controller.initialize();QTRY_COMPARE(init.size(),1);
        MainWindow window(&controller);window.show();window.setPage(6);
        auto* host=window.findChild<InlineTaskSection*>("settingsBypassSection");QVERIFY(host);
        QPointer<QDialog> editor=host->revealEditor();QVERIFY(editor);
        auto* input=editor->findChild<QPlainTextEdit*>("proxyBypassEditor");
        controller.updateProxyBypass("*.external.test");QTRY_COMPARE(controller.settings().proxyBypass,QString("*.external.test"));
        QCOMPARE(input->toPlainText(),QString("*.external.test"));QCOMPARE(host->editor(),editor.data());
        input->setPlainText("*.local-draft.test");controller.updateProxyBypass("*.second.test");
        QTRY_COMPARE(controller.settings().proxyBypass,QString("*.second.test"));QCOMPARE(input->toPlainText(),QString("*.local-draft.test"));
        QVERIFY(!banapig::test::requireChild<QPushButton>(editor,"saveProxyBypass")->isEnabled());
        auto* discard=editor->findChild<QPushButton*>("discardProxyBypass");QVERIFY(discard->isEnabled());QVERIFY(discard->text().contains("载入"));
        discard->click();QVERIFY(!QApplication::activeModalWidget());QCOMPARE(host->editor(),editor.data());
        QCOMPARE(input->toPlainText(),QString("*.second.test"));QVERIFY(!banapig::test::requireChild<QWidget>(editor,"proxyBypassActions")->isVisible());
    }
    void nearestTaskDismissBoundaryOwnsTheDecision() {
        DismissTestHost outer(true),inner(false,&outer);QDialog editor(&inner);
        QVERIFY(!dismissInlineTask(&editor));QCOMPARE(inner.calls,1);QCOMPARE(outer.calls,0);
        inner.handled=true;QVERIFY(dismissInlineTask(&editor));QCOMPARE(inner.calls,2);QCOMPARE(outer.calls,0);
    }
    void inlineBypassKeepsOneDraftAcrossFoldNavigationAndSave() {
        QCOMPARE(feedbackTarget(OperationId::ProxyBypassSettings).page,kSurfaceOwnedPage);
        QTemporaryDir root;auto platform=std::make_shared<WorkspacePlatform>();AppController controller(root.path(),true,nullptr,platform);
        QSignalSpy init(&controller,&AppController::initialized);controller.initialize();QTRY_COMPARE(init.size(),1);
        MainWindow window(&controller);window.show();window.setPage(6);
        auto* section=window.findChild<InlineTaskSection*>("settingsBypassSection");QVERIFY(section);QVERIFY(!section->editor());
        auto* disclosure=section->findChild<SettingsDisclosure*>();QVERIFY(disclosure);QTest::mouseClick(disclosure->toggle(),Qt::LeftButton);
        QPointer<ProxyBypassDialog> editor=window.findChild<ProxyBypassDialog*>();QVERIFY(editor&&!editor->isWindow());
        auto* input=editor->findChild<QPlainTextEdit*>("proxyBypassEditor");QVERIFY(!banapig::test::requireChild<QWidget>(editor,"proxyBypassActions")->isVisible());input->setPlainText("*.retained.test");QVERIFY(banapig::test::requireChild<QWidget>(editor,"proxyBypassActions")->isVisible());
        window.setPage(0);window.setPage(6);QCOMPARE(window.findChild<ProxyBypassDialog*>(),editor.data());QCOMPARE(input->toPlainText(),QString("*.retained.test"));
        QTest::mouseClick(disclosure->toggle(),Qt::LeftButton);QVERIFY(!disclosure->isExpanded());
        QVERIFY(disclosure->toggle()->accessibleDescription().contains("未保存"));
        QTest::mouseClick(disclosure->toggle(),Qt::LeftButton);QCOMPARE(section->editor(),editor.data());QCOMPARE(input->toPlainText(),QString("*.retained.test"));
        auto* discard=editor->findChild<QPushButton*>("discardProxyBypass");QVERIFY(discard);discard->click();
        QVERIFY(!QApplication::activeModalWidget());QCOMPARE(section->editor(),editor.data());
        QCOMPARE(input->toPlainText(),controller.settings().proxyBypass.split(';').join('\n'));input->setPlainText("*.retained.test");
        banapig::test::requireChild<QPushButton>(editor,"saveProxyBypass")->click();
        emit controller.operationFinished(true,"unrelated settings",OperationId::SettingsApply);
        QVERIFY(editor);QVERIFY(!input->isEnabled());QVERIFY(!disclosure->setExpanded(false));
        QTRY_VERIFY(editor.isNull());QTRY_VERIFY(section->editor());QCOMPARE(controller.settings().proxyBypass,QString("*.retained.test"));
        QCOMPARE(window.findChildren<ProxyBypassDialog*>().size(),1);
        QCOMPARE(section->editor()->findChild<QPlainTextEdit*>("proxyBypassEditor")->toPlainText(),QString("*.retained.test"));
        QTRY_VERIFY(!banapig::test::requireChild<QWidget>(&window,"settingsActions")->isVisible());
        banapig::test::requireChild<QScrollArea>(&window,"settingsDirectoryScroll")->ensureWidgetVisible(section);QTest::qWait(80);snapshot(&window,"bypass-inline-saved");
        auto* content=section->editor();QWidget* card=content;
        while(card&&card->property("surfaceRole").toString()!="card")card=card->parentWidget();QVERIFY(card);
        const QPoint localPoint(content->width()/2,content->height()-UiTheme::Spacing2);
        QVERIFY(!qobject_cast<QAbstractButton*>(content->childAt(localPoint)));
        const auto point=content->mapTo(card,localPoint);const auto pixels=card->grab().toImage();
        QCOMPARE(pixels.pixelColor(qRound(point.x()*pixels.devicePixelRatio()),qRound(point.y()*pixels.devicePixelRatio())),QColor(UiTheme::Surface));
    }
    void disclosurePreservesDraftAndRefusesPendingFold() {
        SettingsDisclosure section("高级参数",UiIcons::Glyph::Sliders);
        auto* editor=new QDialog(section.content());editor->setWindowFlags(Qt::Widget);
        auto* layout=new QVBoxLayout(editor);auto* input=new QLineEdit;layout->addWidget(input);section.body()->addWidget(editor);
        bool pending=false;DialogDraftGuard::protect(editor,[input]{return !input->text().isEmpty();},[&pending]{return pending;});
        section.show();QVERIFY(!section.isExpanded());
        QTest::mouseClick(section.toggle(),Qt::LeftButton);QVERIFY(section.isExpanded());input->setText("保留的草稿");
        QTest::mouseClick(section.toggle(),Qt::LeftButton);QVERIFY(!section.isExpanded());
        QTest::keyClick(section.toggle(),Qt::Key_Space);QVERIFY(section.isExpanded());QCOMPARE(input->text(),QString("保留的草稿"));
        pending=true;QVERIFY(!section.setExpanded(false));QVERIFY(section.isExpanded());QVERIFY(section.toggle()->isChecked());
        pending=false;QVERIFY(section.setExpanded(false));QCOMPARE(input->text(),QString("保留的草稿"));
        const auto count=section.content()->findChildren<QDialog*>().size();
        UiTheme::setPreferences("dark",120);QCOMPARE(section.content()->findChildren<QDialog*>().size(),count);
    }
    void rootServiceIsUniqueAndTunActionsBelongToItsCard() {
        QCOMPARE(feedbackTarget(OperationId::TunSettings).page,kSurfaceOwnedPage);
        QTemporaryDir root;auto platform=std::make_shared<WorkspacePlatform>();platform->networkServiceFixture=true;AppController controller(root.path(),true,nullptr,platform);
        QSignalSpy init(&controller,&AppController::initialized);controller.initialize();QTRY_COMPARE(init.size(),1);
        MainWindow window(&controller);window.resize(1040,720);window.show();window.setPage(6);
        const auto panels=window.findChildren<PrivilegeServicePanel*>();QCOMPARE(panels.size(),1);
        auto* tun=window.findChild<TunDialog*>("tunDialog");QVERIFY(tun);QVERIFY(tun->findChildren<PrivilegeServicePanel*>().isEmpty());
        auto* section=window.findChild<QWidget*>("settingsNetworkServiceSection");QVERIFY(section);QVERIFY(section->isAncestorOf(panels.first()));
        auto* apply=tun->findChild<QPushButton*>("applyTunOptions");QVERIFY(apply);
        QWidget* card=apply;while(card&&!card->property("settingsCard").toBool())card=card->parentWidget();
        QVERIFY(card);QVERIFY(tun->isAncestorOf(card));QVERIFY(card->isAncestorOf(tun->findChild<QCheckBox*>("tunEnabledDraft")));
        auto* advanced=tun->findChild<SettingsDisclosure*>("tunAdvancedSection");QVERIFY(advanced);QVERIFY(!advanced->isExpanded());
        QVERIFY(advanced->setExpanded(true));QVERIFY(advanced->content()->isAncestorOf(tun->findChild<QPlainTextEdit*>("tunExcludeRoutes")));
        auto* mtu=tun->findChild<QSpinBox*>("tunMtu");QVERIFY(mtu);const auto originalMtu=mtu->value();mtu->setValue(originalMtu+1);
        QTest::keyClick(tun,Qt::Key_Escape);QVERIFY(!QApplication::activeModalWidget());QVERIFY(!advanced->isExpanded());QCOMPARE(mtu->value(),originalMtu+1);
        advanced->setExpanded(true);banapig::test::requireChild<QPushButton>(tun,"discardTunOptions")->click();QCOMPARE(mtu->value(),originalMtu);
        mtu->setValue(originalMtu+1);const_cast<Settings&>(controller.settings()).tunMtu=originalMtu+2;controller.stateChanged();
        auto* discard=tun->findChild<QPushButton*>("discardTunOptions");QVERIFY(discard->isEnabled());QVERIFY(discard->text().contains("载入"));QCOMPARE(mtu->value(),originalMtu+1);QVERIFY(!apply->isEnabled());
        discard->click();QCOMPARE(mtu->value(),originalMtu+2);QVERIFY(!discard->isVisible());QCOMPARE(platform->writes,0);
        auto* scroll=window.findChild<QScrollArea*>("settingsDirectoryScroll");QVERIFY(scroll);scroll->ensureWidgetVisible(tun);QTest::qWait(80);
        auto* title=card->findChild<QLabel*>("sectionTitle");QVERIFY(title);
        QVERIFY2(title->geometry().top()<=UiTheme::Spacing4*2,qUtf8Printable(QString::number(title->geometry().top())));
        snapshot(&window,"network-unique-root");
    }
    void cleanup() { UiTheme::setPreferences("system",100); }
    void diagnosticWorkspaceDestructionClearsSnapshots() {
        QTemporaryDir root; auto platform=std::make_shared<WorkspacePlatform>(); AppController controller(root.path(),true,nullptr,platform);
        QSignalSpy initialized(&controller,&AppController::initialized); controller.initialize(); QTRY_COMPARE(initialized.size(),1);
        auto* window=new MainWindow(&controller); window->show(); window->setPage(7); banapig::test::requireChild<QPushButton>(window,"websiteDiagnostics")->click();
        QPointer<OutboundDialog> diagnostic=window->findChild<OutboundDialog*>(); QVERIFY(diagnostic);
        auto* service=diagnostic->findChild<QTabWidget*>("outboundTabs"); service->setCurrentIndex(1);
        auto* state=const_cast<OutboundDiagnostics*>(controller.outboundDiagnostics());
        const_cast<QJsonObject&>(state->result())={{"kind","services"},{"route","direct"},{"services",QJsonArray{QJsonObject{{"id","youtube"},{"name","YouTube"},{"state","unknown"},{"http_status",403},{"target","https://example.test/check"}}}}}; state->changed();
        banapig::test::requireChild<QTableWidget>(diagnostic,"serviceDiagnosticsTable")->selectRow(0); banapig::test::requireChild<QPushButton>(diagnostic,"viewServiceEvidence")->click();
        QPointer<QDialog> evidence=window->findChild<QDialog*>("serviceEvidenceSnapshot"); QVERIFY(evidence&&evidence->isVisible()&&!evidence->isWindow());
        delete window; QVERIFY(diagnostic.isNull()); QVERIFY(evidence.isNull()); QVERIFY(state->result().isEmpty()); QVERIFY(!state->busy());
    }
    void compactRowsKeepSeparateMouseTargets() {
        for (int scale:{100,120}) {
            UiTheme::setPreferences("dark",scale);
            QStandardItemModel model(1,1); const auto index=model.index(0,0);
            model.setData(index,"日本 · 示例线路"); model.setData(index,1,NodeRowModel::RowKind);
            NodeRowView view; view.setModel(&model); view.setItemDelegate(new NodeRowDelegate(&view)); view.setTestEnabled(true); view.resize(500,120); view.show(); QCoreApplication::processEvents();
            QSignalSpy selections(&view,&QListView::clicked); int tests=0,details=0;
            view.delayClicked=[&](const QModelIndex&) { ++tests; }; view.infoClicked=[&](const QModelIndex&) { ++details; };
            const auto row=view.visualRect(index);
            QTest::mouseClick(view.viewport(),Qt::LeftButton,{},NodeRowDelegate::delayRect(row).center()); QCOMPARE(tests,1); QCOMPARE(details,0); QCOMPARE(selections.size(),0);
            QTest::mouseClick(view.viewport(),Qt::LeftButton,{},NodeRowDelegate::infoRect(row).center()); QCOMPARE(tests,1); QCOMPARE(details,1); QCOMPARE(selections.size(),0);
            QTest::mouseClick(view.viewport(),Qt::LeftButton,{},QPoint(row.left()+70,row.center().y())); QCOMPARE(selections.size(),1); QCOMPARE(tests,1); QCOMPARE(details,1);
        }
    }
    void logHistoryKeepsDirectReturnAction() {
        QTemporaryDir root; auto platform=std::make_shared<WorkspacePlatform>(); AppController controller(root.path(),true,nullptr,platform);
        QSignalSpy initialized(&controller,&AppController::initialized); controller.initialize(); QTRY_COMPARE(initialized.size(),1);
        MainWindow window(&controller); window.show(); window.setPage(5);
        auto* logs=window.findChild<QPlainTextEdit*>("logView"); auto* follow=window.findChild<QPushButton*>("followLatestLogs");
        QVERIFY(!follow->isVisible()); for (int i=0;i<160;++i) controller.diagnostics()->append("core",QString("record-%1").arg(i));
        auto* scroll=logs->verticalScrollBar(); QTRY_VERIFY(scroll->maximum()>100); scroll->setValue(20);
        QVERIFY(follow->isVisible()); const auto position=scroll->value(); controller.diagnostics()->append("core","new-while-reading"); QCOMPARE(scroll->value(),position);
        QTest::mouseClick(follow,Qt::LeftButton); QCOMPARE(scroll->value(),scroll->maximum()); QVERIFY(!follow->isVisible());
    }
    void prefilledImportsAndInlineEvidenceDoNotAddNavigation() {
        QTemporaryDir root; auto platform=std::make_shared<WorkspacePlatform>(); AppController controller(root.path(),true,nullptr,platform);
        QSignalSpy initialized(&controller,&AppController::initialized); controller.initialize(); QTRY_COMPARE(initialized.size(),1);
        MainWindow window(&controller); window.show(); window.setPage(1);
        auto* import=new ImportDialog(&window); import->setPrefill("https://example.test/sub",true);
        window.presentTask(import,"import"); QVERIFY(!DialogDraftGuard::hasDrafts(import));
        banapig::test::requireChild<QLineEdit>(import,"subscriptionName")->setText("我的名称");
        QVERIFY(DialogDraftGuard::hasDrafts(import)); answer(QMessageBox::No); import->reject(); QVERIFY(import->isVisible());
        answer(QMessageBox::Yes); import->reject(); QCoreApplication::sendPostedEvents(nullptr,QEvent::DeferredDelete);
        window.setPage(7);
        QVERIFY(!banapig::test::requireChild<QToolButton>(&window,"websiteResultDetails")->isVisible());
        const_cast<AppState&>(controller.state()).activeProfile="layout-fixture";
        emit controller.stateChanged();
        auto* info=window.findChild<QToolButton*>("websiteResultDetails"); QVERIFY(info&&info->isVisible()); info->click();
        QPointer<QDialog> evidence=window.findChild<QDialog*>("websiteResultSnapshot"); QVERIFY(evidence&&evidence->isVisible()); QVERIFY(!evidence->isWindow());
        auto* body=evidence->findChild<QPlainTextEdit*>("websiteResultEvidence"); QVERIFY(body->isReadOnly()); QVERIFY(body->toPlainText().contains("尚未开始"));
        QCOMPARE(window.page(),7); window.setPage(0); QTRY_VERIFY(evidence.isNull());
    }
    void embeddedTasksFitNarrowWindowsAndTextScales() {
        QTemporaryDir root; auto platform=std::make_shared<WorkspacePlatform>(); AppController controller(root.path(),true,nullptr,platform);
        QSignalSpy initialized(&controller,&AppController::initialized); controller.initialize(); QTRY_COMPARE(initialized.size(),1);
        MainWindow window(&controller); window.show(); window.setPage(6); window.navigate(Route{ViewIds::Settings,2});
        auto* update=window.findChild<QPushButton*>("manageCoreUpdate"); QVERIFY(update&&update->isVisible()); update->click();
        for (const auto& theme:{QString("light"),QString("dark")}) for (int scale:{100,120}) {
            UiTheme::setPreferences(theme,scale);
            for (auto size:{QSize(840,560),QSize(1040,720),QSize(1440,900)}) {
                window.resize(size); QTest::qWait(20);
                TaskWorkspace* workspace=nullptr; for (auto* candidate:window.findChildren<TaskWorkspace*>()) if (candidate->isVisible()) workspace=candidate;
                QVERIFY(workspace); auto* task=window.findChild<CoreUpdateDialog*>(); QVERIFY(task&&task->isVisible()&&!task->isWindow());
                QVERIFY(banapig::test::requireChild<QPushButton>(task,"downloadOfficialCore")->isHidden());
                QVERIFY(banapig::test::requireChild<QPushButton>(task,"applyCoreUpdate")->isHidden());
                QVERIFY(banapig::test::requireChild<QPushButton>(task,"cancelCorePreview")->isHidden());
                QVERIFY(banapig::test::requireChild<QTableWidget>(task,"coreHistory")->isHidden());
                auto* local=task->findChild<SettingsDisclosure*>("coreLocalFileDisclosure");QVERIFY(local&&!local->isExpanded());

                for (auto* scroll:workspace->findChildren<QScrollArea*>()) if (scroll->isVisible()) QCOMPARE(scroll->horizontalScrollBar()->maximum(),0);
                QVERIFY(task->width()<=workspace->width()); QVERIFY(banapig::test::requireChild<QPushButton>(workspace,"taskBack")->isVisible());
                snapshot(&window,QString("core-%1-%2-%3").arg(theme).arg(scale).arg(size.width()));
                QVERIFY(local->setExpanded(true));QCoreApplication::processEvents();
                for(auto* scroll:workspace->findChildren<QScrollArea*>())if(scroll->isVisible())QCOMPARE(scroll->horizontalScrollBar()->maximum(),0);
                snapshot(&window,QString("core-local-%1-%2-%3").arg(theme).arg(scale).arg(size.width()));QVERIFY(local->setExpanded(false));
            }
        }
    }
    void nestedTaskAndReplacementKeepSubmissionBoundaries() {
        TaskWorkspace workspace; workspace.configure("one","示例任务",{},[] {}); workspace.show();
        auto* parent=new TaskDialog; parent->setObjectName("parent"); auto* parentLayout=new QVBoxLayout(parent); parentLayout->addWidget(new QLabel("父草稿")); workspace.mount(parent,"parent","父任务");
        bool pending=true,dirty=true;
        auto* child=new TaskDialog(parent); child->setObjectName("child"); auto* childLayout=new QVBoxLayout(child); childLayout->addWidget(new QLabel("子草稿"));
        DialogDraftGuard::protect(child,[&] { return dirty; },[&] { return pending; }); workspace.mount(child,"child","子任务");
        QVERIFY(!parent->isWindow()); QVERIFY(!child->isWindow()); QVERIFY(!workspace.configure("two","另一个对象",{},[] {}));
        parent->reject(); QVERIFY(workspace.editor("parent")); QVERIFY(workspace.editor("child"));
        pending=false; answer(QMessageBox::No); parent->reject(); QVERIFY(workspace.editor("parent")); QVERIFY(workspace.editor("child"));
        dirty=false; parent->reject(); QCoreApplication::sendPostedEvents(nullptr,QEvent::DeferredDelete); QVERIFY(!workspace.editor("parent")); QVERIFY(!workspace.editor("child"));
        QVERIFY(workspace.configure("two","另一个对象",{},[] {}));
    }
    void sameProfileRefreshKeepsOnlyRealTaskTabs() {
        TaskWorkspace workspace; workspace.show();
        const auto action=[] {};
        QVERIFY(workspace.configure("profile:p","示例",{{"overview","概览",action},{"rules","规则",action}},action));
        auto* tabs=workspace.findChild<QTabBar*>("taskTabs"); QVERIFY(tabs); QCOMPARE(tabs->count(),2); QVERIFY(tabs->isHidden());
        QVERIFY(workspace.configure("profile:p","示例",{{"rules","规则与分流",action},{"dns","DNS",action}},action));
        QCOMPARE(tabs->count(),2); QCOMPARE(tabs->tabText(0),QString("规则与分流")); QCOMPARE(tabs->tabText(1),QString("DNS"));
        QVERIFY(workspace.findChild<QPushButton*>("taskBack"));
    }
    void singleSessionFailureCancelAndHiddenDrafts() {
        QTemporaryDir root; auto platform=std::make_shared<WorkspacePlatform>(); AppController controller(root.path(),true,nullptr,platform);
        QSignalSpy initialized(&controller,&AppController::initialized); controller.initialize(); QTRY_COMPARE(initialized.size(),1);
        MainWindow window(&controller); window.show(); window.setPage(6);
        window.navigate(Route{ViewIds::Settings,2});
        auto* update=window.findChild<QPushButton*>("manageCoreUpdate"); QVERIFY(update&&update->isVisible()); update->click();
        auto* core=window.findChild<CoreUpdateDialog*>(); QVERIFY(core&&core->isVisible()); QVERIFY(!core->isWindow());
        auto* workspace=window.findChild<TaskWorkspace*>(); QVERIFY(workspace); snapshot(&window,"core");
        auto* path=core->findChild<QLineEdit*>("coreUpdatePath"); path->setText("not-a-real-core");
        for (auto* back:window.findChildren<QPushButton*>("taskBack")) if (back->isVisible()) { back->click(); break; } update->click();
        QCOMPARE(window.findChildren<CoreUpdateDialog*>().size(),1); QCOMPARE(path->text(),QString("not-a-real-core"));
        for (auto* back:window.findChildren<QPushButton*>("taskBack")) if (back->isVisible()) { back->click(); break; } QVERIFY(DialogDraftGuard::hasDrafts(&window));
        answer(QMessageBox::No); QVERIFY(!window.confirmDiscardEdits());
        QVERIFY(!window.findChild<QPushButton*>("settingsBack"));
        QVERIFY(banapig::test::requireChild<QPushButton>(&window,"settingsBypassRow")->isVisible());
        banapig::test::requireChild<QPushButton>(&window,"settingsBypassRow")->click(); auto* bypass=window.findChild<ProxyBypassDialog*>(); QVERIFY(bypass&&!bypass->isWindow());
        auto* editor=bypass->findChild<QPlainTextEdit*>("proxyBypassEditor"); editor->setPlainText(QString(5000,'x'));
        auto* save=bypass->findChild<QPushButton*>("saveProxyBypass"); QVERIFY(save->isEnabled()); save->click();
        QTRY_VERIFY(!banapig::test::requireChild<QLabel>(bypass,"proxyBypassHint")->text().contains("系统代理已开启"));
        QCOMPARE(editor->toPlainText(),QString(5000,'x')); QVERIFY(bypass->isVisible());
        auto* inlineHost=window.findChild<InlineTaskSection*>("settingsBypassSection");QVERIFY(inlineHost);
        QTest::keyClick(bypass,Qt::Key_Escape);QVERIFY(!QApplication::activeModalWidget());QVERIFY(!bypass->isVisible());QCOMPARE(editor->toPlainText(),QString(5000,'x'));
        QCOMPARE(inlineHost->revealEditor(),bypass);QVERIFY(bypass->isVisible());
        banapig::test::requireChild<QPushButton>(bypass,"discardProxyBypass")->click();QVERIFY(!QApplication::activeModalWidget());
        QCOMPARE(window.findChild<ProxyBypassDialog*>(),bypass);QCOMPARE(editor->toPlainText(),controller.settings().proxyBypass.split(';').join('\n'));
        window.setPage(7);
        auto* nav=window.findChild<QListWidget*>("navigation");
        const auto navRow=[nav](int view) {
            for (int row=0;row<nav->count();++row)
                if (nav->item(row)->data(Qt::UserRole).toInt()==view) return row;
            return -1;
        };
        // W3：旧入口 7 落到独立的网站测试页，一级列表不再点亮。
        QCOMPARE(nav->currentRow(),-1);
        const_cast<AppState&>(controller.state()).autoStartConflict=true;
        emit controller.stateChanged();
        banapig::test::requireChild<QToolButton>(&window,"sidebarSettings")->click();
        auto* search=window.findChild<QLineEdit*>("settingsSearch");
        auto* startupHint=window.findChild<QLabel*>("startupLocationHint");
        QVERIFY(search->isVisible());
        QVERIFY(startupHint->isVisible());
        QCOMPARE(nav->currentRow(),-1);
        QVERIFY(!window.findChild<QPushButton*>("settingsToolsRow"));
        auto* filesSection=banapig::test::requireChild<QWidget>(&window,"settingsFilesSection");
        auto* rootScroll=window.findChild<QScrollArea*>("settingsDirectoryScroll");rootScroll->ensureWidgetVisible(filesSection);
        QVERIFY(search->isVisible());QVERIFY(startupHint->isVisible());
        auto settingRow=[&window](const QString& name) -> QWidget* {
            for (auto* row:window.findChildren<QWidget*>("settingRow"))
                if (row->property("settingSearchName")==name) return row;
            return nullptr;
        };
        for(const auto& name:QStringList{"数据目录","日志目录","内核目录"}) {
            auto* item=settingRow(name);QVERIFY(item&&item->isVisible());QVERIFY(filesSection->isAncestorOf(item));
            QCOMPARE(item->findChildren<QPushButton*>().size(),1);
        }
        QVERIFY(settingRow("代理环境变量")->isVisible());QVERIFY(settingRow("链接关联")->isVisible());
        QVERIFY(!window.findChild<QPushButton*>("settingsBack"));snapshot(&window,"settings-files-inline");
        search->setText("代理环境变量");QTest::keyClick(search,Qt::Key_Return);
        QVERIFY(settingRow("代理环境变量")->isVisible());QVERIFY(settingRow("日志目录")->isVisible());
        QVERIFY(banapig::test::requireChild<QScrollArea>(&window,"settingsDirectoryScroll")->isVisible());
        banapig::test::requireChild<QPushButton>(&window,"exportBackupFile")->click();
        auto backups=window.findChildren<BackupDialog*>(); QCOMPARE(backups.size(),1); QVERIFY(!backups.first()->isWindow());
        workspace=nullptr; for (auto* candidate:window.findChildren<TaskWorkspace*>()) if (candidate->isVisible()) workspace=candidate; QVERIFY(workspace);
        auto* tabs=workspace->findChild<QTabBar*>("taskTabs"); int restore=-1; for (int i=0;i<tabs->count();++i) if (tabs->tabText(i)=="恢复备份") restore=i; QVERIFY(restore>=0);
        auto* password=backups.first()->findChild<QLineEdit*>("backupPassword"); QVERIFY(password); password->setText("local-test-password");
        auto* heading=workspace->findChild<QLabel*>("taskTitle");
        QCOMPARE(heading->text(),QString("备份与恢复"));
        auto* form=backups.first()->findChild<QWidget*>("backupForm");
        QVERIFY(form && form->isVisible());
        QVERIFY(form->width()<=640);
        auto* pathField=form->findChild<QLineEdit*>("backupPath");
        auto* include=form->findChild<QCheckBox*>("backupIncludeProfiles");
        auto* backupScroll=backups.first()->findChild<QScrollArea*>("backupScroll");
        QTRY_VERIFY(backupScroll->viewport()->rect().contains(QRect(pathField->mapTo(backupScroll->viewport(),QPoint()),pathField->size())));
        QVERIFY(backupScroll->viewport()->rect().contains(QRect(include->mapTo(backupScroll->viewport(),QPoint()),include->size())));
        QVERIFY(password->y()-pathField->mapTo(password->parentWidget(),QPoint()).y()<70);
        QVERIFY(include->mapTo(form,QPoint()).y()<210);
        password->clear();
        snapshot(&window,"backup-create");
        password->setText("local-test-password");
        tabs->setCurrentIndex(restore); QCOMPARE(window.findChildren<BackupDialog*>().size(),2); QVERIFY(DialogDraftGuard::hasDrafts(workspace));
        QCOMPARE(heading->text(),QString("备份与恢复"));
        auto* restoreForm=workspace->editor("backup:restore");
        QVERIFY(banapig::test::requireChild<QListWidget>(restoreForm,"backupSelection")->isHidden());
        QVERIFY(banapig::test::requireChild<QPushButton>(restoreForm,"previewBackup")->isVisible());
        QVERIFY(!banapig::test::requireChild<QPushButton>(restoreForm,"submitBackup")->isEnabled());
        snapshot(&window,"backup");
        banapig::test::requireChild<QPushButton>(workspace,"taskBack")->click();
        banapig::test::requireChild<QPushButton>(&window,"restoreBackupFile")->click();
        QCOMPARE(tabs->currentIndex(),restore);
        QVERIFY(workspace->isVisible());
        // The isolated window is disposed without issuing an OS exit or real write.
    }
    // P2.3：关于/更新合并为「维护与数据 › 更新与版本」一个任务；版本事实只维护一处。
    void aboutAndUpdateShareOneTaskAndOneVersionFact() {
        QTemporaryDir root;auto platform=std::make_shared<WorkspacePlatform>();AppController controller(root.path(),true,nullptr,platform);
        QSignalSpy initialized(&controller,&AppController::initialized);controller.initialize();QTRY_COMPARE(initialized.size(),1);
        MainWindow window(&controller);window.resize(940,700);window.show();window.setPage(6);
        auto* section=banapig::test::requireChild<QWidget>(&window,"settingsUpdateSection");
        auto* panel=banapig::test::requireChild<QWidget>(section,"appUpdateDialog");
        QVERIFY(section->isVisible());QVERIFY(!panel->isWindow());QVERIFY(!panel->findChild<QScrollArea*>());
        QVERIFY(banapig::test::requireChild<QScrollArea>(&window,"settingsDirectoryScroll")->isVisible());
        QVERIFY(!window.findChild<QWidget*>("settingsUpdatePage"));QVERIFY(!window.findChild<QPushButton*>("settingsUpdateRow"));
        QCOMPARE(window.findChildren<QWidget*>("appUpdateDialog").size(),1);
        auto* version=banapig::test::requireChild<QLabel>(section,"aboutVersion");
        QVERIFY(version->text().contains(QStringLiteral(BANAPIG_VERSION)));
        int versions=0,visibleActions=0;for(auto* label:section->findChildren<QLabel*>())if(label->text().contains(QStringLiteral(BANAPIG_VERSION)))++versions;
        for(auto* button:panel->findChildren<QPushButton*>())if(button->isVisible()){++visibleActions;QCOMPARE(button->text(),QString("检查更新"));}
        QCOMPARE(versions,1);QCOMPARE(visibleActions,1);
        auto* license=section->findChild<SettingsDisclosure*>();QVERIFY(license&&!license->isExpanded());
        license->toggle()->click();QVERIFY(license->isExpanded());
        window.setPage(0);window.setPage(6);QCOMPARE(section->findChild<QWidget*>("appUpdateDialog"),panel);
        auto* scroll=window.findChild<QScrollArea*>("settingsDirectoryScroll");
        for(const auto& theme:{QString("light"),QString("dark")})for(const int scale:{100,120}) {
            UiTheme::setPreferences(theme,scale);window.resize(840,560);scroll->ensureWidgetVisible(section);QCoreApplication::processEvents();
            QCOMPARE(scroll->horizontalScrollBar()->maximum(),0);
            QVERIFY(panel->width()<=scroll->viewport()->width());
            for(auto* button:panel->findChildren<QPushButton*>())if(button->isVisible())QVERIFY(panel->rect().contains(QRect(button->mapTo(panel,QPoint()),button->size())));
            snapshot(&window,QString("settings-update-%1-%2").arg(theme).arg(scale));
        }
        UiTheme::setPreferences("light",100);
    }
    void settingsRowsAreReachableOrRegistered() {
        QTemporaryDir data; AppController controller(data.path(),true);
        QSignalSpy initialized(&controller,&AppController::initialized); controller.initialize(); QTRY_COMPARE(initialized.size(),1);
        MainWindow window(&controller); window.resize(940,700); window.show(); window.setPage(6); QCoreApplication::processEvents();

        QVERIFY(!window.findChild<QStackedWidget*>("settingsTaskStack"));
        QVERIFY(!window.findChild<QWidget*>("settingsSurface"));QVERIFY(!window.findChild<QWidget*>("settingsCanvas"));
        QCOMPARE(window.findChildren<QScrollArea*>("settingsDirectoryScroll").size(),1);
        const QStringList sections{"prototypeGroup","settingsGroup","settingsHotkeysSection","settingsGroup","tunDialog","settingsDnsSection","settingsNetworkServiceSection","settingsBackupSection","settingsGroup","settingsUpdateSection","settingsFilesSection"};
        auto* directory=window.findChild<QWidget*>("settingsDirectory");QCOMPARE(directory->layout()->count(),sections.size()+1);
        for(int i=0;i<sections.size();++i){auto* widget=directory->layout()->itemAt(i)->widget();QVERIFY(widget);QCOMPARE(widget->objectName(),sections[i]);}
        QSet<QString> fields;
        for (const auto& task:SettingsCatalog::sections()) for (const auto& field:task.fields) fields.insert(field);
        QSet<QString> seen;
        for (auto* row:window.findChildren<QWidget*>("settingRow")) {
            // Nested editors are checked under their own primary container, not
            // reclassified as fields of the MainWindow preference transaction.
            bool ownedByEditor=false;
            for(auto* owner=row->parentWidget();owner;owner=owner->parentWidget())if(qobject_cast<QDialog*>(owner)){ownedByEditor=true;break;}
            if(ownedByEditor)continue;
            const auto name=row->property("settingSearchName").toString(); QVERIFY(!name.isEmpty());
            seen.insert(name);
            QVERIFY2(fields.contains(name),qUtf8Printable(QStringLiteral("孤儿设置行：%1").arg(name)));
            QCOMPARE(row->property("settingsEntry").toString(),QString("inline"));
        }
        for (const auto& field:fields) QVERIFY2(seen.contains(field),qUtf8Printable(QStringLiteral("任务字段没有对应行：%1").arg(field)));
        QCOMPARE(seen,fields);
        // 目录行统一带「分组 › 标题」可访问名与可核对状态。
        int directoryRows=0;
        for (auto* action:window.findChildren<QPushButton*>()) {
            if (action->property("settingsDirectorySection").toString().isEmpty()) continue;
            ++directoryRows;
            QVERIFY2(action->accessibleName().contains(QStringLiteral("›")),qUtf8Printable(action->accessibleName()));
            QVERIFY2(!action->accessibleDescription().isEmpty(),qUtf8Printable(action->accessibleName()));
        }
        const QStringList entries{"settingsAppearanceRow","settingsTextSizeRow","settingsGeoRow","settingsDiagnosticsRow"};
        QCOMPARE(directoryRows,entries.size());
        for(const auto& name:entries) QCOMPARE(window.findChildren<QPushButton*>(name).size(),1);
        QVERIFY(window.findChild<QWidget*>("settingsNetworkServiceSection"));
        QVERIFY(banapig::test::requireChild<QWidget>(&window,"tunDialog")->property("inlineSettings").toBool());
        QVERIFY(banapig::test::requireChild<QWidget>(&window,"settingsUpdateSection")->isVisible());
        QVERIFY(!window.findChild<QPushButton*>("settingsStartupRow"));
        QVERIFY(banapig::test::requireChild<QComboBox>(&window,"startupPage")->isVisible());
        QVERIFY(!window.findChild<QWidget*>("hotkeyFields"));
        auto* hotkeySection=window.findChild<InlineTaskSection*>("settingsHotkeysEditor");QVERIFY(hotkeySection);
        hotkeySection->revealEditor();QCoreApplication::processEvents();
        auto* hotkeys=banapig::test::requireChild<QWidget>(&window,"hotkeyFields");
        QVERIFY(hotkeys->isVisible());QVERIFY(!window.findChild<QPushButton*>("settingsHotkeysRow"));
        QVERIFY(!window.findChild<QScrollArea*>("hotkeyScroll"));
        QCOMPARE(hotkeys->findChildren<QLineEdit*>().size(),7);
        QVERIFY(!window.findChild<QPushButton*>("settingsBackupRow"));
        QCOMPARE(window.findChildren<BackupPlanEditor*>().size(),2);
        QSignalSpy exited(&controller,&AppController::exitReady); controller.requestExit(); QTRY_COMPARE(exited.size(),1);
    }
    // P4.1：滚动所有权显式化。自管滚动的编辑器声明 editorOwnsScrolling，任务工作区
    // 不再外包 taskScroll；未声明者恰好只有一个外层滚动源。备份/更新/DNS/快捷键等
    // 不得再出现双层滚动，也不得用固定像素上限代替可用高度。
    void scrollingOwnershipIsDeclaredAndNeverNested() {
        QTemporaryDir root; auto platform=std::make_shared<WorkspacePlatform>();
        AppController controller(root.path(),true,nullptr,platform);
        QSignalSpy initialized(&controller,&AppController::initialized); controller.initialize(); QTRY_COMPARE(initialized.size(),1);
        const auto countScrolling=[](QWidget* host,int& visibleBars,int& areas) {
            visibleBars=0; areas=0;
            for (auto* scroll:host->findChildren<QScrollArea*>()) {
                ++areas;
                if (scroll->isVisible()&&scroll->verticalScrollBar()->isVisible()) ++visibleBars;
            }
        };
        TaskWorkspace workspace; workspace.resize(840,560); workspace.show();
        QVERIFY(workspace.configure("settings","维护与数据",{},[] {}));
        struct EditorCase { QString key; std::function<QWidget*()> create; };
        const QList<EditorCase> cases{
            {QStringLiteral("backup-create"),[&] { return static_cast<QWidget*>(new BackupDialog(&controller,false)); }},
            {QStringLiteral("backup-local"),[&] { return static_cast<QWidget*>(new LocalBackupDialog(&controller)); }},
            {QStringLiteral("backup-remote"),[&] { return static_cast<QWidget*>(new RemoteBackupDialog(&controller)); }},
            {QStringLiteral("hotkeys"),[&] { return static_cast<QWidget*>(new HotkeysDialog(&controller)); }},
            {QStringLiteral("core-update"),[&] { return static_cast<QWidget*>(new CoreUpdateDialog(&controller)); }},
            {QStringLiteral("dns"),[&] { return static_cast<QWidget*>(new DnsDialog(&controller,QStringLiteral("missing-profile"))); }},
        };
        for (const auto& item:cases) {
            UiTheme::setPreferences("dark",120);
            QWidget* editor=item.create(); QVERIFY(editor);
            workspace.mount(editor,item.key,item.key); QTest::qWait(40);
            QVERIFY2(TaskScrolling::editorOwnsScrolling(editor),qUtf8Printable(item.key+QStringLiteral(" 未声明滚动所有权")));
            for (auto* parent=editor->parentWidget();parent;parent=parent->parentWidget())
                QVERIFY2(parent->objectName()!=QStringLiteral("taskScroll"),qUtf8Printable(item.key+QStringLiteral(" 被外层再包一层滚动")));
            int visible=0,areas=0; countScrolling(editor,visible,areas);
            QVERIFY2(visible<=1,qUtf8Printable(QStringLiteral("%1 可见垂直滚动条 %2 条（共 %3 个滚动区）").arg(item.key).arg(visible).arg(areas)));
            if (auto* scroll=editor->findChild<QScrollArea*>("backupScroll")) QVERIFY2(scroll->maximumHeight()>1000,"备份滚动区仍受固定像素上限");
            if (auto* scroll=editor->findChild<QScrollArea*>("hotkeyScroll")) QVERIFY2(scroll->maximumHeight()>1000,"快捷键滚动区仍受固定像素上限");
            if (auto* history=editor->findChild<QTableWidget*>("coreHistory")) QVERIFY2(history->maximumHeight()!=112,"内核历史仍保留 112 硬上限");
            editor->close(); QCoreApplication::sendPostedEvents(nullptr,QEvent::DeferredDelete); QTest::qWait(10);
        }
        // 按可用高度伸缩：同一编辑器在更高窗口里获得更高的滚动视口，而不是停在 240。
        QWidget* backup=new BackupDialog(&controller,false);
        workspace.mount(backup,QStringLiteral("backup-stretch"),QStringLiteral("本地备份")); QTest::qWait(40);
        auto* stretchScroll=backup->findChild<QScrollArea*>("backupScroll"); QVERIFY(stretchScroll);
        const int narrow=stretchScroll->height();
        workspace.resize(1440,900); QTest::qWait(40);
        QVERIFY2(stretchScroll->height()>narrow,qUtf8Printable(QStringLiteral("backupScroll %1 → %2").arg(narrow).arg(stretchScroll->height())));
        // P6 几何断言：编辑器装进 840×560 工作区后不得产生横向滚动——滚动区
        // 视口与内容同宽、横条不可见；"只查纵向滚动条"会漏掉内容被横向裁切。
        workspace.resize(840,560); QTest::qWait(40);
        QVERIFY2(stretchScroll->viewport()->width()<=workspace.width(),
                 qUtf8Printable(QStringLiteral("backupScroll 视口 %1 > 工作区 %2")
                                .arg(stretchScroll->viewport()->width()).arg(workspace.width())));
        QVERIFY2(!stretchScroll->horizontalScrollBar()->isVisible(),
                 qUtf8Printable(QStringLiteral("备份编辑器在 840×560 出现横向滚动条")));
        backup->close(); QCoreApplication::sendPostedEvents(nullptr,QEvent::DeferredDelete); QTest::qWait(10);
        // 未声明者：工作区提供唯一滚动源，编辑器自身不再含滚动区。
        QPointer<TaskDialog> plain=new TaskDialog; plain->setObjectName("plainEditor");
        workspace.mount(plain,QStringLiteral("plain"),QStringLiteral("普通任务")); QTest::qWait(20);
        QVERIFY(!TaskScrolling::editorOwnsScrolling(plain));
        bool wrapped=false;
        for (auto* parent=plain->parentWidget();parent;parent=parent->parentWidget())
            if (parent->objectName()==QStringLiteral("taskScroll")) wrapped=true;
        QVERIFY(wrapped);
        QVERIFY(plain->findChildren<QScrollArea*>().isEmpty());
        plain->close(); QCoreApplication::sendPostedEvents(nullptr,QEvent::DeferredDelete);
        UiTheme::setPreferences("system",100);
    }
    // P4.3：Peer 页空态 + 下一步。没有隧道配置时不再只剩标题：空态说明与
    // 「导入配置」在主行动位；离开 Peer 页后空态收起，表归运行页。
    void peerPageOffersEmptyStateAndNextStep() {
        QTemporaryDir root; auto platform=std::make_shared<WorkspacePlatform>();
        AppController controller(root.path(),true,nullptr,platform);
        QSignalSpy initialized(&controller,&AppController::initialized); controller.initialize(); QTRY_COMPARE(initialized.size(),1);
        MainWindow window(&controller); window.resize(840,560); window.show();
        const auto peerRoute=Route{ViewIds::TunnelPeers,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Tunnel};
        for (int scale:{100,120}) {
            UiTheme::setPreferences("dark",scale);
            window.resize(840,560);
            window.navigate(peerRoute); QCoreApplication::processEvents(); QTest::qWait(30);
            auto* page=banapig::test::requireChild<QWidget>(&window,"tunnelPeersPage");
            QVERIFY(page->isVisible());
            auto* empty=banapig::test::requireChild<QWidget>(page,"tunnelPeerEmptyState");
            QVERIFY2(empty->isVisible(),qUtf8Printable(QStringLiteral("Peer 空态在 %1%% 不可见").arg(scale)));
            auto* text=banapig::test::requireChild<QLabel>(empty,"tunnelPeerEmptyText");
            QVERIFY(!text->text().isEmpty()); QVERIFY(text->toolTip()==text->text());
            auto* next=banapig::test::requireChild<QPushButton>(empty,"tunnelPeerEmptyAction");
            QVERIFY(next->isVisible()); QCOMPARE(next->text(),QStringLiteral("导入配置"));
            // P6 几何断言：空态整体落在 Peer 页可视区内，主行动不小于最小点击高度，
            // 不能出现"空态存在但被页边裁掉/按钮缩成小条"的假通过。
            const QRect emptyInPage(empty->mapTo(page,QPoint()),empty->size());
            QVERIFY2(page->rect().contains(emptyInPage),
                     qUtf8Printable(QStringLiteral("Peer 空态超出页面：empty %1x%2 @%3,%4 / page %5x%6")
                                    .arg(empty->width()).arg(empty->height())
                                    .arg(emptyInPage.x()).arg(emptyInPage.y())
                                    .arg(page->width()).arg(page->height())));
            QVERIFY2(next->height()>=int(UiTheme::MinimumTarget),
                     qUtf8Printable(QStringLiteral("导入配置高 %1 < 最小点击高度 %2")
                                    .arg(next->height()).arg(UiTheme::MinimumTarget)));
            QVERIFY(empty->width()<=page->width());
            auto* peers=banapig::test::requireChild<QTableWidget>(&window,"workspaceTunnelPeers");
            QVERIFY(peers->isHidden());
            QVERIFY(page->width()<=window.width());
        }
        // 下一步真的落到导入入口，而不是死按钮。
        auto* next=banapig::test::requireChild<QPushButton>(&window,"tunnelPeerEmptyAction");
        next->click(); QCoreApplication::processEvents();
        QCOMPARE(window.currentRoute().view,int(ViewIds::TunnelProfiles));
        QVERIFY(banapig::test::requireChild<QToolButton>(&window,"tunnelProfileBrowse")->isVisible());
        window.navigate(Route{ViewIds::Tunnel,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Tunnel}); QCoreApplication::processEvents();
        QVERIFY(!banapig::test::requireChild<QWidget>(&window,"tunnelPeerEmptyState")->isVisible());
        UiTheme::setPreferences("system",100);
    }
    void profileContentAndInspectorKeepShellGeometry() {
        QTemporaryDir root; auto platform=std::make_shared<WorkspacePlatform>(); ProfileStore store(root.path(),platform); QVERIFY(store.load().result.ok);
        Settings settings; settings.startCore=false; Profile profile; profile.id=newId(); profile.name="本地示例"; profile.sourceType="file";
        auto prepared=store.prepare(profile,"proxies: []\nrules: ['MATCH,DIRECT']\n",settings,19090,QString(64,'a')); QVERIFY(prepared.result.ok); profile=prepared.profile; profile.active=profile.candidate; settings.activeProfile=profile.id; QVERIFY(store.save(settings,{profile}).ok);
        AppController controller(root.path(),true,nullptr,platform); QSignalSpy initialized(&controller,&AppController::initialized); controller.initialize(); QTRY_COMPARE(initialized.size(),1);
        auto& state=const_cast<AppState&>(controller.state()); state.ready=true; state.core=CoreState::Running; state.proxy=ProxyState::Owned; state.mode="rule";
        const_cast<Settings&>(controller.settings()).appearance="dark";
        QJsonArray members{"JP 日本","香港 · 日常线路","新加坡 · 工作","美国 · 备用","德国 · 线路 05","英国 · 线路 06"};
        for (int i=7;i<=30;++i) members.append(QString("日本 · 备用线路 %1").arg(i,2,10,QChar('0')));
        auto& proxies=const_cast<QJsonObject&>(controller.proxies());
        proxies={{"示例组",QJsonObject{{"type","Selector"},{"all",members},{"now","JP 日本"}}}};
        for (const auto& member:members) proxies[member.toString()]=QJsonObject{{"type","Shadowsocks"}};
        MainWindow window(&controller); window.show();
        QVERIFY(!banapig::test::requireChild<QLineEdit>(&window,"nodeSearch")->isVisible());
        auto* groupPicker=window.findChild<QToolButton*>("browseGroup");
        QCOMPARE(groupPicker->toolButtonStyle(),Qt::ToolButtonTextBesideIcon);
        QVERIFY(groupPicker->text().contains(QStringLiteral("示例组")));
        QTest::qWait(40); snapshot(&window,"home");
        auto* densityNodes=window.findChild<QListView*>("nodeList");
        const auto first=densityNodes->visualRect(densityNodes->model()->index(1,0));
        const auto header=densityNodes->visualRect(densityNodes->model()->index(0,0));
        qInfo()<<"Home density:"<<"control"<<banapig::test::requireChild<QWidget>(&window,"homeControlCard")->height()<<"headerY"<<densityNodes->viewport()->mapTo(&window,header.topLeft()).y()<<"nodeHeight"<<first.height()<<"viewport"<<densityNodes->viewport()->height()<<"visibleMembers"<<qMax(0,(densityNodes->viewport()->height()-header.height())/first.height());
        QVERIFY2(banapig::test::requireChild<QWidget>(&window,"homeControlCard")->height()<=127,"控制卡高度预算（含 3px 布局取整容差）");
        QVERIFY(first.height()<=40); // 行高阶梯统一后节点区下移 2px：预算同步放宽到 222。
        QVERIFY(!window.findChild<QWidget*>("proxyRunContext"));
        QVERIFY(densityNodes->viewport()->mapTo(&window,header.topLeft()).y()<=240); // 0.1.1: 56 DIP顶栏+24 DIP上距；仍保留下面10行可见预算。
        QVERIFY((densityNodes->viewport()->height()-header.height())/first.height()>=10);
        for (int scale:{100,120}) {
            UiTheme::setPreferences("dark",scale);
            for (const auto size:{QSize(840,560),QSize(1040,720),QSize(1440,900)}) {
                window.resize(size); QTest::qWait(30); densityNodes->scrollToTop();
                const auto row=densityNodes->visualRect(densityNodes->model()->index(1,0));
                QVERIFY(row.height()<= (scale==100?40:50));
                QVERIFY(!NodeRowDelegate::delayRect(row).intersects(NodeRowDelegate::infoRect(row)));
                QCOMPARE(densityNodes->horizontalScrollBar()->maximum(),0);
                snapshot(&window,QString("density-%1-%2").arg(scale).arg(size.width()));
            }
        }
        UiTheme::setPreferences("dark",100); window.resize(1040,720); QTest::qWait(30);
        QJsonArray shortMembers; for (int i=0;i<6;++i) shortMembers.append(members[i]);
        proxies["示例组"]=QJsonObject{{"type","Selector"},{"all",shortMembers},{"now","JP 日本"}}; controller.proxiesChanged(); QTest::qWait(30);
        QVERIFY(densityNodes->viewport()->mapTo(&window,QPoint()).y()<=240); snapshot(&window,"home-short");
        proxies["示例组"]=QJsonObject{{"type","URLTest"},{"all",QJsonArray{members[0],members[1]}},{"now","JP 日本"}}; controller.proxiesChanged();
        UiTheme::setPreferences("light",120); window.resize(840,560); window.setMemberView(1);
        auto* searchToggle=window.findChild<QToolButton*>("nodeSearchToggle"); searchToggle->click(); QTest::qWait(30);
        auto* cards=window.findChild<QListView*>("nodeCards"); QVERIFY(cards->viewport()->height()>=cards->gridSize().height());
        for (int i=0;i<cards->model()->rowCount();++i) {
            const auto card=cards->visualRect(cards->model()->index(i,0));
            QVERIFY2(cards->viewport()->rect().contains(card),qUtf8Printable(QString("row %1 rect %2,%3 %4x%5 viewport %6x%7 grid %8x%9 scroll %10,%11")
                .arg(i).arg(card.x()).arg(card.y()).arg(card.width()).arg(card.height())
                .arg(cards->viewport()->width()).arg(cards->viewport()->height())
                .arg(cards->gridSize().width()).arg(cards->gridSize().height())
                .arg(cards->horizontalScrollBar()->value()).arg(cards->verticalScrollBar()->value())));
        }
        snapshot(&window,"compact-card-search"); searchToggle->click(); window.setMemberView(0); UiTheme::setPreferences("dark",100); window.resize(1040,720);
        proxies["示例组"]=QJsonObject{{"type","Selector"},{"all",members},{"now","JP 日本"}}; controller.proxiesChanged();
        window.setPage(1);
        auto* list=window.findChild<QListView*>("proxyProfileList"); QVERIFY(list);
        const auto index=list->model()->index(0,0); QVERIFY(index.isValid());
        QVERIFY(!banapig::test::requireChild<QPushButton>(list,"emptyStateAction")->isVisible()); snapshot(&window,"profiles");
        QTest::mouseClick(qobject_cast<ProfileCardWidget*>(list->indexWidget(index))->button(ProfileCardWidget::Action::Menu),Qt::LeftButton);
        auto* profileMenu=window.findChild<QMenu*>("profileContextMenu"); QVERIFY(profileMenu);
        profileMenu->hide(); profileMenu->actions().first()->trigger();
        auto* profileWorkspace=window.findChild<TaskWorkspace*>("taskWorkspace"); QVERIFY(profileWorkspace);
        QTRY_VERIFY(profileWorkspace->isVisible()); QVERIFY(profileWorkspace->context().endsWith(":nodes"));
        auto* profileTabs=profileWorkspace->findChild<QTabBar*>("taskTabs"); QVERIFY(profileTabs&&!profileTabs->isVisible());
        QPointer<ProfileTaskWindow> task=window.findChild<ProfileTaskWindow*>();QVERIFY(task&&task->isWindow());
        task->close();QTRY_VERIFY(task.isNull());
        profileMenu->findChild<QAction*>("profileDnsAction")->trigger();
        task=window.findChild<ProfileTaskWindow*>();QVERIFY(task);profileWorkspace=task->workspace();
        auto* dns=task->findChild<QDialog*>("dnsDialog");QVERIFY(dns&&!dns->isWindow());
        auto* dnsFields=dns->findChild<YamlFormEditor*>(); QVERIFY(dnsFields); QVERIFY(dnsFields->isHidden());
        auto* dnsToggle=dns->findChild<QCheckBox*>("dnsOverrideEnabled"); QVERIFY(dnsToggle);
        dnsToggle->setChecked(true); QVERIFY(dnsFields->isVisible());
        auto* dnsEditor=dns->findChild<QPlainTextEdit*>("dnsOverrideEditor"); QVERIFY(dnsEditor);
        auto* dnsMode=dns->findChild<QPushButton*>("dnsEditMode"); QVERIFY(dnsMode&&dnsMode->isVisible());
        dnsMode->click(); QVERIFY(dnsEditor->isVisible()); QCOMPARE(dnsMode->text(),QString("常用字段"));
        dnsMode->click(); QVERIFY(!dnsEditor->isVisible());
        dnsEditor->setPlainText("enable: true\n"); snapshot(task,"profile-dns-editing");
        profileMenu->findChild<QAction*>("profileDnsAction")->trigger();
        QCOMPARE(window.findChildren<ProfileTaskWindow*>().size(),1);
        QCOMPARE(dnsEditor->toPlainText(),QString("enable: true\n"));
        QCOMPARE(window.currentRoute().view,int(ViewIds::Profiles));
        task->resize(840-UiTheme::Spacing6,560-UiTheme::Spacing6);QCoreApplication::processEvents();
        for(auto* parent=dns->parentWidget();parent;parent=parent->parentWidget())QVERIFY(parent->objectName()!="taskScroll");
        auto* close=task->findChild<QToolButton*>("windowClose");QVERIFY(close&&close->isVisible());
        QVERIFY(task->rect().contains(QRect(close->mapTo(task,QPoint()),close->size())));
        snapshot(task,"profile-dns-compact");
        dnsEditor->clear(); dnsToggle->setChecked(false);
        QTimer::singleShot(0,[] { if (auto* box=qobject_cast<QMessageBox*>(QApplication::activeModalWidget())) box->button(QMessageBox::Yes)->click(); });
        task->close();QTRY_VERIFY(task.isNull());
        QTRY_VERIFY(list->isVisible());
        window.setPage(0);
        auto* nodes=window.findChild<QListView*>("nodeList"); QVERIFY(nodes->model()->rowCount()>1);
        for (const auto size:{QSize(840,560),QSize(1040,720),QSize(1440,900)}) {
            window.resize(size); QTest::qWait(40); const auto item=nodes->model()->index(1,0); nodes->scrollTo(item); QCoreApplication::processEvents();
            QTest::mouseClick(nodes->viewport(),Qt::LeftButton,{},NodeRowDelegate::infoRect(nodes->visualRect(item)).center()); QTest::qWait(60);
            auto* top=window.findChild<QWidget*>("topbar"); auto* status=window.findChild<QWidget*>("operationStatusBar"); auto* host=window.findChild<QWidget*>("contentSurface");
            QCOMPARE(top->mapTo(host,QPoint()).y(),0); QCOMPARE(status->mapTo(host,QPoint()).y()+status->height(),host->height());
            snapshot(&window,QString("inspector-%1").arg(size.width())); banapig::test::requireChild<QToolButton>(&window,"drawerClose")->click();
        }
        auto* toggle=window.findChild<QToolButton*>("nodeSearchToggle"); toggle->click();
        auto* search=window.findChild<QLineEdit*>("nodeSearch"); QVERIFY(search->isVisible()); search->setText("no-result"); QCoreApplication::processEvents();
        banapig::test::requireChild<QAction>(&window,"locateCurrent")->trigger(); QCOMPARE(search->text(),QString());
        auto* restore=window.findChild<QPushButton*>("restoreNodeFilters"); QVERIFY(restore->isVisible()); restore->click(); QCOMPARE(search->text(),QString("no-result"));
        banapig::test::requireChild<QAction>(&window,"nodePreferences")->trigger(); QPointer<QDialog> groupEditor=window.findChild<QDialog*>("nodePreferencesDialog"); QVERIFY(groupEditor&&groupEditor->isVisible()&&groupEditor->isWindow());
        snapshot(&window,"group-settings-background");
        if (const auto output=qEnvironmentVariable("BANAPIG_UI_SCREENSHOTS"); !output.isEmpty()) QVERIFY(groupEditor->grab().save(output+"/group-settings-window.png"));
        auto* groupUrl=groupEditor->findChild<QLineEdit*>("groupTestUrl"); groupUrl->setText("https://example.test/check");
        proxies["另一组"]=QJsonObject{{"type","Selector"},{"all",members},{"now","JP 日本"}}; controller.proxiesChanged();
        auto* menu=window.findChild<QMenu*>("nodeGroupMenu"); QVERIFY(menu);
        for (auto* action:menu->actions()) if (action->text()=="另一组") { action->trigger(); break; }
        QVERIFY(!groupEditor->isVisible()); QVERIFY(DialogDraftGuard::hasDrafts(&window));
        answer(QMessageBox::No); banapig::test::requireChild<QAction>(&window,"nodePreferences")->trigger(); QVERIFY(groupEditor); QVERIFY(!groupEditor->isVisible());
        for (auto* action:menu->actions()) if (action->text()=="示例组") { action->trigger(); break; }
        QVERIFY(groupEditor->isVisible()); QCOMPARE(groupUrl->text(),QString("https://example.test/check"));
        window.setPage(1); QVERIFY(!groupEditor->isVisible()); QVERIFY(DialogDraftGuard::hasDrafts(&window));
        window.setPage(0); QVERIFY(groupEditor->isVisible()); QCOMPARE(groupUrl->text(),QString("https://example.test/check"));
        answer(QMessageBox::Yes); groupEditor->reject(); QTRY_VERIFY(groupEditor.isNull());
    }
};
int runFlatWorkspaceTests(int argc,char** argv) {FlatWorkspaceTests test;QTEST_SET_MAIN_SOURCE_PATH return QTest::qExec(&test,argc,argv);}
#include "FlatWorkspaceTests.moc"
