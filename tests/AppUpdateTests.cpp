#include "app/StartupHealth.h"
#include <QThread>
#include <atomic>
#include "app/AppUpdateSource.h"
#include "app/SignedUpdateMetadata.h"
#include "platform/UpdateSignature.h"
#include "UpdateSignatureFixture.h"
#include "app/AppUpdateSchedule.h"
#include "storage/UpdateCheckStamp.h"
#include "common/AtomicFile.h"
#include <QCryptographicHash>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QTemporaryDir>
#include <QTimer>
#include <QtTest>
using namespace banapig;

namespace {
QJsonObject release(const QByteArray& archive,const QString& version="1.20.0") {
    const auto tag="v"+version,asset="Banapig-"+version+"-windows-x64-portable.zip";
    const auto digest="sha256:"+QString::fromLatin1(QCryptographicHash::hash(archive,QCryptographicHash::Sha256).toHex());
    return {{"tag_name",tag},{"draft",false},{"prerelease",false},{"html_url","https://github.com/downdone/banapig/releases/tag/"+tag},
            {"assets",QJsonArray{QJsonObject{{"name",asset},{"browser_download_url","https://github.com/downdone/banapig/releases/download/"+tag+'/'+asset},
                                             {"digest",digest},{"size",archive.size()}}}}};
}
class FakeDownloader final:public SubscriptionDownloader {
public:
    QByteArray bytes; int waitMs=0; bool cancelled=false;
    void download(const QUrl&,std::function<void(Result,QByteArray)> done,const DownloadPolicy&,int,qint64,bool) override {
        QTimer::singleShot(waitMs,this,[this,done=std::move(done)] { if (!cancelled) done({},bytes); });
    }
    void cancel() override { cancelled=true; }
};
class SignedDownloader final:public SubscriptionDownloader {
public:
    QList<QByteArray> responses;QList<QUrl> urls;int waitMs=1;bool manual=false;std::function<void()> pending;
    void advance(){auto completion=std::move(pending);QVERIFY(completion);completion();}
    void download(const QUrl& url,std::function<void(Result,QByteArray)> done,const DownloadPolicy&,int,qint64 maximum,bool)override{
        urls.append(url);auto bytes=responses.isEmpty()?QByteArray{}:responses.takeFirst();
        auto completion=[done=std::move(done),bytes,maximum]{done(bytes.isEmpty()||bytes.size()>maximum?Result::fail("injected missing metadata"):Result{},bytes);};
        if(manual)pending=std::move(completion);else QTimer::singleShot(waitMs,this,std::move(completion));
    }
    void cancel()override{} // 模拟取消后仍迟到的传输，验证来源代次守卫。
};
std::vector<UpdateTrustKey> fixtureKeys(){return {{"test-only",QByteArray::fromHex(TestUpdateX),QByteArray::fromHex(TestUpdateY)}};}
SignedUpdateIdentity fixtureIdentity(){return {"1.20.0","v1.20.0","Banapig-1.20.0-windows-x64-portable.zip",
    QString::fromLatin1(QCryptographicHash::hash("known-test-package",QCryptographicHash::Sha256).toHex()),false,18};}
}
class AppUpdateTests final:public QObject {
    Q_OBJECT
private slots:
    void signedMetadataUsesActualCngAndExactIdentity(){
        const QByteArray raw=TestUpdateManifest,envelope=TestUpdateEnvelope;const auto keys=fixtureKeys();const auto identity=fixtureIdentity();
#ifdef Q_OS_WIN
        QVERIFY(verifySignedUpdateMetadata(raw,envelope,identity,keys,verifyUpdateSignature).ok);
#else
        QVERIFY(!verifySignedUpdateMetadata(raw,envelope,identity,keys,verifyUpdateSignature).ok);return;
#endif
        QVERIFY(!verifySignedUpdateMetadata(raw+' ',envelope,identity,keys,verifyUpdateSignature).ok);
        auto wrongKeys=keys;wrongKeys[0].x[0]^=1;
        QVERIFY(!verifySignedUpdateMetadata(raw,envelope,identity,wrongKeys,verifyUpdateSignature).ok);
        QVERIFY(!verifySignedUpdateMetadata(raw,envelope,identity,releaseTrustKeys(),verifyUpdateSignature).ok);
        auto wrong=identity;wrong.prerelease=true;QVERIFY(!verifySignedUpdateMetadata(raw,envelope,wrong,keys,verifyUpdateSignature).ok);
        wrong=identity;wrong.version="1.20.1";QVERIFY(!verifySignedUpdateMetadata(raw,envelope,wrong,keys,verifyUpdateSignature).ok);
        wrong=identity;wrong.bytes++;QVERIFY(!verifySignedUpdateMetadata(raw,envelope,wrong,keys,verifyUpdateSignature).ok);
        wrong=identity;wrong.sha256=QString(64,'0');QVERIFY(!verifySignedUpdateMetadata(raw,envelope,wrong,keys,verifyUpdateSignature).ok);
        const auto accepting=[](const QByteArray&,const QByteArray&,const QByteArray&,const QByteArray&){return true;};
        for(const auto field:{"repository","platform","channel","tag","version","format"}){
            auto value=QJsonDocument::fromJson(raw).object();value[field]="wrong";
            QVERIFY(!verifySignedUpdateMetadata(QJsonDocument(value).toJson(),envelope,identity,keys,accepting).ok);
        }
        auto value=QJsonDocument::fromJson(raw).object();auto assets=value["assets"].toArray();assets[1]=assets[0];value["assets"]=assets;
        QVERIFY(!verifySignedUpdateMetadata(QJsonDocument(value).toJson(),envelope,identity,keys,accepting).ok);
        QVERIFY(!verifySignedUpdateMetadata(QByteArray(65537,'x'),envelope,identity,keys,accepting).ok);
        QVERIFY(!verifySignedUpdateMetadata(raw,QByteArray(4097,'x'),identity,keys,accepting).ok);
        auto sig=QJsonDocument::fromJson(envelope).object();sig["key_id"]="unknown";
        QVERIFY(!verifySignedUpdateMetadata(raw,QJsonDocument(sig).toJson(),identity,keys,accepting).ok);
        sig=QJsonDocument::fromJson(envelope).object();sig["algorithm"]="ecdsa-der";
        QVERIFY(!verifySignedUpdateMetadata(raw,QJsonDocument(sig).toJson(),identity,keys,accepting).ok);
        const auto actualHash=QCryptographicHash::hash(QByteArray("Banapig.UpdateManifest.v1")+QByteArray(1,'\0')+raw,QCryptographicHash::Sha256);
        QByteArray observed;QVERIFY(verifySignedUpdateMetadata(raw,envelope,identity,keys,[&](auto,auto,auto hash,auto){observed=hash;return true;}).ok);
        QCOMPARE(observed,actualHash);
    }
    void signedCheckCancelsEachStageAndNeverExposesUnverifiedRelease(){
#ifndef Q_OS_WIN
        QSKIP("Windows CNG implementation required");
#endif
        for(int cancelAfter=0;cancelAfter<=3;++cancelAfter){
            auto download=std::make_unique<SignedDownloader>();auto* transport=download.get();transport->manual=cancelAfter>0;
            transport->responses={QJsonDocument(QJsonArray{release("known-test-package")}).toJson(),TestUpdateManifest,TestUpdateEnvelope};
            AppUpdateSource source(nullptr,std::move(download),{fixtureKeys(),verifyUpdateSignature});int calls=0;Result answer;
            source.check("1.19.0",[&](Result result){++calls;answer=result;});
            if(cancelAfter){for(int stage=1;stage<cancelAfter;++stage)transport->advance();QCOMPARE(transport->urls.size(),cancelAfter);QVERIFY(source.release().isEmpty());source.cancel();transport->advance();}
            QTRY_COMPARE(calls,1);QTest::qWait(55);QCOMPARE(calls,1);
            if(cancelAfter){QVERIFY(!answer.ok);QVERIFY(source.release().isEmpty());}
            else {QVERIFY2(answer.ok,qPrintable(answer.error));QCOMPARE(source.release().value("version").toString(),QString("1.20.0"));QCOMPARE(transport->urls.size(),3);}
        }
        auto download=std::make_unique<SignedDownloader>();download->responses={QJsonDocument(QJsonArray{release("known-test-package")}).toJson(),TestUpdateManifest,"unsigned"};
        AppUpdateSource source(nullptr,std::move(download),{fixtureKeys(),verifyUpdateSignature});int calls=0;source.check("1.19.0",[&](Result result){++calls;QVERIFY(!result.ok);});
        QTRY_COMPARE(calls,1);QVERIFY(source.release().isEmpty());
    }
    void productionSigningToolInterop(){
        const auto directory=qEnvironmentVariable("BANAPIG_SIGNED_UPDATE_FIXTURE");if(directory.isEmpty())QSKIP("Explicit signed fixture only");
        QFile manifest(directory+"/Banapig-1.20.0-update.json"),signature(directory+"/Banapig-1.20.0-update.json.sig");
        QVERIFY(manifest.open(QIODevice::ReadOnly));QVERIFY(signature.open(QIODevice::ReadOnly));
        auto expected=fixtureIdentity();expected.prerelease=true;
        QVERIFY(verifySignedUpdateMetadata(manifest.readAll(),signature.readAll(),expected,releaseTrustKeys(),verifyUpdateSignature).ok);
    }
    void dailyChecksPersistAttemptsAndStaySilentOnFailure(){
        QTemporaryDir root;QVERIFY(root.isValid());auto now=QDateTime::fromString("2026-12-04T00:00:00Z",Qt::ISODate);
        bool eligible=false;int checks=0,found=0;
        auto check=[&](Completion done){++checks;done(Result::fail("offline"));};
        AppUpdateSchedule schedule(root.path(),[&]{return eligible;},check,[&](Result){++found;},nullptr,[&]{return now;});
        schedule.start();QTest::qWait(50);schedule.poll();QTest::qWait(30);QCOMPARE(checks,0);
        eligible=true;schedule.poll();QTRY_COMPARE(checks,1);QCOMPARE(found,0);
        for(int i=0;i<5;++i)schedule.poll();QTest::qWait(30);QCOMPARE(checks,1);
        now=now.addSecs(86400);schedule.poll();QTRY_COMPARE(checks,2);
        QByteArray stamp;QVERIFY(readFile(root.filePath("update-check.dat"),stamp,64).ok);QVERIFY(stamp.startsWith("BANAPIG-UPDATE-CHECK-1\n"));
        AppUpdateSchedule restarted(root.path(),[]{return true;},check,[&](Result){++found;},nullptr,[&]{return now;});
        restarted.start();QTest::qWait(50);restarted.poll();QTest::qWait(30);QCOMPARE(checks,2);
        now=now.addDays(-3);restarted.poll();QTRY_COMPARE(checks,3);QCOMPARE(found,0);
    }
    void manualAttemptBeforeLoadingPersistsWithoutBackgroundRequest(){
        QTemporaryDir root;const auto now=QDateTime::fromString("2026-12-04T00:00:00Z",Qt::ISODate);int checks=0;
        AppUpdateSchedule schedule(root.path(),[]{return true;},[&](Completion){++checks;},[](Result){},nullptr,[now]{return now;});
        // No event-loop turn occurs between start and the manual attempt, so readback cannot have completed.
        schedule.start();schedule.noteManualAttempt();
        QTRY_COMPARE(UpdateCheckStamp::read(root.filePath("update-check.dat")).attempted,now.toMSecsSinceEpoch());
        for(int i=0;i<5;++i)schedule.poll();QTest::qWait(30);QCOMPARE(checks,0);
    }
    void dailyCheckSuccessBusyAndManualAttempt(){
        QTemporaryDir root;auto now=QDateTime::fromString("2026-12-04T00:00:00Z",Qt::ISODate);int checks=0,found=0;Completion pending;
        AppUpdateSchedule schedule(root.path(),[]{return true;},[&](Completion done){++checks;pending=std::move(done);},[&](Result result){++found;QCOMPARE(result.data.value("version").toString(),QString("2.0.0"));},nullptr,[&]{return now;});
        schedule.start();QTest::qWait(50);schedule.noteManualAttempt();QTest::qWait(50);schedule.poll();QTest::qWait(30);QCOMPARE(checks,0);
        now=now.addDays(1);schedule.poll();QTRY_COMPARE(checks,1);schedule.poll();QCOMPARE(checks,1);
        pending({true,{},{{"version","2.0.0"}}});QCOMPARE(found,1);schedule.poll();QCOMPARE(checks,1);
    }
    void manualAttemptSupersedesQueuedBackgroundCheck(){
        QTemporaryDir root;int checks=0;
        AppUpdateSchedule schedule(root.path(),[]{return true;},[&](Completion done){++checks;done({true,{},{{"up_to_date",true}}});},[](Result){});
        schedule.start();QTest::qWait(50);schedule.poll();schedule.noteManualAttempt();
        QTest::qWait(80);schedule.poll();QTest::qWait(20);QCOMPARE(checks,0);
    }
    void updateTimingStorageRejectsUnknownWithoutOverwrite(){
        QTemporaryDir root;auto path=root.filePath("stamp");
        QVERIFY(UpdateCheckStamp::write(path,123).ok);QCOMPARE(UpdateCheckStamp::read(path).attempted,qint64(123));
        for(const QByteArray bad:{QByteArray("unknown"),QByteArray(65,'x'),QByteArray("BANAPIG-UPDATE-CHECK-1\n-1\n"),QByteArray("BANAPIG-UPDATE-CHECK-1\n123\nextra"),QByteArray("BANAPIG-UPDATE-CHECK-1\n123\n\n")}){
            QVERIFY(writeAtomic(path,bad).ok);QVERIFY(!UpdateCheckStamp::write(path,456).ok);QByteArray actual;QVERIFY(readFile(path,actual).ok);QCOMPARE(actual,bad);
        }
    }
    void dailyCheckCorruptRecordAndDestroyedCallbackFailClosed(){
        QTemporaryDir root;QVERIFY(writeAtomic(root.filePath("update-check.dat"),"unknown-format").ok);
        int checks=0;Completion completion;
        AppUpdateSchedule corrupt(root.path(),[]{return true;},[&](Completion){++checks;},[](Result){});
        corrupt.start();QTest::qWait(50);corrupt.poll();QTest::qWait(20);QCOMPARE(checks,0);
        QTemporaryDir other;auto* schedule=new AppUpdateSchedule(other.path(),[]{return true;},[&](Completion done){++checks;completion=std::move(done);},[](Result){QFAIL("Destroyed receiver callback");});
        schedule->start();QTest::qWait(50);schedule->poll();QTRY_COMPARE(checks,1);delete schedule;completion({true,{},{{"version","2.0.0"}}});
        QTest::qWait(20);
    }
    void dailyCheckWriteFailureDoesNotRequestNetwork(){
        QTemporaryDir root;QVERIFY(QDir().mkdir(root.filePath("update-check.dat")));
        int checks=0;AppUpdateSchedule schedule(root.path(),[]{return true;},[&](Completion){++checks;},[](Result){});
        schedule.start();QTest::qWait(50);schedule.poll();QTest::qWait(30);QCOMPARE(checks,0);
    }
    void startupHealthKeepsFailureAndReceiverLifetime() {
        std::atomic<int> calls{0}; std::atomic_bool worker{false};
        const auto* ownerThread=QThread::currentThread();
        StartupHealth health(nullptr,[&] { ++calls; worker=QThread::currentThread()!=ownerThread; return Result::fail("injected confirmation refusal"); });
        bool completed=false; Result result;
        health.schedule([&](Result value) { result=std::move(value); completed=true; },0);
        QVERIFY(!completed); QTRY_VERIFY(completed); QVERIFY(worker.load()); QVERIFY(!result.ok);
        QCOMPARE(result.error,QString("injected confirmation refusal")); QCOMPARE(calls.load(),1);
        auto* abandoned=new StartupHealth(nullptr,[&] { ++calls; return Result{}; });
        abandoned->schedule([](Result) { QFAIL("destroyed startup receiver must not complete"); },20);
        delete abandoned; QTest::qWait(40); QCOMPARE(calls.load(),1);
    }
    void managedAssetIsSeparateAndExact() {
        auto r=release("archive"); auto a=r.value("assets").toArray()[0].toObject();
        a["name"]=a.value("name").toString().replace("portable.zip","update.zip");
        a["browser_download_url"]=a.value("browser_download_url").toString().replace("portable.zip","update.zip");
        r["assets"]=QJsonArray{a}; auto bytes=QJsonDocument(QJsonArray{r}).toJson();
        QVERIFY(AppUpdateSource::parseReleases(bytes,"1.19.0",true).ok);
        QVERIFY(!AppUpdateSource::parseReleases(bytes,"1.19.0",false).ok);
        QVERIFY(!AppUpdateSource::parseReleases(QJsonDocument(QJsonArray{release("archive")}).toJson(),"1.19.0",true).ok);
        r["assets"]=QJsonArray{a,a}; QVERIFY(!AppUpdateSource::parseReleases(QJsonDocument(QJsonArray{r}).toJson(),"1.19.0",true).ok);
    }

