#include "app/ApplicationDataCleanup.h"
#include "platform/PlatformServices.h"
#include "platform/Distribution.h"
#include "platform/DistributionTestSupport.h"
#include "common/AtomicFile.h"
#include "storage/InstallerJournal.h"
#include <QtTest>
#include <QJsonDocument>
#include "domain/Validation.h"
#include <QTemporaryDir>
#include <QLockFile>
using namespace banapig;
class CleanupPlatform final:public PlatformServices {
public:
    bool service=false,unknown=false;
    Result readProxy()override{return Result::fail("forbidden");}
    Result writeProxy(const QJsonObject&)override{return Result::fail("forbidden");}
    QJsonObject proxyTarget(int)const override{return {};}
    bool proxyEnabled(const QJsonObject&)const override{return false;}
    Result autoStart(bool,const QString&)override{return Result::fail("forbidden");}
    Result readAutoStart(const QString&)override{return Result::fail("forbidden");}
    Result seal(const QByteArray&,QByteArray&)override{return Result::fail("forbidden");}
    Result open(const QByteArray&,QByteArray&)override{return Result::fail("forbidden");}
    Result secureDirectory(const QString&)override{return Result::fail("forbidden");}
    Result attachChild(qint64)override{return Result::fail("forbidden");}
    Result ownsTcpPort(qint64,int)override{return Result::fail("forbidden");}
    Result tunServiceInfo(bool)override{return unknown?Result::fail("unknown"):Result{true,{},{{"installed",service}}};}
};
class ApplicationDataCleanupTests:public QObject {
    Q_OBJECT
private slots:
    void knownFilesAreRemovedButUnknownAndBackupsRemain() {
        QTemporaryDir temp;const auto root=temp.filePath("data"),intent=temp.filePath("clear.json");
        auto platform=std::make_shared<CleanupPlatform>();
        for(const auto& file:{"state.dat","state.last-good.dat","update-check.dat","traffic-ledger.json","wireguard/catalog.dat","logs/app.log","personal.txt","backups/private.banapigbackup"})QVERIFY(writeAtomic(root+'/'+file,"fixture").ok);
        const auto version="profiles/"+newId()+"/versions/"+newId();
        QVERIFY(writeAtomic(root+'/'+version+"/source.yaml","secret fixture").ok);
        QVERIFY(writeAtomic(root+'/'+version+"/personal.txt","unknown").ok);
        const auto check=clearApplicationData(root,intent,platform,true,[]{return Result{};});QVERIFY(check.ok);QVERIFY(QFile::exists(root+"/state.dat"));QVERIFY(!QFile::exists(intent));
        const auto result=clearApplicationData(root,intent,platform,false,[]{return Result{};});QVERIFY2(result.ok,qUtf8Printable(result.error));
        QVERIFY(!QFile::exists(root+"/state.dat"));QVERIFY(!QFile::exists(root+"/update-check.dat"));QVERIFY(!QFile::exists(root+'/'+version+"/source.yaml"));
        QVERIFY(QFile::exists(root+"/personal.txt"));QVERIFY(QFile::exists(root+"/backups/private.banapigbackup"));QVERIFY(QFile::exists(root+'/'+version+"/personal.txt"));QVERIFY(!QFile::exists(intent));
    }
    void recoveryServiceAndInstancePreventAnyDeletion() {
        QTemporaryDir temp;const auto root=temp.filePath("data"),intent=temp.filePath("clear.json");auto platform=std::make_shared<CleanupPlatform>();
        QVERIFY(writeAtomic(root+"/state.dat","keep").ok);QVERIFY(writeAtomic(root+"/recovery/proxy-journal.dat","keep").ok);
        QVERIFY(!clearApplicationData(root,intent,platform,false,[]{return Result{};}).ok);QVERIFY(QFile::exists(root+"/state.dat"));
        QVERIFY(QFile::remove(root+"/recovery/proxy-journal.dat"));platform->service=true;
        QVERIFY(!clearApplicationData(root,intent,platform,false,[]{return Result{};}).ok);platform->service=false;platform->unknown=true;
        QVERIFY(!clearApplicationData(root,intent,platform,false,[]{return Result{};}).ok);platform->unknown=false;
        QLockFile instance(root+"/instance.lock");QVERIFY(instance.tryLock(0));QVERIFY(!clearApplicationData(root,intent,platform,false,[]{return Result{};}).ok);
        QVERIFY(QFile::exists(root+"/state.dat"));QVERIFY(!QFile::exists(intent));
    }
    void lateRecoveryAndChangedDigestAreRejectedBeforeDeletion() {
        QTemporaryDir temp;const auto root=temp.filePath("data"),intent=temp.filePath("clear.json");auto platform=std::make_shared<CleanupPlatform>();
        QVERIFY(writeAtomic(root+"/state.dat","keep").ok);int checks=0;
        const auto result=clearApplicationData(root,intent,platform,false,[&]{if(++checks==2)writeAtomic(root+"/recovery/proxy-journal.dat","late");return Result{};});
        QVERIFY(!result.ok);QVERIFY(QFile::exists(root+"/state.dat"));
        const auto path=std::filesystem::path((root+"/state.dat").toStdWString());
        std::vector<distribution::Entry> entries{{"state.dat",distribution::sha256(path),4}};
        QVERIFY(writeAtomic(root+"/state.dat","changed").ok);
        const auto removed=distribution::removeApplicationData(std::filesystem::path(root.toStdWString()),entries,[]{return distribution::Outcome{};});
        QVERIFY(!removed.result.ok&&!removed.changed);QVERIFY(QFile::exists(root+"/state.dat"));
    }
    void cleanupRecordRejectsMalformedAndForeignPaths() {
        QTemporaryDir temp;const auto intent=temp.filePath("intent.dat"),root=temp.filePath("data");
        QVERIFY(writeCleanupIntent(intent,root).ok);QVERIFY(readCleanupIntent(intent,root).ok);QVERIFY(!readCleanupIntent(intent,root+"-other").ok);
        for(const auto& bytes:{QByteArray("BANAPIG-CLEAR-2\nYQ==\n"),QByteArray("BANAPIG-CLEAR-1\nYQ==\nextra"),QByteArray(17000,'x')}) {
            QVERIFY(writeAtomic(intent,bytes).ok);QVERIFY(!readCleanupIntent(intent,root).ok);
        }
        const auto legacy=QJsonDocument(QJsonObject{{"schema",1},{"data_root",root},{"consent",true}}).toJson();QVERIFY(writeAtomic(intent,legacy).ok);QVERIFY(readCleanupIntent(intent,root).ok);
    }
    void linksAndForeignIntentArePreserved() {
        QTemporaryDir temp;const auto root=temp.filePath("data"),intent=temp.filePath("clear.json");auto platform=std::make_shared<CleanupPlatform>();
        QVERIFY(QDir().mkpath(root));const auto outside=temp.filePath("outside");QVERIFY(writeAtomic(outside,"outside").ok);
        const auto hard=distribution::testing::makeFileHardLink(std::filesystem::path((root+"/state.dat").toStdWString()),std::filesystem::path(outside.toStdWString()));QVERIFY2(hard.ok,hard.error.c_str());
        QVERIFY(!clearApplicationData(root,intent,platform,false,[]{return Result{};}).ok);QVERIFY(QFile::exists(outside));QVERIFY(QFile::exists(root+"/state.dat"));
        QVERIFY(QFile::remove(root+"/state.dat"));QVERIFY(QDir().mkpath(temp.filePath("target")));
        const auto redirect=distribution::testing::makeDirectoryRedirect(std::filesystem::path((root+"/redirect").toStdWString()),std::filesystem::path(temp.filePath("target").toStdWString()));QVERIFY2(redirect.ok,redirect.error.c_str());
        QVERIFY(!clearApplicationData(root,intent,platform,false,[]{return Result{};}).ok);
        QVERIFY(QDir().rmdir(root+"/redirect"));QVERIFY(writeAtomic(intent,"{\"schema\":999}").ok);
        QVERIFY(!clearApplicationData(root,intent,platform,false,[]{return Result{};}).ok);QVERIFY(QFile::exists(intent));
    }
};
QTEST_GUILESS_MAIN(ApplicationDataCleanupTests)
#include "ApplicationDataCleanupTests.moc"
