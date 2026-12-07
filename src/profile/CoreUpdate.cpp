// CONTRACT owner=profile layer=profile
// invariant: core candidates are verified in staging and active versions remain intact
// forbidden: overwriting the executable used by the current session
// lifecycle: preflight token binds candidate bytes before promotion or rollback
// tests: core_update_tests, core_history_tests, official_core_tests
// spec: docs/architecture.md
#include "domain/LocalizedText.h"
#include "profile/CoreUpdate.h"
#include "common/AtomicFile.h"
#include "profile/ProfileStore.h"
#include <QDir>
#include <QFileInfo>
#include <QCryptographicHash>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QtEndian>
namespace banapig {
namespace {
const QRegularExpression digest("^[a-f0-9]{64}$");
QString hash(const QByteArray& bytes) { return QString::fromLatin1(QCryptographicHash::hash(bytes,QCryptographicHash::Sha256).toHex()); }
bool managedDirectory(const QString& root,const QString& directory) { const auto base=QFileInfo(root+"/core-updates").canonicalFilePath(); const auto folder=QFileInfo(directory); const auto canonical=folder.canonicalFilePath(); return !base.isEmpty()&&!QFileInfo(root+"/core-updates").isSymLink()&&!folder.isSymLink()&&folder.isDir()&&QFileInfo(canonical).absolutePath().compare(base,Qt::CaseInsensitive)==0&&digest.match(folder.fileName()).hasMatch(); }
bool inside(const QString& root,const QString& path) { const auto file=QFileInfo(path); return file.isFile()&&!file.isSymLink()&&file.fileName()=="mihomo.exe"&&managedDirectory(root,file.absolutePath()); }
}
Result CoreUpdate::stage(ProfileStore& store,const QString& source) {
#ifndef Q_OS_WIN
    Q_UNUSED(store); Q_UNUSED(source); return Result::fail(localized("CoreUpdate","Windows core updates are not supported on this platform"));
#else
    const auto file=QFileInfo(source); if (!file.isAbsolute()||!file.isFile()||file.isSymLink()) return Result::fail(localized("CoreUpdate","Select a complete local mihomo.exe file; links are not allowed")); QByteArray bytes; auto result=readFile(file.absoluteFilePath(),bytes,128*1024*1024); if (!result.ok) return result;
    return stageBytes(store,bytes);
#endif
}
Result CoreUpdate::stageBytes(ProfileStore& store,const QByteArray& bytes) {
#ifndef Q_OS_WIN
    Q_UNUSED(store); Q_UNUSED(bytes); return Result::fail(localized("CoreUpdate","Windows core updates are not supported on this platform"));
#else
    if (bytes.size()>128*1024*1024) return Result::fail(localized("CoreUpdate","The core executable exceeds 128 MiB"));
    Result result;
    if (bytes.size()<64||bytes.left(2)!="MZ") return Result::fail(localized("CoreUpdate","The core file is not a Windows PE executable")); const auto offset=qFromLittleEndian<quint32>(bytes.constData()+0x3c); if (offset>quint32(bytes.size()-6)||bytes.mid(offset,4)!=QByteArray("PE\0\0",4)||qFromLittleEndian<quint16>(bytes.constData()+offset+4)!=0x8664) return Result::fail(localized("CoreUpdate","The core file is not a Windows x64 executable"));
    const auto sha=hash(bytes),base=store.root()+"/core-updates",directory=base+'/'+sha,path=directory+"/mihomo.exe"; if (QFileInfo(base).isSymLink()||QFileInfo(directory).isSymLink()) return Result::fail(localized("CoreUpdate","The core storage directory must not be a link")); result=store.createPrivateDirectory(base); if (!result.ok) return result;
    const QJsonObject record{{"sha256",sha},{"bytes",double(bytes.size())},{"path",path}}; if (QFileInfo::exists(directory)) { const auto verified=verify(store.root(),record); return verified.ok?Result{true,{},record}:verified; }
    if (QDir(base).entryList(QDir::Dirs|QDir::NoDotAndDotDot).size()>=8) return Result::fail(localized("CoreUpdate","At most 8 core copies can be kept; clean up unused versions first")); result=store.createPrivateDirectory(directory); if (!result.ok) return result; result=writeAtomic(path,bytes); if (result.ok) result=writeAtomic(directory+"/managed-core.json",QJsonDocument(record).toJson(QJsonDocument::Compact)); if (!result.ok) { if (managedDirectory(store.root(),directory)) QDir(QFileInfo(directory).canonicalFilePath()).removeRecursively(); return result; } return {true,{},record};
#endif
}
Result CoreUpdate::verify(const QString& root,const QJsonObject& record) {
    const auto path=record.value("path").toString(),sha=record.value("sha256").toString(); if (!inside(root,path)||!digest.match(sha).hasMatch()||QFileInfo(QFileInfo(path).absolutePath()).fileName()!=sha) return Result::fail(localized("CoreUpdate","The core copy path or hash is invalid")); QByteArray bytes,metadata; auto result=readFile(path,bytes,128*1024*1024); if (!result.ok||hash(bytes)!=sha||double(bytes.size())!=record.value("bytes").toDouble(-1)) return Result::fail(localized("CoreUpdate","The core copy changed after preflight; it was not executed")); result=readFile(QFileInfo(path).absolutePath()+"/managed-core.json",metadata,4096); if (!result.ok||QJsonDocument::fromJson(metadata).object()!=QJsonObject{{"sha256",sha},{"bytes",double(bytes.size())},{"path",path}}) return Result::fail(localized("CoreUpdate","The core copy manifest does not match")); return {};
}
Result CoreUpdate::clean(ProfileStore& store,const QStringList& keep) {
    const auto base=store.root()+"/core-updates"; if (QFileInfo(base).isSymLink()) return Result::fail(localized("CoreUpdate","The core directory is a link; it was not cleaned up")); int count=0;
    for (const auto& entry:QDir(base).entryInfoList(QDir::Dirs|QDir::NoDotAndDotDot)) { if (entry.isSymLink()||!digest.match(entry.fileName()).hasMatch()) continue; const auto path=entry.absoluteFilePath()+"/mihomo.exe"; bool retained=false; for (const auto& saved:keep) if (QFileInfo(saved).absoluteFilePath().compare(path,Qt::CaseInsensitive)==0) retained=true; if (retained) continue; const auto files=QDir(entry.absoluteFilePath()).entryList(QDir::AllEntries|QDir::NoDotAndDotDot|QDir::Hidden); if (files.size()!=2||!files.contains("mihomo.exe")||!files.contains("managed-core.json")) continue; QByteArray metadata; if (!readFile(entry.absoluteFilePath()+"/managed-core.json",metadata,4096).ok) continue; const auto record=QJsonDocument::fromJson(metadata).object(); if (record.size()!=3||record.value("path").toString()!=path||record.value("sha256").toString()!=entry.fileName()||!inside(store.root(),path)) continue; if (!QDir(entry.canonicalFilePath()).removeRecursively()) return Result::fail(localized("CoreUpdate","Could not clean up an unused core copy")); ++count; }
    return {true,{},{{"removed",count}}};
}
}
