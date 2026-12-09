// CONTRACT owner=app layer=app
// invariant: plan all known files before persisting intent; final recovery guard precedes handle-based deletion
// forbidden: recursive removal, following links, deleting backups or reporting a partial deletion complete
// lifecycle: bounded installer worker; instance lock spans plan, intent and native batch
// tests: application_data_cleanup_tests
// spec: docs/adr/0087-owned-application-data-removal.md
#include <QCoreApplication>
#include "domain/LocalizedText.h"
#include "ApplicationDataCleanup.h"
#include "platform/PlatformServices.h"
#include "platform/Distribution.h"
#include "storage/InstallerJournal.h"
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QLockFile>
#include <QRegularExpression>
#include <algorithm>
namespace banapig {
namespace {
bool knownFile(const QString& path) {
    static const auto uuid=QString("[0-9a-f]{8}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{12}");
    static const QString geo="(?:country\\.mmdb|geoip\\.db|geoip\\.metadb|geoip\\.dat|geosite\\.dat|asn\\.mmdb)";
    static const QRegularExpression profile("^profiles/"+uuid+"/versions/"+uuid+"/(?:source\\.yaml|overrides\\.json|work/(?:config\\.yaml|provider-snapshots\\.json|"+geo+"|providers/[0-9a-f]{24}\\.cache))$");
    static const QRegularExpression wireguard("^wireguard/versions/"+uuid+"_"+uuid+"\\.dat$");
    static const QRegularExpression core("^core-updates/[0-9a-f]{64}/(?:mihomo\\.exe|managed-core\\.json)$");
    static const QRegularExpression geodata("^(?:geodata(?:\\.previous)?|geo-import-"+uuid+")/(?:manifest\\.json|"+geo+")$");
    return QStringList{"state.dat","state.last-good.dat","update-check.dat","traffic-ledger.json","wireguard/catalog.dat","logs/app.log","logs/app.log.1"}.contains(path)
        ||profile.match(path).hasMatch()||wireguard.match(path).hasMatch()||core.match(path).hasMatch()||geodata.match(path).hasMatch();
}
Result ready(const QString& root,const std::shared_ptr<PlatformServices>& platform,const std::function<Result()>& guard) {
    if(!distribution::safeTree(std::filesystem::path(root.toStdWString())))return Result::fail("The data directory contains links; no files were cleared");
    const QDir recovery(QDir(root).filePath("recovery"));
    if(recovery.exists()&&!recovery.entryList(QDir::AllEntries|QDir::NoDotAndDotDot|QDir::Hidden|QDir::System).isEmpty())
        return Result::fail(localized("ApplicationDataCleanup","Proxy recovery is not confirmed; finish recovery in the app before clearing data"));
    const auto service=platform->tunServiceInfo(false);
    if(!service.ok||!service.data.value("installed").isBool()||service.data.value("installed").toBool())
        return Result::fail(localized("ApplicationDataCleanup","Remove the network permissions service in Settings before clearing data"));
    const auto observed=guard?guard():Result::fail(localized("ApplicationDataCleanup","Could not confirm that the installation is idle"));if(!observed.ok)return observed;
    if(recovery.exists()&&!recovery.entryList(QDir::AllEntries|QDir::NoDotAndDotDot|QDir::Hidden|QDir::System).isEmpty())
        return Result::fail(localized("ApplicationDataCleanup","Proxy recovery changed; resolve it in the app and retry"));
    return {};
}
}
Result clearApplicationData(const QString& dataRoot,const QString& intentPath,const std::shared_ptr<PlatformServices>& platform,
    bool checkOnly,const std::function<Result()>& installationGuard) {
    const auto root=QDir::cleanPath(QFileInfo(dataRoot).absoluteFilePath());
    if(!distribution::safeTree(std::filesystem::path(root.toStdWString())))return Result::fail(localized("ApplicationDataCleanup","Safe cleanup is unsupported on this platform or data directory"));
    QString journal;const auto resolved=resolveInstallerJournal(intentPath,journal);if(!resolved.ok)return resolved;
    const bool prior=QFile::exists(journal);
    if(prior) {
        const auto read=readCleanupIntent(journal,root);
        if(!read.ok)return Result::fail(localized("ApplicationDataCleanup","The cleanup record cannot be verified; retain it and repair the installation"));
    }
    if(!QFileInfo::exists(root)) {
        if(prior&&!checkOnly&&!QFile::remove(journal))return Result::fail(localized("ApplicationDataCleanup","Could not finalize the cleanup record; retry"));
        return {};
    }
    if(!QFileInfo(root).isDir()||!distribution::safeTree(std::filesystem::path(root.toStdWString())))return Result::fail("The data directory cannot be verified; no files were cleared");
    QLockFile instance(QDir(root).filePath("instance.lock"));instance.setStaleLockTime(0);
    if(!instance.tryLock(0))return Result::fail(localized("ApplicationDataCleanup","Exit the app from the tray before clearing data"));
    const auto initial=ready(root,platform,installationGuard);if(!initial.ok)return initial;
    std::vector<distribution::Entry> entries;int visited=0,retained=0;quint64 bytes=0;
    QDirIterator iterator(root,QDir::AllEntries|QDir::NoDotAndDotDot|QDir::Hidden|QDir::System,QDirIterator::Subdirectories);
    while(iterator.hasNext()) {
        iterator.next();const auto info=iterator.fileInfo();
        if(++visited>20000)return Result::fail(localized("ApplicationDataCleanup","Too many data files; organize backups or clear caches in the app first"));
        if(info.isSymLink()||!distribution::safeTree(std::filesystem::path(info.absoluteFilePath().toStdWString())))return Result::fail("The data directory contains links; no files were cleared");
        if(!info.isFile())continue;
        const auto relative=QDir(root).relativeFilePath(info.absoluteFilePath());
        if(relative=="instance.lock")continue;
        if(!knownFile(relative)){++retained;continue;}
        if(info.size()<0||info.size()>128*1024*1024)return Result::fail("A known data file exceeds the size limit; no files were cleared");
        bytes+=quint64(info.size());if(bytes>quint64(2)*1024*1024*1024)return Result::fail(localized("ApplicationDataCleanup","The cleanup batch is too large; clear caches in the app first"));
        const auto digest=distribution::sha256(std::filesystem::path(info.absoluteFilePath().toStdWString()));
        if(digest.empty())return Result::fail("A data file is in use or changed; no files were cleared");
        entries.push_back({relative.toStdString(),digest,uint64_t(info.size())});
    }
    if(checkOnly)return {true,{},{{"known_files",int(entries.size())},{"retained_files",retained}}};
    if(entries.empty()) {
        if(prior&&!QFile::remove(journal))return Result::fail(localized("ApplicationDataCleanup","Could not finalize the cleanup record; retry"));
        return {true,{},{{"removed_files",0},{"retained_files",retained}}};
    }
    // Remove the index last; a failed preflight must never leave an apparently empty configuration.
    std::stable_sort(entries.begin(),entries.end(),[](const auto& left,const auto& right){
        const auto index=[](const std::string& path){return path=="state.dat"||path=="state.last-good.dat";};
        return index(left.path)<index(right.path);
    });
    const auto recorded=writeCleanupIntent(journal,root);if(!recorded.ok)return recorded;
    const auto removed=distribution::removeApplicationData(std::filesystem::path(root.toStdWString()),entries,[&]{
        const auto result=ready(root,platform,installationGuard);return distribution::Outcome{result.ok,result.error.toStdString()};
    });
    if(!removed.result) {
        if(!removed.changed&&!prior)QFile::remove(journal);
        return Result::fail(removed.changed?QCoreApplication::translate("ApplicationDataCleanup","Data cleanup is incomplete; run the uninstaller again"):QCoreApplication::translate("ApplicationDataCleanup","A file is in use or changed; exit the app and retry"));
    }
    if(!QFile::remove(journal))return Result::fail(localized("ApplicationDataCleanup","Data was cleared but its completion record could not be removed; retry uninstalling"));
    return {true,{},{{"removed_files",int(entries.size())},{"retained_files",retained}}};
}
}
