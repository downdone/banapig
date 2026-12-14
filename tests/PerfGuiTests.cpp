#include "app/AppController.h"
#include "MockHttp.h"
#include "ui/LogPanel.h"
#include <QAction>
#include <QLineEdit>
#include <QListView>
#include <QToolButton>
#include "platform/ProcessMetrics.h"
#include "platform/GlobalHotkeys.h"
#include "profile/SubscriptionDownloader.h"
#include "profile/WebDavClient.h"
#include "ui/MainWindow.h"
#include "ui/GuiHost.h"
#include <QPixmapCache>
#include "ui/UiTheme.h"
#include "ui/UiIcons.h"
#include "ui/WindowChrome.h"
#include "diagnostics/StartupProbe.h"
#include "qualification/QualificationRun.h"
#include "ui/ActivityTableModel.h"
#include <QSortFilterProxyModel>
#include <QCryptographicHash>
#include <QFileInfo>
#include <cmath>
#include "ui/ViewIds.h"
#include <QApplication>
#include <QElapsedTimer>
#include <QFile>
#include <QLabel>
#include <QFontDatabase>
#include <QFontMetrics>
#include <QPainterPath>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QThread>
#include <QtTest>

using namespace banapig;

// GUI 性能采样：真实 QApplication + MainWindow（offscreen 渲染），补上 headless 夹具测不到的那一半。
// 默认跳过；BANAPIG_PERF_GUI_SECONDS 显式开启。
class PerfGuiTests final : public QObject {
    Q_OBJECT
private slots:
    void topbarRegistryFollowsWindowLifetime();
    void releasedWindowHandlesDeferredDeletion();
    void measureLifecycleMemory();
    void measureGuiFootprint();
    void measureConnectionHotPaths();
    void measureNodeViews();
    void measureLogEntry();
};

namespace {
QByteArray syntheticConfig(int nodes) {
    QByteArray yaml;
    yaml += "mixed-port: 17890\nmode: rule\nlog-level: info\n\nproxies:\n";
    for (int index = 0; index < nodes; ++index) {
        yaml += "  - { name: \"node-" + QByteArray::number(index) +
                "\", type: ss, server: 127.0.0.1, port: " + QByteArray::number(20000 + index) +
                ", cipher: aes-128-gcm, password: secret }\n";
    }
    yaml += "\nproxy-groups:\n  - { name: G, type: select, proxies: [";
    for (int index = 0; index < nodes; ++index) {
        if (index) yaml += ", ";
        yaml += "\"node-" + QByteArray::number(index) + "\"";
    }
    yaml += "] }\n\nrules:\n  - MATCH,G\n";
    return yaml;
}
} // namespace

void PerfGuiTests::topbarRegistryFollowsWindowLifetime() {
    const auto baseline=WindowParts::topbarRegistry().size();
    for (int cycle=0;cycle<30;++cycle) {
        auto* window=new QWidget;
        auto* title=new QLabel(window);
        WindowParts::TopbarInfo info;info.title=title;
        WindowParts::registerTopbar(window,info);
        WindowParts::registerTopbar(window,info);
        QCOMPARE(WindowParts::topbarRegistry().size(),baseline+1);
        WindowParts::updateTopbar(window,"fixture",{},{},{});
        QCOMPARE(title->text(),QString("fixture"));
        delete window;
        QCOMPARE(WindowParts::topbarRegistry().size(),baseline);
    }
}

void PerfGuiTests::releasedWindowHandlesDeferredDeletion() {
    QTemporaryDir root;QVERIFY(root.isValid());
    AppController controller(root.path(),true,nullptr,createMeasurementPlatform());
    GuiHost host(&controller,true);host.show(workspaceRoute(WorkspaceArea::Proxy,WorkspacePage::Run));
    QPointer<MainWindow> window=host.window();QVERIFY(window);
    window->close();
    QCoreApplication::sendPostedEvents(nullptr,QEvent::DeferredDelete);
    QVERIFY(window.isNull());
    QCOMPARE(WindowParts::topbarRegistry().size(),0);
}

