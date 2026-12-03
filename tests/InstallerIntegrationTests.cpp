#include "app/InstallerIntegration.h"
#include "platform/PlatformServices.h"
#include "common/AtomicFile.h"
#include "storage/InstallerJournal.h"
#include <QtTest>
#include <QTemporaryDir>
#include <QJsonDocument>
using namespace banapig;
class IntegrationPlatform final:public PlatformServices {
public:
    QString journal;bool startup=false,protocol=false,foreign=false,failProtocol=false,failRollback=false;
    int writes=0;bool intentPrecedesWrites=true;
    Result readProxy() override{return Result::fail("forbidden");}
    Result writeProxy(const QJsonObject&) override{return Result::fail("forbidden");}
    QJsonObject proxyTarget(int)const override{return {};}
    bool proxyEnabled(const QJsonObject&)const override{return false;}
    Result readAutoStart(const QString&)override{return {true,{},{{"enabled",startup},{"conflict",foreign}}};}
    Result readUrlProtocol(const QString&)override{return {true,{},{{"enabled",protocol},{"conflict",false}}};}
    Result autoStart(bool enabled,const QString&)override{
        ++writes;intentPrecedesWrites&=QFile::exists(journal);
        if(!enabled&&failRollback)return Result::fail("rollback injected");startup=enabled;return {};
    }
    Result setUrlProtocol(bool enabled,const QString&)override{
        ++writes;intentPrecedesWrites&=QFile::exists(journal);
        if(failProtocol)return Result::fail("protocol injected");protocol=enabled;return {};
    }
    Result seal(const QByteArray&,QByteArray&)override{return Result::fail("forbidden");}
    Result open(const QByteArray&,QByteArray&)override{return Result::fail("forbidden");}
    Result secureDirectory(const QString&)override{return Result::fail("forbidden");}
    Result attachChild(qint64)override{return Result::fail("forbidden");}
    Result ownsTcpPort(qint64,int)override{return Result::fail("forbidden");}
};
class InstallerIntegrationTests:public QObject {
    Q_OBJECT
private slots:
    void secondWriteFailureRestoresAndRetainsNoFalseSuccess() {
        QTemporaryDir root;auto platform=std::make_shared<IntegrationPlatform>();platform->journal=root.filePath("intent.json");platform->failProtocol=true;
        const auto result=reconcileInstallerIntegration(platform->journal,"entry",true,true,platform);
        QVERIFY(!result.ok);QVERIFY(!platform->startup&&!platform->protocol);QVERIFY(platform->intentPrecedesWrites);QVERIFY(!QFile::exists(platform->journal));
    }
    void failedRollbackRetainsIntentAndRetryRecovers() {
        QTemporaryDir root;auto platform=std::make_shared<IntegrationPlatform>();platform->journal=root.filePath("intent.json");platform->failProtocol=platform->failRollback=true;
        QVERIFY(!reconcileInstallerIntegration(platform->journal,"entry",true,true,platform).ok);
        QVERIFY(platform->startup);QVERIFY(QFile::exists(platform->journal));
        platform->failProtocol=platform->failRollback=false;
        QVERIFY(reconcileInstallerIntegration(platform->journal,"entry",false,false,platform).ok);
        QVERIFY(!platform->startup&&!platform->protocol);QVERIFY(!QFile::exists(platform->journal));
    }
    void foreignOwnershipCannotBeEnabledOrRemoved() {
        QTemporaryDir root;auto platform=std::make_shared<IntegrationPlatform>();platform->journal=root.filePath("intent.json");platform->foreign=true;
        QVERIFY(!reconcileInstallerIntegration(platform->journal,"entry",true,false,platform).ok);QCOMPARE(platform->writes,0);
        QVERIFY(reconcileInstallerIntegration(platform->journal,"entry",false,false,platform).ok);QCOMPARE(platform->writes,0);
    }
    void unrelatedRecoveryRecordNeverWrites() {
        QTemporaryDir root;auto platform=std::make_shared<IntegrationPlatform>();platform->journal=root.filePath("intent.json");
        QVERIFY(writeAtomic(platform->journal,"{\"schema\":1,\"entry\":\"other\"}").ok);
        QVERIFY(!reconcileInstallerIntegration(platform->journal,"entry",true,true,platform).ok);QCOMPARE(platform->writes,0);QVERIFY(QFile::exists(platform->journal));
    }
    void repairPreservesChangesMadeInTheApplication() {
        QTemporaryDir root;auto platform=std::make_shared<IntegrationPlatform>();platform->journal=root.filePath("intent.json");platform->startup=true;
        QVERIFY(reconcileInstallerIntegration(platform->journal,"entry",std::nullopt,std::nullopt,platform).ok);
        QVERIFY(platform->startup&&!platform->protocol);QCOMPARE(platform->writes,0);
        platform->startup=false;platform->protocol=true;
        QVERIFY(reconcileInstallerIntegration(platform->journal,"entry",std::nullopt,std::nullopt,platform).ok);
        QVERIFY(!platform->startup&&platform->protocol);QCOMPARE(platform->writes,0);
    }
    void legacyRecordRecoversAndAmbiguousJournalsAreRejected() {
        QTemporaryDir root;auto platform=std::make_shared<IntegrationPlatform>();platform->journal=root.filePath("intent.dat");platform->startup=true;
        const auto legacy=root.filePath("intent.json");
        QVERIFY(writeAtomic(legacy,R"({"schema":1,"entry":"entry","before":{"auto_start":false,"protocol":false},"desired":{"auto_start":true,"protocol":true}})").ok);
        QVERIFY(reconcileInstallerIntegration(platform->journal,"entry",false,false,platform).ok);QVERIFY(!platform->startup);QVERIFY(!QFile::exists(legacy));
        QVERIFY(writeIntegrationIntent(platform->journal,{"entry",{false,false},{true,true}}).ok);QVERIFY(writeAtomic(legacy,"{}").ok);
        const auto writes=platform->writes;QVERIFY(!reconcileInstallerIntegration(platform->journal,"entry",false,false,platform).ok);QCOMPARE(platform->writes,writes);
        QVERIFY(QFile::exists(legacy)&&QFile::exists(platform->journal));
    }
    void successfulCommitIsObservedAndIdempotent() {
        QTemporaryDir root;auto platform=std::make_shared<IntegrationPlatform>();platform->journal=root.filePath("intent.json");
        QVERIFY(reconcileInstallerIntegration(platform->journal,"entry",true,true,platform).ok);QVERIFY(platform->startup&&platform->protocol);QVERIFY(!QFile::exists(platform->journal));
        const auto writes=platform->writes;QVERIFY(reconcileInstallerIntegration(platform->journal,"entry",true,true,platform).ok);QCOMPARE(platform->writes,writes);
    }
};
QTEST_GUILESS_MAIN(InstallerIntegrationTests)
#include "InstallerIntegrationTests.moc"
