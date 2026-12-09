#include "UiTestHelpers.h"
#include "app/AppController.h"
#include "domain/Validation.h"
#include "common/AtomicFile.h"
#include "common/Translation.h"
#include "ui/ConnectionOptions.h"
#include "ui/ConnectionDetailsDialog.h"
#include "ui/RuleOverlayDialog.h"
#include "ui/DetailsDrawer.h"
#include <QClipboard>
#include <QComboBox>
#include <QPlainTextEdit>
#include <QTableWidget>
#include <QDialog>
#include <QDialogButtonBox>
#include <QMessageBox>
#include <QScopeGuard>
#include <QPointer>
#include <type_traits>
#include "ui/ActivityTableModel.h"
#include "ui/MainWindow.h"
#include "ui/WidgetStyle.h"
#include "ui/UiTheme.h"
#include "app/ConnectionSession.h"
#include "profile/ProfileStore.h"
#include "MockHttp.h"
#include "LanguageRoundTrip.h"
#include "domain/LocalizedText.h"
#include "ui/UiText.h"
#include "ui/NodeRowModel.h"
#include <QStandardItemModel>
#include <QSet>
#include <QAbstractButton>
#include <QFile>
#include <QLabel>
#include <QTranslator>
#include <QRegularExpression>
#include "ui/MainWindow.h"
#include <QtTest>
#include <QTemporaryDir>
#include <QTableView>
#include <QHeaderView>
#include <QLineEdit>
#include <QLabel>
#include <QToolButton>
#include <QCheckBox>
#include <QKeyEvent>
#include <QAction>
#include <QPushButton>
#include <QJsonDocument>
#include <QScrollBar>
#include <QFrame>
#include <QScrollArea>
#include <QMenu>
#include <QContextMenuEvent>
#include "platform/GlobalHotkeys.h"
#include "profile/WebDavClient.h"
#include "profile/SubscriptionDownloader.h"
using namespace banapig;
class ViewPlatform final : public PlatformServices {
public:
    int writes=0; bool failSeal=false;
    Result readProxy() override { return {true,{},{{"flags",1},{"server",""},{"bypass",""},{"pac",""}}}; }
    Result writeProxy(const QJsonObject&) override { ++writes; return Result::fail("prohibited"); }
    QJsonObject proxyTarget(int) const override { return {}; }
    bool proxyEnabled(const QJsonObject&) const override { return false; }
    Result autoStart(bool,const QString&) override { ++writes; return Result::fail("prohibited"); }
    Result readAutoStart(const QString&) override { return {true,{},{{"enabled",false}}}; }
    Result seal(const QByteArray& in,QByteArray& out) override { if (failSeal) return Result::fail("injected index failure"); out=in; return {}; }
    Result open(const QByteArray& in,QByteArray& out) override { out=in; return {}; }
    Result secureDirectory(const QString& path) override { return QDir().mkpath(path)?Result{}:Result::fail("mkdir"); }
    Result attachChild(qint64) override { return {}; }
    Result ownsTcpPort(qint64,int) override { return {}; }
};
class ConnectionViewTests final : public QObject {
    Q_OBJECT
private slots:
    void languageChangesOnlyConnectionPresentation() {
        const auto restore=qScopeGuard([]{Translation::instance().setLanguage("zh_CN");});
        ActivityTableModel model(true);const QJsonArray rows{QJsonObject{{"id","stable"},{"_paused",true},{"download",512},{"metadata",QJsonObject{{"host","user-%1.example"},{"process","中文.exe"}}}}};
        model.setRows(rows);QPersistentModelIndex index(model.index(0,0));
        QSignalSpy resets(&model,&QAbstractItemModel::modelReset);const auto facts=model.index(0,0).data(Qt::UserRole+3);
        QVERIFY(Translation::instance().setLanguage("en"));QTRY_COMPARE(model.headerData(ConnectionColumns::Process,Qt::Horizontal,Qt::DisplayRole).toString(),QString("Process"));
        QCOMPARE(model.index(0,ConnectionColumns::State).data().toString(),QString("Paused snapshot"));
        QCOMPARE(model.index(0,ConnectionColumns::Download).data(Qt::UserRole+1).toDouble(),512.0);QCOMPARE(model.index(0,0).data(Qt::UserRole+3),facts);
        QVERIFY(index.isValid());QCOMPARE(index.data(Qt::UserRole).toString(),QString("stable"));QCOMPARE(index.data().toString(),QString("user-%1.example"));QCOMPARE(resets.count(),0);
        QVERIFY(Translation::instance().setLanguage("zh_CN"));QCOMPARE(model.index(0,ConnectionColumns::State).data().toString(),QString::fromUtf8("暂停快照"));QCOMPARE(resets.count(),0);
    }
    void nodeRowContextFollowsLanguageWithoutReset() {
        QStandardItemModel source;
        for (const auto& name : {QStringLiteral("node-a"), QStringLiteral("node-b")}) {
            auto* item = new QStandardItem(name);
            item->setData(name, Qt::UserRole);
            source.appendRow(item);
        }
        NodeRowModel model;
        model.setSource(&source);
        model.setGroupAutomatic(false);
        model.setGroupContext(QStringLiteral("group-a"),
                              localized("ProxyNodes", "Pending \u00b7 last observed %1").arg(QStringLiteral("12:00")));
        const auto member = model.memberAt(1);
        QSignalSpy reset(&model, &QAbstractItemModel::modelReset);
        QSignalSpy changed(&model, &QAbstractItemModel::dataChanged);
        QVERIFY(Translation::instance().setLanguage("en"));
        QCoreApplication::processEvents();
        QCOMPARE(reset.count(), 0);
        QVERIFY(changed.count() > 0);
        QCOMPARE(model.memberAt(1), member);
        QVERIFY(Translation::instance().setLanguage("zh_CN"));
        QCoreApplication::processEvents();
        QCOMPARE(reset.count(), 0);
    }
    void englishUiAfterLanguageSwitchHasNoChinese() {
        QTemporaryDir root; auto platform=std::make_shared<ViewPlatform>();
        AppController c(root.path(),true,nullptr,platform);
        QSignalSpy initialized(&c,&AppController::initialized); c.initialize(); QTRY_COMPARE(initialized.size(),1);
        MainWindow window(&c); window.resize(1200,800); window.show();
        const auto restore=qScopeGuard([]{Translation::instance().setLanguage("zh_CN");});
        QVERIFY(Translation::instance().setLanguage("en"));
        QCoreApplication::processEvents(); QCoreApplication::processEvents(); QCoreApplication::processEvents();
        QStringList offenders;
        const QRegularExpression han(QStringLiteral("[\u3400-\u9fff]"));
        // Qt 自带的滚动条子控件在创建时由框架本地化，应用层无法重绑；仅这两个名字豁免。
        const QSet<QString> frameworkOwned{QStringLiteral("ScrollLeftButton"),QStringLiteral("ScrollRightButton")};
        const auto note=[&](const QString& name,const QString& where,const QString& text){
            if(frameworkOwned.contains(name)||!han.match(text).hasMatch())return;
            offenders<<where+":"+text.left(48);
        };
        for(auto* w:window.findChildren<QWidget*>()){
            note(w->objectName(),w->objectName()+".tooltip",w->toolTip());
            note(w->objectName(),w->objectName()+".a11y",w->accessibleName());
            if(auto* label=qobject_cast<QLabel*>(w)) note(label->objectName(),label->objectName(),label->text());
            if(auto* button=qobject_cast<QAbstractButton*>(w)) note(button->objectName(),button->objectName(),button->text());
            if(auto* edit=qobject_cast<QLineEdit*>(w)) note(edit->objectName(),edit->objectName()+".placeholder",edit->placeholderText());
        }
        QVERIFY2(offenders.isEmpty(),qUtf8Printable(offenders.join(" | ")));
    }
    void bundledTranslationResourcesLoad() {
        QFile zh(":/i18n/banapig_zh_CN.qm"); QVERIFY(zh.exists()); QVERIFY(zh.size()>4096);
        QFile en(":/i18n/banapig_en.qm"); QVERIFY(en.exists());
        QFile qt(":/i18n/qtbase_zh_CN.qm"); QVERIFY(qt.exists());
        QTranslator translator; QVERIFY(translator.load(":/i18n/banapig_zh_CN.qm"));
        QTranslator english; QVERIFY(english.load(":/i18n/banapig_en.qm"));
        QTranslator framework; QVERIFY(framework.load(":/i18n/qtbase_zh_CN.qm"));
    }
    void englishUiContainsNoChineseLiterals() {
        const auto restore=qScopeGuard([]{Translation::instance().setLanguage("zh_CN");});
        QVERIFY(Translation::instance().setLanguage("en"));
        QCoreApplication::processEvents();
        QTemporaryDir root; auto platform=std::make_shared<ViewPlatform>();
        AppController c(root.path(),true,nullptr,platform);
        QSignalSpy initialized(&c,&AppController::initialized); c.initialize(); QTRY_COMPARE(initialized.size(),1);
        MainWindow window(&c); window.resize(1200,800); window.show();
        QCoreApplication::processEvents(); QCoreApplication::processEvents();
        QStringList offenders;
        const QRegularExpression han(QStringLiteral("[\u3400-\u9fff]"));
        const auto note=[&](const QString& where,const QString& text){ if(han.match(text).hasMatch()) offenders<<where+":"+text.left(48); };
        for(auto* w:window.findChildren<QWidget*>()){
            note(w->objectName()+".tooltip",w->toolTip());
            note(w->objectName()+".a11y",w->accessibleName());
            if(auto* label=qobject_cast<QLabel*>(w)) note(label->objectName(),label->text());
            if(auto* button=qobject_cast<QAbstractButton*>(w)) note(button->objectName(),button->text());
            if(auto* edit=qobject_cast<QLineEdit*>(w)) note(edit->objectName()+".placeholder",edit->placeholderText());
        }
        QVERIFY2(offenders.isEmpty(),qUtf8Printable(offenders.join(" | ")));
    }
    void languageRoundTripHelperKeepsUiTextBindingInSync() {
        QWidget root; auto* label=new QLabel(&root); label->setObjectName("roundTripProbe");
        UiText::set(label,"text",localized("Settings","Appearance"));
        QSet<QString> seen;
        QVERIFY(banapig::test::runInBothLanguages(root,[&]{
            // 期望值取自当前语言的同一目录项，不硬编码某一种译文。
            const auto expected=QCoreApplication::translate("Settings","Appearance");
            QCOMPARE(label->text(),expected);
            seen.insert(label->text());
        }));
        QCOMPARE(seen.size(),2);
    }
    void sparseConnectionRefreshPreservesIdentityAndBoundsNotifications() {
        ActivityTableModel model(true);
        QJsonArray rows;
        for (int i=0;i<100;++i) rows.append(QJsonObject{{"id",QString::number(i)},{"download",i}});
        model.setRows(rows);
        QSortFilterProxyModel proxy; proxy.setSourceModel(&model); proxy.setSortRole(Qt::UserRole+1);
        proxy.sort(ConnectionColumns::Download,Qt::DescendingOrder);
        QPersistentModelIndex selected(proxy.mapFromSource(model.index(50,0)));
        QSignalSpy changed(&model,&QAbstractItemModel::dataChanged), reset(&model,&QAbstractItemModel::modelReset);
        auto update=[&](int index) { auto row=rows[index].toObject(); row["download"]=row["download"].toInt()+1; rows[index]=row; };
        update(50); model.setRows(rows);
        QCOMPARE(changed.size(),1); QCOMPARE(reset.size(),0);
        QCOMPARE(qvariant_cast<QModelIndex>(changed[0][0]).row(),50);
        QCOMPARE(qvariant_cast<QModelIndex>(changed[0][1]).row(),50);
        QVERIFY(selected.isValid()); QCOMPARE(selected.data(Qt::UserRole).toString(),QString("50"));
        for (int i=1;i<proxy.rowCount();++i)
            QVERIFY(proxy.index(i-1,ConnectionColumns::Download).data(Qt::UserRole+1).toDouble() >= proxy.index(i,ConnectionColumns::Download).data(Qt::UserRole+1).toDouble());
        changed.clear(); model.setRows(rows); QCOMPARE(changed.size(),0);
        update(2); update(98); model.setRows(rows);
        QCOMPARE(changed.size(),1);
        QCOMPARE(qvariant_cast<QModelIndex>(changed[0][0]).row(),2);
        QCOMPARE(qvariant_cast<QModelIndex>(changed[0][1]).row(),98);
        auto reordered=rows; reordered[0]=rows[1]; reordered[1]=rows[0]; model.setRows(reordered);
        QCOMPARE(reset.size(),1); QVERIFY(!selected.isValid());
    }
    void viewPreferenceRejectionBelongsToConnections() {
        QTemporaryDir root;
        auto platform=std::make_shared<ViewPlatform>();
        AppController c(root.path(),true,nullptr,platform);
        QSignalSpy initialized(&c,&AppController::initialized);
        c.initialize(); QTRY_COMPARE(initialized.size(),1);
        MainWindow window(&c); window.show(); window.setPage(4);
        QSignalSpy finished(&c,&AppController::operationFinished);
        c.updateConnectionView(QJsonObject{{"columns","invalid"}});
        QVERIFY(!finished.isEmpty());
        QCOMPARE(qvariant_cast<OperationId>(finished.last()[2]),OperationId::ConnectionViewSave);
        auto* hint=window.findChild<QLabel*>("connectionSamplingStatus");
        QVERIFY(hint); QVERIFY(hint->text().contains("操作未完成"));
        window.setPage(6);
        QVERIFY(!window.findChild<QLabel*>("settingsDraftHint"));
        window.setPage(4);
        QVERIFY(hint->text().contains("操作未完成"));
    }