void PerfGuiTests::measureLifecycleMemory(){
 if(!qEnvironmentVariableIntValue("BANAPIG_MEMORY_LIFECYCLE"))QSKIP("Explicit lifecycle memory experiment only");
 QTemporaryDir root;QVERIFY(root.isValid());QFile config(root.filePath("fixture.yaml"));QVERIFY(config.open(QIODevice::WriteOnly));config.write(syntheticConfig(1000));config.close();
 AppController controller(root.path(),true,nullptr,createMeasurementPlatform());QSignalSpy init(&controller,&AppController::initialized),finished(&controller,&AppController::operationFinished);
 controller.initialize();QTRY_COMPARE_WITH_TIMEOUT(init.size(),1,60000);controller.importFile("fixture",config.fileName());QTRY_VERIFY_WITH_TIMEOUT(!finished.isEmpty(),60000);
 const int requested=qEnvironmentVariableIntValue("BANAPIG_MEMORY_CYCLES");const int cycles=requested>0?qBound(1,requested,30):5;
 GuiHost host(&controller,true);QJsonArray stages;
 auto sample=[&](const QString& name){QCoreApplication::sendPostedEvents(nullptr,QEvent::DeferredDelete);QTest::qWait(500);auto counters=processCounters(QCoreApplication::applicationPid());QVERIFY(counters.ok);auto row=counters.data;row["stage"]=name;row["widgets"]=QApplication::allWidgets().size();row["topbar_entries"]=WindowParts::topbarRegistry().size();row["app_objects"]=qApp->findChildren<QObject*>().size();row["controller_objects"]=controller.findChildren<QObject*>().size();if(name.startsWith("released-")){QCOMPARE(WindowParts::topbarRegistry().size(),0);QCOMPARE(QApplication::allWidgets().size(),0);}stages.append(row);};
 sample("controller");
 for(int cycle=0;cycle<cycles;++cycle){
  host.show(workspaceRoute(WorkspaceArea::Proxy,WorkspacePage::Run));QCoreApplication::processEvents();sample("shown-"+QString::number(cycle));
  host.window()->hide();sample("hidden-"+QString::number(cycle));
  host.dispose();
  if(qEnvironmentVariableIntValue("BANAPIG_MEMORY_CLEAR_ICONS"))UiIcons::invalidate();
  sample("released-"+QString::number(cycle));
 }
 QFile output(qEnvironmentVariable("BANAPIG_PERF_GUI_OUT"));QVERIFY(output.open(QIODevice::WriteOnly));
 QFile executable(QCoreApplication::applicationFilePath());QVERIFY(executable.open(QIODevice::ReadOnly));
 output.write(QJsonDocument(QJsonObject{{"stages",stages},{"clear_icons",qEnvironmentVariableIntValue("BANAPIG_MEMORY_CLEAR_ICONS")!=0},{"platform",QGuiApplication::platformName()},
  {"qt_version",qVersion()},{"nodes",1000},{"cycles",cycles},{"system_writes_blocked",true},
  {"executable_sha256",QString::fromLatin1(QCryptographicHash::hash(executable.readAll(),QCryptographicHash::Sha256).toHex())}}).toJson());
}

