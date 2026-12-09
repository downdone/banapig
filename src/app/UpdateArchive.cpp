// CONTRACT owner=app layer=app
// invariant: archive publication rejects unsafe paths and binds verified payload contents
// forbidden: extracting links, traversal paths or unbounded archive entries
// lifecycle: worker staging precedes atomic candidate installation
// tests: update_archive_tests
// spec: docs/architecture.md
#include "UpdateArchive.h"
#include "platform/Distribution.h"
#include <QDir>
#include <QSaveFile>
#include <QFileInfo>
#include <QSet>
#include <QtEndian>
#include <zlib.h>
#include <array>
namespace banapig {
Result UpdateArchive::extract(const QByteArray& bytes,const QString& directory,const std::function<bool()>& cancelled){
 auto fail=[] {return Result::fail("Invalid update package format, path or integrity; the current version is unchanged");};
 const auto n=bytes.size();auto span=[&](quint64 p,quint64 len){return p<=quint64(n)&&len<=quint64(n)-p;};
 auto u16=[&](qsizetype p){return qFromLittleEndian<quint16>(bytes.constData()+p);};auto u32=[&](qsizetype p){return qFromLittleEndian<quint32>(bytes.constData()+p);};
 if(n<22||n>128*1024*1024)return fail();qsizetype end=-1;
 for(qsizetype p=n-22;p>=qMax<qsizetype>(0,n-65557);--p)if(u32(p)==0x06054b50&&span(p,22)&&p+22+u16(p+20)==n){end=p;break;}
 if(end<0||u16(end+4)||u16(end+6)||u16(end+8)!=u16(end+10)||!u16(end+10)||u16(end+10)>512)return fail();
 const quint64 cd=u32(end+16),cdSize=u32(end+12);if(cd+cdSize!=quint64(end))return fail();
 auto root=std::filesystem::path(directory.toStdWString());if(!distribution::safeTree(root)||!QDir(directory).entryList(QDir::AllEntries|QDir::NoDotAndDotDot|QDir::Hidden).isEmpty())return fail();
 if(!QDir().mkpath(directory))return fail();
 struct File {QByteArray name;quint16 flags,method;quint32 crc,packed,size,offset;quint64 data,finish;bool dir;};QList<File> files;QSet<QByteArray> seen;quint64 total=0;qsizetype p=qsizetype(cd);
 for(int i=0;i<u16(end+10);++i){
  if(!span(p,46)||u32(p)!=0x02014b50)return fail();auto nameLen=u16(p+28),extra=u16(p+30),comment=u16(p+32);
  if(!span(p,46ULL+nameLen+extra+comment)||u16(p+34)||u16(p+6)>20)return fail();
  File f{bytes.mid(p+46,nameLen),u16(p+8),u16(p+10),u32(p+16),u32(p+20),u32(p+24),u32(p+42),0,0,false};
  f.dir=f.name.endsWith('/');auto path=f.dir?f.name.chopped(1):f.name;
  auto mode=(u32(p+38)>>16)&0170000;if((mode&&mode!=0100000&&mode!=0040000)||!distribution::safePath(path.toStdString())||f.flags&~quint16(0x800)|| (f.method!=0&&f.method!=8)||f.size>256U*1024*1024||seen.contains(path.toLower()))return fail();
  seen.insert(path.toLower());total+=f.size;if(total>512ULL*1024*1024||f.packed==0xffffffff||f.size==0xffffffff||f.offset==0xffffffff)return fail();
  if(f.dir&&(f.size||f.packed))return fail();
  if(!span(f.offset,30)||u32(f.offset)!=0x04034b50||u16(f.offset+6)!=f.flags||u16(f.offset+8)!=f.method||u32(f.offset+14)!=f.crc||u32(f.offset+18)!=f.packed||u32(f.offset+22)!=f.size)return fail();
  auto localName=u16(f.offset+26),localExtra=u16(f.offset+28);f.data=quint64(f.offset)+30+localName+localExtra;f.finish=f.data+f.packed;
  if(localName!=nameLen||!span(f.offset+30,quint64(localName)+localExtra)||bytes.mid(f.offset+30,localName)!=f.name||!span(f.data,f.packed)||f.finish>cd)return fail();
  for(const auto&old:files)if(f.offset<old.finish&&old.offset<f.finish)return fail();
  files.push_back(f);p+=46+nameLen+extra+comment;
 }
 if(quint64(p)!=cd+cdSize)return fail();
 for(const auto&f:files){
  if(cancelled&&cancelled())return Result::fail("Application update cancelled");auto name=QString::fromLatin1(f.name);auto target=QDir(directory).filePath(name);
  if(!distribution::safeTree(std::filesystem::path(target.toStdWString())))return fail();
  if(f.dir){if(!QDir().mkpath(target))return fail();continue;}if(!QDir().mkpath(QFileInfo(target).absolutePath()))return fail();
  QSaveFile out(target);if(!out.open(QIODevice::WriteOnly))return fail();quint64 written=0;uLong crc=crc32(0,nullptr,0);
  if(f.method==0){if(f.size!=f.packed)return fail();crc=crc32(crc,reinterpret_cast<const Bytef*>(bytes.constData()+f.data),f.size);if(out.write(bytes.constData()+f.data,f.size)!=f.size)return fail();written=f.size;}
  else{
   z_stream z{};if(inflateInit2(&z,-MAX_WBITS)!=Z_OK)return fail();z.next_in=reinterpret_cast<Bytef*>(const_cast<char*>(bytes.constData()+f.data));z.avail_in=f.packed;std::array<char,65536> buffer{};int code=Z_OK;bool okay=true;
   while(code==Z_OK){if(cancelled&&cancelled()){okay=false;break;}z.next_out=reinterpret_cast<Bytef*>(buffer.data());z.avail_out=buffer.size();code=inflate(&z,Z_NO_FLUSH);auto count=buffer.size()-z.avail_out;written+=count;if(written>f.size||out.write(buffer.data(),qint64(count))!=qint64(count)){okay=false;break;}crc=crc32(crc,reinterpret_cast<const Bytef*>(buffer.data()),uInt(count));}
   okay=okay&&code==Z_STREAM_END&&z.total_in==f.packed;inflateEnd(&z);if(!okay)return fail();
  }
  if(written!=f.size||crc!=f.crc||!out.commit())return fail();
 }return {};
}
}
