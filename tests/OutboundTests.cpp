#include "common/Translation.h"
#include "domain/LocalizedText.h"
#include "ui/WidgetStyle.h"
#include "ui/UiTheme.h"
#include "ui/TaskWorkspace.h"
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
#include "common/AtomicFile.h"
#include "platform/GlobalHotkeys.h"
#include "platform/PlatformServices.h"
#include "profile/ProfileStore.h"
#include "profile/WebDavClient.h"
#include "profile/SubscriptionDownloader.h"
#include <QTcpServer>
#include <QTcpSocket>
#include <QMap>
#include <QDir>
using namespace banapig;
namespace {
// 本文件的最小平台替身：只回答"受控内核端口归属"，禁止真实写入系统代理/自启。
class OutboundPlatform final : public PlatformServices {
public:
    int writes=0;
    Result readProxy() override { return {true,{},{{"flags",1},{"server",""},{"bypass",""},{"pac",""}}}; }
    Result writeProxy(const QJsonObject&) override { ++writes; return Result::fail("proxy write prohibited"); }
    QJsonObject proxyTarget(int) const override { return {}; }
    bool proxyEnabled(const QJsonObject&) const override { return false; }
    Result autoStart(bool,const QString&) override { ++writes; return Result::fail("run write prohibited"); }
    Result readAutoStart(const QString&) override { return {true,{},{{"enabled",false}}}; }
    Result seal(const QByteArray& in,QByteArray& out) override { out="sealed:"+in.toBase64(); return {}; }
    Result open(const QByteArray& in,QByteArray& out) override { if (!in.startsWith("sealed:")) return Result::fail("bad index"); out=QByteArray::fromBase64(in.mid(7)); return {}; }
    Result secureDirectory(const QString& path) override { return QDir().mkpath(path)?Result{}:Result::fail("mkdir"); }
    Result attachChild(qint64) override { return {}; }
    Result ownsTcpPort(qint64,int) override { return {true,{},{{"owned",true}}}; }
};
// 受控内核混合端口的替身：接受 CONNECT 后立刻断开，使每项服务检测都以"无响应"失败落地。
// 单项重测的判据因此不依赖公网，也不依赖 TLS。
class TunnelRefuser final : public QTcpServer {
public:
    QMap<QString,int> connects;
    explicit TunnelRefuser() {
        connect(this,&QTcpServer::newConnection,this,[this] {
            while (hasPendingConnections()) {
                auto* socket=nextPendingConnection();
                connect(socket,&QTcpSocket::disconnected,socket,&QObject::deleteLater);
                connect(socket,&QTcpSocket::readyRead,this,[this,socket] {
                    const auto request=socket->readAll();
                    if (!request.startsWith("CONNECT ")) return;
                    const auto host=QString::fromLatin1(request.mid(8)).section(':',0,0); ++connects[host];
                    socket->write("HTTP/1.1 200 Connection established\r\n\r\n");
                    socket->disconnectFromHost();
                });
            }
        });
    }
    int total() const { int sum=0; for (auto value:connects) sum+=value; return sum; }
};
} // namespace
class OutboundTests final : public QObject {
    Q_OBJECT
    const QByteArray payload="{\"ip\":\"8.8.8.8\",\"country\":\"Fixture country\",\"country_code\":\"US\",\"region\":\"Fixture region\",\"asn\":15169,\"asn_organization\":\"Fixture ASN\"}";
private slots:
    void initTestCase(){QVERIFY(Translation::instance().setLanguage("zh_CN"));WidgetStyle::install();UiTheme::install();}
    void diagnosticSourcesSurviveLocaleAndCancellation() {
        const auto restore=qScopeGuard([]{Translation::instance().setLanguage("zh_CN");});
        LocalizedText evidence;const auto facts=analyzeService("chatgpt",200,"{\"cookie_policy\":{}}",{},&evidence);
        QCOMPARE(facts.value("state").toString(),QString("supported"));QVERIFY(evidence.render().contains(QString::fromUtf8("启发式")));
        OutboundDiagnostics diagnostics;auto token=diagnostics.prepare({{"route","direct"}});
        diagnostics.fail(token,localized("Outbound","Exit response is empty or exceeds 64 KiB"));const auto snapshot=diagnostics.result();QSignalSpy changes(&diagnostics,&OutboundDiagnostics::changed);
        QVERIFY(Translation::instance().setLanguage("en"));QVERIFY(evidence.render().contains("heuristic only"));QVERIFY(diagnostics.errorMessage().render().startsWith("Exit response"));QCOMPARE(diagnostics.result(),snapshot);QCOMPARE(changes.count(),0);
        diagnostics.cancel();QVERIFY(diagnostics.errorMessage().render().isEmpty());diagnostics.fail(token,localized("Outbound","Invalid service target"));QVERIFY(diagnostics.result().isEmpty());
        token=diagnostics.prepare({{"route","direct"}});diagnostics.fail(token,localized("ProfileChanges","Running: %1 · %2").arg(QString(600,'x')).arg("secret-tail"));
        QCOMPARE(diagnostics.errorMessage().render().size(),512);const auto cut=diagnostics.errorMessage().render();QVERIFY(Translation::instance().setLanguage("zh_CN"));QCOMPARE(diagnostics.errorMessage().render(),cut);QVERIFY(!cut.contains("secret-tail"));
    }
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
        const auto output=qEnvironmentVariable("BANAPIG_UI_SCREENSHOTS");
        // 离开/隐藏窗口后快照清空；诊断结果不落盘。