void PerfGuiTests::measureGuiFootprint() {
    const int seconds = qEnvironmentVariableIntValue("BANAPIG_PERF_GUI_SECONDS");
    if (seconds <= 0) QSKIP("未设置 BANAPIG_PERF_GUI_SECONDS，跳过 GUI 性能采样");
    const int nodes = qMax(1, qEnvironmentVariableIntValue("BANAPIG_PERF_GUI_NODES"));

    const qint64 appPid = QCoreApplication::applicationPid();
    const auto appFloor = processCounters(appPid);
    const double appFloorMiB = appFloor.ok ? appFloor.data.value("private_bytes").toDouble() / 1048576.0 : -1.0;

    if (qEnvironmentVariableIntValue("BANAPIG_STAGE_EXPERIMENT")) {
        // 隔离实验：分别量化"全局样式表"与"首次中文字形"的成本
        startupProbeReset();
        startupProbeMark("experiment_start");
        // 隔离实验 4：内置字体与主题安装的成本
        startupProbeMark("before_theme_install");
        UiTheme::install();
        startupProbeMark("after_theme_install");
        {
            const auto font = UiTheme::bodyFont();
            qInfo("fontMetricsCheck family=%s pointSize=%.1f advance=%d",
                  qPrintable(font.families().join(',')),
                  font.pointSizeF(),
                  QFontMetrics(font).horizontalAdvance(QString::fromUtf8("代理节点 规则 延迟 测试 500")));
        }
        // 区分"字体引擎实例化"与"字形位图"：只做度量，不绘制
        startupProbeMark("before_metrics");
        { volatile int width = QFontMetrics(UiTheme::bodyFont()).horizontalAdvance(QString::fromUtf8("代理节点规则延迟")); Q_UNUSED(width); }
        startupProbeMark("after_metrics");
        {
            QFont f = UiTheme::bodyFont();
            QPainterPath path;
            path.addText(0, 20, f, QString::fromUtf8("代理节点规则延迟测试"));
            startupProbeMark("after_glyph_path");
        }
        QFontDatabase::addApplicationFont(":/fonts/NotoSansSC-variable.ttf");
        startupProbeMark("after_raw_font_add");
        qApp->setStyleSheet(UiTheme::styleSheet());
        startupProbeMark("after_stylesheet");
        auto* probe = new QLabel(QStringLiteral("代理节点 规则 延迟 测试"));
        probe->setAttribute(Qt::WA_DontShowOnScreen);
        probe->show();
        QCoreApplication::processEvents();
        startupProbeMark("after_label_show");
        probe->grab();
        startupProbeMark("after_label_render");
        delete probe;
        QCoreApplication::processEvents();
        startupProbeMark("after_label_delete");
    }

    QTemporaryDir data;
    QVERIFY(data.isValid());
    const auto path = data.filePath("perf-gui.yaml");
    {
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(syntheticConfig(nodes));
    }

    AppController controller(data.path(), true,nullptr,createMeasurementPlatform());
    QSignalSpy initialized(&controller, &AppController::initialized);
    QSignalSpy finished(&controller, &AppController::operationFinished);
    QElapsedTimer startup;
    startup.start();
    controller.initialize();
    QTRY_COMPARE_WITH_TIMEOUT(initialized.size(), 1, 60000);
    const qint64 initializedMs = startup.elapsed();

    controller.importFile("perf", path);
    QTRY_VERIFY_WITH_TIMEOUT(finished.size() >= 1, 60000);
    const qint64 importedMs = startup.elapsed();

    const qint64 pid = QCoreApplication::applicationPid();
    auto stage = [pid](const char* name) {
        const auto counters = processCounters(pid);
        return QJsonObject{{QString::fromLatin1(name),
                            counters.ok ? counters.data.value("private_bytes").toDouble() / 1048576.0 : -1.0}};
    };
    QJsonObject stages{{"after_qapplication", appFloorMiB}};
    const auto mergeStage = [&stages](const QJsonObject& one) {
        for (auto it = one.constBegin(); it != one.constEnd(); ++it) stages.insert(it.key(), it.value());
    };
    mergeStage(stage("after_import"));

    if (qEnvironmentVariableIntValue("BANAPIG_STAGE_QSS_EARLY")) {
        // 实验：在控件创建之前应用全局样式表，避免控件被 polish 两次
        qApp->setStyleSheet(UiTheme::styleSheet());
        startupProbeMark("after_early_stylesheet");
    }
    if (qEnvironmentVariableIntValue("BANAPIG_STAGE_ICONS")) {
        startupProbeMark("before_icons");
        int count = 0;
        for (int glyph = 0; glyph < 40; ++glyph) {
            UiIcons::icon(UiIcons::Glyph(glyph), UiTheme::Ink);
            UiIcons::icon(UiIcons::Glyph(glyph), UiTheme::Secondary);
            count += 2;
        }
        startupProbeMark("after_icons");
        qInfo("icons generated: %d", count);
    }
    MainWindow window(&controller);
    mergeStage(stage("after_window_ctor"));
    window.resize(1000, 700);
    QElapsedTimer showTimer;
    showTimer.start();
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window, 5000));
    const qint64 shownMs = showTimer.elapsed();
    QCoreApplication::processEvents();
    const qint64 paintedMs = showTimer.elapsed();
    mergeStage(stage("after_show"));
    QTest::qWait(500);
    mergeStage(stage("after_settle"));
    if(qEnvironmentVariableIntValue("BANAPIG_PERF_GUI_HIDDEN"))window.hide();

    const bool loadMode = qEnvironmentVariableIntValue("BANAPIG_PERF_GUI_LOAD") != 0;
    const QVector<int> loadViews{ViewIds::Home, ViewIds::Profiles, ViewIds::Rules, ViewIds::Data,
                                 ViewIds::Settings, ViewIds::Tunnel};
    QJsonArray samples;
    QElapsedTimer window_clock;
    window_clock.start();
    qint64 previousCpuMs = -1;
    while (window_clock.elapsed() < qint64(seconds) * 1000) {
        const auto counters = processCounters(pid);
        if (!counters.ok) {
            QTest::qWait(1000);
            continue;
        }
        const double cpuSeconds = counters.data.value("cpu_seconds").toDouble();
        QJsonObject sample{{"t_ms", double(window_clock.elapsed())},
                           {"private_bytes", counters.data.value("private_bytes").toDouble()},
                           {"working_set", counters.data.value("working_set").toDouble()},
                           {"handles", counters.data.value("handles").toDouble()},
                           {"cpu_seconds", cpuSeconds}};
        if (previousCpuMs >= 0)
            sample.insert("cpu_delta_seconds", cpuSeconds - double(previousCpuMs) / 1000.0);
        previousCpuMs = qint64(cpuSeconds * 1000.0);
        samples.append(sample);
        if (loadMode) {
            // 运行态：每秒完整走一遍七个页面，模拟用户操作负载
            for (int view : loadViews) {
                window.navigate(Route{view});
                QCoreApplication::processEvents();
            }
            QTest::qWait(900);
        } else {
            QTest::qWait(1000);
        }
    }

    // 页面切换：同步段耗时（含布局与模型准备），每页 5 次取中位数
    QJsonObject navigation;
    const QVector<int> views{ViewIds::Home, ViewIds::Profiles, ViewIds::Rules, ViewIds::Data,
                             ViewIds::Settings, ViewIds::Tunnel};
    for (int view : views) {
        QVector<qint64> costs;
        for (int repeat = 0; repeat < 5; ++repeat) {
            QElapsedTimer timer;
            timer.start();
            window.navigate(Route{view});
            QCoreApplication::processEvents();
            costs.append(timer.nsecsElapsed() / 1000);
        }
        std::sort(costs.begin(), costs.end());
        navigation.insert(QString::number(view), double(costs.at(costs.size() / 2)));
    }

    const auto fullStart = processMetrics(pid);
    const int threadsStart = fullStart.ok ? int(fullStart.data.value("threads").toDouble()) : 0;
    QJsonObject report{{"nodes", nodes},
                       {"profiles", controller.profiles().size()},
                       {"initialize_ms", double(initializedMs)},
                       {"import_ms", double(importedMs - initializedMs)},
                       {"show_ms", double(shownMs)},
                       {"first_paint_ms", double(paintedMs)},
                       {"threads", threadsStart},
                       {"logical_processors", QThread::idealThreadCount()},
                       {"seconds", seconds},
                       {"navigation_us", navigation},
                       {"load_mode", loadMode},
                       {"hidden",!window.isVisible()},
                       {"platform",QGuiApplication::platformName()},
                       {"qobject_count", window.findChildren<QObject*>().size()},
                       {"widget_count", window.findChildren<QWidget*>().size()},
                       {"stages_mib", stages},
                       {"ctor_stages", startupProbeStages()},
                       {"samples", samples}};
    const auto out = qEnvironmentVariable("BANAPIG_PERF_GUI_OUT");
    if (!out.isEmpty()) {
        QFile file(out);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(QJsonDocument(report).toJson(QJsonDocument::Compact));
    }
    QVERIFY2(samples.size() >= seconds - 2, "采样点数量不足");
}

