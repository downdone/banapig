// Explicit opt-in network acceptance. No input path means no network activity.
#include "ManualSubscriptionJourney.h"
#include "profile/SubscriptionDownloader.h"
#include "app/AppController.h"
#include "profile/ProfileStore.h"
#include "profile/WebDavClient.h"
#include "platform/GlobalHotkeys.h"
#include <QtTest>
#include <QTemporaryDir>
#include <QSignalSpy>
#include <QNetworkReply>
#include <QNetworkProxy>
#include <QTcpServer>
#include <QJsonDocument>
#include <QScopeGuard>
using namespace banapig;
namespace {
class JourneyDownloader final:public SubscriptionDownloader {
public:
    QJsonArray attempts;
    void download(const QUrl& url,std::function<void(Result,QByteArray)> done,const DownloadPolicy& policy,int port,qint64 maximum,bool inspect)override {
        SubscriptionDownloader::download(url,[this,done=std::move(done)](Result result,QByteArray bytes)mutable{
            attempts.append(QJsonObject{{"route",result.data.value("download_route")},{"ok",result.ok},{"bytes",bytes.size()},{"received",result.data.value("received_bytes")},{"transport",result.data.value("transport_error")},{"http",result.data.value("http_status")}});
            done(result,std::move(bytes));
        },policy,port,maximum,inspect);
    }
};
class JourneyPlatform final:public PlatformServices {
    std::shared_ptr<PlatformServices> real_=createPlatformServices();
public:
    int attemptedWrites=0;
    Result readProxy()override{return real_->readProxy();}
    Result writeProxy(const QJsonObject&)override{++attemptedWrites;return Result::fail("manual journey forbids OS mutation");}
    QJsonObject proxyTarget(int port)const override{return real_->proxyTarget(port);}
    bool proxyEnabled(const QJsonObject& value)const override{return real_->proxyEnabled(value);}
    Result autoStart(bool,const QString&)override{++attemptedWrites;return Result::fail("manual journey forbids autostart mutation");}
    Result readAutoStart(const QString& path)override{return real_->readAutoStart(path);}
    Result setUrlProtocol(bool,const QString&)override{++attemptedWrites;return Result::fail("manual journey forbids protocol mutation");}
    Result manageTunService(bool,const QString&)override{++attemptedWrites;return Result::fail("manual journey forbids service mutation");}
    Result repairTunService(const QString&)override{++attemptedWrites;return Result::fail("manual journey forbids service mutation");}
    Result seal(const QByteArray& plain,QByteArray& encrypted)override{return real_->seal(plain,encrypted);}
    Result open(const QByteArray& encrypted,QByteArray& plain)override{return real_->open(encrypted,plain);}
    Result secureDirectory(const QString& path)override{return real_->secureDirectory(path);}
    Result attachChild(qint64 pid)override{return real_->attachChild(pid);}
    Result ownsTcpPort(qint64 pid,int port)override{return real_->ownsTcpPort(pid,port);}
};
}
void runManualSubscriptionJourney() {
    const auto input=qEnvironmentVariable("BANAPIG_SUBSCRIPTION_INPUT");
    if(input.isEmpty())QSKIP("Explicit protected subscription input is required; default tests never use the network");
    QVERIFY(qEnvironmentVariable("BANAPIG_CONTROLLED_NETWORK_JOURNEY")=="1");
    QFile file(input);QVERIFY(file.open(QIODevice::ReadOnly));QVERIFY(file.size()>0&&file.size()<4096);
    const auto url=QUrl::fromEncoded(file.readAll().trimmed(),QUrl::StrictMode);file.close();
    QVERIFY(url.isValid()&&url.scheme()=="https"&&!url.host().isEmpty());
    QTemporaryDir root;QVERIFY(root.isValid());auto platform=std::make_shared<JourneyPlatform>();
    const auto before=platform->readProxy();QVERIFY(before.ok);
    ProfileStore store(root.path(),platform);QVERIFY(store.load().result.ok);
    QTcpServer reservation;QVERIFY(reservation.listen(QHostAddress::LocalHost,0));const int port=reservation.serverPort();reservation.close();
    Settings settings;settings.corePath=QString(BANAPIG_SOURCE_DIR)+"/cores/mihomo.exe";settings.mixedPort=port;
    settings.startCore=false;settings.desiredProxy=false;settings.restoreProxy=false;settings.tunEnabled=false;settings.autoStart=false;
    QVERIFY(store.save(settings,{}).ok);
    auto downloader=std::make_unique<JourneyDownloader>();auto* transport=downloader.get();
    AppController controller(root.path(),true,nullptr,platform,WebsiteTests::defaults(),{},{},{},std::move(downloader));controller.suppressAutomaticStartup();
    QSignalSpy exited(&controller,&AppController::exitReady);
    QJsonObject report{{"imported",false},{"activated",false},{"ready",false},{"http_responded",false},{"stopped",false}};
    QObject::connect(&controller,&AppController::operationClassified,&controller,[&](ErrorCategory,const QString& code){report["failure_code"]=code;});
    const auto cleanup=qScopeGuard([&]{
        report["downloads"]=transport->attempts;
        const auto error=controller.state().lastError;QJsonArray tags;
        for(const auto& tag:QStringList{"Geo","直连","系统代理","自定义代理","网络请求失败","TLS","超时","HTTP","证书","无响应","校验","Provider","订阅","规则","DNS","拒绝"})if(error.contains(tag,Qt::CaseInsensitive))tags.append(tag);report["error_tags"]=tags;
        if(!controller.state().exiting)controller.requestExit();
        QElapsedTimer clock;clock.start();while(exited.isEmpty()&&clock.elapsed()<15000)QTest::qWait(25);
        const auto after=platform->readProxy();report["host_proxy_unchanged"]=after.ok&&after.data==before.data;
        report["os_write_attempts"]=platform->attemptedWrites;report["exit_ready"]=!exited.isEmpty();
        report["core_stopped"]=controller.state().core==CoreState::Stopped;
        const auto path=qEnvironmentVariable("BANAPIG_JOURNEY_REPORT");if(!path.isEmpty()){QFile out(path);if(out.open(QIODevice::WriteOnly))out.write(QJsonDocument(report).toJson());}
        QVERIFY(after.ok);QVERIFY(after.data==before.data);QCOMPARE(platform->attemptedWrites,0);QVERIFY(!exited.isEmpty());QCOMPARE(controller.state().core,CoreState::Stopped);
    });
    QSignalSpy initialized(&controller,&AppController::initialized);controller.initialize(false);QTRY_COMPARE_WITH_TIMEOUT(initialized.size(),1,10000);
    QVERIFY(!controller.state().busy);QVERIFY(controller.profiles().isEmpty());
    DownloadPolicy policy;policy.route=qEnvironmentVariable("BANAPIG_JOURNEY_ROUTE","custom");policy.proxyHost="127.0.0.1";policy.proxyPort=7897;policy.timeoutSeconds=90;
    QSignalSpy finished(&controller,&AppController::operationFinished);
    controller.importUrl("Controlled acceptance",url,policy);QTRY_VERIFY_WITH_TIMEOUT(!controller.state().busy,240000);
    QVERIFY(!finished.isEmpty()&&finished.last().at(0).toBool());QCOMPARE(controller.profiles().size(),1);report["imported"]=true;
    const auto id=controller.profiles().first().id;QVERIFY(!controller.profiles().first().candidate.isEmpty());
    finished.clear();controller.activateProfile(id);QTRY_VERIFY_WITH_TIMEOUT(!controller.state().busy,45000);
    QVERIFY(!finished.isEmpty()&&finished.last().at(0).toBool());QCOMPARE(controller.settings().activeProfile,id);report["activated"]=true;
    if(!controller.state().ready){controller.startCore(false);QTRY_VERIFY_WITH_TIMEOUT(controller.state().ready,30000);}
    QCOMPARE(controller.state().core,CoreState::Running);QVERIFY(controller.coreProcessId()>0);report["ready"]=true;
    QNetworkAccessManager network;network.setProxy(QNetworkProxy(QNetworkProxy::HttpProxy,"127.0.0.1",port));
    QNetworkRequest request(QUrl("https://www.gstatic.com/generate_204"));request.setTransferTimeout(30000);
    auto* reply=network.get(request);QSignalSpy response(reply,&QNetworkReply::finished);QTRY_COMPARE_WITH_TIMEOUT(response.size(),1,35000);
    const auto status=reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();report["http_status"]=status;
    report["http_responded"]=status>=200&&status<400;reply->deleteLater();QVERIFY(status>=200&&status<400);
    controller.stopCore();QTRY_VERIFY_WITH_TIMEOUT(!controller.state().busy,15000);QCOMPARE(controller.state().core,CoreState::Stopped);report["stopped"]=true;
}
