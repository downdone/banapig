#include <QtTest>
#include "profile/GeoDependencies.h"
#include "app/PreparedGeo.h"
#include "profile/SubscriptionDownloader.h"
#include <QJsonDocument>
#include "common/AtomicFile.h"
#include <QTemporaryDir>
#include <QProcess>
#include <QTimer>
#include <QNetworkReply>
using namespace banapig;
class GeoDependencyTests final : public QObject {
    Q_OBJECT
    static QByteArray geoSite() {return QByteArray::fromHex("0a160a02434e12100803120c6578616d706c652e74657374");}
    static QString config(const QString& work,const QByteArray& yaml) {const auto path=work+"/config.yaml";if(!writeAtomic(path,yaml).ok)return {};return path;}
private slots:
    void manualPublicGeoTransport() {
        if(qEnvironmentVariable("BANAPIG_GEO_TRANSPORT")!="1")QSKIP("Explicit public Geo network probe only");
        SubscriptionDownloader downloader;DownloadPolicy policy;policy.route=qEnvironmentVariable("BANAPIG_GEO_ROUTE","auto");policy.proxyHost="127.0.0.1";policy.proxyPort=7897;policy.timeoutSeconds=20;
        bool done=false;Result result;QByteArray bytes;
        downloader.download(QUrl("https://github.com/MetaCubeX/meta-rules-dat/releases/download/latest/geosite.dat"),[&](Result value,QByteArray body){result=value;bytes=body;done=true;},policy,0,128*1024*1024);
        QTRY_VERIFY_WITH_TIMEOUT(done,25000);
        qInfo().noquote()<<QJsonDocument(QJsonObject{{"ok",result.ok},{"bytes",bytes.size()},{"received",result.data.value("received_bytes")},{"route",result.data.value("download_route")},{"transport",result.data.value("transport_error")},{"http",result.data.value("http_status")}}).toJson(QJsonDocument::Compact);
        QVERIFY(result.ok);QVERIFY(bytes.size()>0);
    }
    void planUsesRulesDnsProvidersAndCustomSources() {
        QTemporaryDir dir;const auto path=config(dir.path(),"geodata-mode: true\ngeox-url: {geosite: 'https://example.test/site', geoip: 'https://example.test/ip'}\nrules: ['AND,((GEOSITE,CN),(NETWORK,TCP)),DIRECT']\ndns: {fallback: [1.1.1.1]}\n");
        auto plan=planGeoDependencies(path,dir.path());QVERIFY2(plan.result.ok,qUtf8Printable(plan.result.error));QCOMPARE(plan.missing.size(),2);QCOMPARE(plan.missing.first().url,QUrl("https://example.test/site"));QCOMPARE(plan.missing.last().name,QString("geoip.dat"));
        QVERIFY(writeGeoDependency(dir.path(),"geosite.dat",geoSite()).ok);plan=planGeoDependencies(path,dir.path());QCOMPARE(plan.missing.size(),1);QCOMPARE(plan.missing.first().name,QString("geoip.dat"));
        QVERIFY(!writeGeoDependency(dir.path(),"geosite.dat","replace").ok);QByteArray bytes;QVERIFY(readFile(dir.path()+"/geosite.dat",bytes).ok);QCOMPARE(bytes,geoSite());QVERIFY(!writeGeoDependency(dir.path(),"../escape","x").ok);
        QVERIFY(writeAtomic(dir.path()+"/rules.yaml","payload: ['IP-ASN,13335,DIRECT']\n").ok);
        config(dir.path(),"rule-providers: {P: {behavior: classical, path: rules.yaml}}\nrules: ['MATCH,DIRECT']\n");plan=planGeoDependencies(path,dir.path());QVERIFY(plan.result.ok);QCOMPARE(plan.missing.size(),1);QCOMPARE(plan.missing.first().name,QString("asn.mmdb"));
        config(dir.path(),"rules: ['GEOIP,private,DIRECT']\n");plan=planGeoDependencies(path,dir.path());QVERIFY(plan.result.ok);QVERIFY(plan.missing.isEmpty());
        config(dir.path(),"rules: ['GEOIP,CN,DIRECT']\n");QCOMPARE(planGeoDependencies(path,dir.path()).missing.first().name,QString("geoip.metadb"));
        QVERIFY(writeAtomic(dir.path()+"/country.mmdb","existing snapshot").ok);QVERIFY(planGeoDependencies(path,dir.path()).missing.isEmpty());
    }
    void parseBudgetsAndInvalidSourceAreRejected() {
        QTemporaryDir dir;auto path=config(dir.path(),"rules: [\n");QVERIFY(!planGeoDependencies(path,dir.path()).result.ok);
        path=config(dir.path(),"rules: ['GEOSITE,CN,DIRECT']\ngeox-url: {geosite: 'file:///private-value'}\n");auto plan=planGeoDependencies(path,dir.path());QVERIFY(!plan.result.ok);QVERIFY(!plan.result.error.contains("private-value"));
        QByteArray deep="dns: ";for(int i=0;i<70;++i)deep+='[';deep+="x";for(int i=0;i<70;++i)deep+=']';deep+='\n';config(dir.path(),deep);QVERIFY(!planGeoDependencies(path,dir.path()).result.ok);
        config(dir.path(),"rule-providers: {P: {behavior: classical, path: '../outside.yaml'}}\n");QVERIFY(!planGeoDependencies(path,dir.path()).result.ok);
    }
    void asyncDownloadCacheAndRealCoreValidation() {
        QTemporaryDir dir;const auto path=config(dir.path(),"mixed-port: 0\ngeo-auto-update: false\nrules: ['GEOSITE,CN,DIRECT','MATCH,DIRECT']\n");QObject owner;int requests=0;bool done=false;Result result;
        const GeoFetch fetch=[&](const QUrl&,auto completion){++requests;QTimer::singleShot(0,&owner,[completion]{completion({},geoSite());});};
        prepareGeo(&owner,path,dir.path(),fetch,[]{return false;},[&](Result value){result=value;done=true;});QTRY_VERIFY(done);QVERIFY2(result.ok,qUtf8Printable(result.error));QCOMPARE(requests,1);
        QProcess core;core.start(QString(BANAPIG_SOURCE_DIR)+"/cores/mihomo.exe",{"-t","-d",dir.path(),"-f",path});QVERIFY(core.waitForFinished(5000));QCOMPARE(core.exitCode(),0);
        done=false;prepareGeo(&owner,path,dir.path(),fetch,[]{return false;},[&](Result value){result=value;done=true;});QTRY_VERIFY(done);QVERIFY(result.ok);QCOMPARE(requests,1);
    }
    void failuresCancellationAndReceiverDestructionDoNotContinue() {
        QTemporaryDir dir;const auto path=config(dir.path(),"rules: ['GEOSITE,CN,DIRECT']\n");QObject owner;bool done=false;Result result;
        prepareGeo(&owner,path,dir.path(),[](const QUrl&,auto completion){completion(Result::fail("transport token-private"),{});},[]{return false;},[&](Result value){result=value;done=true;});QTRY_VERIFY(done);QVERIFY(!result.ok);QVERIFY(!result.error.contains("token-private"));QVERIFY(!QFileInfo::exists(dir.path()+"/geosite.dat"));
        done=false;prepareGeo(&owner,path,dir.path(),[](const QUrl&,auto completion){completion({false,"SECRET_URL",{{"download_route","direct"},{"transport_error",int(QNetworkReply::TimeoutError)}}},{});},[]{return false;},[&](Result value){result=value;done=true;});QTRY_VERIFY(done);QCOMPARE(result.data.value("download_route").toString(),QString("direct"));QCOMPARE(result.data.value("transport_error").toInt(),int(QNetworkReply::TimeoutError));QVERIFY(!result.error.isEmpty());QVERIFY(!result.error.contains("SECRET_URL"));
        bool cancelled=false;std::function<void(Result,QByteArray)> held;done=false;
        prepareGeo(&owner,path,dir.path(),[&](const QUrl&,auto completion){held=std::move(completion);},[&]{return cancelled;},[&](Result value){result=value;done=true;});QTRY_VERIFY(bool(held));cancelled=true;held({},geoSite());QTRY_VERIFY(done);QVERIFY(!result.ok);QVERIFY(result.data.value("cancelled").toBool());QVERIFY(!QFileInfo::exists(dir.path()+"/geosite.dat"));
        auto* receiver=new QObject;held={};done=false;prepareGeo(receiver,path,dir.path(),[&](const QUrl&,auto completion){held=std::move(completion);},[]{return false;},[&](Result){done=true;});QTRY_VERIFY(bool(held));delete receiver;held({},geoSite());QTest::qWait(20);QVERIFY(!done);QVERIFY(!QFileInfo::exists(dir.path()+"/geosite.dat"));
    }
};
QTEST_GUILESS_MAIN(GeoDependencyTests)
#include "GeoDependencyTests.moc"
