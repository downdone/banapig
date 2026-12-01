#include "platform/Distribution.h"
#include "platform/HelperIdentity.h"
#include <QtTest>
#include <QTemporaryDir>
#include <QFile>
#include <QDir>
#include <QCryptographicHash>
#include <future>
#include <QProcess>
using namespace banapig::distribution;
class ManagedInstallTests:public QObject{Q_OBJECT
 static fs::path path(const QString&s){return fs::path(s.toStdWString());}
 static std::string payload(const fs::path& dir,const std::string& version){
  fs::create_directories(dir);QByteArray manifest="BANAPIG-PAYLOAD-2\nversion\t"+QByteArray::fromStdString(version)+'\n';
  for(auto name:{"Banapig.exe","Qt6Core.dll","platforms/qwindows.dll","qt.conf","cores/mihomo.exe","BanapigTunService.exe","BanapigWireGuard.exe"}){
   auto target=dir/name;fs::create_directories(target.parent_path());QFile f(QString::fromStdWString(target.wstring()));if(!f.open(QIODevice::WriteOnly))return {};f.write("payload");f.close();
   if(std::string(name)=="Banapig.exe") {f.remove();QFile::copy(QCoreApplication::applicationDirPath()+"/BanapigBootstrapFixture.exe",f.fileName());}
   QFile data(f.fileName());if(!data.open(QIODevice::ReadOnly))return {};auto bytes=data.readAll();
   manifest+=QCryptographicHash::hash(bytes,QCryptographicHash::Sha256).toHex()+"\t"+QByteArray::number(bytes.size())+"\t"+name+'\n';
  }QFile m(QString::fromStdWString((dir/"payload.manifest").wstring()));if(!m.open(QIODevice::WriteOnly))return {};m.write(manifest);m.close();return sha256(dir/"payload.manifest");
 }
private slots:
 void protectedHelperCommandsStayExact(){auto root=fs::path(L"C:/Program Files/BanapigTun");using namespace banapig::helperIdentity;QVERIFY(matchesTunCommand(root,tunCommand(root)));QVERIFY(!matchesTunCommand(root,tunCommand(root)+L" --extra"));QVERIFY(!matchesTunCommand(root,L"\"C:\\Program Files\\BanapigTun\\Other.exe\" --service"));}

