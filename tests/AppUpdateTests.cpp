#include "app/StartupHealth.h"
#include <QThread>
#include <atomic>
#include "app/AppUpdateSource.h"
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
}
class AppUpdateTests final:public QObject {
    Q_OBJECT
private slots:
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
