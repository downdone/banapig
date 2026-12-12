#include "UiTestHelpers.h"
#include "app/HomeMetrics.h"
#include "app/AppController.h"
#include "ui/HomeMetricsView.h"
#include "ui/MainWindow.h"
#include "ui/ViewIds.h"
#include "ui/UiTheme.h"
#include "platform/ProcessMetrics.h"
#include "MockHttp.h"
#include "common/AtomicFile.h"
#include <QtTest>
#include <QPushButton>
#include <QJsonDocument>
#include <QFile>
#include <QElapsedTimer>
#include <algorithm>
#include <QLabel>
#include <QToolButton>
#include <QTemporaryDir>
#include <QScrollArea>
#include "platform/GlobalHotkeys.h"
#include "profile/WebDavClient.h"
#include "profile/SubscriptionDownloader.h"
using namespace banapig;
class HomeMetricsTests final : public QObject {
    Q_OBJECT
private slots:
    void visibleSamplingRatesAndBounds() {
        MockHttp server; QVERIFY(listenIsolated(server)); double upload=100,download=200; server.handler=[&](const QByteArray&) { return HttpResponse{200,QJsonDocument(QJsonObject{{"connections",QJsonArray{QJsonObject{}}},{"uploadTotal",upload},{"downloadTotal",download}}).toJson()}; }; MihomoClient api; api.configure(server.serverPort(),"test"); int memoryCalls=0; HomeMetrics metrics(&api,nullptr,[&](qint64 pid) { ++memoryCalls; return pid==11?Result{true,{},{{"working_set",1024*1024}}}:Result::fail("missing"); }); metrics.setContext(true,11,1); QTest::qWait(40); QCOMPARE(server.requests.size(),0); metrics.setVisible(true); QTRY_VERIFY(metrics.snapshot().contains("active_count")); QCOMPARE(server.requests.size(),1); QCOMPARE(metrics.snapshot()["active_count"].toInt(),1); QVERIFY(metrics.snapshot()["uploadTotal_rate"].isNull()); QCOMPARE(metrics.snapshot()["core_working_set"].toInt(),1024*1024);
        upload=200; download=400; metrics.refresh(); QTRY_COMPARE(metrics.snapshot()["uploadTotal"].toDouble(),upload); QVERIFY(metrics.snapshot()["uploadTotal_rate"].toDouble()>0); QCOMPARE(metrics.history().size(),2);
        for (int i=0;i<31;++i) { upload+=100; metrics.refresh(); QTRY_COMPARE(metrics.snapshot()["uploadTotal"].toDouble(),upload); } QCOMPARE(metrics.history().size(),30);
        upload=1; metrics.refresh(); QTRY_COMPARE(metrics.snapshot()["uploadTotal"].toDouble(),upload); QVERIFY(metrics.snapshot()["uploadTotal_rate"].isNull()); metrics.setVisible(false); QVERIFY(metrics.snapshot().isEmpty()); QVERIFY(metrics.history().isEmpty()); const auto requests=server.requests.size(); const auto calls=memoryCalls; QTest::qWait(2100); QCOMPARE(server.requests.size(),requests); QCOMPARE(memoryCalls,calls); metrics.setVisible(true); QTRY_VERIFY(!metrics.snapshot().isEmpty()); QVERIFY(metrics.snapshot()["downloadTotal_rate"].isNull()); metrics.setVisible(false);
    }
    void errorsGenerationsAndUnknownDisplay() {
        MockHttp server; QVERIFY(listenIsolated(server)); bool bad=false; int delay=0; server.handler=[&](const QByteArray&) { return HttpResponse{200,bad?QByteArray("{\"connections\":[],\"uploadTotal\":-1,\"downloadTotal\":2}"):QByteArray("{\"connections\":null,\"uploadTotal\":100,\"downloadTotal\":200}"),delay}; }; MihomoClient api; api.configure(server.serverPort(),"test"); HomeMetrics metrics(&api,nullptr,[](qint64) { return Result::fail("unavailable"); }); metrics.setContext(true,1,1); HomeMetricsView view(&metrics); view.show(); metrics.setVisible(true); QTRY_VERIFY(metrics.snapshot().contains("active_count")); QCOMPARE(banapig::test::requireChild<QLabel>(&view,"homeMetric3")->text(),QString("—")); QVERIFY(!metrics.error().isEmpty()); bad=true; metrics.refresh(); QTRY_VERIFY(metrics.snapshot().isEmpty()); QVERIFY(!metrics.error().isEmpty()); QCOMPARE(banapig::test::requireChild<QLabel>(&view,"homeMetric2")->text(),QString("—"));
        bad=false; delay=200; metrics.refresh(); QTRY_VERIFY(server.requests.size()>=3); metrics.setContext(false,0,2); QTest::qWait(300); QVERIFY(metrics.snapshot().isEmpty()); QVERIFY(metrics.history().isEmpty()); metrics.setContext(true,2,3); QTRY_VERIFY_WITH_TIMEOUT(metrics.snapshot().contains("active_count"),8000); QCOMPARE(metrics.snapshot()["active_count"].toInt(),0); metrics.setVisible(false);
    }
    void measureSamplingPaths() {
        const int rows=qEnvironmentVariableIntValue("BANAPIG_COMPARE_SAMPLE_ROWS");
        if(rows<=0)QSKIP("Explicit polling comparison only");
        QJsonArray connections;
        for(int i=0;i<rows;++i)connections.append(QJsonObject{
            {"id",QString("00000000-0000-4000-8000-%1").arg(i,12,16,QLatin1Char('0'))},{"upload",double(i)},{"download",double(i)},
            {"start","2026-12-12T04:00:00Z"},{"chains",QJsonArray{"DIRECT"}},
            {"metadata",QJsonObject{{"host","example.invalid"},{"destinationIP","192.0.2.1"},{"destinationPort","443"}}}});
        const auto payload=QJsonDocument(QJsonObject{{"connections",connections},{"uploadTotal",1000+rows},{"downloadTotal",10000+rows}}).toJson(QJsonDocument::Compact);
        QVector<qint64> parseTimes;
        QElapsedTimer stopwatch;
        for(int i=0;i<30;++i){
            stopwatch.restart();
            const auto parsed=QJsonDocument::fromJson(payload).object();
            QCOMPARE(parsed.value("connections").toArray().size(),rows);
            parseTimes.append(stopwatch.nsecsElapsed()/1000);
        }
        std::sort(parseTimes.begin(),parseTimes.end());
        QTemporaryDir root;
        AppController controller(root.path(),true);
        MockHttp server;
        QVERIFY(listenIsolated(server));
        int responses=0;
        server.handler=[&](const QByteArray& request){
            if(request.startsWith("GET /connections ")){++responses;return HttpResponse{200,payload};}
            return HttpResponse{200};
        };
        controller.configureApiForTests(server.serverPort(),"fixture");
        auto& state=const_cast<AppState&>(controller.state());
        state.ready=true;
        state.busy=false;
        auto* metrics=const_cast<HomeMetrics*>(controller.homeMetrics());
        metrics->setContext(true,qApp->applicationPid(),1);
        int homeUpdates=0,connectionUpdates=0;
        qint64 homeReadyUs=0,connectionReadyUs=0,homeFirstUs=0,connectionFirstUs=0;
        connect(metrics,&HomeMetrics::changed,this,[&]{
            if(!metrics->snapshot().isEmpty()){homeReadyUs=stopwatch.nsecsElapsed()/1000;if(++homeUpdates==1)homeFirstUs=homeReadyUs;}
        });
        connect(&controller,&AppController::connectionsChanged,this,[&]{
            if(!controller.connections().isEmpty()){connectionReadyUs=stopwatch.nsecsElapsed()/1000;if(++connectionUpdates==1)connectionFirstUs=connectionReadyUs;}
        });
        QJsonArray stage;
        auto sample=[&](const char* name,int before){
            QTest::qWait(2200);
            const int requests=responses-before;
            stage.append(QJsonObject{{"stage",name},{"requests",requests},{"body_bytes",double(payload.size())*requests},
                {"home_updates",homeUpdates},{"connection_updates",connectionUpdates},
                {"home_first_update_us",double(homeFirstUs)},{"connection_first_update_us",double(connectionFirstUs)},
                {"home_last_update_us",double(homeReadyUs)},{"connection_last_update_us",double(connectionReadyUs)}});
            homeUpdates=connectionUpdates=0;
            homeReadyUs=connectionReadyUs=homeFirstUs=connectionFirstUs=0;
            stopwatch.restart();
            return requests;
        };
        stopwatch.start();
        controller.setHomeVisible(true);
        QVERIFY(sample("overview",0)>=1);
        controller.setHomeVisible(false);
        controller.setConnectionsVisible(true);
        QVERIFY(sample("connections",responses)>=1);
        QCOMPARE(controller.connections().size(),rows);
        controller.setConnectionsPaused(true);
        const auto frozen=controller.connections();
        QCOMPARE(sample("paused",responses),0);
        QCOMPARE(controller.connections(),frozen);
        controller.setConnectionsVisible(false);
        QCOMPARE(sample("hidden",responses),0);
        controller.setHomeVisible(true);
        controller.setConnectionsVisible(true);
        QVERIFY(sample("both_visible_comparison",responses)>=2);
        controller.setHomeVisible(false);
        controller.setConnectionsVisible(false);
        QFile out(qEnvironmentVariable("BANAPIG_COMPARE_SAMPLE_OUT"));
        QVERIFY(out.open(QIODevice::WriteOnly));
        out.write(QJsonDocument(QJsonObject{{"rows",rows},{"payload_bytes",payload.size()},
            {"parse_p50_us",double(parseTimes.at(14))},{"parse_p95_us",double(parseTimes.at(28))},{"stages",stage}}).toJson());
    }
    void nativeMemoryAndPageVisibility() {
#ifdef Q_OS_WIN
        const auto memory=processMemory(QCoreApplication::applicationPid()); QVERIFY(memory.ok); QVERIFY(memory.data.value("working_set").toDouble()>0); QVERIFY(!processMemory(0).ok);
#endif
        // K5/K6：流量指标与曲线移进「数据 › 流量」，首页不再有指标段与展开入口。
        // 采样仍然只在指标可见时进行，这条才是本用例的要点。
        QTemporaryDir root; AppController controller(root.path(),true); MainWindow window(&controller); window.resize(840,560); window.show(); QTest::qWait(50);
        auto* metrics=window.findChild<QWidget*>("overviewTrafficPanel"); QVERIFY(metrics); QVERIFY(!metrics->isVisible());
        QVERIFY(!window.findChild<QToolButton*>("homeDetailsDisclosure"));
        QVERIFY(!window.findChild<QWidget*>("homeOnboarding"));
        // 流量已并入总览：进入总览后流量面板可见且为空态；离开后隐藏。
        window.setPage(4); QCoreApplication::processEvents();
        window.navigate(Route{ViewIds::Overview, kNoCategory, HomeAnchor::Control});
        QCoreApplication::processEvents();
        QCOMPARE(window.currentRoute().view,int(ViewIds::Overview));
        QTRY_VERIFY(metrics->isVisible());
        QVERIFY(window.findChild<QWidget*>("trafficEmptyState"));
        QVERIFY(!window.findChild<QPushButton*>("trafficNextStep"));

        window.setPage(0); QCoreApplication::processEvents();
        QCOMPARE(window.currentRoute().view,int(ViewIds::Home));
        QVERIFY(!metrics->isVisible());
        window.hide(); QVERIFY(!window.isVisible());
    }
};
QTEST_MAIN(HomeMetricsTests)
#include "HomeMetricsTests.moc"