void PerfGuiTests::measureNodeViews() {
    const int count=qEnvironmentVariableIntValue("BANAPIG_COMPARE_NODES");
    if(count<=0)QSKIP("Explicit node view comparison only");
    const int mode=qEnvironmentVariableIntValue("BANAPIG_COMPARE_VIEW");
    QTemporaryDir root;
    QVERIFY(root.isValid());
    QFile yaml(root.filePath("fixture.yaml"));
    QVERIFY(yaml.open(QIODevice::WriteOnly));
    yaml.write(syntheticConfig(count));
    yaml.close();
    AppController controller(root.path(),true,nullptr,createMeasurementPlatform());
    QSignalSpy initialized(&controller,&AppController::initialized),finished(&controller,&AppController::operationFinished);
    controller.initialize();
    QTRY_COMPARE(initialized.size(),1);
    controller.importFile("Fixture",yaml.fileName());
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(),1,60000);
    QVERIFY(finished.first().first().toBool());
    QVERIFY(!controller.state().activeProfile.isEmpty());

    QJsonObject proxies;
    QJsonArray members;
    for(int i=0;i<count;++i){
        const auto name=QString("node-%1").arg(i);
        proxies[name]=QJsonObject{{"type","Shadowsocks"}};
        members.append(name);
    }
    const auto first=members.first().toString(),last=members.last().toString();
    auto group=QJsonObject{{"type","Selector"},{"all",members},{"now",first}};
    proxies["G"]=group;
    MockHttp server;
    QVERIFY(server.listenIsolated());
    server.handler=[&](const QByteArray& request){
        if(request.startsWith("PUT /proxies/G")){
            group["now"]=last;
            proxies["G"]=group;
            return HttpResponse{204,{}};
        }
        if(request.startsWith("GET /proxies/G "))return HttpResponse{200,QJsonDocument(group).toJson(QJsonDocument::Compact)};
        if(request.startsWith("GET /proxies "))return HttpResponse{200,QJsonDocument(QJsonObject{{"proxies",proxies}}).toJson(QJsonDocument::Compact)};
        if(request.contains("/delay?"))return HttpResponse{200,"{\"delay\":37}"};
        if(request.startsWith("GET /connections"))return HttpResponse{200,"{\"connections\":[],\"uploadTotal\":0,\"downloadTotal\":0}"};
        return HttpResponse{200};
    };
    controller.configureApiForTests(server.serverPort(),"fixture");
    auto& state=const_cast<AppState&>(controller.state());
    state.ready=true;
    state.core=CoreState::Running;
    const_cast<QJsonObject&>(controller.proxies())=proxies;

    QElapsedTimer measure;
    measure.start();
    MainWindow window(&controller);
    window.resize(1040,720);
    window.navigate(workspaceRoute(WorkspaceArea::Proxy,WorkspacePage::Members));
    window.setMemberView(mode);
    window.show();
    auto* view=window.findChild<QListView*>(mode==1?"nodeCards":"nodeList");
    QVERIFY(view);
    QCoreApplication::processEvents();
    QVERIFY(!view->viewport()->grab().isNull());
    const auto firstPaint=measure.nsecsElapsed()/1000;
    auto* search=window.findChild<QLineEdit*>("nodeSearch");
    QVERIFY(search);
    measure.restart();
    search->setText(last);
    QCoreApplication::processEvents();
    QVERIFY(view->model()->rowCount()<=2);
    const auto searchTime=measure.nsecsElapsed()/1000;
    auto* locate=window.findChild<QAction*>("locateCurrent");
    QVERIFY(locate);
    measure.restart();
    locate->trigger();
    QCoreApplication::processEvents();
    QCOMPARE(window.nodeBookmark().value("member").toString(),first);
    const auto locateTime=measure.nsecsElapsed()/1000;
    search->setText(last);
    QCoreApplication::processEvents();
    const auto member=view->model()->index(view->model()->rowCount()-1,0);
    QVERIFY(member.isValid());
    view->setCurrentIndex(member);
    window.activateWindow();
    QApplication::setActiveWindow(&window);
    view->setFocus(Qt::ShortcutFocusReason);
    QCoreApplication::processEvents();
    QVERIFY(view->hasFocus());
    QCOMPARE(window.nodeBookmark().value("member").toString(),last);

    measure.restart();
    auto* test=window.findChild<QToolButton*>("nodeTestButton");
    QVERIFY(test&&test->isEnabled());
    test->click();
    QTRY_VERIFY_WITH_TIMEOUT(std::any_of(server.requests.cbegin(),server.requests.cend(),
        [](const QByteArray& request){return request.contains("/delay?");}),3000);
    QTRY_VERIFY_WITH_TIMEOUT(!controller.testingNodes(),3000);
    const auto latencyTime=measure.nsecsElapsed()/1000;
    measure.restart();
    QTest::keyClick(view,Qt::Key_Return);
    QTRY_VERIFY_WITH_TIMEOUT(std::any_of(server.requests.cbegin(),server.requests.cend(),
        [](const QByteArray& request){return request.startsWith("PUT /proxies/G");}),3000);
    QTRY_COMPARE_WITH_TIMEOUT(controller.proxies().value("G").toObject().value("now").toString(),last,3000);
    const auto selectTime=measure.nsecsElapsed()/1000;
    QFile out(qEnvironmentVariable("BANAPIG_PERF_GUI_OUT"));
    QVERIFY(out.open(QIODevice::WriteOnly));
    out.write(QJsonDocument(QJsonObject{{"nodes",count},{"view",mode},{"first_paint_us",double(firstPaint)},
        {"search_us",double(searchTime)},{"locate_us",double(locateTime)},{"keyboard_latency_us",double(latencyTime)},
        {"keyboard_select_us",double(selectTime)},{"selection_readback",true}}).toJson());
}

