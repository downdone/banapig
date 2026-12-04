// CONTRACT owner=storage layer=storage
// invariant: only a bounded known UTC stamp format may be replaced atomically
// forbidden: storing credentials or overwriting corrupt/unknown formats
// lifecycle: bounded worker reads before writes; failures stop automatic checks
// tests: app_update_tests
// spec: docs/adr/0090-daily-update-checks.md
#include "UpdateCheckStamp.h"
#include "common/AtomicFile.h"
#include <QFileInfo>
#include <QRegularExpression>
namespace banapig {
UpdateCheckStamp UpdateCheckStamp::read(const QString& path){
 const QFileInfo info(path);
 if(info.isSymLink())return {Result::fail("Unsafe update timing record"),0};
 if(!info.exists())return {};
 QByteArray bytes;auto result=readFile(path,bytes,64);if(!result.ok)return {result,0};
 const auto match=QRegularExpression("^BANAPIG-UPDATE-CHECK-1\\n([0-9]{1,16})\\n$").match(QString::fromLatin1(bytes));
 bool valid=false;auto stamp=match.captured(1).toLongLong(&valid);
 return match.hasMatch()&&match.capturedLength()==bytes.size()&&valid?UpdateCheckStamp{{},stamp}:UpdateCheckStamp{Result::fail("Invalid update timing record"),0};
}
Result UpdateCheckStamp::write(const QString& path,qint64 attempted){
 const auto prior=read(path);if(!prior.result.ok)return prior.result;
 if(attempted<=0)return Result::fail("Invalid update attempt time");
 return writeAtomic(path,"BANAPIG-UPDATE-CHECK-1\n"+QByteArray::number(attempted)+"\n");
}
}