    void readonlyColumnControlReportsFailureWithoutRetryLoop() {
        QTemporaryDir root;
        QVERIFY(writeAtomic(root.path()+"/state.dat","damaged-index").ok);
        auto platform=std::make_shared<ViewPlatform>();
        AppController c(root.path(),true,nullptr,platform);
        QSignalSpy initialized(&c,&AppController::initialized);
        c.initialize(); QTRY_COMPARE(initialized.size(),1); QVERIFY(c.state().readOnly);
        MainWindow window(&c); window.show(); window.setPage(4);
        QSignalSpy finished(&c,&AppController::operationFinished);
        auto* regex=window.findChild<QToolButton*>("connectionRegex"); QVERIFY(regex);
        regex->click();
        QTRY_VERIFY(!finished.isEmpty());
        QCOMPARE(qvariant_cast<OperationId>(finished.last()[2]),OperationId::ConnectionViewSave);
        QVERIFY(!finished.last()[0].toBool());
        QVERIFY(banapig::test::requireChild<QLabel>(&window,"connectionSamplingStatus")->text().contains("草稿"));
        const int attempts=finished.size();
        QTest::qWait(900);
        QCOMPARE(finished.size(),attempts);
        QCOMPARE(platform->writes,0);
    }
    void initTestCase() { QVERIFY(Translation::instance().setLanguage("zh_CN"));WidgetStyle::install(); }
    void returningToConnectionsRestoresFilterSelectionAndPosition() {
        QTemporaryDir root; auto platform=std::make_shared<ViewPlatform>(); AppController c(root.path(),true,nullptr,platform);
        QSignalSpy initialized(&c,&AppController::initialized); c.initialize(); QTRY_COMPARE(initialized.size(),1);
        MainWindow window(&c); window.resize(850,540); window.show(); window.setPage(4);
        auto* table=window.findChild<QTableView*>("connectionsTable");
        auto* search=window.findChild<QLineEdit*>("connectionsSearch");
        QVERIFY(table && search && c.connectionsVisible());
        QJsonArray snapshot;
        for (int i=0;i<60;++i)
            snapshot.append(QJsonObject{{"id",QString("connection-%1").arg(i)},
                {"metadata",QJsonObject{{"host",QString("match-%1.example").arg(i)},
                    {"destinationPort",443}}}});
        const auto refresh=[&] { const_cast<QJsonArray&>(c.connections())=snapshot; c.connectionsChanged(); };
        search->setText("match-"); refresh();
        QTRY_COMPARE(table->model()->rowCount(),60);
        auto* scroll=table->verticalScrollBar(); QTRY_VERIFY(scroll->maximum()>0);
        table->selectRow(20);
        const auto selected=table->selectionModel()->selectedRows().first().data(Qt::UserRole).toString();
        scroll->setValue(qMin(250,scroll->maximum())); const int position=scroll->value(); QVERIFY(position>0);
        window.setPage(0); QVERIFY(!c.connectionsVisible());
        window.setPage(4); QVERIFY(c.connectionsVisible()); refresh();
        window.setPage(5); QVERIFY(!c.connectionsVisible());   // 独立页：离开即隐藏
        window.setPage(4); QVERIFY(c.connectionsVisible()); refresh();
        QCOMPARE(search->text(),QString("match-")); QCOMPARE(scroll->value(),position);
        QCOMPARE(table->selectionModel()->selectedRows().first().data(Qt::UserRole).toString(),selected);
        scroll->setValue(qMin(330,scroll->maximum())); const int tabPosition=scroll->value();
        QCOMPARE(scroll->value(),tabPosition);
        QCOMPARE(search->text(),QString("match-"));
        // P2.6：详情不再是独立 QDialog；抽屉在离开页面后关闭，且不会自动重开。
        auto* detailDrawer=window.findChild<QFrame*>("nodeDetailsDrawer");
        QVERIFY(!detailDrawer || !detailDrawer->isVisible());
        QCOMPARE(platform->writes,0);
    }
    // 页级回执 tone 贯通（页4）：断开/关闭连接的结论与采样状态共用一条 hint。
    // 失败必须错误色、成功必须成功色，切页后由页面缓存重放而不能退化成中性。
    void connectionFeedbackKeepsToneAcrossPages() {
        QTemporaryDir root; auto platform=std::make_shared<ViewPlatform>();
        AppController c(root.path(),true,nullptr,platform); QSignalSpy init(&c,&AppController::initialized); c.initialize(); QTRY_COMPARE(init.size(),1);
        MockHttp server; QVERIFY(listenIsolated(server));
        server.handler=[&](const QByteArray& request) {
            if (request.startsWith("GET /connections ")) return HttpResponse{200,QJsonDocument(QJsonObject{{"connections",QJsonArray{}},{"uploadTotal",0},{"downloadTotal",0}}).toJson()};
            return HttpResponse{200,QByteArray("{\"proxies\":{}}")};
        };
        c.findChild<MihomoClient*>()->configure(server.serverPort(),"fixture");
        auto& state=const_cast<AppState&>(c.state()); state.ready=true; state.core=CoreState::Running;
        MainWindow window(&c); window.resize(850,540); window.show(); window.setPage(4);
        QTRY_VERIFY(c.connectionsCurrent());
        auto* hint=banapig::test::requireChild<QLabel>(&window,"connectionSamplingStatus");
        banapig::test::deliverReceiptFixture(c,false,"连接已离开当前快照，请重新选择",OperationId::ConnectionClose);
        QCoreApplication::processEvents();
        QVERIFY2(hint->text().contains("重新选择"),qUtf8Printable(hint->text()));
        QCOMPARE(hint->property("tone").toString(),QString("error"));
        banapig::test::deliverReceiptFixture(c,true,"连接已关闭",OperationId::ConnectionClose);
        QCoreApplication::processEvents();
        QVERIFY2(hint->text().contains("连接已关闭"),qUtf8Printable(hint->text()));
        QCOMPARE(hint->property("tone").toString(),QString("success"));
        // 离开再回来：页面 refresh() 用同一份缓存重放结论，tone 不退化。
        window.setPage(0); QCoreApplication::processEvents();
        window.setPage(4); QCoreApplication::processEvents();
        QVERIFY2(hint->text().contains("连接已关闭"),qUtf8Printable(hint->text()));
        QCOMPARE(hint->property("tone").toString(),QString("success"));
        banapig::test::deliverReceiptFixture(c,true,"操作完成",OperationId::ConnectionViewSave);
        QCoreApplication::processEvents();
        QVERIFY(hint->text().isEmpty());
        QVERIFY(!hint->text().startsWith(" · "));
        QCOMPARE(platform->writes,0); window.hide();
    }
    void logCommandsHaveOneVisibleEntryAndCopySelection() {
        QTemporaryDir root; auto platform=std::make_shared<ViewPlatform>(); AppController c(root.path(),true,nullptr,platform);
        QSignalSpy initialized(&c,&AppController::initialized); c.initialize(); QTRY_COMPARE(initialized.size(),1);
        MainWindow window(&c); window.show(); window.setPage(5);
        auto* view=window.findChild<QPlainTextEdit*>("logView");
        auto* menu=window.findChild<QMenu*>("logOptionsMenu");
        auto* exportButton=window.findChild<QToolButton*>("exportDiagnosticsButton");
        auto* logToolbar=window.findChild<QWidget*>("logToolbar");
        QVERIFY(view && menu && exportButton && exportButton->isVisible() && logToolbar);
        // The export belongs to the same local toolbar as the log filters.
        QVERIFY(logToolbar->isAncestorOf(exportButton));
        // 动作唯一所有权：每页只有一套导出/清空/暂停/回到最新，且各自只定义一次。
        auto* proxyPage=window.findChild<QWidget*>("proxyLogsPage"); QVERIFY(proxyPage);
        auto* tunnelPage=window.findChild<QWidget*>("tunnelLogsPage"); QVERIFY(tunnelPage);
        QCOMPARE(proxyPage->findChildren<QAction*>("exportDiagnostics").size(),1);
        QCOMPARE(proxyPage->findChildren<QAction*>("clearLogView").size(),1);
        QCOMPARE(tunnelPage->findChildren<QAction*>("tunnelExportDiagnostics").size(),1);
        QCOMPARE(tunnelPage->findChildren<QAction*>("tunnelClearLogView").size(),1);
        QCOMPARE(tunnelPage->findChildren<QComboBox*>("tunnelLogLevelFilter").size(),1);
        // P5：级别下拉有可见标签（而不只有 tooltip），标签 buddy 指向下拉，两页都有可读名字。
        for (const auto& pair:QList<QPair<QString,QString>>{{"logLevelFilter","logLevelLabel"},{"tunnelLogLevelFilter","tunnelLogLevelLabel"}}) {
            auto* combo=window.findChild<QComboBox*>(pair.first); QVERIFY(combo);
            auto* label=window.findChild<QLabel*>(pair.second);
            QVERIFY2(label,qUtf8Printable(pair.second));
            QCOMPARE(label->text(),QString("级别"));
            QCOMPARE(label->buddy(),static_cast<QWidget*>(combo));
            QVERIFY2(combo->accessibleName().contains("日志级别"),qUtf8Printable(combo->accessibleName()));
        }
        // 导出是控制器级全来源快照：入口必须明示范围，不能暗示"只导出本页来源"。
        auto* exportAction=window.findChild<QAction*>("exportDiagnostics"); QVERIFY(exportAction);
        QVERIFY(exportAction->text().contains("导出诊断")); QVERIFY(exportAction->toolTip().contains("全部来源"));
        // P2 复核③：可见按钮文案本身也要写明「全部来源」，不能只藏在 tooltip/a11y 里。
        QVERIFY2(exportButton->text().contains("导出诊断"),qUtf8Printable(exportButton->text()));
        auto* tunnelExportButton=window.findChild<QToolButton*>("tunnelExportDiagnosticsButton"); QVERIFY(tunnelExportButton);
        QVERIFY2(tunnelExportButton->text().contains("导出诊断"),qUtf8Printable(tunnelExportButton->text()));
        auto* tunnelExportAction=window.findChild<QAction*>("tunnelExportDiagnostics"); QVERIFY(tunnelExportAction);
        // 隧道页导出与代理页一样受 busy/exiting 门控：导入/退出进行中不得弹出保存对话框。
        auto& logState=const_cast<AppState&>(c.state());
        logState.busy=true; c.stateChanged(); QCoreApplication::processEvents();
        QVERIFY(!exportAction->isEnabled()); QVERIFY(!tunnelExportAction->isEnabled());
        logState.busy=false; logState.exiting=true; c.stateChanged(); QCoreApplication::processEvents();
        QVERIFY(!exportAction->isEnabled()); QVERIFY(!tunnelExportAction->isEnabled());
        logState.exiting=false; c.stateChanged(); QCoreApplication::processEvents();
        QVERIFY(exportAction->isEnabled()); QVERIFY(tunnelExportAction->isEnabled());
        // 回到最新是视口浮层胶囊，不占工具条骨架行；两页实现同一个契约。
        auto* follow=window.findChild<QPushButton*>("followLatestLogs"); QVERIFY(follow);
        QVERIFY(!logToolbar->isAncestorOf(follow));
        QCOMPARE(follow->parentWidget(),view->viewport());
        auto* tunnelFollow=window.findChild<QPushButton*>("tunnelFollowLatestLogs"); QVERIFY(tunnelFollow);
        auto* tunnelToolbar=window.findChild<QWidget*>("tunnelLogToolbar"); QVERIFY(tunnelToolbar);
        QVERIFY(!tunnelToolbar->isAncestorOf(tunnelFollow));
        c.diagnostics()->append("core", "Log page remains readable before core startup");
        QTRY_VERIFY(view->toPlainText().contains("Log page remains readable"));
        QVERIFY(!banapig::test::requireChild<QLabel>(&window,"logEmptyState")->isVisible());
        QVERIFY(!window.findChild<QToolButton*>("clearLogViewButton"));
        QAction* copy=nullptr; int clearCount=0, exportCount=0;
        for (auto* action:menu->actions()) {
            if (action->text()=="复制选中") copy=action;
            if (action->text()=="清空视图") ++clearCount;
            if (action->text().contains("导出")) ++exportCount;
        }
        QVERIFY(copy); QCOMPARE(clearCount,1); QCOMPARE(exportCount,0);
        view->setPlainText("line one\nline two");
        auto cursor=view->textCursor(); cursor.movePosition(QTextCursor::Start); cursor.movePosition(QTextCursor::EndOfLine,QTextCursor::KeepAnchor); view->setTextCursor(cursor);
        QVERIFY(copy->isEnabled());
        const auto old=QApplication::clipboard()->text(); const auto restore=qScopeGuard([old] { QApplication::clipboard()->setText(old); });
        copy->trigger(); QCOMPARE(QApplication::clipboard()->text(),QString("line one"));
        // 导出范围=全部来源：本页固定的代理来源不显示的隧道/应用行也必须出现在导出快照里。
        c.diagnostics()->append("wireguard","all-source tunnel line");
        c.diagnostics()->append("app","all-source app line");
        QVERIFY(!view->toPlainText().contains("all-source tunnel line"));
        QVERIFY(!view->toPlainText().contains("all-source app line"));
        QSignalSpy finished(&c,&AppController::operationFinished);
        const auto report=root.path()+"/diagnostics-all-sources.json";
        c.exportDiagnostics(report); QTRY_COMPARE(finished.size(),1); QVERIFY(finished.last()[0].toBool());
        QByteArray exported; QVERIFY(readFile(report,exported).ok);
        QVERIFY(exported.contains("all-source tunnel line")); QVERIFY(exported.contains("all-source app line"));
        QVERIFY(QJsonDocument::fromJson(exported).object().value("logs").isArray());
        QCOMPARE(platform->writes,0);
    }
    void ruleSuggestionsUseOnlySafeObservedFields() {
        const auto suggestions=ConnectionDetailsInspector::ruleSuggestions({{"metadata",QJsonObject{{"host","Example.TEST."},{"destinationIP","2001:db8::1"},{"processPath","C:\\Apps\\browser.exe"}}}});
        QCOMPARE(suggestions.size(),3); QCOMPARE(suggestions[0].toObject().value("payload").toString(),QString("example.test")); QCOMPARE(suggestions[1].toObject().value("type").toString(),QString("IP-CIDR6")); QCOMPARE(suggestions[1].toObject().value("payload").toString(),QString("2001:db8::1/128")); QCOMPARE(suggestions[1].toObject().value("option").toString(),QString("no-resolve")); QCOMPARE(suggestions[2].toObject().value("payload").toString(),QString("browser.exe"));
        for (const auto& host:QStringList{"127.0.0.1","bad,example.test","bad\nexample.test",QString(254,'a')}) QVERIFY(ConnectionDetailsInspector::ruleSuggestions({{"metadata",QJsonObject{{"host",host}}}}).isEmpty());
        for (const auto& process:QStringList{"a,b.exe","a\nb.exe",QString(257,'a')}) QVERIFY(ConnectionDetailsInspector::ruleSuggestions({{"metadata",QJsonObject{{"process",process}}}}).isEmpty());
        QVERIFY(ConnectionDetailsInspector::ruleSuggestions({{"metadata",QJsonObject{{"destinationIP","fe80::1%4"}}}}).isEmpty()); QVERIFY(ConnectionDetailsInspector::ruleSuggestions({}).isEmpty());
        const auto v4=ConnectionDetailsInspector::ruleSuggestions({{"metadata",QJsonObject{{"destinationIP","192.0.2.1"}}}}); QCOMPARE(v4[0].toObject().value("payload").toString(),QString("192.0.2.1/32"));
    }
    // P2.6：详情内容写进 DetailsDrawer（与节点详情同一外壳），字段/复制/上下文禁用在
    // 打开时快照上仍然成立；不再有 QDialog 包装与第二套滚动。
    void structuredSnapshotCopyAndStaleContext() {
        QTemporaryDir root; auto platform=std::make_shared<ViewPlatform>(); AppController c(root.path(),true,nullptr,platform); QSignalSpy initialized(&c,&AppController::initialized); c.initialize(); QTRY_COMPARE(initialized.size(),1);
        Profile profile; profile.id=newId(); profile.name="Fixture"; profile.active="v1"; const_cast<QVector<Profile>&>(c.profiles()).append(profile); auto& state=const_cast<AppState&>(c.state()); state.ready=true; state.core=CoreState::Running; state.activeProfile=profile.id;
        const_cast<QJsonObject&>(c.proxies())=QJsonObject{{"G",QJsonObject{{"all",QJsonArray{"Leaf"}},{"now","Leaf"}}},{"Leaf",QJsonObject{{"type","Http"}}}};
        const QString path="C:/"+QString(900,'x')+"/browser.exe"; const QJsonObject row{{"id",newId()},{"metadata",QJsonObject{{"host","example.test"},{"destinationIP","2001:db8::1"},{"destinationPort",443},{"processPath",path}}},{"chains",QJsonArray{"Leaf","G","Missing"}},{"_observed_at","2026-10-17T01:02:03.000Z"},{"rule","Domain"},{"rulePayload","example.test"},{"_active",false}};
        ActivityTableModel model(true); model.setRows({row}); QCOMPARE(model.index(0,0).data(Qt::UserRole+3).value<QJsonObject>(),row);
        QWidget host; host.resize(1200,800); auto* drawer=new WindowParts::DetailsDrawer(&host); QPointer<ConnectionDetailsInspector> inspector=new ConnectionDetailsInspector(&c,drawer,row,profile.id,profile.active,drawer); drawer->setHeader("连接详情","打开时的观察快照"); host.show(); drawer->open(); QTest::qWait(80);
        QVERIFY(drawer->isVisible()); QCOMPARE(drawer->findChildren<QScrollArea*>().size(),1);
        auto* groups=drawer->findChild<QComboBox*>("connectionGroups"); QCOMPARE(groups->count(),1); QCOMPARE(groups->currentData().toString(),QString("G")); QVERIFY(drawer->findChild<QPushButton*>("locateConnectionGroup")->isEnabled()); QVERIFY(drawer->findChild<QPushButton*>("createConnectionRule")->isEnabled()); QVERIFY(!drawer->findChild<QPushButton*>("disconnectConnection")->isEnabled()); QCOMPARE(drawer->findChild<QLabel*>("connectionField_destination")->text(),QString("[2001:db8::1]:443"));
        auto* displayed=drawer->findChild<QLabel*>("connectionField_processPath"); QCOMPARE(displayed->text(),path.left(512)+"…");
        QSignalSpy suggestion(inspector,&ConnectionDetailsInspector::createRule); drawer->findChild<QAction*>("connectionRule_DOMAIN")->trigger(); QCOMPARE(suggestion.size(),1); QCOMPARE(suggestion[0][0].toJsonObject().value("target").toString(),QString("G")); QCOMPARE(suggestion[0][0].toJsonObject().value("active_version").toString(),profile.active);
        const_cast<QVector<Profile>&>(c.profiles())[0].active="v2"; c.stateChanged(); QVERIFY(!drawer->findChild<QPushButton*>("locateConnectionGroup")->isEnabled()); QVERIFY(!drawer->findChild<QPushButton*>("createConnectionRule")->isEnabled()); drawer->findChild<QAction*>("connectionRule_DOMAIN")->trigger(); QCOMPARE(suggestion.size(),1); QCOMPARE(displayed->text(),path.left(512)+"…"); QVERIFY(drawer->findChild<QLabel*>("drawerHint")->text().contains("上下文")); drawer->closeDrawer(); QTRY_VERIFY(inspector.isNull());
        const_cast<QVector<Profile>&>(c.profiles())[0].active="v1"; inspector=new ConnectionDetailsInspector(&c,drawer,row,profile.id,profile.active,drawer); QSignalSpy browse(inspector,&ConnectionDetailsInspector::browseGroup); drawer->open(); QTest::qWait(40); drawer->findChild<QPushButton*>("locateConnectionGroup")->click(); QCOMPARE(browse.size(),1); QCOMPARE(browse[0][0].toString(),QString("G")); QCOMPARE(c.proxies().value("G").toObject().value("now").toString(),QString("Leaf")); QCOMPARE(platform->writes,0);
    }
    void connectionGenerationInvalidatesAssociatedCommands() {
        QTemporaryDir root; auto platform=std::make_shared<ViewPlatform>(); AppController c(root.path(),true,nullptr,platform);
        QSignalSpy init(&c,&AppController::initialized); c.initialize(); QTRY_COMPARE(init.size(),1);
        Profile profile; profile.id=newId(); profile.name="Context"; profile.active="v1"; const_cast<QVector<Profile>&>(c.profiles()).append(profile);
        auto& state=const_cast<AppState&>(c.state()); state.ready=true; state.activeProfile=profile.id;
        const_cast<QJsonObject&>(c.proxies())={{"G",QJsonObject{{"all",QJsonArray{"Leaf"}},{"now","Leaf"}}},{"Leaf",QJsonObject{{"type","Http"}}}};
        const QJsonObject row{{"id",newId()},{"metadata",QJsonObject{{"host","example.test"}}},{"chains",QJsonArray{"Leaf","G"}},{"_active",false}};
        QWidget host; host.resize(1200,800); auto* drawer=new WindowParts::DetailsDrawer(&host); QPointer<ConnectionDetailsInspector> inspector=new ConnectionDetailsInspector(&c,drawer,row,profile.id,"v1",drawer); drawer->setHeader("连接详情","打开时的观察快照"); host.show(); drawer->open();
        QSignalSpy suggestions(inspector,&ConnectionDetailsInspector::createRule); auto* rule=drawer->findChild<QAction*>("connectionRule_DOMAIN"); QVERIFY(rule); rule->trigger(); QCOMPARE(suggestions.size(),1);
        QCOMPARE(suggestions[0][0].toJsonObject().value("generation").toInteger(),qint64(state.generation));
        ++state.generation; c.stateChanged(); QVERIFY(!drawer->findChild<QPushButton*>("createConnectionRule")->isEnabled()); QVERIFY(!drawer->findChild<QPushButton*>("locateConnectionGroup")->isEnabled()); rule->trigger(); QCOMPARE(suggestions.size(),1); QCOMPARE(platform->writes,0);
        drawer->closeDrawer(); QTRY_VERIFY(inspector.isNull());
    }
    void fullFieldCopyPreservesUnabridgedText() {
        QTemporaryDir root; auto platform=std::make_shared<ViewPlatform>(); AppController c(root.path(),true,nullptr,platform); QSignalSpy init(&c,&AppController::initialized); c.initialize(); QTRY_COMPARE(init.size(),1);
        const QString path="C:/"+QString(900,'x')+"/browser.exe"; QWidget host; host.resize(1200,800); auto* drawer=new WindowParts::DetailsDrawer(&host); QPointer<ConnectionDetailsInspector> inspector=new ConnectionDetailsInspector(&c,drawer,{{"metadata",QJsonObject{{"processPath",path}}}},{}, {},drawer); host.show(); drawer->open();
        const auto old=QApplication::clipboard()->text(); const auto restore=qScopeGuard([old] { QApplication::clipboard()->setText(old); }); drawer->findChild<QToolButton*>("copyConnection_processPath")->click(); QCOMPARE(QApplication::clipboard()->text(),path); QVERIFY(drawer->findChild<QLabel*>("drawerHint")->text().contains("已复制进程路径")); drawer->closeDrawer(); QTRY_VERIFY(inspector.isNull()); QCOMPARE(platform->writes,0);
    }
    // P2.6：抽屉里必须展示全部 19 个字段，且每行都有复制完整原值的按钮。
    void connectionDetailsDrawerShowsEveryFieldAndCopyAffordance() {
        QTemporaryDir root; auto platform=std::make_shared<ViewPlatform>(); AppController c(root.path(),true,nullptr,platform); QSignalSpy init(&c,&AppController::initialized); c.initialize(); QTRY_COMPARE(init.size(),1);
        const QJsonObject row{{"id",newId()},{"metadata",QJsonObject{{"host","example.test"},{"destinationIP","2001:db8::1"},{"destinationPort",443},{"network","tcp"},{"type","socks5"},{"sourceIP","::1"},{"sourcePort",5555},{"process","browser.exe"},{"processPath","C:/Apps/browser.exe"}}},{"chains",QJsonArray{"G","Leaf"}},{"rule","Domain"},{"rulePayload","example.test"},{"upload",2048},{"download",4096},{"_upload_rate",1500},{"_download_rate",2500},{"start","2026-10-17T01:02:03Z"},{"_observed_at","2026-10-17T01:02:04Z"},{"_left_at","2026-10-17T01:03:05Z"}};
        QWidget host; host.resize(1200,800); auto* drawer=new WindowParts::DetailsDrawer(&host); auto* inspector=new ConnectionDetailsInspector(&c,drawer,row,{}, {},drawer); drawer->setHeader(localized("ConnectionDetails","Connection details"),localized("ConnectionDetails","Observation snapshot captured when opened")); host.show(); drawer->open(); QTest::qWait(40);
        const QStringList keys{"host","destination","network","inbound","source","process","processPath","profile","rule","rulePayload","chain","state","upload","download","rates","start","observed","left","id"};
        for (const auto& key:keys) {
            QVERIFY2(drawer->findChild<QLabel*>("connectionField_"+key),qUtf8Printable("缺少字段："+key));
            QVERIFY2(drawer->findChild<QToolButton*>("copyConnection_"+key),qUtf8Printable("缺少复制按钮："+key));
        }
        QCOMPARE(drawer->findChildren<QLabel*>("sectionTitle").size(),4);
        QCOMPARE(drawer->findChild<QLabel*>("connectionField_destination")->text(),QString("[2001:db8::1]:443"));
        QCOMPARE(drawer->findChild<QLabel*>("connectionField_state")->text(),QString("活动观察快照"));
        // 空字段统一显示「—」且复制禁用；不是隐藏控件，也不是不可达的死入口。
        QVERIFY(!drawer->findChild<QToolButton*>("copyConnection_profile")->isEnabled());
        QCOMPARE(drawer->findChild<QLabel*>("connectionField_profile")->text(),QString("—"));
        QCOMPARE(drawer->findChild<QLabel*>("connectionField_left")->text(),QString("2026-10-17T01:03:05Z"));
        const auto restoreLanguage=qScopeGuard([] {Translation::instance().setLanguage("zh_CN");});
        const auto oldClipboard=QApplication::clipboard()->text();const auto restoreClipboard=qScopeGuard([oldClipboard] {QApplication::clipboard()->setText(oldClipboard);});
        const auto fields=drawer->findChildren<QLabel*>(QRegularExpression("^connectionField_"));const auto copies=drawer->findChildren<QToolButton*>(QRegularExpression("^copyConnection_"));
        auto* scroll=drawer->findChild<QScrollArea*>("drawerScroll");QVERIFY(scroll);scroll->verticalScrollBar()->setValue(20);const int position=scroll->verticalScrollBar()->value();
        auto* groups=drawer->findChild<QComboBox*>("connectionGroups");const auto group=groups->currentData();QSignalSpy commands(&c,&AppController::operationFinished),rules(inspector,&ConnectionDetailsInspector::createRule);
        drawer->findChild<QToolButton*>("copyConnection_processPath")->click();QCOMPARE(QApplication::clipboard()->text(),QString("C:/Apps/browser.exe"));
        QVERIFY(Translation::instance().setLanguage("en"));QTRY_COMPARE(drawer->findChild<QLabel*>("drawerTitle")->text(),QString("Connection details"));
        QTRY_COMPARE(drawer->findChild<QLabel*>("connectionField_state")->text(),QString("Active observation snapshot"));
        QTRY_VERIFY(drawer->findChild<QLabel*>("drawerHint")->text().contains("Copied Process path"));
        QCOMPARE(drawer->findChildren<QLabel*>(QRegularExpression("^connectionField_")),fields);QCOMPARE(drawer->findChildren<QToolButton*>(QRegularExpression("^copyConnection_")),copies);
        QCOMPARE(drawer->findChild<QLabel*>("connectionField_destination")->text(),QString("[2001:db8::1]:443"));QCOMPARE(groups->currentData(),group);QCOMPARE(scroll->verticalScrollBar()->value(),position);QCOMPARE(commands.count(),0);QCOMPARE(rules.count(),0);
        QCOMPARE(drawer->findChild<QAction*>("connectionRule_DOMAIN")->text(),QString("Create a domain rule…"));
        drawer->findChild<QToolButton*>("copyConnection_processPath")->click();QCOMPARE(QApplication::clipboard()->text(),QString("C:/Apps/browser.exe"));
        if(const auto out=qEnvironmentVariable("BANAPIG_UI_SCREENSHOTS");!out.isEmpty()){QDir().mkpath(out);scroll->verticalScrollBar()->setValue(0);QCoreApplication::processEvents();QVERIFY(drawer->grab().save(out+"/connection-inspector-en.png"));}
        QVERIFY(Translation::instance().setLanguage("zh_CN"));QTRY_COMPARE(drawer->findChild<QLabel*>("connectionField_state")->text(),QString::fromUtf8("活动观察快照"));QTRY_VERIFY(drawer->findChild<QLabel*>("drawerHint")->text().contains(QString::fromUtf8("已复制进程路径")));QCOMPARE(commands.count(),0);
        QCOMPARE(platform->writes,0); drawer->closeDrawer(); Q_UNUSED(inspector);
    }
    // P2.6：右键 / Enter / 双击 / 程序化 action 都打开同一个抽屉；Esc 关闭并归还焦点，
    // 切页关闭（ADR 0017），不再有独立 QDialog 残留。
    void connectionDetailsDrawerEntrypointsCloseOnExitAndReturnFocus() {
        QTemporaryDir root; auto platform=std::make_shared<ViewPlatform>(); AppController c(root.path(),true,nullptr,platform); QSignalSpy initialized(&c,&AppController::initialized); c.initialize(); QTRY_COMPARE(initialized.size(),1);
        const QJsonObject row{{"id",newId()},{"metadata",QJsonObject{{"host","example.test"},{"destinationPort",443}}},{"_active",true}};
        MainWindow window(&c); window.resize(1200,800); window.show(); window.setPage(4);
        auto* table=window.findChild<QTableView*>("connectionsTable"); QVERIFY(table); auto* filter=qobject_cast<QSortFilterProxyModel*>(table->model()); QVERIFY(filter);
        auto* model=static_cast<ActivityTableModel*>(filter->sourceModel()); QVERIFY(model); model->setRows(QJsonArray{row}); QTRY_COMPARE(table->model()->rowCount(),1);
        window.activateWindow(); QApplication::setActiveWindow(&window); QTest::qWait(40);
        table->selectRow(0); table->setFocus(Qt::OtherFocusReason); QCoreApplication::processEvents();
        QTest::keyClick(table,Qt::Key_Return);
        auto* drawer=window.findChild<QFrame*>("nodeDetailsDrawer"); QTRY_VERIFY(drawer&&drawer->isVisible());
        QCOMPARE(drawer->findChild<QLabel*>("drawerTitle")->text(),QString("连接详情"));
        QCOMPARE(drawer->findChild<QLabel*>("connectionField_host")->text(),QString("example.test"));
        QTest::keyClick(drawer,Qt::Key_Escape); QTRY_VERIFY(!drawer->isVisible());
        QTRY_COMPARE(window.focusWidget(),table);
        const auto index=table->model()->index(0,0); const auto center=table->visualRect(index).center();
        QVERIFY2(table->visualRect(index).isValid(),"row 0 must be laid out");
        // QTest::mouseDClick 在 offscreen 下不会把 MouseButtonDblClick 交给 QAbstractItemView；
        // 这里直接送同一个平台事件，验证双击入口真的打开抽屉（不是绕过页面直调槽）。
        QTest::mouseClick(table->viewport(),Qt::LeftButton,{},center);
        QMouseEvent dblEvent(QEvent::MouseButtonDblClick,QPointF(center),QPointF(table->viewport()->mapToGlobal(center)),Qt::LeftButton,Qt::LeftButton,Qt::NoModifier);
        QApplication::sendEvent(table->viewport(),&dblEvent);
        QTRY_VERIFY(drawer->isVisible()); banapig::test::requireChild<QToolButton>(&window,"drawerClose")->click(); QTRY_VERIFY(!drawer->isVisible());
        QContextMenuEvent context(QContextMenuEvent::Mouse,center,table->viewport()->mapToGlobal(center)); QApplication::sendEvent(table->viewport(),&context);
        QPointer<QMenu> menu=table->findChild<QMenu*>("connectionContextMenu"); QVERIFY(menu); QTRY_VERIFY(menu->isVisible());
        QCOMPARE(menu->actions().first()->text(),QString("详情")); menu->actions().first()->trigger(); QTRY_VERIFY(drawer->isVisible()); if (menu) menu->close();
        banapig::test::requireChild<QAction>(&window,"connectionDetailsAction")->trigger(); QVERIFY(drawer->isVisible());
        window.setPage(0); QTRY_VERIFY(!drawer->isVisible());
        QCOMPARE(platform->writes,0);
    }
    // P2.6：右键菜单打开时焦点在弹出菜单上，程序化 action 可能从搜索框触发；这两种入口
    // 都必须把焦点来源记成连接表，关闭抽屉后回到来源行，而不是落到临时/无关控件。
    void connectionDetailsDrawerReturnsFocusToTableForEveryEntry() {
        QTemporaryDir root; auto platform=std::make_shared<ViewPlatform>(); AppController c(root.path(),true,nullptr,platform); QSignalSpy initialized(&c,&AppController::initialized); c.initialize(); QTRY_COMPARE(initialized.size(),1);
        const QJsonObject row{{"id",newId()},{"metadata",QJsonObject{{"host","example.test"},{"destinationPort",443}}},{"_active",true}};
        MainWindow window(&c); window.resize(1200,800); window.show(); window.setPage(4);
        auto* table=window.findChild<QTableView*>("connectionsTable"); QVERIFY(table); auto* filter=qobject_cast<QSortFilterProxyModel*>(table->model()); QVERIFY(filter);
        auto* model=static_cast<ActivityTableModel*>(filter->sourceModel()); QVERIFY(model); model->setRows(QJsonArray{row}); QTRY_COMPARE(table->model()->rowCount(),1);
        window.activateWindow(); QApplication::setActiveWindow(&window); QTest::qWait(40);
        // 抽屉按需创建：第一次打开后才有可查询的实例。
        QPointer<QFrame> drawer;
        auto* search=window.findChild<QLineEdit*>("connectionsSearch"); QVERIFY(search);
        const auto closeWithEsc=[&] { QTest::keyClick(drawer,Qt::Key_Escape); QTRY_VERIFY(!drawer->isVisible()); };
        const auto openFromContextMenu=[&] {
            table->selectRow(0); table->setFocus(Qt::OtherFocusReason); QCoreApplication::processEvents();
            const auto center=table->visualRect(table->model()->index(0,0)).center();
            QContextMenuEvent context(QContextMenuEvent::Mouse,center,table->viewport()->mapToGlobal(center)); QApplication::sendEvent(table->viewport(),&context);
            QPointer<QMenu> menu=table->findChild<QMenu*>("connectionContextMenu"); QVERIFY(menu); QTRY_VERIFY(menu->isVisible());
            menu->actions().first()->trigger(); if (!drawer) drawer=window.findChild<QFrame*>("nodeDetailsDrawer"); QTRY_VERIFY(drawer&&drawer->isVisible());
        };
        // 右键菜单打开 → Esc 关闭：来源是连接表，不是已经收起的 QMenu。
        openFromContextMenu(); closeWithEsc(); QTRY_COMPARE(window.focusWidget(),table);
        // 右键菜单打开 → 关闭钮关闭：同样回到连接表。
        openFromContextMenu();
        banapig::test::requireChild<QToolButton>(&window,"drawerClose")->click(); QTRY_VERIFY(!drawer->isVisible());
        QTRY_COMPARE(window.focusWidget(),table);
        // 程序化 action（焦点在搜索框）打开 → Esc 关闭：仍回到来源行/表格。
        table->selectRow(0); search->setFocus(Qt::OtherFocusReason); QCoreApplication::processEvents();
        banapig::test::requireChild<QAction>(&window,"connectionDetailsAction")->trigger(); QTRY_VERIFY(drawer->isVisible());
        closeWithEsc(); QTRY_COMPARE(window.focusWidget(),table);
        QCOMPARE(platform->writes,0);
    }
    // P2.6 验收：840×560 只有抽屉自己的一个滚动轴，没有 QDialog 造成的第二层滚动。
    void connectionDetailsDrawerKeepsSingleScrollAtNarrowWidth() {
        QTemporaryDir root; auto platform=std::make_shared<ViewPlatform>(); AppController c(root.path(),true,nullptr,platform); QSignalSpy initialized(&c,&AppController::initialized); c.initialize(); QTRY_COMPARE(initialized.size(),1);
        const QString longPath="C:/"+QString(700,'x')+"/browser.exe";
        const QJsonObject row{{"id",newId()},{"metadata",QJsonObject{{"host","example.test"},{"destinationIP","2001:db8::1"},{"destinationPort",443},{"network","tcp"},{"sourceIP","::1"},{"sourcePort",5555},{"processPath",longPath}}},{"rule","Domain"},{"rulePayload","example.test"},{"_observed_at","2026-10-17T01:02:03Z"},{"start","2026-10-17T01:02:03Z"}};
        MainWindow window(&c); window.resize(840,560); window.show(); window.setPage(4);
        auto* table=window.findChild<QTableView*>("connectionsTable"); QVERIFY(table); auto* filter=qobject_cast<QSortFilterProxyModel*>(table->model()); QVERIFY(filter);
        auto* model=static_cast<ActivityTableModel*>(filter->sourceModel()); QVERIFY(model); model->setRows(QJsonArray{row}); QTRY_COMPARE(table->model()->rowCount(),1);
        table->selectRow(0); banapig::test::requireChild<QAction>(&window,"connectionDetailsAction")->trigger();
        auto* drawer=window.findChild<QFrame*>("nodeDetailsDrawer"); QTRY_VERIFY(drawer&&drawer->isVisible()); QTest::qWait(60);
        const auto areas=drawer->findChildren<QScrollArea*>();
        QCOMPARE(areas.size(),1); QCOMPARE(areas.first()->objectName(),QString("drawerScroll"));
        QVERIFY(!areas.first()->horizontalScrollBar()->isVisible());
        int visibleScrollbars=0;
        for (auto* bar:drawer->findChildren<QScrollBar*>()) if (bar->isVisible()) { ++visibleScrollbars; QCOMPARE(bar->orientation(),Qt::Vertical); }
        QVERIFY2(visibleScrollbars<=1,qUtf8Printable(QStringLiteral("抽屉内可见滚动轴 %1 个，应为 0 或 1").arg(visibleScrollbars)));
        QVERIFY(areas.first()->widget()->width()<=areas.first()->viewport()->width());
        QVERIFY(drawer->width()<=window.width());
        QCOMPARE(platform->writes,0); window.hide();
    }
    // P2.6：抽屉里的「断开连接」沿用确认框 + OperationId 回执；取消不发 DELETE，
    // 确认后以回读快照为准给出成功回执（旧 QDialog 的行为必须原样保留）。
    void connectionDetailsDisconnectConfirmsAndReportsReadBack() {
        QTemporaryDir root; auto platform=std::make_shared<ViewPlatform>(); ProfileStore store(root.path(),platform); QVERIFY(store.load().result.ok); Settings settings; settings.startCore=false; Profile p; p.id=newId(); p.name="Fixture"; p.sourceType="file";
        const auto prepared=store.prepare(p,"proxies: [{name: Leaf, type: http, server: 127.0.0.1, port: 9}]\nproxy-groups: [{name: G, type: select, proxies: [Leaf, DIRECT]}]\nrules: ['MATCH,G']\n",settings,19090,QString(64,'a')); QVERIFY2(prepared.result.ok,qUtf8Printable(prepared.result.error)); auto profile=prepared.profile; profile.active=prepared.version; settings.activeProfile=p.id; QVERIFY(store.save(settings,{profile}).ok);
        AppController c(root.path(),true,nullptr,platform); QSignalSpy initialized(&c,&AppController::initialized),finished(&c,&AppController::operationFinished); c.initialize(); QTRY_COMPARE(initialized.size(),1);
        const auto id=newId(); bool deleted=false; int deletes=0; MockHttp server; QVERIFY(listenIsolated(server));
        server.handler=[&](const QByteArray& request) {
            if (request.startsWith("DELETE /connections/")) { ++deletes; deleted=true; return HttpResponse{200,"{}"}; }
            if (request.startsWith("GET /connections ")) return HttpResponse{200,QJsonDocument(QJsonObject{{"connections",deleted?QJsonArray{}:QJsonArray{QJsonObject{{"id",id},{"metadata",QJsonObject{{"host","example.test"}}},{"upload",0},{"download",0}}}},{"uploadTotal",0},{"downloadTotal",0}}).toJson()};
            return HttpResponse{200,R"({"proxies":{"G":{"all":["Leaf","DIRECT"],"now":"Leaf","type":"Selector"},"Leaf":{"type":"Http"}}})"};
        };
        c.findChild<MihomoClient*>()->configure(server.serverPort(),"fixture");
        auto& state=const_cast<AppState&>(c.state()); state.ready=true; state.core=CoreState::Running; state.activeProfile=p.id; const_cast<QJsonObject&>(c.proxies())={{"G",QJsonObject{{"all",QJsonArray{"Leaf","DIRECT"}},{"now","Leaf"}}},{"Leaf",QJsonObject{{"type","Http"}}}};
        MainWindow window(&c); window.resize(1200,800); window.show(); window.setPage(4); QTRY_VERIFY(c.connectionsCurrent());
        auto* table=window.findChild<QTableView*>("connectionsTable"); QVERIFY(table); QTRY_COMPARE(table->model()->rowCount(),1);
        table->selectRow(0); banapig::test::requireChild<QAction>(&window,"connectionDetailsAction")->trigger();
        auto* drawer=window.findChild<QFrame*>("nodeDetailsDrawer"); QTRY_VERIFY(drawer&&drawer->isVisible());
        auto* disconnect=drawer->findChild<QPushButton*>("disconnectConnection"); QVERIFY(disconnect); QTRY_VERIFY(disconnect->isEnabled());
        // 取消：不写内核、不发回执，按钮保持可用。
        QTimer::singleShot(0,[] { if (auto* box=qobject_cast<QMessageBox*>(QApplication::activeModalWidget())) box->button(QMessageBox::No)->click(); });
        QTest::mouseClick(disconnect,Qt::LeftButton);
        QCOMPARE(deletes,0); QCOMPARE(finished.size(),0); QVERIFY(disconnect->isEnabled());
        // 确认：DELETE 后回读空快照 → 成功回执 + 快照过期说明；不得再可用。
        QTimer::singleShot(0,[] { if (auto* box=qobject_cast<QMessageBox*>(QApplication::activeModalWidget())) box->button(QMessageBox::Yes)->click(); });
        QTest::mouseClick(disconnect,Qt::LeftButton);
        QTRY_COMPARE(finished.size(),1); QVERIFY2(finished[0][0].toBool(),qUtf8Printable(finished[0][1].toString()));
        QTRY_COMPARE(deletes,1);
        auto* hint=drawer->findChild<QLabel*>("drawerHint"); QVERIFY(hint);
        QTRY_VERIFY(hint->text().contains("连接关闭已回读确认"));
        QCOMPARE(hint->property("tone").toString(),QString("success"));
        // 回读快照里已经没有该连接：成功来自实际回读，而不是 DELETE 返回 200。
        QTRY_COMPARE(table->model()->rowCount(),0);
        QTRY_VERIFY(!disconnect->isEnabled());
        QCOMPARE(platform->writes,0); window.hide();
    }
    // P2.6 验收：抽屉是唯一 QScrollArea 所有者；19 个字段都在抽屉里，字段与动作按钮
    // 都不依赖 QDialog 外壳就能完整可见（旧 QDialog 几何断言改写到这里）。
    void connectionDetailsInspectorHasNoDialogShellAndOneScrollOwner() {
        QTemporaryDir root; auto platform=std::make_shared<ViewPlatform>(); AppController c(root.path(),true,nullptr,platform); QSignalSpy initialized(&c,&AppController::initialized); c.initialize(); QTRY_COMPARE(initialized.size(),1);
        // 编译期锁定：Inspector 不再是 QDialog，只是依附抽屉的 QObject。
        static_assert(!std::is_base_of_v<QDialog,ConnectionDetailsInspector>,"连接详情不得再是 QDialog");
        static_assert(std::is_base_of_v<QObject,ConnectionDetailsInspector>);
        const QJsonObject row{{"id",newId()},{"metadata",QJsonObject{{"host","example.test"},{"destinationIP","2001:db8::1"},{"destinationPort",443},{"network","tcp"},{"sourceIP","::1"},{"sourcePort",5555},{"processPath","C:/Apps/browser.exe"}}},{"rule","Domain"},{"rulePayload","example.test"},{"_observed_at","2026-10-17T01:02:03Z"}};
        MainWindow window(&c); window.resize(1200,800); window.show(); window.setPage(4);
        auto* table=window.findChild<QTableView*>("connectionsTable"); QVERIFY(table); auto* filter=qobject_cast<QSortFilterProxyModel*>(table->model()); QVERIFY(filter);
        auto* model=static_cast<ActivityTableModel*>(filter->sourceModel()); QVERIFY(model); model->setRows(QJsonArray{row}); QTRY_COMPARE(table->model()->rowCount(),1);
        table->selectRow(0); banapig::test::requireChild<QAction>(&window,"connectionDetailsAction")->trigger();
        auto* drawer=window.findChild<QFrame*>("nodeDetailsDrawer"); QTRY_VERIFY(drawer&&drawer->isVisible()); QTest::qWait(60);
        // 不是独立窗口，也没有第二层 QDialog 包装。
        QVERIFY(!drawer->isWindow());
        QVERIFY(drawer->findChildren<QDialog*>().isEmpty());
        QVERIFY(!window.findChild<QDialog*>("connectionDetails"));
        // 19 个键值行、19 个复制动作、4 个分区：字段没有藏在第二个骨架里。
        QCOMPARE(drawer->findChildren<QLabel*>("drawerKey").size(),19);
        int fields=0; for (auto* label:drawer->findChildren<QLabel*>()) if (label->objectName().startsWith("connectionField_")) ++fields;
        QCOMPARE(fields,19);
        int copies=0; for (auto* button:drawer->findChildren<QToolButton*>()) if (button->objectName().startsWith("copyConnection_")) ++copies;
        QCOMPARE(copies,19);
        QCOMPARE(drawer->findChildren<QLabel*>("sectionTitle").size(),4);
        // 单滚动源：每个字段值向上只有 drawerScroll 一个滚动区域。
        auto* scroll=drawer->findChild<QScrollArea*>("drawerScroll"); QVERIFY(scroll);
        for (auto* label:drawer->findChildren<QLabel*>("drawerValue")) {
            int owners=0;
            for (QWidget* w=label; w; w=w->parentWidget()) if (qobject_cast<QScrollArea*>(w)) ++owners;
            QCOMPARE(owners,1);
        }
        // 底部动作在抽屉内可见，不靠对话框按钮盒。
        for (const auto& name:{QString("createConnectionRule"),QString("disconnectConnection")}) {
            auto* button=drawer->findChild<QPushButton*>(name); QVERIFY(button);
            QVERIFY(button->isVisible());
            QVERIFY2(drawer->rect().contains(button->geometry().bottomRight()),qUtf8Printable(name+" 超出抽屉可见区域"));
            QVERIFY(!qobject_cast<QDialogButtonBox*>(button->parentWidget()));
        }
        QCOMPARE(platform->writes,0); window.hide();
    }
    void connectionContextMenuKeepsItsOriginalIdentity() {
        QTemporaryDir root; auto platform=std::make_shared<ViewPlatform>(); AppController c(root.path(),true,nullptr,platform);
        QSignalSpy initialized(&c,&AppController::initialized); c.initialize(); QTRY_COMPARE(initialized.size(),1);
        const QString first=newId(), second=newId();
        auto row=[](const QString& id,const QString& host) { return QJsonObject{{"id",id},{"metadata",QJsonObject{{"host",host}}},{"_active",true}}; };
        MainWindow window(&c); window.resize(900,600); window.show(); window.setPage(4);
        auto* table=window.findChild<QTableView*>("connectionsTable"); QVERIFY(table);
        auto* filter=qobject_cast<QSortFilterProxyModel*>(table->model()); QVERIFY(filter);
        auto* model=static_cast<ActivityTableModel*>(filter->sourceModel()); QVERIFY(model);
        model->setRows(QJsonArray{row(first,"first.example")}); QTRY_COMPARE(table->model()->rowCount(),1);
        const QPoint at=table->visualRect(table->model()->index(0,0)).center();
        QContextMenuEvent event(QContextMenuEvent::Mouse,at,table->viewport()->mapToGlobal(at)); QApplication::sendEvent(table->viewport(),&event);
        QPointer<QMenu> menu=table->findChild<QMenu*>("connectionContextMenu"); QVERIFY(menu); QTRY_VERIFY(menu->isVisible());
        QCOMPARE(menu->actions().first()->text(),QString("详情"));
        const QString previous=QApplication::clipboard()->text(); QApplication::clipboard()->setText("unchanged");
        model->setRows(QJsonArray{row(second,"second.example")}); QCoreApplication::processEvents();
        menu->actions().at(1)->trigger(); QCOMPARE(QApplication::clipboard()->text(),QString("unchanged"));
        QApplication::clipboard()->setText(previous); if (menu) menu->close(); QCOMPARE(platform->writes,0);
    }
    void connectionRulePrefillsStoredRulesAndCancelKeepsStore() {
        QTemporaryDir root; auto platform=std::make_shared<ViewPlatform>(); ProfileStore store(root.path(),platform); QVERIFY(store.load().result.ok); Settings settings; settings.startCore=false; Profile p; p.id=newId(); p.name="Fixture"; p.sourceType="file";
        const auto prepared=store.prepare(p,"proxies: [{name: Leaf, type: http, server: 127.0.0.1, port: 9}]\nproxy-groups: [{name: G, type: select, proxies: [Leaf, DIRECT]}]\nrules: ['MATCH,G']\n",settings,19090,QString(64,'a')); QVERIFY2(prepared.result.ok,qUtf8Printable(prepared.result.error)); auto profile=prepared.profile; profile.active=prepared.version; settings.activeProfile=p.id; QVERIFY(store.save(settings,{profile}).ok);
        AppController c(root.path(),true,nullptr,platform); QSignalSpy initialized(&c,&AppController::initialized),finished(&c,&AppController::operationFinished); c.initialize(); QTRY_COMPARE(initialized.size(),1);
        MockHttp server; QVERIFY(listenIsolated(server)); const auto row=QJsonObject{{"id",newId()},{"metadata",QJsonObject{{"host","example.test"}}},{"chains",QJsonArray{"G","Leaf"}},{"upload",0},{"download",0}}; server.handler=[&](const QByteArray& request) { if (request.startsWith("GET /connections ")) return HttpResponse{200,QJsonDocument(QJsonObject{{"connections",QJsonArray{row}},{"uploadTotal",0},{"downloadTotal",0}}).toJson()}; return HttpResponse{200,R"({"proxies":{"G":{"all":["Leaf","DIRECT"],"now":"Leaf","type":"Selector"},"Leaf":{"type":"Http"}}})"}; }; c.findChild<MihomoClient*>()->configure(server.serverPort(),"fixture"); auto& state=const_cast<AppState&>(c.state()); state.ready=true; state.core=CoreState::Running; state.activeProfile=p.id; const_cast<QJsonObject&>(c.proxies())={{"G",QJsonObject{{"all",QJsonArray{"Leaf","DIRECT"}},{"now","Leaf"}}},{"Leaf",QJsonObject{{"type","Http"}}}};
        MainWindow window(&c); window.show(); window.setPage(4); QTRY_VERIFY(c.connectionsCurrent()); auto* table=window.findChild<QTableView*>("connectionsTable"); table->selectRow(0); banapig::test::requireChild<QAction>(&window,"connectionDetailsAction")->trigger(); auto* details=window.findChild<QFrame*>("nodeDetailsDrawer"); QVERIFY(details&&details->isVisible());
        QCOMPARE(details->findChild<QLabel*>("drawerTitle")->text(),QString("连接详情"));
        const auto screenshot=qEnvironmentVariable("BANAPIG_UI_SCREENSHOTS"); if (!screenshot.isEmpty()) { QDir().mkpath(screenshot); QTest::qWait(40); QVERIFY(window.grab().save(screenshot+"/connection-inspector-page.png")); window.resize(1440,900); QTest::qWait(40); QVERIFY(window.grab().save(screenshot+"/connection-inspector-side.png")); }
        details->findChild<QAction*>("connectionRule_DOMAIN")->trigger(); QPointer<RuleOverlayDialog> overlay=window.findChild<RuleOverlayDialog*>(); QVERIFY(overlay); auto* rules=overlay->findChild<QTableWidget*>("prependRulesTable"); QCOMPARE(rules->rowCount(),1); QCOMPARE(rules->item(0,1)->text(),QString("example.test")); QCOMPARE(rules->item(0,2)->text(),QString("G")); auto* origin=overlay->findChild<QLabel*>("ruleDraftOrigin"); QVERIFY(origin); QVERIFY(!origin->text().isEmpty()); const auto zhOrigin=origin->text(); { const auto restoreLanguage=qScopeGuard([]{Translation::instance().setLanguage("zh_CN");}); QSignalSpy commands(&c,&AppController::operationStarted); QVERIFY(Translation::instance().setLanguage("en")); QCoreApplication::processEvents(); QCoreApplication::processEvents(); QVERIFY(!origin->text().isEmpty()); QVERIFY(origin->text()!=zhOrigin); QCOMPARE(commands.size(),0); }
        // Reject dirty child through the real discard guard, never save or mutate the parent draft.
        QTimer::singleShot(0,[] { if (auto* box=qobject_cast<QMessageBox*>(QApplication::activeModalWidget())) box->button(QMessageBox::Yes)->click(); }); overlay->close();
        QTRY_VERIFY(overlay.isNull()); QCOMPARE(c.profiles()[0].customRules,QStringList{}); QCOMPARE(c.profiles()[0].active,prepared.version); QCOMPARE(finished.size(),0); for (const auto& request:server.requests) QVERIFY(request.startsWith("GET ")); QCOMPARE(platform->writes,0);
        window.setPage(4);
        QTRY_VERIFY(c.connectionsCurrent());
        c.setConnectionsPaused(true);
        const auto pausedAt=c.connectionSampleTime(); QVERIFY(!pausedAt.isEmpty());
        table->selectRow(0);
        banapig::test::requireChild<QAction>(&window,"connectionDetailsAction")->trigger();
        auto* runtimeRules=window.findChild<QPushButton*>("viewConnectionRuntimeRules"); QVERIFY(runtimeRules);
        QVERIFY(runtimeRules->isEnabled()); runtimeRules->click();
        QCOMPARE(window.page(),3);
        auto* reference=window.findChild<QLabel*>("rulesConnectionReference"); QVERIFY(reference);
        QVERIFY(reference->text().contains(prepared.version));
        auto& changedProfiles=const_cast<QVector<Profile>&>(c.profiles());
        changedProfiles[0].active=QString(64,'b'); emit c.profilesChanged();
        QVERIFY(reference->text().contains("运行版本已变化"));
        banapig::test::requireChild<QPushButton>(&window,"rulesReturnToConnections")->click();
        QCOMPARE(window.page(),4);
        QVERIFY(banapig::test::requireChild<QLabel>(&window,"connectionSamplingStatus")->text().contains("原暂停快照"));
        QVERIFY(banapig::test::requireChild<QLabel>(&window,"connectionSamplingStatus")->text().contains(pausedAt));
        changedProfiles[0].active=prepared.version;
        window.hide();
        // P5 键盘/a11y：独立窗口形态下断言初始焦点、Enter 默认动作与可访问名
        // （嵌入任务的焦点由 TaskWorkspace 决定，不在本用例覆盖）。
        {
            RuleOverlayDialog standalone(&c,p.id);
            standalone.show(); standalone.activateWindow(); QApplication::setActiveWindow(&standalone);
            auto* editor=standalone.findChild<QLineEdit*>("newRuleValue"); QVERIFY(editor);
            QTRY_VERIFY(editor->hasFocus());
            QVERIFY(!banapig::test::requireChild<QComboBox>(&standalone,"newRuleType")->accessibleName().isEmpty());
            QVERIFY(!banapig::test::requireChild<QComboBox>(&standalone,"newRuleTarget")->accessibleName().isEmpty());
            QVERIFY(!banapig::test::requireChild<QLineEdit>(&standalone,"ruleSearch")->accessibleName().isEmpty());
            auto* addProviderButton=standalone.findChild<QPushButton*>("addRuleProvider"); QVERIFY(addProviderButton);
            QVERIFY2(!addProviderButton->isVisible(),"隐藏的规则集动作不得出现在当前视图（也不进 Tab 链）");
            QVERIFY2(standalone.windowTitle().startsWith(QStringLiteral("分流规则 · ")),qUtf8Printable(standalone.windowTitle()));
            auto* table=standalone.findChild<QTableWidget*>("prependRulesTable"); QVERIFY(table);
            QTRY_VERIFY(!banapig::test::requireChild<QLabel>(&standalone,"ruleOverlayHint")->text().contains("正在"));
            const int before=table->rowCount();
            editor->setText("enter.test");
            QTest::keyClick(editor,Qt::Key_Return);
            QCoreApplication::processEvents();
            QCOMPARE(table->rowCount(),before+1);
            QVERIFY(editor->text().isEmpty());
        }
    }
    void optionalColumnsAndLegacyPreferences() {
        QTemporaryDir root; auto platform=std::make_shared<ViewPlatform>(); ProfileStore store(root.path(),platform); QVERIFY(store.load().result.ok);
        QJsonArray legacy; for (int id=0;id<7;++id) legacy.append(QJsonObject{{"id",id},{"width",id==3?231:90},{"visible",id!=4}}); const QJsonValue third=legacy[3]; legacy.removeAt(3); legacy.insert(1,third); Settings settings; settings.connectionView={{"columns",legacy}}; QVERIFY(store.save(settings,{}).ok);
        AppController c(root.path(),true,nullptr,platform); QSignalSpy init(&c,&AppController::initialized); c.initialize(); QTRY_COMPARE(init.size(),1); QSignalSpy finished(&c,&AppController::operationFinished);
        ActivityTableModel model(true); const auto row=QJsonObject{{"id",newId()},{"metadata",QJsonObject{{"destinationIP","2001:db8::1"},{"destinationPort",443},{"sourceIP","::1"},{"sourcePort",1234},{"processPath","C:\\Apps\\browser.exe"}}},{"upload",2048},{"download",100},{"_upload_rate",1500},{"start","2026-10-17T01:02:03Z"}}; auto unknown=row; unknown["id"]=newId(); unknown["metadata"]=QJsonObject{}; unknown["start"]="bad time"; unknown["upload"]=10; unknown["_upload_rate"]=QJsonValue(); model.setRows({row,unknown}); QCOMPARE(model.columnCount(),int(ConnectionColumns::Count)); QCOMPARE(model.index(0,0).data().toString(),QString("[2001:db8::1]:443")); QCOMPARE(model.index(0,ConnectionColumns::Process).data().toString(),QString("browser.exe")); QCOMPARE(model.index(0,ConnectionColumns::Source).data().toString(),QString("[::1]:1234")); QVERIFY(model.index(0,0).data(Qt::ToolTipRole).toString().contains("来源：[::1]:1234")); QVERIFY(model.index(0,ConnectionColumns::Started).data(Qt::UserRole+1).toLongLong()>0); QCOMPARE(model.index(1,ConnectionColumns::Process).data().toString(),QString("—")); QCOMPARE(model.index(1,ConnectionColumns::Started).data().toString(),QString("—"));
        QSortFilterProxyModel filter; filter.setSourceModel(&model); filter.setSortRole(Qt::UserRole+1); filter.sort(ConnectionColumns::Upload,Qt::AscendingOrder); QCOMPARE(filter.index(0,0).data(Qt::UserRole).toString(),unknown.value("id").toString());
        QWidget host; QTableView table(&host); table.setModel(&filter); QLineEdit search(&host); QLabel error(&host); ConnectionOptions options(&c,&table,&filter,&search,&error,&host); QCOMPARE(table.horizontalHeader()->logicalIndex(1),3); QCOMPARE(table.columnWidth(3),231); QVERIFY(table.isColumnHidden(4)); for (int id=7;id<ConnectionColumns::Count;++id) QVERIFY(table.isColumnHidden(id)); QCOMPARE(options.preferences().value("columns").toArray().size(),int(ConnectionColumns::Count)); QVERIFY(validateConnectionView(options.preferences()).ok); banapig::test::requireChild<QCheckBox>(&options,"connectionColumn7")->setChecked(true); QVERIFY(!table.isColumnHidden(7)); options.flushPreferences(); QTRY_COMPARE(finished.size(),1); QVERIFY(finished[0][0].toBool()); QCOMPARE(c.settings().connectionView,options.preferences()); const auto reloaded=store.load(); QVERIFY(reloaded.result.ok); QCOMPARE(reloaded.settings.connectionView,options.preferences());
        auto partial=options.preferences(); auto columns=partial.value("columns").toArray(); columns.removeLast(); partial["columns"]=columns; QVERIFY(!validateConnectionView(partial).ok); QCOMPARE(platform->writes,0);
    }
    void suspendedSessionStartsANewRateAndDisappearanceBaseline() {
        ConnectionSession session; auto row=QJsonObject{{"id",newId()},{"metadata",QJsonObject{}},{"upload",100},{"download",100}}; QJsonObject snapshot{{"connections",QJsonArray{row}},{"uploadTotal",100},{"downloadTotal",100}}; QVERIFY(session.update(snapshot,0).ok); row["download"]=500; snapshot["connections"]=QJsonArray{row}; snapshot["downloadTotal"]=500; QVERIFY(session.update(snapshot,2000).ok); QCOMPARE(session.active()[0].toObject().value("_download_rate").toDouble(),200.0); const auto observed=session.totals().value("_observed_at"); session.suspend(); QVERIFY(session.active()[0].toObject().value("_paused").toBool()); QVERIFY(session.active()[0].toObject().value("_download_rate").isNull()); QCOMPARE(session.totals().value("_observed_at"),observed);
        snapshot["connections"]=QJsonArray{}; QVERIFY(session.update(snapshot,10000).ok); QVERIFY(session.closed().isEmpty()); QVERIFY(session.totals().value("_downloadTotal_rate").isNull()); QVERIFY(!session.totals().value("_paused").toBool());
        snapshot["connections"]=QJsonArray{row}; QVERIFY(session.update(snapshot,12000).ok); snapshot["connections"]=QJsonArray{}; QVERIFY(session.update(snapshot,14000).ok); QCOMPARE(session.closed().size(),1); const auto last=session.observedAt(); QVERIFY(!last.isEmpty()); session.invalidate(); QCOMPARE(session.observedAt(),last); session.reset(); QVERIFY(session.observedAt().isEmpty());
    }
    void pauseRejectsLateReadsAndDisablesFrozenCloseCommands() {
        QTemporaryDir root; auto platform=std::make_shared<ViewPlatform>(); AppController c(root.path(),true,nullptr,platform); QSignalSpy init(&c,&AppController::initialized),finished(&c,&AppController::operationFinished); c.initialize(); QTRY_COMPARE(init.size(),1);
        const auto first=newId(),next=newId(); int reads=0; bool fail=false; MockHttp server; QVERIFY(listenIsolated(server)); server.handler=[&](const QByteArray& request) { if (!request.startsWith("GET /connections ")) return HttpResponse{200,"{\"proxies\":{}}"}; ++reads; if (fail) return HttpResponse{500,"{}"}; const auto name=reads==1?"first.example":reads==2?"late.example":"next.example"; const auto id=reads<3?first:next; const auto row=QJsonObject{{"id",id},{"metadata",QJsonObject{{"host",name},{"network","tcp"}}},{"upload",100*reads},{"download",200*reads}}; return HttpResponse{200,QJsonDocument(QJsonObject{{"connections",QJsonArray{row}},{"uploadTotal",100*reads},{"downloadTotal",200*reads}}).toJson(),reads==2?350:0}; };
        c.findChild<MihomoClient*>()->configure(server.serverPort(),"fixture"); auto& state=const_cast<AppState&>(c.state()); state.ready=true; state.core=CoreState::Running;
        MainWindow window(&c); window.setPage(4); window.show(); QTRY_COMPARE(c.connections().size(),1); QVERIFY(c.connectionsCurrent()); const auto observed=c.connectionTotals().value("_observed_at"); auto* table=window.findChild<QTableView*>("connectionsTable"); table->selectRow(0); auto* pause=window.findChild<QPushButton*>("pauseConnections"); QVERIFY(pause->isEnabled());
        // P3-A：断开选中是常驻可见入口（创建后不再 hide），无选中/暂停时禁用。
        auto* visibleClose=window.findChild<QPushButton*>("closeSelectedConnection"); QVERIFY(visibleClose); QVERIFY(visibleClose->isVisible()); QTRY_COMPARE_WITH_TIMEOUT(reads,2,10000); pause->click(); QVERIFY(c.connectionsPaused()); QVERIFY(!c.connectionsCurrent()); QTest::qWait(450); QCOMPARE(c.connections()[0].toObject().value("metadata").toObject().value("host").toString(),QString("first.example")); QCOMPARE(c.connectionTotals().value("_observed_at"),observed); QCOMPARE(table->model()->index(0,6).data().toString(),QString("暂停快照")); QVERIFY(table->columnWidth(6)>=table->fontMetrics().horizontalAdvance("暂停快照")+12); QVERIFY(!banapig::test::requireChild<QPushButton>(&window,"closeSelectedConnection")->isEnabled()); QVERIFY(!banapig::test::requireChild<QAction>(&window,"closeAllConnections")->isEnabled()); QVERIFY(banapig::test::requireChild<QLabel>(&window,"connectionSamplingStatus")->text().contains("已暂停")); 
        const auto restoreLanguage=qScopeGuard([]{Translation::instance().setLanguage("zh_CN");});
        const auto selected=table->selectionModel()->selectedRows().first().data(Qt::UserRole);auto* connectionModel=qobject_cast<QSortFilterProxyModel*>(table->model());QVERIFY(connectionModel);
        auto* options=window.findChild<ConnectionOptions*>();QVERIFY(options);const auto preferences=options->preferences();
        const auto frozenConnections=c.connections();const auto sample=c.connectionSampleTime();const int beforeLanguageReads=reads,beforeLanguageOperations=finished.size();
        QList<int> widths;for(int column=0;column<ConnectionColumns::Count;++column)widths.append(table->columnWidth(column));
        QSignalSpy reset(connectionModel->sourceModel(),&QAbstractItemModel::modelReset),toggle(pause,&QPushButton::toggled);
        QVERIFY(Translation::instance().setLanguage("en"));QTRY_COMPARE(pause->text(),QString("Resume refresh"));
        QTRY_COMPARE(table->model()->headerData(ConnectionColumns::Process,Qt::Horizontal).toString(),QString("Process"));
        QCOMPARE(table->selectionModel()->selectedRows().first().data(Qt::UserRole),selected);QCOMPARE(options->preferences(),preferences);
        for(int column=0;column<ConnectionColumns::Count;++column)QCOMPARE(table->columnWidth(column),widths[column]);
        QCOMPARE(c.connections(),frozenConnections);QCOMPARE(c.connectionSampleTime(),sample);QCOMPARE(reads,beforeLanguageReads);QCOMPARE(finished.size(),beforeLanguageOperations);QCOMPARE(reset.count(),0);QCOMPARE(toggle.count(),0);QVERIFY(c.connectionsPaused());
        if(const auto out=qEnvironmentVariable("BANAPIG_UI_SCREENSHOTS");!out.isEmpty()){QDir().mkpath(out);QVERIFY(window.grab().save(out+"/connections-paused-en.png"));}
        QVERIFY(Translation::instance().setLanguage("zh_CN"));QTRY_COMPARE(pause->text(),QString::fromUtf8("恢复刷新"));QCOMPARE(options->preferences(),preferences);QCOMPARE(reset.count(),0);
        const auto geometry=table->geometry(); auto* search=window.findChild<QLineEdit*>("connectionsSearch"); banapig::test::requireChild<QToolButton>(&window,"connectionRegex")->click(); search->setText("["); QCoreApplication::processEvents(); QCOMPARE(table->geometry(),geometry); QVERIFY(banapig::test::requireChild<QLabel>(&window,"connectionSamplingStatus")->text().contains("搜索条件无效")); QCOMPARE(banapig::test::requireChild<QLabel>(&window,"connectionSamplingStatus")->property("tone").toString(),QString("error")); search->clear(); QVERIFY(banapig::test::requireChild<QLabel>(&window,"connectionSamplingStatus")->text().contains("已暂停")); QVERIFY2(banapig::test::requireChild<QLabel>(&window,"connectionSamplingStatus")->property("tone").toString().isEmpty(),"暂停是正常态，不得沿用错误色");
        // P3：暂停态拒绝关闭也必须按页面级归属（ConnectionClose/ConnectionCloseAll）发回执，
        // 这样连接页的结论行拿得到原因，而不是以 Unspecified 冒泡到状态栏。
        const auto beforeClose=finished.size(); c.closeConnection(first); c.closeAllConnections(); QCOMPARE(finished.size(),beforeClose+2); QVERIFY(!finished[beforeClose][0].toBool()); QVERIFY(!finished[beforeClose+1][0].toBool()); QCOMPARE(qvariant_cast<OperationId>(finished[beforeClose][2]),OperationId::ConnectionClose); QCOMPARE(qvariant_cast<OperationId>(finished[beforeClose+1][2]),OperationId::ConnectionCloseAll); QTest::qWait(2100); QCOMPARE(reads,2); const auto output=qEnvironmentVariable("BANAPIG_UI_SCREENSHOTS"); if (!output.isEmpty()) { QVERIFY(QDir().mkpath(output)); QVERIFY(window.grab().save(output+"/connections-paused.png")); }
        pause->click(); QVERIFY(!c.connectionsPaused()); QVERIFY(!c.connectionsCurrent()); QTRY_VERIFY(c.connectionsCurrent()); QCOMPARE(c.connections()[0].toObject().value("id").toString(),next); QVERIFY(c.closedConnections().isEmpty()); QVERIFY(c.connections()[0].toObject().value("_download_rate").isNull()); table->selectRow(0); QVERIFY(banapig::test::requireChild<QPushButton>(&window,"closeSelectedConnection")->isEnabled()); fail=true; const auto lastSuccess=c.connectionSampleTime(); QTRY_VERIFY_WITH_TIMEOUT(!c.connectionError().isEmpty(),15000);
        // 刷新失败保留上一份快照并标注过期，而不是清空列表（状态呈现规格「通用约束」）。
        QVERIFY(!c.connectionsCurrent());
        QVERIFY(c.connectionsStale());
        QCOMPARE(c.connections().size(),1);
        QCOMPARE(c.connectionSampleTime(),lastSuccess); QVERIFY(banapig::test::requireChild<QLabel>(&window,"connectionSamplingStatus")->text().contains("失败")); QCOMPARE(banapig::test::requireChild<QLabel>(&window,"connectionSamplingStatus")->property("tone").toString(),QString("error")); window.hide(); QVERIFY(c.connectionSampleTime().isEmpty()); QVERIFY(!c.connectionsVisible()); QVERIFY(!c.connectionsPaused()); QVERIFY(c.connections().isEmpty()); const int stopped=reads; QTest::qWait(2100); QCOMPARE(reads,stopped); for (const auto& request:server.requests) QVERIFY(!request.startsWith("DELETE")); QByteArray persisted; QVERIFY(readFile(root.path()+"/state.dat",persisted).ok); QVERIFY(!persisted.contains("first.example")); QVERIFY(!persisted.contains("_observed_at")); QCOMPARE(platform->writes,0);
    }
    // P3-A：暂停态的空态 CTA 必须真的恢复采样（切回未暂停 → 立刻重读一次），
    // 而不是调用只刷新代理组的 refresh()。
    void pausedEmptyStateResumeRefreshesConnections() {
        QTemporaryDir root; auto platform=std::make_shared<ViewPlatform>();
        AppController c(root.path(),true,nullptr,platform);
        QSignalSpy initialized(&c,&AppController::initialized); c.initialize(); QTRY_COMPARE(initialized.size(),1);
        int reads=0; MockHttp server; QVERIFY(listenIsolated(server));
        server.handler=[&](const QByteArray& request) {
            if (!request.startsWith("GET /connections ")) return HttpResponse{200,"{\"proxies\":{}}"};
            ++reads;
            return HttpResponse{200,QJsonDocument(QJsonObject{{"connections",QJsonArray{}},{"uploadTotal",0},{"downloadTotal",0}}).toJson()};
        };
        auto* client=c.findChild<MihomoClient*>(); QVERIFY(client); client->configure(server.serverPort(),"fixture");
        auto& state=const_cast<AppState&>(c.state()); state.ready=true; state.core=CoreState::Running;
        MainWindow window(&c); window.resize(850,540); window.show(); window.setPage(4);
        auto* table=window.findChild<QTableView*>("connectionsTable"); QVERIFY(table);
        QTRY_VERIFY_WITH_TIMEOUT(reads>0,5000);
        auto* pause=window.findChild<QPushButton*>("pauseConnections"); QVERIFY(pause&&pause->isEnabled());
        pause->click(); QVERIFY(c.connectionsPaused());
        auto* action=table->viewport()->findChild<QPushButton*>("emptyStateAction"); QVERIFY(action);
        QCOMPARE(action->text(),QString("恢复刷新"));
        QVERIFY(action->isVisible());
        const int before=reads;
        QTest::mouseClick(action,Qt::LeftButton);
        QVERIFY(!c.connectionsPaused());
        QTRY_VERIFY_WITH_TIMEOUT(reads>before,5000);
        // 恢复后不再留一个没有语义的「刷新」死按钮：采样本来就是自动的。
        QVERIFY(!action->isVisible()||action->text()!=QString("刷新"));
        window.hide();
    }
    void searchFlagsErrorsAndColumnPersistence() {
        QTemporaryDir root; auto platform=std::make_shared<ViewPlatform>(); AppController c(root.path(),true,nullptr,platform); QSignalSpy initialized(&c,&AppController::initialized),finished(&c,&AppController::operationFinished); c.initialize(); QTRY_COMPARE(initialized.size(),1); ActivityTableModel model(true); QJsonArray rows; for (const auto& host:QStringList{"alpha.example","AlphaBeta.example","beta.example"}) rows.append(QJsonObject{{"id",newId()},{"metadata",QJsonObject{{"host",host},{"destinationPort",443},{"process","browser.exe"}}},{"upload",0},{"download",0}}); model.setRows(rows); QSortFilterProxyModel filter; filter.setSourceModel(&model); filter.setFilterKeyColumn(0); filter.setFilterRole(Qt::UserRole+2);
        QWidget host; host.resize(700,400); auto* table=new QTableView(&host); table->setModel(&filter); table->resize(680,240); auto* search=new QLineEdit(&host); auto* error=new QLabel(&host); ConnectionOptions options(&c,table,&filter,search,error,&host); options.show(); host.show(); UiTheme::setPreferences("light",120); QCoreApplication::processEvents();
        auto* searchOptions=banapig::test::requireChild<QToolButton>(&options,"connectionSearchOptions");
        QVERIFY(!banapig::test::requireChild<QToolButton>(&options,"connectionCase")->isVisible());
        searchOptions->click(); QCoreApplication::processEvents();
        QVERIFY(banapig::test::requireChild<QToolButton>(&options,"connectionCase")->isVisible()); QVERIFY(banapig::test::requireChild<QToolButton>(&options,"connectionWholeWord")->isVisible()); QVERIFY(banapig::test::requireChild<QToolButton>(&options,"connectionRegex")->isVisible()); auto* chooser=options.findChild<QWidget*>("connectionColumnsPopup"); QVERIFY(chooser); QCOMPARE(chooser->findChildren<QCheckBox*>().size(),int(ConnectionColumns::Count)); QVERIFY(table->columnWidth(6)>=table->fontMetrics().horizontalAdvance("暂停快照")+12); QVERIFY(!options.preferences().contains("columns"));
        for (int id:{ConnectionColumns::Target,ConnectionColumns::Process,ConnectionColumns::Rule,ConnectionColumns::Chain,ConnectionColumns::Bytes,ConnectionColumns::State}) QVERIFY(!table->isColumnHidden(id));
        QCOMPARE(table->horizontalHeader()->logicalIndex(1),int(ConnectionColumns::Process));
        UiTheme::setPreferences("system",100); QCoreApplication::processEvents(); search->setText("alpha"); QCOMPARE(filter.rowCount(),2); banapig::test::requireChild<QToolButton>(&options,"connectionCase")->click(); QCOMPARE(filter.rowCount(),1); banapig::test::requireChild<QToolButton>(&options,"connectionCase")->click(); banapig::test::requireChild<QToolButton>(&options,"connectionWholeWord")->click(); QCOMPARE(filter.rowCount(),1); banapig::test::requireChild<QToolButton>(&options,"connectionRegex")->click(); search->setText("^beta"); QCOMPARE(filter.rowCount(),1); search->setText("["); QVERIFY(error->isVisible()); QCOMPARE(filter.rowCount(),1); search->setText("(*ACCEPT)"); QVERIFY(error->isVisible()); QCOMPARE(filter.rowCount(),1); search->setText("alpha"); QVERIFY(!error->isVisible()); QCOMPARE(filter.rowCount(),1);
        banapig::test::requireChild<QWidget>(&options,"connectionSearchPopup")->hide();
        auto* columnsButton=options.findChild<QToolButton*>("connectionColumns"); QVERIFY(columnsButton);
        QAction orderAction(QStringLiteral("恢复默认顺序")); options.addViewAction(&orderAction);
        columnsButton->click();
        QTRY_VERIFY(chooser->isVisible()); QVERIFY(chooser->height()<=480);
        QCOMPARE(chooser->grab().toImage().pixelColor(0,0).alpha(),0);
        // P2.7：页脚动作要有可见文案/可访问名，且不能被高度上限裁出弹层。
        auto* resetColumns=chooser->findChild<QPushButton*>("resetConnectionColumns"); QVERIFY(resetColumns);
        QVERIFY2(!resetColumns->text().isEmpty(),"恢复默认列必须有可见文案");
        QCOMPARE(resetColumns->property("buttonTier").toString(),QString("secondary"));
        QVERIFY2(!resetColumns->accessibleName().isEmpty(),"页脚动作必须有可访问名");
        auto* viewAction=chooser->findChild<QPushButton*>("connectionViewAction"); QVERIFY(viewAction);
        QVERIFY2(!viewAction->text().isEmpty(),"页脚视图动作必须有可见文案");
        for (auto* footerAction:{resetColumns,viewAction}) {
            QVERIFY(footerAction->isVisible());
            const QPoint topLeft=footerAction->mapTo(chooser,QPoint(0,0));
            QVERIFY2(topLeft.y()>=0 && topLeft.y()+footerAction->height()<=chooser->height(),
                     qUtf8Printable(QStringLiteral("页脚动作被裁切：%1 y=%2 h=%3 popup=%4")
                         .arg(footerAction->objectName()).arg(topLeft.y()).arg(footerAction->height()).arg(chooser->height())));
        }
        const auto position=chooser->geometry(); QTest::qWait(60); QCOMPARE(chooser->geometry(),position);
        if (const auto output=qEnvironmentVariable("BANAPIG_UI_SCREENSHOTS"); !output.isEmpty()) { QVERIFY(QDir().mkpath(output)); QVERIFY(chooser->grab().save(output+"/connection-columns.png")); }
        auto* column7=options.findChild<QCheckBox*>("connectionColumn7"); auto* column8=options.findChild<QCheckBox*>("connectionColumn8"); QVERIFY(column7 && column8);
        column7->setChecked(true); column8->setChecked(true); QVERIFY(chooser->isVisible()); QVERIFY(!table->isColumnHidden(7) && !table->isColumnHidden(8));
        QKeyEvent escape(QEvent::KeyPress,Qt::Key_Escape,Qt::NoModifier); QCoreApplication::sendEvent(column7,&escape); QVERIFY(!chooser->isVisible());
        columnsButton->click(); QTRY_VERIFY(chooser->isVisible()); QVERIFY(column7->isChecked() && column8->isChecked());
        host.move(host.pos()+QPoint(5,0)); QTRY_VERIFY(!chooser->isVisible());
        auto* header=table->horizontalHeader(); header->moveSection(header->visualIndex(3),1); table->setColumnWidth(3,230); banapig::test::requireChild<QCheckBox>(&options,"connectionColumn4")->setChecked(false); QVERIFY(table->isColumnHidden(4)); QVERIFY(!banapig::test::requireChild<QCheckBox>(&options,"connectionColumn0")->isEnabled()); const auto desired=options.preferences(); QVERIFY(validateConnectionView(desired).ok);
        const auto restoreLanguage=qScopeGuard([]{Translation::instance().setLanguage("zh_CN");});
        const auto selectedCell=table->currentIndex();const auto pattern=filter.filterRegularExpression().pattern();
        QVERIFY(Translation::instance().setLanguage("en"));QTRY_COMPARE(columnsButton->text(),QString("Columns"));
        QTRY_COMPARE(column7->text(),QString("Process"));QCOMPARE(options.preferences(),desired);QCOMPARE(filter.filterRegularExpression().pattern(),pattern);QCOMPARE(table->currentIndex(),selectedCell);QCOMPARE(finished.size(),0);
        QVERIFY(Translation::instance().setLanguage("zh_CN"));QTRY_COMPARE(columnsButton->text(),QString::fromUtf8("列"));QCOMPARE(options.preferences(),desired);
        const auto generation=c.state().generation; options.flushPreferences(); QTRY_COMPARE(finished.size(),1); QVERIFY(finished[0][0].toBool()); QCOMPARE(c.settings().connectionView,desired); QCOMPARE(c.state().generation,generation); QByteArray bytes; QVERIFY(readFile(root.path()+"/state.dat",bytes).ok); QVERIFY(!bytes.contains("alpha.example"));
        auto* restoredTable=new QTableView(&host); restoredTable->setModel(&filter); auto* restoredSearch=new QLineEdit(&host); auto* restoredError=new QLabel(&host); ConnectionOptions restored(&c,restoredTable,&filter,restoredSearch,restoredError,&host); QCOMPARE(restoredTable->horizontalHeader()->logicalIndex(1),3); QCOMPARE(restoredTable->columnWidth(3),230); QVERIFY(restoredTable->isColumnHidden(4)); QVERIFY(banapig::test::requireChild<QToolButton>(&restored,"connectionRegex")->isChecked()); QVERIFY(restoredSearch->text().isEmpty()); banapig::test::requireChild<QPushButton>(&restored,"resetConnectionColumns")->click(); QVERIFY(!restored.preferences().contains("columns")); restored.flushPreferences(); QTRY_COMPARE(finished.size(),2); QVERIFY(finished[1][0].toBool()); QVERIFY(!c.settings().connectionView.contains("columns")); QCOMPARE(platform->writes,0);
    }
    void queuedSaveFailureAndSchemaBounds() {
        QTemporaryDir root; auto platform=std::make_shared<ViewPlatform>(); AppController c(root.path(),true,nullptr,platform); QSignalSpy initialized(&c,&AppController::initialized),finished(&c,&AppController::operationFinished); c.initialize(); QTRY_COMPARE(initialized.size(),1); const QJsonObject preferences{{"regex",true},{"whole_word",false},{"case_sensitive",true}}; c.updateWebsiteTargets(QJsonArray{QJsonObject{{"id","fixture"},{"name","Fixture"},{"url","https://example.test/"},{"mark","F"}}}); QVERIFY(c.state().busy); c.updateConnectionView(preferences); QTRY_COMPARE_WITH_TIMEOUT(finished.size(),2,10000); QVERIFY(finished[0][0].toBool()); QVERIFY(finished[1][0].toBool()); QCOMPARE(c.settings().connectionView,preferences); platform->failSeal=true; auto next=preferences; next["regex"]=false; QByteArray before,after; QVERIFY(readFile(root.path()+"/state.dat",before).ok); c.updateConnectionView(next); QTRY_COMPARE(finished.size(),3); QVERIFY(!finished[2][0].toBool()); QCOMPARE(c.settings().connectionView,preferences); QVERIFY(readFile(root.path()+"/state.dat",after).ok); QCOMPARE(after,before);
        QVERIFY(!validateConnectionView({{"regex","yes"}}).ok); QVERIFY(!validateConnectionView({{"search","private host"}}).ok); QVERIFY(!validateConnectionView({{"columns",QJsonArray{}}}).ok); QJsonArray columns; for (int id=0;id<7;++id) columns.append(QJsonObject{{"id",id},{"width",100},{"visible",true}}); QVERIFY(validateConnectionView({{"columns",columns}}).ok); auto bad=columns[0].toObject(); bad["visible"]=false; columns[0]=bad; QVERIFY(!validateConnectionView({{"columns",columns}}).ok); bad["visible"]=true; bad["width"]=1001; columns[0]=bad; QVERIFY(!validateConnectionView({{"columns",columns}}).ok); QCOMPARE(platform->writes,0);
    }
    void logAndRuleRegionsDistinguishStates() {
        QTemporaryDir root; AppController c(root.path(),true,nullptr,std::make_shared<ViewPlatform>()); QSignalSpy init(&c,&AppController::initialized); c.initialize(); QTRY_COMPARE(init.size(),1);
        MainWindow window(&c); window.resize(940,620); window.show(); QCoreApplication::processEvents();
        // 日志页：已有应用日志时正文优先；真正无记录时才展示空态。
        window.setPage(5); QCoreApplication::processEvents();
        auto* logEmpty=window.findChild<QLabel*>("logEmptyState"); QVERIFY(logEmpty);
        auto* logView=window.findChild<QPlainTextEdit*>("logView"); QVERIFY(logView);
        QVERIFY((logEmpty->isVisible() && !logEmpty->text().isEmpty()) || !logView->toPlainText().isEmpty());
        // 无配置时规则页只提供导入路径，不展示不可用的规则编辑器。
        window.setPage(3); QCoreApplication::processEvents();
        auto* rulesNoProfile=window.findChild<QWidget*>("rulesNoProfile"); QVERIFY(rulesNoProfile); QVERIFY(rulesNoProfile->isVisible());
        auto* rulesTabs=window.findChild<QTabWidget*>("rulesTabs"); QVERIFY(rulesTabs); QVERIFY(!rulesTabs->isVisible());
        // 连接页：没有配置时的唯一下一步直达配置。
        window.setPage(4); QCoreApplication::processEvents();
        auto* connectionsEmpty=window.findChild<QTableView*>("connectionsTable"); QVERIFY(connectionsEmpty);
        auto* emptyLabel=connectionsEmpty->viewport()->findChild<QLabel*>("emptyState"); QVERIFY(emptyLabel);
        QTRY_VERIFY(emptyLabel->isVisible()); QCOMPARE(emptyLabel->text(),QString("还没有配置"));
        QSignalSpy exited(&c,&AppController::exitReady); c.requestExit(); QTRY_COMPARE(exited.size(),1);
    }
    // i18n35 共享空态：连接页在没有任何配置时显示 ProfileSetup 的共享文案。
    // 语言往返只重译既有控件，不重建控件、不重发命令，也不写平台或配置。
    void profileSetupEmptyStateFollowsLanguageWithoutCommands() {
        const auto restore=qScopeGuard([]{Translation::instance().setLanguage("zh_CN");});
        QVERIFY(Translation::instance().setLanguage("zh_CN"));
        QTemporaryDir root; auto platform=std::make_shared<ViewPlatform>();
        AppController c(root.path(),true,nullptr,platform);
        QSignalSpy initialized(&c,&AppController::initialized); c.initialize(); QTRY_COMPARE(initialized.size(),1);
        MainWindow window(&c); window.resize(940,620); window.show(); window.setPage(4);
        QCoreApplication::processEvents();
        auto* table=banapig::test::requireChild<QTableView>(&window,"connectionsTable");
        auto* empty=table->viewport()->findChild<QLabel*>("emptyState");
        auto* action=table->viewport()->findChild<QPushButton*>("emptyStateAction");
        QVERIFY(empty&&action);
        QTRY_VERIFY(empty->isVisible());
        QTRY_VERIFY(action->isVisible());
        // 期望值只取自同一目录项，不写死任何一种译文。
        QCOMPARE(empty->text(),QCoreApplication::translate("ProfileSetup","No profiles yet"));
        QCOMPARE(action->text(),QCoreApplication::translate("ProfileSetup","Import profile"));
        const auto chineseTitle=empty->text(),chineseAction=action->text();
        QPointer<QLabel> emptyIdentity(empty);
        QPointer<QPushButton> actionIdentity(action);
        QSignalSpy finished(&c,&AppController::operationFinished);
        const auto generation=c.state().generation;
        const auto profileCount=c.profiles().size();
        for (const auto& language : {QStringLiteral("zh_CN"),QStringLiteral("en"),QStringLiteral("zh_CN")}) {
            QVERIFY2(Translation::instance().setLanguage(language),"语言未生效");
            QCoreApplication::processEvents();
            QTRY_COMPARE(empty->text(),QCoreApplication::translate("ProfileSetup","No profiles yet"));
            QTRY_COMPARE(action->text(),QCoreApplication::translate("ProfileSetup","Import profile"));
            // 控件身份不变：切换语言只重译，不重建空态。
            QVERIFY(emptyIdentity&&actionIdentity);
            QCOMPARE(table->viewport()->findChild<QLabel*>("emptyState"),emptyIdentity.data());
            QCOMPARE(table->viewport()->findChild<QPushButton*>("emptyStateAction"),actionIdentity.data());
            QVERIFY(empty->isVisible()); QVERIFY(action->isVisible());
            if (language==QStringLiteral("en")) {
                // 英文态必须真的换了文案，而不只是期望值跟着翻译器走。
                QVERIFY2(empty->text()!=chineseTitle,"空态标题没有随语言变化");
                QVERIFY2(action->text()!=chineseAction,"空态按钮没有随语言变化");
            }
            // 只改显示：不重发导入/保存/采样命令，不写平台。
            QCOMPARE(finished.size(),0);
            QCOMPARE(c.profiles().size(),profileCount);
            QVERIFY(c.wireGuardProfiles().isEmpty());
            QCOMPARE(c.state().generation,generation);
            QCOMPARE(platform->writes,0);
        }
    }
};
QTEST_MAIN(ConnectionViewTests)
#include "ConnectionViewTests.moc"