 void launcherPromotesAndRollsBackRealChild(){QTemporaryDir tmp;auto base=path(tmp.path()),root=base/"install";fs::create_directories(root);
  QVERIFY(QFile::copy(QCoreApplication::applicationDirPath()+"/BanapigLauncher.exe",QString::fromStdWString((root/"Banapig.exe").wstring())));
  auto one=payload(base/"one","1.0.0");QVERIFY(stage(root,base/"one","1.0.0",one));
  QProcess child;child.start(QString::fromStdWString((root/"Banapig.exe").wstring()),{"--confirm"});QVERIFY(child.waitForFinished(15000));QCOMPARE(child.exitCode(),0);State s;QVERIFY(readState(root,s));QCOMPARE(s.active,std::string("1.0.0"));QVERIFY(s.trial.empty());
  auto two=payload(base/"two","2.0.0");QVERIFY(stage(root,base/"two","2.0.0",two));child.start(QString::fromStdWString((root/"Banapig.exe").wstring()),{"--fail"});QVERIFY(child.waitForFinished(15000));QCOMPARE(child.exitCode(),7);QVERIFY(readState(root,s));QCOMPARE(s.active,std::string("1.0.0"));
  auto three=payload(base/"three","3.0.0");QVERIFY(stage(root,base/"three","3.0.0",three));QProcess running;running.start(QString::fromStdWString((root/"versions/1.0.0/Banapig.exe").wstring()),{"--hold"});QVERIFY(running.waitForStarted());QTest::qWait(100);
  child.start(QString::fromStdWString((root/"Banapig.exe").wstring()),{"--fail"});QVERIFY(child.waitForFinished(10000));QVERIFY(readState(root,s));QCOMPARE(s.active,std::string("1.0.0"));QCOMPARE(s.pending,std::string("3.0.0"));QVERIFY(running.waitForFinished(5000));
 }
 void obsoletePayloadRejected(){QTemporaryDir tmp;auto b=path(tmp.path());payload(b,"1.0.0");QFile f(tmp.filePath("payload.manifest"));QVERIFY(f.open(QIODevice::ReadOnly));auto bytes=f.readAll();f.close();bytes.replace("BANAPIG-PAYLOAD-2","BANAPIG-PAYLOAD-1");QVERIFY(f.open(QIODevice::WriteOnly));f.write(bytes);f.close();QVERIFY(!verify(b,"1.0.0"));}
 void installerStagesExplicitRoot(){QTemporaryDir tmp;auto b=path(tmp.path()),root=b/"installed";auto hash=payload(b/"source","1.0.0");QProcess p;p.start(QCoreApplication::applicationDirPath()+"/BanapigUpdater.exe",{"--stage-root",QString::fromStdWString(root.wstring()),QString::fromStdWString((b/"source").wstring()),"1.0.0",QString::fromStdString(hash)});QVERIFY(p.waitForFinished(10000));QCOMPARE(p.exitCode(),0);State s;QVERIFY(readState(root,s));QCOMPARE(s.pending,std::string("1.0.0"));p.start(QCoreApplication::applicationDirPath()+"/BanapigUpdater.exe",{"--stage-root",QString::fromStdWString((b/"bad").wstring()),QString::fromStdWString((b/"source").wstring()),"1.0.0",QString(64,'0')});QVERIFY(p.waitForFinished(10000));QVERIFY(p.exitCode()!=0);QVERIFY(!fs::exists(b/"bad/versions/1.0.0"));}
 void pathBoundary(){for(auto name:{"../escape","/absolute","x\\y","CON.txt","a/../b","a:stream","x.4/../x","a/","x ","a//b"})QVERIFY(!safePath(name));QVERIFY(safePath("platforms/qwindows.dll"));QVERIFY(!validVersion("01.2.3"));QVERIFY(validVersion("1.24.0"));}
 void integrityAndExtras(){QTemporaryDir tmp;auto dir=path(tmp.path());auto hash=payload(dir,"1.0.0");QVERIFY(verify(dir,"1.0.0",hash));QFile extra(tmp.filePath("extra"));QVERIFY(extra.open(QIODevice::WriteOnly));extra.write("x");extra.close();QVERIFY(!verify(dir,"1.0.0",hash));extra.remove();QFile changed(tmp.filePath("Banapig.exe"));QVERIFY(changed.open(QIODevice::Append));changed.write("x");changed.close();QVERIFY(!verify(dir,"1.0.0",hash));}
 void stageAndBootRollback(){QTemporaryDir tmp;auto base=path(tmp.path()),root=base/"install";auto one=payload(base/"one","1.0.0"),two=payload(base/"two","2.0.0");
  QVERIFY(stage(root,base/"one","1.0.0",one));State s;QVERIFY(readState(root,s));QCOMPARE(s.pending,std::string("1.0.0"));QVERIFY(s.active.empty());std::string chosen;QVERIFY(select(root,chosen));QCOMPARE(chosen,std::string("1.0.0"));QVERIFY(confirm(root,"1.0.0"));
  QVERIFY(stage(root,base/"two","2.0.0",two));QVERIFY(readState(root,s));QCOMPARE(s.active,std::string("1.0.0"));QVERIFY(select(root,chosen));QCOMPARE(chosen,std::string("2.0.0"));QVERIFY(!confirm(root,"1.0.0"));
  QVERIFY(select(root,chosen));QCOMPARE(chosen,std::string("1.0.0"));QVERIFY(readState(root,s));QVERIFY(s.trial.empty());
 }
 void cancellationAndInvalidPending(){QTemporaryDir tmp;auto b=path(tmp.path()),root=b/"root";auto hash=payload(b/"source","1.0.0");QVERIFY(!stage(root,b/"source","1.0.0",hash,[]{return true;}));State s;QVERIFY(readState(root,s));QVERIFY(s.pending.empty());QVERIFY(stage(root,b/"source","1.0.0",hash));std::string chosen;QVERIFY(select(root,chosen));QVERIFY(confirm(root,"1.0.0"));QVERIFY(readState(root,s));s.pending="2.0.0";QVERIFY(writeState(root,s));QVERIFY(select(root,chosen));QCOMPARE(chosen,std::string("1.0.0"));}
 void immutableAndDowngrade(){QTemporaryDir tmp;auto b=path(tmp.path()),root=b/"root";auto hash=payload(b/"source","2.0.0");QVERIFY(stage(root,b/"source","2.0.0",hash));std::string v;QVERIFY(select(root,v));QVERIFY(confirm(root,v));QVERIFY(stage(root,b/"source","2.0.0",hash));auto old=payload(b/"old","1.0.0");QVERIFY(!stage(root,b/"old","1.0.0",old));QCOMPARE(sha256(root/"versions/2.0.0/payload.manifest"),hash);}
 void concurrentPublication(){QTemporaryDir tmp;auto b=path(tmp.path()),root=b/"root";auto hash=payload(b/"source","1.0.0");auto first=std::async(std::launch::async,[&]{return stage(root,b/"source","1.0.0",hash);});auto second=std::async(std::launch::async,[&]{return stage(root,b/"source","1.0.0",hash);});QVERIFY(first.get());QVERIFY(second.get());State s;QVERIFY(readState(root,s));QCOMPARE(s.pending,std::string("1.0.0"));}
 void cleanupRemovesCompleteVersions(){QTemporaryDir tmp;auto root=path(tmp.path())/"installed";payload(root/"versions/1.0.0","1.0.0");fs::create_directories(root/"config");QFile proof(QString::fromStdWString((root/"config/install-proof.ini").wstring()));QVERIFY(proof.open(QIODevice::WriteOnly));proof.write("[Banapig]\nProduct={11111111-1111-1111-1111-111111111111}\n");proof.close();QVERIFY(cleanup(root,"{11111111-1111-1111-1111-111111111111}"));QVERIFY(!fs::exists(root));}
 void cleanupRequiresProofAndPreservesUnknown(){QTemporaryDir tmp;auto root=path(tmp.path())/"installed";auto hash=payload(root/"versions/1.0.0","1.0.0");QVERIFY(!cleanup(root,"{11111111-1111-1111-1111-111111111111}"));fs::create_directories(root/"config");QFile proof(QString::fromStdWString((root/"config/install-proof.ini").wstring()));QVERIFY(proof.open(QIODevice::WriteOnly));proof.write("[Banapig]\nProduct={11111111-1111-1111-1111-111111111111}\n");proof.close();QFile unknown(QString::fromStdWString((root/"versions/1.0.0/unknown").wstring()));QVERIFY(unknown.open(QIODevice::WriteOnly));unknown.write("keep");unknown.close();QVERIFY(cleanup(root,"{11111111-1111-1111-1111-111111111111}"));QVERIFY(unknown.exists());}
 void corruptedStateFailsClosed(){QTemporaryDir tmp;auto b=path(tmp.path());fs::create_directories(b/"config");QFile f(tmp.filePath("config/install-state.ini"));QVERIFY(f.open(QIODevice::WriteOnly));f.write("schema=1\nactive=1.0.0\nactive=2.0.0\n");f.close();State s;QVERIFY(!readState(b,s));}
};
QTEST_GUILESS_MAIN(ManagedInstallTests)
#include "ManagedInstallTests.moc"
