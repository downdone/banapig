#include "platform/DistributionTestSupport.h"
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
class ManagedInstallTests:public QObject{
 Q_OBJECT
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
 static VersionReferences noReferences(){return {};}
 static bool history(const fs::path& base,const fs::path& root){
  for(const auto& version:{"1.0.0","2.0.0","3.0.0"}){
   auto hash=payload(base/version,version);if(hash.empty()||!stage(root,base/version,version,hash))return false;
   std::string selected;if(!select(root,selected)||!confirm(root,selected))return false;
   State state;if(!readState(root,state))return false;state.previous.clear();if(!writeState(root,state)||!collectVersions(root,noReferences))return false;
  }
  State state;if(!readState(root,state))return false;state.previous="2.0.0";return bool(writeState(root,state));
 }
private slots:
 void gcRemovesOnlyConfirmedOlderPayloads(){
  QTemporaryDir tmp;auto base=path(tmp.path()),root=base/"install";QVERIFY(history(base,root));payload(root/"versions/0.5.0","0.5.0");
  std::vector<std::string> removed;auto result=collectVersions(root,noReferences,{},&removed);QVERIFY2(result,result.error.c_str());
  QCOMPARE(removed,std::vector<std::string>{"1.0.0"});QVERIFY(!fs::exists(root/"versions/1.0.0"));
  for(auto version:{"0.5.0","2.0.0","3.0.0"})QVERIFY(fs::exists(root/"versions"/version/"Banapig.exe"));
  QVERIFY(versionLess("1.9.0","1.10.0"));QVERIFY(!versionLess("1.10.0","1.9.0"));
 }
 void gcProtectsStateAndConfiguredReferences(){
  for(const auto& field:{"active","previous","pending","trial","running","configured-service"}){
   QTemporaryDir tmp;auto base=path(tmp.path()),root=base/"install";QVERIFY(history(base,root));State state;QVERIFY(readState(root,state));
   const std::string name=field;if(name=="active")state.active="1.0.0";if(name=="previous")state.previous="1.0.0";
   if(name=="pending")state.pending="1.0.0";if(name=="trial")state.trial="1.0.0";QVERIFY(writeState(root,state));
   auto query=[&] {VersionReferences refs;if(name=="running"||name=="configured-service")refs.images.push_back(root/"versions/1.0.0"/(name=="running"?"Banapig.exe":"BanapigTunService.exe"));return refs;};
   std::vector<std::string> removed;auto result=collectVersions(root,query,{},&removed);QVERIFY2(result,result.error.c_str());QVERIFY(removed.empty());QVERIFY(fs::exists(root/"versions/1.0.0/Banapig.exe"));
  }
 }
 void gcPreservesUnknownModifiedAndLateFiles(){
  for(const auto& kind:{"file","directory","modified","late"}){
   QTemporaryDir tmp;auto base=path(tmp.path()),root=base/"install";QVERIFY(history(base,root));auto version=root/"versions/1.0.0";
   auto add=[&] {QFile f(QString::fromStdWString((version/"personal.txt").wstring()));if(!f.open(QIODevice::WriteOnly))return false;return f.write("keep private data")==17;};
   const std::string mode=kind;if(mode=="file")QVERIFY(add());if(mode=="directory")fs::create_directory(version/"personal-folder");
   if(mode=="modified"){QFile f(QString::fromStdWString((version/"Qt6Core.dll").wstring()));QVERIFY(f.open(QIODevice::Append));f.write("changed");}
   int queries=0;auto query=[&] {++queries;if(mode=="late"&&queries==2){if(!add())return VersionReferences{{false,"fixture cannot insert late file"},{}};}return VersionReferences{};};
   std::vector<std::string> removed;auto result=collectVersions(root,query,{},&removed);QVERIFY2(result,result.error.c_str());QVERIFY(removed.empty());
   QVERIFY(fs::exists(version/"Banapig.exe"));QVERIFY(fs::exists(version/"payload.manifest"));
   if(mode=="late"||mode=="file"){QFile f(QString::fromStdWString((version/"personal.txt").wstring()));QVERIFY(f.open(QIODevice::ReadOnly));QCOMPARE(f.readAll(),QByteArray("keep private data"));}
  }
 }
 void gcRejectsCorruptLedgerAndIncompleteOrLateReferences(){
  for(const auto& kind:{"ledger","unobservable","late-reference","late-unobservable","cancel"}){
   QTemporaryDir tmp;auto base=path(tmp.path()),root=base/"install";QVERIFY(history(base,root));const std::string mode=kind;
   if(mode=="ledger"){QFile f(QString::fromStdWString((root/"config/confirmed-versions.ini").wstring()));QVERIFY(f.open(QIODevice::WriteOnly));f.write("broken confirmation record");}
   int queries=0;bool cancelled=false;auto query=[&]{++queries;VersionReferences refs;
    if(mode=="unobservable"||(mode=="late-unobservable"&&queries==2))refs.result={false,"injected reference refusal"};
    if(mode=="late-reference"&&queries==2)refs.images.push_back(root/"versions/1.0.0/Banapig.exe");
    if(mode=="cancel"&&queries==2)cancelled=true;return refs;};
   std::vector<std::string> removed;auto result=collectVersions(root,query,[&]{return cancelled;},&removed);
   if(mode=="late-reference")QVERIFY2(result,result.error.c_str());else QVERIFY(!result);
   QVERIFY(removed.empty());QVERIFY(fs::exists(root/"versions/1.0.0/Banapig.exe"));
   if(mode=="ledger"){QFile f(QString::fromStdWString((root/"config/confirmed-versions.ini").wstring()));QVERIFY(f.open(QIODevice::ReadOnly));QCOMPARE(f.readAll(),QByteArray("broken confirmation record"));}
  }
 }
 void gcRejectsRedirectedVersionAndNestedDirectory(){
  for(bool nested:{false,true}){
   QTemporaryDir tmp;auto base=path(tmp.path()),root=base/"install";QVERIFY(history(base,root));
   auto version=root/"versions/1.0.0",foreign=base/"foreign";auto link=nested?version/"platforms":version;
   if(nested){fs::create_directory(foreign);QFile f(QString::fromStdWString((foreign/"qwindows.dll").wstring()));QVERIFY(f.open(QIODevice::WriteOnly));f.write("payload");}
   else payload(foreign,"1.0.0");
   fs::rename(link,base/"saved-original");auto linked=banapig::distribution::testing::makeDirectoryRedirect(link,foreign);QVERIFY2(linked,linked.error.c_str());
   std::vector<std::string> removed;auto result=collectVersions(root,noReferences,{},&removed);
   std::error_code error;fs::remove(link,error);
   QVERIFY2(result,result.error.c_str());QVERIFY(removed.empty());QVERIFY(!error);
   QFile retained(QString::fromStdWString((foreign/(nested?"qwindows.dll":"Qt6Core.dll")).wstring()));QVERIFY(retained.open(QIODevice::ReadOnly));QCOMPARE(retained.readAll(),QByteArray("payload"));
  }
 }
 void gcWriteRefusalDoesNotUndoHealth(){
  QTemporaryDir tmp;auto base=path(tmp.path()),root=base/"install";auto hash=payload(base/"one","1.0.0");QVERIFY(stage(root,base/"one","1.0.0",hash));std::string version;QVERIFY(select(root,version));QVERIFY(confirm(root,version));
  fs::create_directory(root/"config/confirmed-versions.tmp");auto result=collectVersions(root,noReferences);QVERIFY(!result);
  State state;QVERIFY(readState(root,state));QVERIFY(state.trial.empty());QCOMPARE(state.active,std::string("1.0.0"));QVERIFY(fs::exists(root/"versions/1.0.0/Banapig.exe"));
 }
 void gcObservesRealRunningVersionWithoutSystemWrites(){
  QTemporaryDir tmp;auto base=path(tmp.path()),root=base/"install";QVERIFY(history(base,root));
  QProcess child;child.start(QString::fromStdWString((root/"versions/1.0.0/Banapig.exe").wstring()),{"--hold-input"});QVERIFY(child.waitForStarted(5000));if(!child.bytesAvailable())QVERIFY(child.waitForReadyRead(5000));QVERIFY(child.readAllStandardOutput().contains("waiting"));QVERIFY(child.state()==QProcess::Running);
  auto snapshot=versionReferences();bool found=false;for(const auto& image:snapshot.images){std::error_code error;if(fs::equivalent(image,root/"versions/1.0.0/Banapig.exe",error))found=true;}
  std::vector<std::string> removed;auto result=collectVersions(root,{}, {},&removed);child.closeWriteChannel();QVERIFY(child.waitForFinished(5000));
  QVERIFY2(found,"The current-user test child image must be observed even if other images are inaccessible");QVERIFY(fs::exists(root/"versions/1.0.0/Banapig.exe"));QVERIFY(removed.empty());
  if(!snapshot.result){QVERIFY(!result);qInfo("Host snapshot incomplete; current-user child observed and all deletion refused. Full host snapshot is unqualified.");}
  else QVERIFY2(result,result.error.c_str());
 }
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
 void installationGateBlocksLaunchAndOccupantWrites(){
  QTemporaryDir tmp;
  const auto base=path(tmp.path()),root=base/"installed",source=base/"source";
  const auto digest=payload(source,"1.0.0");
  QVERIFY(stage(root,source,"1.0.0",digest));
  const auto binaries=QCoreApplication::applicationDirPath();
  const auto launcher=QString::fromStdWString((root/"Banapig.exe").wstring());
  QVERIFY(QFile::copy(binaries+"/BanapigLauncher.exe",launcher));
  const auto updater=binaries+"/BanapigUpdater.exe";
  const auto rootArg=QString::fromStdWString(root.wstring());
  auto run=[](const QString& exe,const QStringList& arguments){
   QProcess process;process.start(exe,arguments);
   return process.waitForFinished(8000)?process.exitCode():-1;
  };
  const auto held=testing::withMaintenanceLock(root,[&]()->Outcome{
   return {run(launcher,{"--version"})==125,"A second process launched through the maintenance gate"};
  });
  QVERIFY2(held,held.error.c_str());
  QCOMPARE(run(launcher,{"--version"}),0);
  const auto stableDigest=sha256(root/"Banapig.exe");
  for(const auto& name:{"Banapig.exe","BanapigUpdater.exe","versions/1.0.0/Banapig.exe"}){
   const auto image=root/name;
   const bool prepared=std::string_view(name).starts_with("versions/");
   if(!prepared){
    if(fs::exists(image))fs::rename(image,root/"stable.saved");
    QVERIFY(QFile::copy(binaries+"/BanapigBootstrapFixture.exe",QString::fromStdWString(image.wstring())));
   }
   QProcess occupant;occupant.start(QString::fromStdWString(image.wstring()),{"--hold-input"});
   QVERIFY(occupant.waitForStarted(5000));QVERIFY(occupant.bytesAvailable()||occupant.waitForReadyRead(5000));
   QCOMPARE(run(updater,{"--check-app",rootArg}),1);
   occupant.closeWriteChannel();QVERIFY(occupant.waitForFinished(5000));
   if(!prepared){
    fs::remove(image);
    if(fs::exists(root/"stable.saved"))fs::rename(root/"stable.saved",image);
   }
  }
  QCOMPARE(run(updater,{"--check-app",rootArg}),0);
  QCOMPARE(sha256(root/"Banapig.exe"),stableDigest);
  State state;QVERIFY(readState(root,state));QCOMPARE(state.pending,std::string("1.0.0"));
 }
 void pathBoundary(){for(auto name:{"../escape","/absolute","x\\y","CON.txt","a/../b","a:stream","x.4/../x","a/","x ","a//b"})QVERIFY(!safePath(name));QVERIFY(safePath("platforms/qwindows.dll"));QVERIFY(!validVersion("01.2.3"));QVERIFY(validVersion("1.24.0"));}
 void integrityAndExtras(){QTemporaryDir tmp;auto dir=path(tmp.path());auto hash=payload(dir,"1.0.0");QVERIFY(verify(dir,"1.0.0",hash));QFile extra(tmp.filePath("extra"));QVERIFY(extra.open(QIODevice::WriteOnly));extra.write("x");extra.close();QVERIFY(!verify(dir,"1.0.0",hash));extra.remove();QFile changed(tmp.filePath("Banapig.exe"));QVERIFY(changed.open(QIODevice::Append));changed.write("x");changed.close();QVERIFY(!verify(dir,"1.0.0",hash));}
 void stageAndBootRollback(){QTemporaryDir tmp;auto base=path(tmp.path()),root=base/"install";auto one=payload(base/"one","1.0.0"),two=payload(base/"two","2.0.0");
  QVERIFY(stage(root,base/"one","1.0.0",one));State s;QVERIFY(readState(root,s));QCOMPARE(s.pending,std::string("1.0.0"));QVERIFY(s.active.empty());std::string chosen;QVERIFY(select(root,chosen));QCOMPARE(chosen,std::string("1.0.0"));QVERIFY(confirm(root,"1.0.0"));
  QVERIFY(stage(root,base/"two","2.0.0",two));QVERIFY(readState(root,s));QCOMPARE(s.active,std::string("1.0.0"));QVERIFY(select(root,chosen));QCOMPARE(chosen,std::string("2.0.0"));QVERIFY(!confirm(root,"1.0.0"));
  QVERIFY(select(root,chosen));QCOMPARE(chosen,std::string("1.0.0"));QVERIFY(readState(root,s));QVERIFY(s.trial.empty());
 }
 void zeroExitDoesNotAcknowledgeAndDiagnosticDoesNotPromote(){
  QTemporaryDir tmp;auto base=path(tmp.path()),root=base/"install";fs::create_directories(root);
  QVERIFY(QFile::copy(QCoreApplication::applicationDirPath()+"/BanapigLauncher.exe",QString::fromStdWString((root/"Banapig.exe").wstring())));
  auto one=payload(base/"one","1.0.0"),two=payload(base/"two","2.0.0");QVERIFY(stage(root,base/"one","1.0.0",one));
  std::string v;QVERIFY(select(root,v));QVERIFY(confirm(root,v));QVERIFY(stage(root,base/"two","2.0.0",two));
  QProcess child;child.start(QString::fromStdWString((root/"Banapig.exe").wstring()),{"--qualification-seconds","1"});QVERIFY(child.waitForFinished(15000));QCOMPARE(child.exitCode(),0);
  State s;QVERIFY(readState(root,s));QCOMPARE(s.active,std::string("1.0.0"));QCOMPARE(s.pending,std::string("2.0.0"));QVERIFY(s.trial.empty());
  child.start(QString::fromStdWString((root/"Banapig.exe").wstring()),QStringList{});QVERIFY(child.waitForFinished(15000));QCOMPARE(child.exitCode(),0);
  QVERIFY(readState(root,s));QCOMPARE(s.active,std::string("2.0.0"));QCOMPARE(s.trial,std::string("2.0.0"));
  child.start(QString::fromStdWString((root/"Banapig.exe").wstring()),{"--confirm"});QVERIFY(child.waitForFinished(15000));QCOMPARE(child.exitCode(),0);
  QVERIFY(readState(root,s));QCOMPARE(s.active,std::string("1.0.0"));QVERIFY(s.trial.empty());
 }
 void confirmationWriteRefusalRetainsTrial(){
  QTemporaryDir tmp;auto base=path(tmp.path()),root=base/"install";auto hash=payload(base/"one","1.0.0");QVERIFY(stage(root,base/"one","1.0.0",hash));
  std::string v;QVERIFY(select(root,v));QFile blocked(QString::fromStdWString((root/"config/install-state.tmp").wstring()));
  QVERIFY(blocked.open(QIODevice::WriteOnly));blocked.write("guard");blocked.close();QVERIFY(blocked.setPermissions(QFileDevice::ReadOwner));
  auto result=confirm(root,v);State s;auto observed=readState(root,s);blocked.setPermissions(QFileDevice::ReadOwner|QFileDevice::WriteOwner);
  QVERIFY(!result);QVERIFY(observed);QCOMPARE(s.active,std::string("1.0.0"));QCOMPARE(s.trial,std::string("1.0.0"));
 }
 void cancellationAndInvalidPending(){QTemporaryDir tmp;auto b=path(tmp.path()),root=b/"root";auto hash=payload(b/"source","1.0.0");QVERIFY(!stage(root,b/"source","1.0.0",hash,[]{return true;}));State s;QVERIFY(readState(root,s));QVERIFY(s.pending.empty());QVERIFY(stage(root,b/"source","1.0.0",hash));std::string chosen;QVERIFY(select(root,chosen));QVERIFY(confirm(root,"1.0.0"));QVERIFY(readState(root,s));s.pending="2.0.0";QVERIFY(writeState(root,s));QVERIFY(select(root,chosen));QCOMPARE(chosen,std::string("1.0.0"));}
 void immutableAndDowngrade(){QTemporaryDir tmp;auto b=path(tmp.path()),root=b/"root";auto hash=payload(b/"source","2.0.0");QVERIFY(stage(root,b/"source","2.0.0",hash));std::string v;QVERIFY(select(root,v));QVERIFY(confirm(root,v));QVERIFY(stage(root,b/"source","2.0.0",hash));auto old=payload(b/"old","1.0.0");QVERIFY(!stage(root,b/"old","1.0.0",old));QCOMPARE(sha256(root/"versions/2.0.0/payload.manifest"),hash);}
 void concurrentPublication(){QTemporaryDir tmp;auto b=path(tmp.path()),root=b/"root";auto hash=payload(b/"source","1.0.0");auto first=std::async(std::launch::async,[&]{return stage(root,b/"source","1.0.0",hash);});auto second=std::async(std::launch::async,[&]{return stage(root,b/"source","1.0.0",hash);});QVERIFY(first.get());QVERIFY(second.get());State s;QVERIFY(readState(root,s));QCOMPARE(s.pending,std::string("1.0.0"));}
 void cleanupBlockedPayloadRetainsProofAndRetries(){
  QTemporaryDir tmp;auto root=path(tmp.path())/"installed";
  const auto digest=payload(root/"versions/1.0.0","1.0.0");QVERIFY(!digest.empty());
  fs::create_directories(root/"config");QFile proof(QString::fromStdWString((root/"config/install-proof.ini").wstring()));
  QVERIFY(proof.open(QIODevice::WriteOnly));proof.write("[Banapig]\nProduct={11111111-1111-1111-1111-111111111111}\n");proof.close();
  const auto blocked=testing::withReadLease(root/"versions/1.0.0/Qt6Core.dll",[&]{return cleanup(root,"{11111111-1111-1111-1111-111111111111}");});
  QVERIFY(!blocked);QVERIFY(blocked.error.find("locked or changed")!=std::string::npos);
  QVERIFY(fs::exists(root/"config/install-proof.ini"));QVERIFY(verify(root/"versions/1.0.0","1.0.0",digest));
  const auto retry=cleanup(root,"{11111111-1111-1111-1111-111111111111}");QVERIFY2(retry,retry.error.c_str());QVERIFY(!fs::exists(root));
 }
 void cleanupRemovesCompleteVersions(){QTemporaryDir tmp;auto root=path(tmp.path())/"installed";payload(root/"versions/1.0.0","1.0.0");fs::create_directories(root/"config");QFile proof(QString::fromStdWString((root/"config/install-proof.ini").wstring()));QVERIFY(proof.open(QIODevice::WriteOnly));proof.write("[Banapig]\nProduct={11111111-1111-1111-1111-111111111111}\n");proof.close();QVERIFY(cleanup(root,"{11111111-1111-1111-1111-111111111111}"));QVERIFY(!fs::exists(root));}
 void cleanupRequiresProofAndPreservesUnknown(){QTemporaryDir tmp;auto root=path(tmp.path())/"installed";auto hash=payload(root/"versions/1.0.0","1.0.0");QVERIFY(!cleanup(root,"{11111111-1111-1111-1111-111111111111}"));fs::create_directories(root/"config");QFile proof(QString::fromStdWString((root/"config/install-proof.ini").wstring()));QVERIFY(proof.open(QIODevice::WriteOnly));proof.write("[Banapig]\nProduct={11111111-1111-1111-1111-111111111111}\n");proof.close();QFile unknown(QString::fromStdWString((root/"versions/1.0.0/unknown").wstring()));QVERIFY(unknown.open(QIODevice::WriteOnly));unknown.write("keep");unknown.close();QVERIFY(cleanup(root,"{11111111-1111-1111-1111-111111111111}"));QVERIFY(unknown.exists());}
 void corruptedStateFailsClosed(){QTemporaryDir tmp;auto b=path(tmp.path());fs::create_directories(b/"config");QFile f(tmp.filePath("config/install-state.ini"));QVERIFY(f.open(QIODevice::WriteOnly));f.write("schema=1\nactive=1.0.0\nactive=2.0.0\n");f.close();State s;QVERIFY(!readState(b,s));QVERIFY(!confirm(b,"1.0.0"));QVERIFY(f.open(QIODevice::ReadOnly));QCOMPARE(f.readAll(),QByteArray("schema=1\nactive=1.0.0\nactive=2.0.0\n"));}
};
QTEST_GUILESS_MAIN(ManagedInstallTests)
#include "ManagedInstallTests.moc"
