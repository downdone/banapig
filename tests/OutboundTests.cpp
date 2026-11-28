#include "UiTestHelpers.h"
#include "app/AppController.h"
#include "domain/Validation.h"
#include "app/OutboundDiagnostics.h"
#include "ui/OutboundDialog.h"
#include "ui/MainWindow.h"
#include "MockHttp.h"
#include <QtTest>
#include <QToolButton>
#include <QTemporaryDir>
#include <QPushButton>
#include <QComboBox>
#include <QJsonDocument>
#include <QTabWidget>
#include <QTableWidget>
#include <QLabel>
#include <QLayout>
#include <QPlainTextEdit>
#include <QScrollArea>
#include <QScrollBar>
#include "ui/HomeMetricsView.h"
#include "storage/Storage.h"
#include "platform/GlobalHotkeys.h"
#include "profile/WebDavClient.h"
#include "profile/SubscriptionDownloader.h"
using namespace mlash;
class OutboundTests final : public QObject {
    Q_OBJECT
    const QByteArray payload="{\"ip\":\"8.8.8.8\",\"country\":\"Fixture country\",\"country_code\":\"US\",\"region\":\"Fixture region\",\"asn\":15169,\"asn_organization\":\"Fixture ASN\"}";
private slots:
    void homeSummaryRetainsOnlyVisibleSnapshotAndServiceEvidenceIsExplicit() {
        // Isolated presentation fixture; real core readiness and first-screen geometry are covered by UiTests.
        // 出口摘要随数据页退役；快照/隐私语义改由测试页的诊断对话框验证。
        QTemporaryDir root; AppController c(root.path(),true); QSignalSpy init(&c,&AppController::initialized);
        c.initialize(); QTRY_COMPARE(init.size(),1);
        MainWindow window(&c); window.resize(840,560); window.show(); QTest::qWait(50);
        window.setPage(7); QCoreApplication::processEvents();
        auto* diagnostics=const_cast<OutboundDiagnostics*>(c.outboundDiagnostics());
        QVERIFY(diagnostics->result().isEmpty());
        auto& result=const_cast<QJsonObject&>(diagnostics->result()); result={{"ip","8.8.8.8"},{"country","Fixture country"},{"region","Fixture region"},{"asn","AS15169"},{"route","direct"},{"measured_utc","2026-10-17T01:02:03.000Z"}};
        diagnostics->changed();
        QPointer<OutboundDialog> parent;
        const auto output=qEnvironmentVariable("MLASH_UI_SCREENSHOTS");
        // 离开/隐藏窗口后快照清空；诊断结果不落盘。

        mlash::test::requireChild<QPushButton>(&window,"websiteDiagnostics")->click(); parent=window.findChild<OutboundDialog*>("outboundDialog"); QVERIFY(parent); parent->findChild<QTabWidget*>("outboundTabs")->setCurrentIndex(1); result={{"kind","services"},{"route","direct"},{"services",QJsonArray{QJsonObject{{"id","youtube"},{"name","YouTube"},{"state","unknown"},{"evidence","HTTP 403; no region evidence"},{"http_status",403},{"target","https://example.test/feature"},{"destination_ip","192.0.2.1"},{"measured_utc","2026-10-17T01:02:03.000Z"}}}}}; diagnostics->changed(); auto* table=parent->findChild<QTableWidget*>("serviceDiagnosticsTable"); QCOMPARE(table->rowCount(),1); table->selectRow(0); auto* show=parent->findChild<QPushButton*>("viewServiceEvidence"); QVERIFY(show->isEnabled()); show->click(); QPointer<QDialog> evidence=window.findChild<QDialog*>("serviceEvidenceSnapshot"); QVERIFY(evidence); QVERIFY(!evidence->isWindow()); auto* text=evidence->findChild<QPlainTextEdit*>("serviceEvidenceText"); QVERIFY(text->isReadOnly()); QVERIFY(text->toPlainText().contains("HTTP 状态：403")); QVERIFY(text->toPlainText().contains("结果：未知")); QVERIFY(text->toPlainText().contains("https://example.test/feature")); QVERIFY(text->toPlainText().contains("192.0.2.1")); QVERIFY(text->toPlainText().contains("核心返回链：未知")); QCOMPARE(text->horizontalScrollBarPolicy(),Qt::ScrollBarAlwaysOff); QCOMPARE(text->wordWrapMode(),QTextOption::WrapAnywhere); const auto frozen=text->toPlainText(); auto changed=result.value("services").toArray()[0].toObject(); changed["http_status"]=204; result["services"]=QJsonArray{changed}; diagnostics->changed(); QCOMPARE(text->toPlainText(),frozen); if (!output.isEmpty()) QVERIFY(evidence->grab().save(output+"/service-evidence.png")); diagnostics->cancel(); QTRY_VERIFY(evidence.isNull()); parent->close(); QTRY_VERIFY(parent.isNull());
        QByteArray persisted; if (QFile::exists(root.path()+"/state.dat")) { QVERIFY(readFile(root.path()+"/state.dat",persisted).ok); QVERIFY(!persisted.contains("8.8.8.8")); QVERIFY(!persisted.contains("Fixture country")); } QVERIFY(!diagnostics->busy());
    }
    void schemaUnknownAndPublicIp() {
        const auto result=OutboundDiagnostics::parseIp(payload); QVERIFY(result.ok); QCOMPARE(result.data.value("asn").toString(),QString("AS15169")); for (const auto& bytes:QList<QByteArray>{"{}","[]","broken","{\"ip\":\"127.0.0.1\"}",QByteArray(65537,'x')}) QVERIFY(!OutboundDiagnostics::parseIp(bytes).ok);
        auto object=QJsonDocument::fromJson(payload).object(); object["asn"]=-1; object["ip"]="2001:4860:4860::8888"; const auto partial=OutboundDiagnostics::parseIp(QJsonDocument(object).toJson()); QVERIFY(partial.ok); QVERIFY(!partial.data.contains("asn")); object["country"]=QString(1000,'x'); QVERIFY(OutboundDiagnostics::parseIp(QJsonDocument(object).toJson()).data["country"].toString().size()<=128);
    }
    void directProxyCancellationAndNoFallback() {
        MockHttp target,proxy; QVERIFY(listenIsolated(target)); QVERIFY(listenIsolated(proxy)); int delay=0; target.handler=[&](const QByteArray&) { return HttpResponse{200,payload,delay}; }; proxy.handler=[&](const QByteArray& request) { if (request.startsWith("CONNECT ")) { HttpResponse response; response.tunnel=true; return response; } return HttpResponse{200,payload}; }; OutboundDiagnostics diagnostics(nullptr,true,QUrl("http://127.0.0.1:"+QString::number(target.serverPort())+"/geoip"));
        auto token=diagnostics.prepare({{"route","direct"}}); diagnostics.runIp(token,0); QTRY_VERIFY(!diagnostics.busy()); QCOMPARE(diagnostics.result().value("ip").toString(),QString("8.8.8.8")); QCOMPARE(diagnostics.result().value("destination_ip").toString(),QString("127.0.0.1")); QCOMPARE(target.requests.size(),1); QCOMPARE(proxy.requests.size(),0); QVERIFY(QDateTime::fromString(diagnostics.result().value("measured_utc").toString(),Qt::ISODateWithMs).isValid());
        token=diagnostics.prepare({{"route","core"},{"mode","rule"},{"mixed_port",proxy.serverPort()},{"chain","未观测"}}); diagnostics.runIp(token,proxy.serverPort()); QTRY_VERIFY(!diagnostics.busy()); QCOMPARE(proxy.requests.size(),1); QCOMPARE(target.requests.size(),1); QVERIFY(proxy.requests[0].startsWith("GET http://127.0.0.1:"+QByteArray::number(target.serverPort())+"/geoip ")); QVERIFY(proxy.requests[0].contains("User-Agent: Mlash/")); QCOMPARE(diagnostics.result().value("chain").toString(),QString("未观测"));
        const auto port=proxy.serverPort(); proxy.close(); token=diagnostics.prepare({{"route","core"}}); diagnostics.runIp(token,port); QTRY_VERIFY_WITH_TIMEOUT(!diagnostics.busy(),18000); QVERIFY(diagnostics.result().contains("error")); QCOMPARE(target.requests.size(),1);
        delay=200; token=diagnostics.prepare({{"route","direct"}}); diagnostics.runIp(token,0); QTRY_COMPARE(target.requests.size(),2); diagnostics.cancel(); QTest::qWait(300); QVERIFY(diagnostics.result().isEmpty()); QVERIFY(!diagnostics.busy()); diagnostics.fail(token,"late"); QVERIFY(diagnostics.result().isEmpty()); token=diagnostics.prepare({{"route","direct"}}); diagnostics.runIp(token,0); QTRY_VERIFY(!diagnostics.busy()); QVERIFY(diagnostics.result().contains("ip"));
    }
    void uiExplicitPathAndHideCleanup() {
        QTemporaryDir root;
        AppController controller(root.path(),true);
        MainWindow window(&controller);
        window.show();
        window.setPage(7);
        auto* nextStep=window.findChild<QPushButton*>("websiteNextStep");
        auto* diagnostics=window.findChild<QPushButton*>("websiteDiagnostics");
        QVERIFY(nextStep&&diagnostics);
        QTRY_VERIFY(nextStep->isVisible()&&diagnostics->isVisible());
        QCOMPARE(nextStep->text(),QString("导入配置"));

        diagnostics->click();
        QTRY_VERIFY(window.findChild<OutboundDialog*>("outboundDialog"));
        auto* dialog=window.findChild<OutboundDialog*>("outboundDialog");
        auto* start=dialog->findChild<QPushButton*>("startIpProbe");
        auto* routes=dialog->findChild<QComboBox*>("outboundRoute");
        QVERIFY(start&&routes);
        QCOMPARE(routes->currentData().toString(),QString("core"));
        QVERIFY(!start->isEnabled());
        QVERIFY(routes->findData("direct")>=0);
        QVERIFY(controller.outboundDiagnostics()->result().isEmpty());

        dialog->findChild<QTabWidget*>("outboundTabs")->setCurrentIndex(1);
        QCOMPARE(start->text(),QString("检测全部服务"));
        window.hide();
        QTRY_VERIFY(!window.findChild<OutboundDialog*>("outboundDialog"));
        QVERIFY(!controller.outboundDiagnostics()->busy());
    }
// P3-B：单项重测不再清空整张服务表——prepare() 清空诊断结果时，对话框保留其它已完成行，
    // 只把本轮返回的那一项覆盖进去；重测失败也只给提示，不抹掉其它行。
    void singleServiceRetestKeepsOtherRows() {
        QTemporaryDir root;
        AppController controller(root.path(),true);
        QSignalSpy initialized(&controller,&AppController::initialized);
        controller.initialize(); QTRY_COMPARE(initialized.size(),1);
        OutboundDialog dialog(&controller);
        dialog.resize(700,470); dialog.show();
        auto* diagnostics=const_cast<OutboundDiagnostics*>(controller.outboundDiagnostics());
        auto& result=const_cast<QJsonObject&>(diagnostics->result());
        const auto serviceRow=[](const QString& id,const QString& name,int status,const QString& evidence) {
            return QJsonObject{{"id",id},{"name",name},{"state",status==403?"restricted":"supported"},
                               {"http_status",status},{"target","https://example.test/"+id},{"evidence",evidence},
                               {"destination_ip","192.0.2.1"},{"measured_utc","2026-10-17T01:02:03.000Z"}};
        };
        result={{"kind","services"},{"route","direct"},{"services",QJsonArray{
            serviceRow("youtube","YouTube",403,"最初依据"),serviceRow("netflix","Netflix",200,"最初依据"),
            serviceRow("chatgpt","ChatGPT",200,"最初依据")}}};
        diagnostics->changed();
        auto* tabs=dialog.findChild<QTabWidget*>("outboundTabs"); QVERIFY(tabs); tabs->setCurrentIndex(1);
        auto* table=dialog.findChild<QTableWidget*>("serviceDiagnosticsTable"); QVERIFY(table);
        QCOMPARE(table->rowCount(),3);
        const auto beforeEvidence=table->item(1,3)->text();
        QCOMPARE(table->item(2,3)->text(),beforeEvidence);
        // 重测入口就在服务页：先走 direct 路径（不需要内核就绪）。
        auto* route=dialog.findChild<QComboBox*>("outboundRoute"); QVERIFY(route);
        route->setCurrentIndex(route->findData("direct"));
        auto* servicePage=tabs->widget(1); QVERIFY(servicePage);
        QPushButton* retest=nullptr;
        for (auto* button:servicePage->findChildren<QPushButton*>()) if (button->text().contains(QStringLiteral("重测"))) retest=button;
        QVERIFY2(retest,"缺少单项重测入口");
        table->selectRow(0); QCoreApplication::processEvents();
        QVERIFY(retest->isEnabled());
        retest->click();
        // prepare() 已清空诊断结果；这里模拟本轮唯一一行结果落地。
        result={{"kind","services"},{"route","direct"},{"services",QJsonArray{serviceRow("youtube","YouTube",200,"重测后依据")}}};
        diagnostics->changed();
        QCOMPARE(table->rowCount(),3);
        QCOMPARE(table->item(0,3)->text(),QString("重测后依据"));
        QCOMPARE(table->item(0,1)->text(),QString("疑似支持"));
        QCOMPARE(table->item(1,3)->text(),beforeEvidence);
        QCOMPARE(table->item(2,3)->text(),beforeEvidence);
        // 重测失败保留其它行，页面给出明确提示。
        diagnostics->cancel();
        QCOMPARE(table->rowCount(),3);
        result={{"kind","services"},{"route","direct"},{"error","网络不可达"}};
        diagnostics->changed();
        QCOMPARE(table->rowCount(),3);
        auto* serviceHint=servicePage->findChild<QLabel*>(); QVERIFY(serviceHint);
        QVERIFY2(serviceHint->text().contains(QStringLiteral("网络不可达")),qUtf8Printable(serviceHint->text()));
        // 换成出口 IP 结果后不再残留服务行。
        result={{"route","direct"},{"kind","ip"},{"ip","8.8.8.8"}};
        diagnostics->changed();
        QCOMPARE(table->rowCount(),0);
    }
};
QTEST_MAIN(OutboundTests)
#include "OutboundTests.moc"