void PerfGuiTests::measureLogEntry() {
    if(!qEnvironmentVariableIntValue("BANAPIG_COMPARE_LOGS"))QSKIP("Explicit startup page comparison only");
    QTemporaryDir root;
    AppController controller(root.path(),true,nullptr,createMeasurementPlatform());
    QSignalSpy initialized(&controller,&AppController::initialized);
    controller.initialize();
    QTRY_COMPARE(initialized.size(),1);
    GuiHost host(&controller,true);
    QElapsedTimer clock;
    clock.start();
    host.show(workspaceRoute(WorkspaceArea::Proxy,WorkspacePage::Run));
    QVERIFY(!host.window()->grab().isNull());
    const auto firstPaint=clock.nsecsElapsed()/1000;
    const auto widgets=host.window()->findChildren<QWidget*>().size();
    const auto memory=processCounters(qApp->applicationPid());
    QVERIFY(memory.ok);
    clock.restart();
    host.show(Route{ViewIds::ProxyLogs});
    QVERIFY(!host.window()->grab().isNull());
    const auto firstEntry=clock.nsecsElapsed()/1000;
    auto* panel=host.window()->findChild<LogPanel*>("proxyLogPanel");
    QVERIFY(panel);
    host.show(workspaceRoute(WorkspaceArea::Proxy,WorkspacePage::Run));
    host.show(Route{ViewIds::ProxyLogs});
    QCOMPARE(host.window()->findChild<LogPanel*>("proxyLogPanel"),panel);
    host.dispose();
    clock.restart();
    host.show(Route{ViewIds::ProxyLogs});
    QVERIFY(!host.window()->grab().isNull());
    QCOMPARE(host.window()->currentRoute().view,int(ViewIds::ProxyLogs));
    const auto reopen=clock.nsecsElapsed()/1000;
    QFile out(qEnvironmentVariable("BANAPIG_PERF_GUI_OUT"));
    QVERIFY(out.open(QIODevice::WriteOnly));
    out.write(QJsonDocument(QJsonObject{{"first_paint_us",double(firstPaint)},{"first_entry_us",double(firstEntry)},
      {"reopen_to_logs_us",double(reopen)},{"initial_widgets",widgets},{"private_bytes",memory.data.value("private_bytes")}}).toJson());
}

