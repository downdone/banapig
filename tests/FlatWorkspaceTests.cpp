#include "app/AppController.h"
#include "domain/Validation.h"
#include "ui/MainWindow.h"
#include "ui/MainWindowSettings.h"
#include "UiTestHelpers.h"
#include "ui/NodeRowDelegate.h"
#include "ui/NodeRowModel.h"
#include "ui/NodeRowView.h"
#include "ui/ProfileRowDelegate.h"
#include "ui/ProfileCardWidget.h"
#include "ui/TaskWorkspace.h"
#include "ui/TaskDialog.h"
#include "ui/YamlFormEditor.h"
#include "ui/DialogDraftGuard.h"
#include "ui/ViewIds.h"
#include "ui/ImportDialog.h"
#include "ui/CoreUpdateDialog.h"
#include "ui/ProxyBypassDialog.h"
#include "ui/BackupDialog.h"
#include "ui/LocalBackupDialog.h"
#include "ui/RemoteBackupDialog.h"
#include "ui/HotkeysDialog.h"
#include "ui/DnsDialog.h"
#include "ui/OutboundDialog.h"
#include "app/OutboundDiagnostics.h"
#include "ui/UiTheme.h"
#include "profile/ProfileStore.h"
#include "storage/Storage.h"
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
#include <QStandardItemModel>
#include <QTableWidget>
#include <QSet>
#include "platform/GlobalHotkeys.h"
#include "profile/WebDavClient.h"
#include "profile/SubscriptionDownloader.h"
using namespace banapig;
class WorkspacePlatform final:public PlatformServices {
public:
    Result readProxy() override { return {true,{},{{"flags",1},{"server",""},{"bypass",""},{"pac",""}}}; }
    Result writeProxy(const QJsonObject&) override { return Result::fail("prohibited"); }
    QJsonObject proxyTarget(int) const override { return {}; }
    bool proxyEnabled(const QJsonObject&) const override { return false; }
    Result autoStart(bool,const QString&) override { return Result::fail("prohibited"); }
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
    void cleanup() { UiTheme::setPreferences("system",100); }
    void diagnosticWorkspaceDestructionClearsSnapshots() {
        QTemporaryDir root; auto platform=std::make_shared<WorkspacePlatform>(); AppController controller(root.path(),true,nullptr,platform);
        QSignalSpy initialized(&controller,&AppController::initialized); controller.initialize(); QTRY_COMPARE(initialized.size(),1);
        auto* window=new MainWindow(&controller); window->show(); window->setPage(7); window->findChild<QPushButton*>("websiteDiagnostics")->click();
        QPointer<OutboundDialog> diagnostic=window->findChild<OutboundDialog*>(); QVERIFY(diagnostic);
        auto* service=diagnostic->findChild<QTabWidget*>("outboundTabs"); service->setCurrentIndex(1);
        auto* state=const_cast<OutboundDiagnostics*>(controller.outboundDiagnostics());
        const_cast<QJsonObject&>(state->result())={{"kind","services"},{"route","direct"},{"services",QJsonArray{QJsonObject{{"id","youtube"},{"name","YouTube"},{"state","unknown"},{"http_status",403},{"target","https://example.test/check"}}}}}; state->changed();
        diagnostic->findChild<QTableWidget*>("serviceDiagnosticsTable")->selectRow(0); diagnostic->findChild<QPushButton*>("viewServiceEvidence")->click();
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
        import->findChild<QLineEdit*>("subscriptionName")->setText("我的名称");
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
        MainWindow window(&controller); window.show(); window.setPage(6); banapig::test::requireChild<QPushButton>(&window,"settingsCoreRow")->click();
        auto* update=window.findChild<QPushButton*>("manageCoreUpdate"); QVERIFY(update&&update->isVisible()); update->click();
        for (const auto& theme:{QString("light"),QString("dark")}) for (int scale:{100,120}) {
            UiTheme::setPreferences(theme,scale);
            for (auto size:{QSize(840,560),QSize(1040,720),QSize(1440,900)}) {
                window.resize(size); QTest::qWait(20);
                TaskWorkspace* workspace=nullptr; for (auto* candidate:window.findChildren<TaskWorkspace*>()) if (candidate->isVisible()) workspace=candidate;
                QVERIFY(workspace); auto* task=window.findChild<CoreUpdateDialog*>(); QVERIFY(task&&task->isVisible()&&!task->isWindow());
                for (auto* scroll:workspace->findChildren<QScrollArea*>()) if (scroll->isVisible()) QCOMPARE(scroll->horizontalScrollBar()->maximum(),0);
                QVERIFY(task->width()<=workspace->width()); QVERIFY(workspace->findChild<QPushButton*>("taskBack")->isVisible());
                snapshot(&window,QString("core-%1-%2-%3").arg(theme).arg(scale).arg(size.width()));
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
        banapig::test::requireChild<QPushButton>(&window,"settingsCoreRow")->click();
        auto* update=window.findChild<QPushButton*>("manageCoreUpdate"); QVERIFY(update&&update->isVisible()); update->click();
        auto* core=window.findChild<CoreUpdateDialog*>(); QVERIFY(core&&core->isVisible()); QVERIFY(!core->isWindow());
        auto* workspace=window.findChild<TaskWorkspace*>(); QVERIFY(workspace); snapshot(&window,"core");
        auto* path=core->findChild<QLineEdit*>("coreUpdatePath"); path->setText("not-a-real-core");
        for (auto* back:window.findChildren<QPushButton*>("taskBack")) if (back->isVisible()) { back->click(); break; } update->click();
        QCOMPARE(window.findChildren<CoreUpdateDialog*>().size(),1); QCOMPARE(path->text(),QString("not-a-real-core"));
        for (auto* back:window.findChildren<QPushButton*>("taskBack")) if (back->isVisible()) { back->click(); break; } QVERIFY(DialogDraftGuard::hasDrafts(&window));
        answer(QMessageBox::No); QVERIFY(!window.confirmDiscardEdits());
        banapig::test::requireChild<QPushButton>(&window,"settingsBypassRow")->click(); auto* bypass=window.findChild<ProxyBypassDialog*>(); QVERIFY(bypass&&!bypass->isWindow());
        auto* editor=bypass->findChild<QPlainTextEdit*>("proxyBypassEditor"); editor->setPlainText(QString(5000,'x'));
        auto* save=bypass->findChild<QPushButton*>("saveProxyBypass"); QVERIFY(save->isEnabled()); save->click();
        QTRY_VERIFY(!bypass->findChild<QLabel*>("proxyBypassHint")->text().contains("系统代理已开启"));
        QCOMPARE(editor->toPlainText(),QString(5000,'x')); QVERIFY(bypass->isVisible());
        answer(QMessageBox::No); bypass->reject(); QVERIFY(bypass->isVisible()); QCOMPARE(editor->toPlainText(),QString(5000,'x'));
        answer(QMessageBox::Yes); bypass->reject(); QTRY_VERIFY(!window.findChild<ProxyBypassDialog*>());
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
        banapig::test::requireChild<QPushButton>(&window,"settingsToolsRow")->click();
        QVERIFY(!search->isVisible());
        QVERIFY(!startupHint->isVisible());
        auto settingRow=[&window](const QString& name) -> QWidget* {
            for (auto* row:window.findChildren<QWidget*>("settingRow"))
                if (row->property("settingSearchName")==name) return row;
            return nullptr;
        };
        QVERIFY(settingRow("日志目录")->isVisible());
        QVERIFY(!settingRow("代理环境变量")->isVisible());
        QVERIFY(!settingRow("链接导入")->isVisible());
        auto* back=window.findChild<QPushButton*>("settingsBack");
        auto* topbar=window.findChild<QLabel*>("topbarTitle");
        QTRY_VERIFY(back->mapTo(&window,QPoint()).y()-topbar->mapTo(&window,QPoint(0,topbar->height())).y()<28);
        snapshot(&window,"settings-tools");
        back->click();
        QVERIFY(search->isVisible());
        search->setText("代理环境变量");
        QTest::keyClick(search,Qt::Key_Return);
        QVERIFY(settingRow("代理环境变量")->isVisible());
        QVERIFY(!settingRow("日志目录")->isVisible());
        back->click();
        banapig::test::requireChild<QPushButton>(&window,"settingsBackupRow")->click();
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
        QVERIFY(restoreForm->findChild<QListWidget*>("backupSelection")->isHidden());
        QVERIFY(restoreForm->findChild<QPushButton*>("previewBackup")->isVisible());
        QVERIFY(!restoreForm->findChild<QPushButton*>("submitBackup")->isEnabled());
        snapshot(&window,"backup");
        workspace->findChild<QPushButton*>("taskBack")->click();
        search->setText("恢复与迁移");
        QTest::keyClick(search,Qt::Key_Return);
        QCOMPARE(tabs->currentIndex(),restore);
        QVERIFY(workspace->isVisible());
        // The isolated window is disposed without issuing an OS exit or real write.
    }
    // P2.3：关于/更新合并为「维护与数据 › 更新与版本」一个任务；版本事实只维护一处。
    void aboutAndUpdateShareOneTaskAndOneVersionFact() {
        QTemporaryDir data; AppController controller(data.path(),true);
        QSignalSpy initialized(&controller,&AppController::initialized); controller.initialize(); QTRY_COMPARE(initialized.size(),1);
        MainWindow window(&controller); window.resize(940,700); window.show(); window.setPage(6); QCoreApplication::processEvents();
        // 旧的双入口（关于窗 + 独立更新窗）删除，只保留一个目录入口。
        QVERIFY(!window.findChild<QPushButton*>("settingsAboutRow"));
        QVERIFY(!window.findChild<QPushButton*>("settingsAppUpdateRow"));
        auto* entry=banapig::test::requireChild<QPushButton>(&window,"settingsUpdateRow");
        QCOMPARE(window.findChildren<QPushButton*>("settingsUpdateRow").size(),1);
        entry->click(); QCoreApplication::processEvents();
        auto* stack=banapig::test::requireChild<QStackedWidget>(&window,"settingsTaskStack");
        QCOMPARE(stack->currentWidget()->objectName(),QString("settingsUpdatePage"));
        auto* page=stack->currentWidget();
        auto* about=banapig::test::requireChild<QWidget>(&window,"aboutTask");
        QVERIFY(about->isVisible()); QVERIFY(page->isAncestorOf(about));
        auto* version=banapig::test::requireChild<QLabel>(&window,"aboutVersion");
        QVERIFY(version->isVisible()); QVERIFY(version->text().contains(QStringLiteral(BANAPIG_VERSION)));
        // 更新面板并入同一任务：不是独立窗口，也不再重复版本行。
        auto* panel=banapig::test::requireChild<QWidget>(&window,"appUpdateDialog");
        QVERIFY(panel->isVisible()); QVERIFY(!panel->isWindow()); QVERIFY(page->isAncestorOf(panel));
        bool hasCheck=false; for (auto* button:panel->findChildren<QPushButton*>()) if (button->text()==QString("检查更新")) hasCheck=true;
        QVERIFY2(hasCheck,"更新任务里必须有检查更新入口");
        int panelVersions=0; for (auto* label:panel->findChildren<QLabel*>()) if (label->text().contains(QStringLiteral(BANAPIG_VERSION))) ++panelVersions;
        QCOMPARE(panelVersions,0);
        int taskVersions=0; for (auto* label:page->findChildren<QLabel*>()) if (label->text().contains(QStringLiteral(BANAPIG_VERSION))) ++taskVersions;
        QCOMPARE(taskVersions,1);
        // 仍留在设置页内：没有另开任务工作区或独立工具窗。
        auto* host=banapig::test::requireChild<QStackedWidget>(&window,"contentHost");
        QCOMPARE(host->currentIndex(),0);
        QSignalSpy exited(&controller,&AppController::exitReady); controller.requestExit(); QTRY_COMPARE(exited.size(),1);
    }
    // P2.5：每个 settingRow 要么属于任务字段、要么显式登记为搜索专用；目录行有状态与可访问名。
    void settingsRowsAreReachableOrRegistered() {
        QTemporaryDir data; AppController controller(data.path(),true);
        QSignalSpy initialized(&controller,&AppController::initialized); controller.initialize(); QTRY_COMPARE(initialized.size(),1);
        MainWindow window(&controller); window.resize(940,700); window.show(); window.setPage(6); QCoreApplication::processEvents();
        // 合并后的更新任务懒创建：先打开一次，让它的两行也进入登记检查。
        banapig::test::requireChild<QPushButton>(&window,"settingsUpdateRow")->click(); QCoreApplication::processEvents();
        banapig::test::requireChild<QPushButton>(&window,"settingsBack")->click(); QCoreApplication::processEvents();
        QSet<QString> fields, searchOnly;
        for (const auto& task:SettingsCatalog::tasks()) for (const auto& field:task.fields) fields.insert(field);
        for (const auto& row:SettingsCatalog::searchOnlyRows()) searchOnly.insert(row.name);
        QSet<QString> seen;
        for (auto* row:window.findChildren<QWidget*>("settingRow")) {
            const auto name=row->property("settingSearchName").toString(); QVERIFY(!name.isEmpty());
            seen.insert(name);
            QVERIFY2(fields.contains(name)||searchOnly.contains(name),qPrintable(QStringLiteral("孤儿设置行：%1").arg(name)));
            QCOMPARE(row->property("settingsEntry").toString(),searchOnly.contains(name)?QString("search"):QString("task"));
        }
        for (const auto& field:fields) QVERIFY2(seen.contains(field),qPrintable(QStringLiteral("任务字段没有对应行：%1").arg(field)));
        QVERIFY2(seen.size()>=24,qPrintable(QStringLiteral("设置行只剩 %1 行").arg(seen.size())));
        // 目录行统一带「分组 › 标题」可访问名与可核对状态。
        int directoryRows=0;
        for (auto* action:window.findChildren<QPushButton*>()) {
            if (action->property("settingsDirectorySection").toString().isEmpty()) continue;
            ++directoryRows;
            QVERIFY2(action->accessibleName().contains(QStringLiteral("›")),qPrintable(action->accessibleName()));
            QVERIFY2(!action->accessibleDescription().isEmpty(),qPrintable(action->accessibleName()));
        }
        QVERIFY2(directoryRows>=15,qPrintable(QStringLiteral("目录行只剩 %1 行").arg(directoryRows)));
        auto* update=banapig::test::requireChild<QPushButton>(&window,"settingsUpdateRow");
        QVERIFY2(update->accessibleDescription().contains(QStringLiteral(BANAPIG_VERSION)),qPrintable(update->accessibleDescription()));
        auto* startup=banapig::test::requireChild<QPushButton>(&window,"settingsStartupRow");
        QVERIFY2(startup->accessibleDescription().startsWith(QStringLiteral("启动页：")),qPrintable(startup->accessibleDescription()));
        auto* hotkeys=banapig::test::requireChild<QPushButton>(&window,"settingsHotkeysRow");
        QVERIFY(!hotkeys->accessibleDescription().isEmpty());
        auto* backup=banapig::test::requireChild<QPushButton>(&window,"settingsBackupRow");
        QVERIFY2(backup->accessibleDescription().contains(QStringLiteral("备份")),qPrintable(backup->accessibleDescription()));
        // 搜索专用的四个备份行仍能到达各自的备份任务页（不是死入口）。
        for (const auto& entry:SettingsCatalog::searchOnlyRows()) {
            window.setPage(6); QCoreApplication::processEvents();
            auto* search=banapig::test::requireChild<QLineEdit>(&window,"settingsSearch");
            search->clear(); search->setText(entry.name); QTest::keyClick(search,Qt::Key_Return); QCoreApplication::processEvents();
            TaskWorkspace* workspace=nullptr;
            for (auto* candidate:window.findChildren<TaskWorkspace*>()) if (candidate->isVisible()) workspace=candidate;
            QVERIFY2(workspace,qPrintable(entry.name));
            auto* tabs=workspace->findChild<QTabBar*>("taskTabs"); QVERIFY(tabs);
            int index=-1; for (int i=0;i<tabs->count();++i) if (tabs->tabText(i)==entry.title) index=i;
            QVERIFY2(index>=0,qPrintable(entry.title));
            QCOMPARE(tabs->currentIndex(),index);
            auto* back=workspace->findChild<QPushButton*>("taskBack"); QVERIFY(back); back->click(); QCoreApplication::processEvents();
        }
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
            QVERIFY2(TaskScrolling::editorOwnsScrolling(editor),qPrintable(item.key+QStringLiteral(" 未声明滚动所有权")));
            for (auto* parent=editor->parentWidget();parent;parent=parent->parentWidget())
                QVERIFY2(parent->objectName()!=QStringLiteral("taskScroll"),qPrintable(item.key+QStringLiteral(" 被外层再包一层滚动")));
            int visible=0,areas=0; countScrolling(editor,visible,areas);
            QVERIFY2(visible<=1,qPrintable(QStringLiteral("%1 可见垂直滚动条 %2 条（共 %3 个滚动区）").arg(item.key).arg(visible).arg(areas)));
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
        QVERIFY2(stretchScroll->height()>narrow,qPrintable(QStringLiteral("backupScroll %1 → %2").arg(narrow).arg(stretchScroll->height())));
        // P6 几何断言：编辑器装进 840×560 工作区后不得产生横向滚动——滚动区
        // 视口与内容同宽、横条不可见；"只查纵向滚动条"会漏掉内容被横向裁切。
        workspace.resize(840,560); QTest::qWait(40);
        QVERIFY2(stretchScroll->viewport()->width()<=workspace.width(),
                 qPrintable(QStringLiteral("backupScroll 视口 %1 > 工作区 %2")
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
            QVERIFY2(empty->isVisible(),qPrintable(QStringLiteral("Peer 空态在 %1%% 不可见").arg(scale)));
            auto* text=banapig::test::requireChild<QLabel>(empty,"tunnelPeerEmptyText");
            QVERIFY(!text->text().isEmpty()); QVERIFY(text->toolTip()==text->text());
            auto* next=banapig::test::requireChild<QPushButton>(empty,"tunnelPeerEmptyAction");
            QVERIFY(next->isVisible()); QCOMPARE(next->text(),QStringLiteral("导入配置"));
            // P6 几何断言：空态整体落在 Peer 页可视区内，主行动不小于最小点击高度，
            // 不能出现"空态存在但被页边裁掉/按钮缩成小条"的假通过。
            const QRect emptyInPage(empty->mapTo(page,QPoint()),empty->size());
            QVERIFY2(page->rect().contains(emptyInPage),
                     qPrintable(QStringLiteral("Peer 空态超出页面：empty %1x%2 @%3,%4 / page %5x%6")
                                    .arg(empty->width()).arg(empty->height())
                                    .arg(emptyInPage.x()).arg(emptyInPage.y())
                                    .arg(page->width()).arg(page->height())));
            QVERIFY2(next->height()>=int(UiTheme::MinimumTarget),
                     qPrintable(QStringLiteral("导入配置高 %1 < 最小点击高度 %2")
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
            QVERIFY2(cards->viewport()->rect().contains(card),qPrintable(QString("row %1 rect %2,%3 %4x%5 viewport %6x%7 grid %8x%9 scroll %10,%11")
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
        QVERIFY(!list->findChild<QPushButton*>("emptyStateAction")->isVisible()); snapshot(&window,"profiles");
        QTest::mouseClick(qobject_cast<ProfileCardWidget*>(list->indexWidget(index))->button(ProfileCardWidget::Action::Menu),Qt::LeftButton);
        auto* profileMenu=window.findChild<QMenu*>("profileContextMenu"); QVERIFY(profileMenu);
        profileMenu->hide(); profileMenu->actions().first()->trigger();
        auto* profileWorkspace=window.findChild<TaskWorkspace*>("taskWorkspace"); QVERIFY(profileWorkspace);
        QTRY_VERIFY(profileWorkspace->isVisible()); QVERIFY(profileWorkspace->context().endsWith(":content"));
        auto* profileTabs=profileWorkspace->findChild<QTabBar*>("taskTabs"); QVERIFY(profileTabs&&profileTabs->isVisible());
        QCOMPARE(profileTabs->tabText(0),QString("节点与组"));
        profileTabs->setCurrentIndex(2); auto* dns=window.findChild<QDialog*>("dnsDialog"); QVERIFY(dns&&!dns->isWindow());
        auto* dnsFields=dns->findChild<YamlFormEditor*>(); QVERIFY(dnsFields); QVERIFY(dnsFields->isHidden());
        auto* dnsToggle=dns->findChild<QCheckBox*>("dnsOverrideEnabled"); QVERIFY(dnsToggle);
        dnsToggle->setChecked(true); QVERIFY(dnsFields->isVisible());
        auto* dnsEditor=dns->findChild<QPlainTextEdit*>("dnsOverrideEditor"); QVERIFY(dnsEditor);
        auto* dnsMode=dns->findChild<QPushButton*>("dnsEditMode"); QVERIFY(dnsMode&&dnsMode->isVisible());
        dnsMode->click(); QVERIFY(dnsEditor->isVisible()); QCOMPARE(dnsMode->text(),QString("常用字段"));
        dnsMode->click(); QVERIFY(!dnsEditor->isVisible());
        dnsEditor->setPlainText("enable: true\n"); snapshot(&window,"profile-dns-editing");
        profileTabs->setCurrentIndex(1); profileTabs->setCurrentIndex(2);
        QCOMPARE(dnsEditor->toPlainText(),QString("enable: true\n"));
        window.setPage(0); QVERIFY(!profileWorkspace->isVisible());
        window.setPage(1); QVERIFY(profileWorkspace->isVisible());
        QCOMPARE(dnsEditor->toPlainText(),QString("enable: true\n"));
        window.resize(840,560); QCoreApplication::processEvents();
        QCOMPARE(banapig::test::requireChild<QWidget>(&window,"sidebar")->width(),144);
        for (auto* parent=dns->parentWidget();parent;parent=parent->parentWidget())
            QVERIFY(parent->objectName()!="taskScroll");
        snapshot(&window,"profile-dns-compact");
        dnsEditor->clear(); dnsToggle->setChecked(false);
        QTimer::singleShot(0,[] { if (auto* box=qobject_cast<QMessageBox*>(QApplication::activeModalWidget())) box->button(QMessageBox::Yes)->click(); });
        profileWorkspace->findChild<QPushButton*>("taskBack")->click();
        QTRY_VERIFY(list->isVisible());
        window.setPage(0);
        QVERIFY(!profileWorkspace->isVisible());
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
QTEST_MAIN(FlatWorkspaceTests)
#include "FlatWorkspaceTests.moc"
