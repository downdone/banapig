#include "app/UpdateArchive.h"
#include "platform/Distribution.h"
#include <QtTest>
#include <QTemporaryDir>
#include <QFile>
#include <QtEndian>
#include <zlib.h>
using namespace banapig;
class UpdateArchiveTests:public QObject{Q_OBJECT
 static void add16(QByteArray&b,quint16 n){char p[2];qToLittleEndian(n,p);b.append(p,2);}static void add32(QByteArray&b,quint32 n){char p[4];qToLittleEndian(n,p);b.append(p,4);}
 static QByteArray zip(QByteArray name="hello.txt",QByteArray data="hello",bool compressed=false){QByteArray out,packed=data;quint16 method=0;
  if(compressed){method=8;z_stream z{};deflateInit2(&z,6,Z_DEFLATED,-MAX_WBITS,8,Z_DEFAULT_STRATEGY);packed.resize(100);z.next_in=reinterpret_cast<Bytef*>(data.data());z.avail_in=data.size();z.next_out=reinterpret_cast<Bytef*>(packed.data());z.avail_out=packed.size();deflate(&z,Z_FINISH);packed.resize(z.total_out);deflateEnd(&z);}
  auto crc=crc32(0,reinterpret_cast<const Bytef*>(data.data()),data.size());add32(out,0x04034b50);add16(out,20);add16(out,0);add16(out,method);add32(out,0);add32(out,crc);add32(out,packed.size());add32(out,data.size());add16(out,name.size());add16(out,0);out+=name;out+=packed;auto cd=out.size();
  add32(out,0x02014b50);add16(out,20);add16(out,20);add16(out,0);add16(out,method);add32(out,0);add32(out,crc);add32(out,packed.size());add32(out,data.size());add16(out,name.size());add16(out,0);add16(out,0);add16(out,0);add16(out,0);add32(out,0);add32(out,0);out+=name;auto size=out.size()-cd;
  add32(out,0x06054b50);add16(out,0);add16(out,0);add16(out,1);add16(out,1);add32(out,size);add32(out,cd);add16(out,0);return out;
 }
private slots:
 void realPackage(){auto file=qEnvironmentVariable("BANAPIG_TEST_UPDATE_ZIP");if(file.isEmpty())QSKIP("Real packaged ZIP is selected only for distribution verification");QFile input(file);QVERIFY(input.open(QIODevice::ReadOnly));QVERIFY(input.size()<=128*1024*1024);auto bytes=input.readAll();QTemporaryDir tmp;auto extracted=UpdateArchive::extract(bytes,tmp.path());QVERIFY2(extracted.ok,qUtf8Printable(extracted.error));auto verified=distribution::verify(std::filesystem::path(tmp.path().toStdWString()),BANAPIG_VERSION);QVERIFY2(verified.ok,verified.error.c_str());}

 void storedAndDeflated(){for(bool c:{false,true}){QTemporaryDir tmp;QVERIFY(UpdateArchive::extract(zip("dir/hello.txt","hello",c),tmp.path()).ok);QFile f(tmp.filePath("dir/hello.txt"));QVERIFY(f.open(QIODevice::ReadOnly));QCOMPARE(f.readAll(),QByteArray("hello"));}}
 void traversal(){for(auto name:{"../outside","C:/escape","CON.txt","dir\\escape","a/../../escape"}){QTemporaryDir tmp;QVERIFY(!UpdateArchive::extract(zip(name),tmp.path()).ok);}}
 void corruptCrcAndHeaders(){auto valid=zip();for(int at:{0,14,30,35}){auto broken=valid;broken[at]=char(broken.at(at)^1);QTemporaryDir tmp;QVERIFY(!UpdateArchive::extract(broken,tmp.path()).ok);}}
 void expansionAndCancellation(){auto b=zip();qToLittleEndian<quint32>(300U*1024*1024,b.data()+22);QTemporaryDir tmp;QVERIFY(!UpdateArchive::extract(b,tmp.path()).ok);QVERIFY(!UpdateArchive::extract(zip(),tmp.path(),[]{return true;}).ok);}
 void noOverwrite(){QTemporaryDir tmp;QFile f(tmp.filePath("existing"));QVERIFY(f.open(QIODevice::WriteOnly));f.write("preserved");f.close();QVERIFY(!UpdateArchive::extract(zip(),tmp.path()).ok);QVERIFY(f.open(QIODevice::ReadOnly));QCOMPARE(f.readAll(),QByteArray("preserved"));}
};
QTEST_GUILESS_MAIN(UpdateArchiveTests)
#include "UpdateArchiveTests.moc"
