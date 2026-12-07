// CONTRACT owner=storage layer=storage
// invariant: paths bind an intent to one owner; legacy JSON is translated only at this persistence boundary
// forbidden: unbounded parsing, unknown flags, noncanonical encoding or silently dropping a foreign record
// lifecycle: worker-only atomic writes; legacy records remain until the caller confirms recovery
// tests: installer_integration_tests, application_data_cleanup_tests
// spec: docs/design/managed-installation-update.md
#include "InstallerJournal.h"
#include "common/AtomicFile.h"
#include <QJsonDocument>
#include <QFile>
namespace banapig {
namespace {
QByteArray encoded(const QString& path){const auto bytes=path.toUtf8();return path.contains(QChar::Null)||QString::fromUtf8(bytes)!=path?QByteArray{}:bytes.toBase64();}
bool matches(const QByteArray& field,const QString& expected) {
    return !field.isEmpty()&&field.size()<=12000&&field==encoded(expected);
}
int bits(const std::array<bool,2>& values){return (values[0]?1:0)|(values[1]?2:0);}
std::array<bool,2> flags(int value){return {bool(value&1),bool(value&2)};}
bool mask(const QByteArray& field){return field.size()==1&&field[0]>='0'&&field[0]<='3';}
Result invalid(){return Result::fail("The installation recovery record is invalid or belongs to another path; keep the record and repair the installation");}
}
Result resolveInstallerJournal(const QString& requested,QString& resolved) {
    const auto legacy=requested.endsWith(".dat")?requested.left(requested.size()-4)+".json":QString();
    if(QFile::exists(requested)&&!legacy.isEmpty()&&QFile::exists(legacy))return invalid();
    resolved=!legacy.isEmpty()&&QFile::exists(legacy)?legacy:requested;return {};
}
Result readIntegrationIntent(const QString& path,const QString& expectedEntry,IntegrationIntent& intent) {
    QByteArray bytes;const auto read=readFile(path,bytes,16384);if(!read.ok)return read;
    const auto lines=bytes.split('\n');
    if(lines.size()==5&&lines[0]=="BANAPIG-INSTALL-1"&&matches(lines[1],expectedEntry)&&mask(lines[2])&&mask(lines[3])&&lines[4].isEmpty()) {
        intent={expectedEntry,flags(lines[2][0]-'0'),flags(lines[3][0]-'0')};return {};
    }
    // Compatibility for unpublished local candidates; the application sees only typed values.
    const auto document=QJsonDocument::fromJson(bytes);if(!document.isObject())return invalid();
    const auto object=document.object(),before=object.value("before").toObject(),desired=object.value("desired").toObject();
    if(object.size()!=4||object.value("schema").toDouble()!=1||object.value("entry").toString()!=expectedEntry||before.size()!=2||desired.size()!=2)return invalid();
    const QStringList keys{"auto_start","protocol"};
    for(int i=0;i<2;++i){if(!before.value(keys[i]).isBool()||!desired.value(keys[i]).isBool())return invalid();intent.before[i]=before.value(keys[i]).toBool();intent.desired[i]=desired.value(keys[i]).toBool();}
    intent.entry=expectedEntry;return {};
}
Result writeIntegrationIntent(const QString& path,const IntegrationIntent& intent) {
    const auto entry=encoded(intent.entry);if(entry.isEmpty()||entry.size()>12000)return invalid();
    return writeAtomic(path,"BANAPIG-INSTALL-1\n"+entry+'\n'+QByteArray::number(bits(intent.before))+'\n'+QByteArray::number(bits(intent.desired))+"\n");
}
Result readCleanupIntent(const QString& path,const QString& expectedRoot) {
    QByteArray bytes;const auto read=readFile(path,bytes,16384);if(!read.ok)return read;
    const auto lines=bytes.split('\n');
    if(lines.size()==3&&lines[0]=="BANAPIG-CLEAR-1"&&matches(lines[1],expectedRoot)&&lines[2].isEmpty())return {};
    const auto document=QJsonDocument::fromJson(bytes);if(!document.isObject())return invalid();
    const auto object=document.object();
    if(object.size()!=3||object.value("schema").toDouble()!=1||object.value("data_root").toString()!=expectedRoot||!object.value("consent").isBool()||!object.value("consent").toBool())return invalid();
    return {};
}
Result writeCleanupIntent(const QString& path,const QString& root) {
    const auto value=encoded(root);if(value.isEmpty()||value.size()>12000)return invalid();
    return writeAtomic(path,"BANAPIG-CLEAR-1\n"+value+"\n");
}
}