    void releaseAndCandidateValidation() {
        const QByteArray archive("known-test-package");
        const auto metadata=QJsonDocument(QJsonArray{release(archive)}).toJson();
        const auto newer=AppUpdateSource::parseReleases(metadata,"1.19.0");
        QVERIFY(newer.ok); QCOMPARE(newer.data.value("version").toString(),QString("1.20.0"));
        QVERIFY(!newer.data.value("up_to_date").toBool());
        QTemporaryDir brandedRoot; QVERIFY(AppUpdateSource::stageArchive(archive,newer.data,brandedRoot.path()).ok);
        auto duplicate=release(archive); auto duplicateAssets=duplicate.value("assets").toArray();
        duplicateAssets.append(duplicateAssets[0]); duplicate["assets"]=duplicateAssets;
        QVERIFY(!AppUpdateSource::parseReleases(QJsonDocument(QJsonArray{duplicate}).toJson(),"1.19.0").ok);
        auto foreign=release(archive); auto foreignAsset=foreign.value("assets").toArray()[0].toObject();
        foreignAsset["name"]="Other-1.20.0-windows-x64-portable.zip"; foreign["assets"]=QJsonArray{foreignAsset};
        QVERIFY(!AppUpdateSource::parseReleases(QJsonDocument(QJsonArray{foreign}).toJson(),"1.19.0").ok);
        QCOMPARE(AppUpdateSource::parseReleases(metadata,"1.20.0").data.value("up_to_date").toBool(),true);
        auto wrong=release(archive); auto assets=wrong.value("assets").toArray(); auto asset=assets[0].toObject();
        asset["digest"]="sha256:"+QString(64,'0'); assets[0]=asset; wrong["assets"]=assets;
        const auto invalid=AppUpdateSource::parseReleases(QJsonDocument(QJsonArray{wrong}).toJson(),"1.19.0");
        QVERIFY(invalid.ok); QVERIFY(!AppUpdateSource::verifyArchive(archive,invalid.data).ok);
        auto misplaced=release(archive); assets=misplaced.value("assets").toArray(); asset=assets[0].toObject();
        asset["browser_download_url"]="https://example.org/package.zip"; assets[0]=asset; misplaced["assets"]=assets;
        QVERIFY(!AppUpdateSource::parseReleases(QJsonDocument(QJsonArray{misplaced}).toJson(),"1.19.0").ok);
        QTemporaryDir root; QVERIFY(root.isValid());
        const auto staged=AppUpdateSource::stageArchive(archive,newer.data,root.path()); QVERIFY(staged.ok);
        QFile file(staged.data.value("path").toString()); QVERIFY(file.open(QIODevice::ReadOnly)); QCOMPARE(file.readAll(),archive); file.close();
        QVERIFY(!AppUpdateSource::stageArchive("corrupt",newer.data,root.path()).ok);
        QVERIFY(file.open(QIODevice::ReadOnly)); QCOMPARE(file.readAll(),archive);
    }
    void cancellationDiscardsLateMetadata() {
        auto downloader=std::make_unique<FakeDownloader>();
        downloader->bytes=QJsonDocument(QJsonArray{release("payload")}).toJson(); downloader->waitMs=30;
        AppUpdateSource source(nullptr,std::move(downloader));
        int callbacks=0; Result answer;
        source.check("1.19.0",[&](Result result) { ++callbacks; answer=result; });
        source.cancel();
        QTest::qWait(70);
        QCOMPARE(callbacks,1); QVERIFY(!answer.ok); QVERIFY(source.release().isEmpty());
    }
};
QTEST_GUILESS_MAIN(AppUpdateTests)
#include "AppUpdateTests.moc"