void PerfGuiTests::measureConnectionHotPaths(){
    const int count=qEnvironmentVariableIntValue("BANAPIG_PERF_CONNECTIONS");
    if(count<=0)QSKIP("显式设置BANAPIG_PERF_CONNECTIONS才测模型热点");
    QVERIFY(count<=10000);QJsonArray rows;
    for(int i=0;i<count;++i)rows.append(QJsonObject{{"id",QString::number(i)},{"upload",i*100.0},{"download",double((i*7919)%100003)},
        {"_upload_rate",double(i)},{"_download_rate",double(i%10)},{"start","2026-01-01T00:00:00.123Z"},
        {"rule","DOMAIN-SUFFIX"},{"rulePayload","example.invalid"},{"chains",QJsonArray{"Fixture","DIRECT"}},
        {"metadata",QJsonObject{{"host",QString("target-%1.example.invalid").arg(i)},{"destinationIP","192.0.2.1"},{"destinationPort","443"},
                               {"sourceIP","127.0.0.1"},{"sourcePort","20000"},{"network","tcp"},{"processPath","C:/fixture/client.exe"}}}});
    ActivityTableModel model(true);model.setRows(rows);QSortFilterProxyModel proxy;proxy.setSourceModel(&model);proxy.setSortRole(Qt::UserRole+1);
    QJsonArray semantics;
    for(int row=0;row<qMin(count,10);++row)for(int col=0;col<model.columnCount();++col)
        for(int role:{int(Qt::DisplayRole),int(Qt::ToolTipRole),Qt::UserRole+1,Qt::UserRole+2,int(Qt::BackgroundRole)})
            semantics.append(QJsonValue::fromVariant(model.data(model.index(row,col),role)));
    const auto semanticHash=QString::fromLatin1(QCryptographicHash::hash(QJsonDocument(semantics).toJson(QJsonDocument::Compact),QCryptographicHash::Sha256).toHex());
    quint64 checksum=0;QJsonObject timings;
    const auto measure=[&](const QString& name,const std::function<void()>& work){
        for(int warm=0;warm<2;++warm)work();QVector<double> sorted;QJsonArray samples;
        for(int repeat=0;repeat<20;++repeat){QElapsedTimer timer;timer.start();work();const double ms=timer.nsecsElapsed()/1e6;sorted.append(ms);samples.append(ms);}
        std::sort(sorted.begin(),sorted.end());timings[name]=QJsonObject{{"samples_ms",samples},{"p50_ms",sorted[9]},{"p95_ms",sorted[18]}};
    };
    measure("display_cells",[&]{for(int row=0;row<count;++row)for(int col:{0,2,4,5,7})checksum+=model.data(model.index(row,col)).toString().size();});
    measure("ignored_roles",[&]{for(int row=0;row<count;++row)checksum+=model.data(model.index(row,0),Qt::BackgroundRole).isValid();});
    measure("numeric_sort",[&]{proxy.sort(-1);proxy.sort(ConnectionColumns::Download,Qt::DescendingOrder);checksum+=proxy.index(0,0).data(Qt::UserRole).toString().size();});
    qint64 notified=0;connect(&model,&QAbstractItemModel::dataChanged,&model,[&](const QModelIndex& first,const QModelIndex& last){notified+=last.row()-first.row()+1;});
    int mutation=0;measure("single_row_sorted_update",[&]{auto next=rows;auto row=next[count/2].toObject();row["download"]=double(++mutation);next[count/2]=row;model.setRows(next);});
    const auto counters=processCounters(QCoreApplication::applicationPid());
    QFile executable(QCoreApplication::applicationFilePath());QVERIFY(executable.open(QIODevice::ReadOnly));
    QJsonObject report{{"connections",count},{"warmups",2},{"samples_per_metric",20},{"timings",timings},{"semantic_sha256",semanticHash},
        {"notified_rows",double(notified)},{"checksum",double(checksum)},{"platform",QGuiApplication::platformName()},
        {"qt_version",qVersion()},{"executable_sha256",QString::fromLatin1(QCryptographicHash::hash(executable.readAll(),QCryptographicHash::Sha256).toHex())},
        {"private_bytes",counters.data.value("private_bytes")},{"working_set",counters.data.value("working_set")}};
    QFile out(qEnvironmentVariable("BANAPIG_PERF_GUI_OUT"));QVERIFY(out.open(QIODevice::WriteOnly));out.write(QJsonDocument(report).toJson());
}

QTEST_MAIN(PerfGuiTests)
#include "PerfGuiTests.moc"