        window.setPage(6);banapig::test::requireChild<QPushButton>(&window,"settingsDiagnosticsRow")->click(); parent=window.findChild<OutboundDialog*>("outboundDialog"); QVERIFY(parent); parent->findChild<QTabWidget*>("outboundTabs")->setCurrentIndex(1); result={{"kind","services"},{"route","direct"},{"services",QJsonArray{QJsonObject{{"id","youtube"},{"name","YouTube"},{"state","unknown"},{"evidence","HTTP 403; no region evidence"},{"http_status",403},{"target","https://example.test/feature"},{"destination_ip","192.0.2.1"},{"measured_utc","2026-10-17T01:02:03.000Z"}}}}}; diagnostics->changed(); auto* table=parent->findChild<QTableWidget*>("serviceDiagnosticsTable"); QCOMPARE(table->rowCount(),1); table->selectRow(0); auto* show=parent->findChild<QPushButton*>("viewServiceEvidence"); QVERIFY(show->isEnabled()); show->click(); QPointer<QDialog> evidence=window.findChild<QDialog*>("serviceEvidenceSnapshot"); QVERIFY(evidence); QVERIFY(!evidence->isWindow()); auto* text=evidence->findChild<QPlainTextEdit*>("serviceEvidenceText"); QVERIFY(text->isReadOnly()); QVERIFY(text->toPlainText().contains("HTTP 状态：403")); QVERIFY(text->toPlainText().contains("结果：未知")); QVERIFY(text->toPlainText().contains("https://example.test/feature")); QVERIFY(text->toPlainText().contains("192.0.2.1")); QVERIFY(text->toPlainText().contains("核心返回链：未知")); QCOMPARE(text->horizontalScrollBarPolicy(),Qt::ScrollBarAlwaysOff); QCOMPARE(text->wordWrapMode(),QTextOption::WrapAnywhere); const auto frozen=text->toPlainText();
        const auto restoreLanguage=qScopeGuard([]{Translation::instance().setLanguage("zh_CN");});const auto model=table->model();const auto cell=table->item(0,0);const auto document=text->document();
        QSignalSpy resets(model,&QAbstractItemModel::modelReset),operations(&c,&AppController::operationFinished),diagnosticChanges(diagnostics,&OutboundDiagnostics::changed);
        const auto original=result;QVERIFY(Translation::instance().setLanguage("en"));QTRY_VERIFY(text->toPlainText().contains("HTTP status: 403"));
        QTRY_COMPARE(table->horizontalHeaderItem(0)->text(),QString("Service"));QTRY_COMPARE(window.findChild<TaskWorkspace*>("taskWorkspace")->findChild<QLabel*>("taskTitle")->text(),QString("Settings"));QCOMPARE(table->item(0,0),cell);QCOMPARE(table->currentRow(),0);QCOMPARE(table->model(),model);QCOMPARE(text->document(),document);QCOMPARE(diagnostics->result(),original);QCOMPARE(resets.count(),0);QCOMPARE(operations.count(),0);QCOMPARE(diagnosticChanges.count(),0);
        if(!output.isEmpty()){QDir().mkpath(output);QVERIFY(window.grab().save(output+"/service-evidence-en.png"));}
        QVERIFY(Translation::instance().setLanguage("zh_CN"));QTRY_COMPARE(text->toPlainText(),frozen);QCOMPARE(diagnosticChanges.count(),0);
        auto changed=result.value("services").toArray()[0].toObject(); changed["http_status"]=204; result["services"]=QJsonArray{changed}; diagnostics->changed(); QCOMPARE(text->toPlainText(),frozen); if (!output.isEmpty()) QVERIFY(evidence->grab().save(output+"/service-evidence.png")); diagnostics->cancel(); QTRY_VERIFY(evidence.isNull()); parent->close(); QTRY_VERIFY(parent.isNull());
        QByteArray persisted; if (QFile::exists(root.path()+"/state.dat")) { QVERIFY(readFile(root.path()+"/state.dat",persisted).ok); QVERIFY(!persisted.contains("8.8.8.8")); QVERIFY(!persisted.contains("Fixture country")); } QVERIFY(!diagnostics->busy());
    }
    void serviceSourceIsBoundToItsCompletedRun() {
        const auto restore=qScopeGuard([]{Translation::instance().setLanguage("zh_CN");});
        MockHttp server;QVERIFY(listenIsolated(server));server.handler=[](const QByteArray&){return HttpResponse{200,"{\"cookie_policy\":{},\"country\":\"US\"}"};};
        OutboundDiagnostics diagnostics(nullptr,true,QUrl("https://example.invalid/"),{{"chatgpt",QUrl("http://127.0.0.1:"+QString::number(server.serverPort())+"/compliance")}});
        const auto token=diagnostics.prepare({{"route","direct"}});diagnostics.runServices(token,0,"chatgpt");QTRY_VERIFY(!diagnostics.busy());QCOMPARE(server.requests.size(),1);
        const auto snapshot=diagnostics.result();QCOMPARE(snapshot.value("services").toArray().first().toObject().value("state").toString(),QString("supported"));
        QVERIFY(diagnostics.serviceEvidence("chatgpt").render().contains(QString::fromUtf8("启发式")));QSignalSpy changes(&diagnostics,&OutboundDiagnostics::changed);
        QVERIFY(Translation::instance().setLanguage("en"));QVERIFY(diagnostics.serviceEvidence("chatgpt").render().contains("cookie_policy"));QVERIFY(diagnostics.serviceEvidence("chatgpt").render().contains("heuristic only"));QCOMPARE(diagnostics.result(),snapshot);QCOMPARE(changes.count(),0);QCOMPARE(server.requests.size(),1);
        diagnostics.cancel();QVERIFY(diagnostics.serviceEvidence("chatgpt").render().isEmpty());QVERIFY(diagnostics.result().isEmpty());
    }
    void schemaUnknownAndPublicIp() {
        const auto result=OutboundDiagnostics::parseIp(payload); QVERIFY(result.ok); QCOMPARE(result.data.value("asn").toString(),QString("AS15169")); for (const auto& bytes:QList<QByteArray>{"{}","[]","broken","{\"ip\":\"127.0.0.1\"}",QByteArray(65537,'x')}) QVERIFY(!OutboundDiagnostics::parseIp(bytes).ok);
        auto object=QJsonDocument::fromJson(payload).object(); object["asn"]=-1; object["ip"]="2001:4860:4860::8888"; const auto partial=OutboundDiagnostics::parseIp(QJsonDocument(object).toJson()); QVERIFY(partial.ok); QVERIFY(!partial.data.contains("asn")); object["country"]=QString(1000,'x'); QVERIFY(OutboundDiagnostics::parseIp(QJsonDocument(object).toJson()).data["country"].toString().size()<=128);
    }
    void directProxyCancellationAndNoFallback() {
        MockHttp target,proxy; QVERIFY(listenIsolated(target)); QVERIFY(listenIsolated(proxy)); int delay=0; target.handler=[&](const QByteArray&) { return HttpResponse{200,payload,delay}; }; proxy.handler=[&](const QByteArray& request) { if (request.startsWith("CONNECT ")) { HttpResponse response; response.tunnel=true; return response; } return HttpResponse{200,payload}; }; OutboundDiagnostics diagnostics(nullptr,true,QUrl("http://127.0.0.1:"+QString::number(target.serverPort())+"/geoip"));
        auto token=diagnostics.prepare({{"route","direct"}}); diagnostics.runIp(token,0); QTRY_VERIFY(!diagnostics.busy()); QCOMPARE(diagnostics.result().value("ip").toString(),QString("8.8.8.8")); QCOMPARE(diagnostics.result().value("destination_ip").toString(),QString("127.0.0.1")); QCOMPARE(target.requests.size(),1); QCOMPARE(proxy.requests.size(),0); QVERIFY(QDateTime::fromString(diagnostics.result().value("measured_utc").toString(),Qt::ISODateWithMs).isValid());
        token=diagnostics.prepare({{"route","core"},{"mode","rule"},{"mixed_port",proxy.serverPort()},{"chain","未观测"}}); diagnostics.runIp(token,proxy.serverPort()); QTRY_VERIFY(!diagnostics.busy()); QCOMPARE(proxy.requests.size(),1); QCOMPARE(target.requests.size(),1); QVERIFY(proxy.requests[0].startsWith("GET http://127.0.0.1:"+QByteArray::number(target.serverPort())+"/geoip ")); QVERIFY(proxy.requests[0].contains("User-Agent: Banapig/")); QCOMPARE(diagnostics.result().value("chain").toString(),QString("未观测"));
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
        QVERIFY(nextStep);QTRY_VERIFY(nextStep->isVisible());
        QCOMPARE(nextStep->text(),QString("导入配置"));
        QVERIFY(!window.findChild<QPushButton*>("websiteDiagnostics"));
        window.setPage(6);
        auto* diagnostics=window.findChild<QPushButton*>("settingsDiagnosticsRow");QVERIFY(diagnostics);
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
    // P3-B 遗留：真实单项重测走生产路径（对话框按钮 → AppController 命令 → 真实
    // OutboundDiagnostics，只把"受控内核混合端口"换成本地夹具），不再用 const_cast 直写结果。
    // 断言：其余行保留、失败保行、一轮结束后 retesting_ 复位——复位后控制器侧发起的下一轮
    // 服务检测必须替换旧行，而不是把上一轮的行并进新结果。
    void realServiceRetestKeepsRowsAndResetsRetestMode() {
        TunnelRefuser core; QVERIFY(core.listen(QHostAddress::LocalHost,0));
        const int corePort=core.serverPort(); QVERIFY(corePort>=1024);
        auto platform=std::make_shared<OutboundPlatform>();
        QTemporaryDir root;
        {
            ProfileStore store(root.path(),platform); QVERIFY(store.load().result.ok);
            Settings settings; settings.startCore=false; settings.mixedPort=corePort;
            QVERIFY(store.save(settings,{}).ok);
        }
        AppController controller(root.path(),true,nullptr,platform);
        QSignalSpy initialized(&controller,&AppController::initialized);
        controller.initialize(); QTRY_COMPARE(initialized.size(),1);
        // 只读替身不启动内核：内核就绪状态由夹具声明，端口归属由平台替身确认。
        const_cast<AppState&>(controller.state()).ready=true;
        OutboundDialog dialog(&controller); dialog.resize(700,470); dialog.show();
        emit controller.stateChanged();
        auto* tabs=dialog.findChild<QTabWidget*>("outboundTabs"); QVERIFY(tabs); tabs->setCurrentIndex(1);
        auto* table=dialog.findChild<QTableWidget*>("serviceDiagnosticsTable"); QVERIFY(table);
        auto* start=dialog.findChild<QPushButton*>("startIpProbe"); QVERIFY(start);
        auto* route=dialog.findChild<QComboBox*>("outboundRoute"); QVERIFY(route);
        QCOMPARE(route->currentData().toString(),QString("core"));
        QPushButton* retest=nullptr;
        for (auto* button:tabs->widget(1)->findChildren<QPushButton*>()) if (button->text().contains(QStringLiteral("重测"))) retest=button;
        QVERIFY2(retest,"缺少单项重测入口");
        QVERIFY(start->isEnabled());
        // 第一轮：真实整轮检测。夹具拒绝隧道，5 项都以失败行落地（失败保行同时被钉住）。
        start->click();
        QTRY_VERIFY_WITH_TIMEOUT(table->rowCount()==5,15000);
        QTRY_VERIFY_WITH_TIMEOUT(core.connects.size()==5,15000);
        QCOMPARE(controller.outboundDiagnostics()->result().value("kind").toString(),QString("services"));
        for (int row=0;row<5;++row) QCOMPARE(table->item(row,1)->text(),QString("未知"));
        // 单项重测：只重测所选行，其它行逐字保留。
        QCOMPARE(table->item(2,0)->text(),QString("Netflix"));
        const auto keptEvidence=table->item(1,3)->text();
        const auto keptTooltip=table->item(1,0)->toolTip();
        const auto retestedBefore=table->item(2,0)->toolTip();
        const auto countsBefore=core.connects;
        table->selectRow(2); QCoreApplication::processEvents();
        QVERIFY2(retest->isEnabled(),"重测入口应在选中且就绪时可用");
        retest->click();
        QTRY_VERIFY_WITH_TIMEOUT(core.connects.value("www.netflix.com")>=countsBefore.value("www.netflix.com")+1,15000);
        QTRY_VERIFY(!controller.outboundDiagnostics()->busy());
        QCoreApplication::processEvents();
        QCOMPARE(table->rowCount(),5);                                   // 其它行保留
        QCOMPARE(table->item(1,3)->text(),keptEvidence);
        QCOMPARE(table->item(1,0)->toolTip(),keptTooltip);
        QVERIFY2(table->item(2,0)->toolTip()!=retestedBefore,"本轮结果必须覆盖所选行");
        for (auto it=countsBefore.cbegin();it!=countsBefore.cend();++it)
            if (it.key()!=QString("www.netflix.com")) QCOMPARE(core.connects.value(it.key()),it.value());
        // 复位：一轮结束即归位；控制器侧发起的下一轮替换旧行而不并入上一轮。
        controller.startServiceProbe(true,"netflix");
        QTRY_VERIFY_WITH_TIMEOUT(!controller.outboundDiagnostics()->busy(),15000);
        QTRY_COMPARE(table->rowCount(),1);
        QCOMPARE(table->item(0,0)->data(Qt::UserRole).toString(),QString("netflix"));
    }
};
QTEST_MAIN(OutboundTests)
#include "OutboundTests.moc"