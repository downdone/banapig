// CONTRACT owner=app layer=app
// invariant: version installation is immutable; acknowledgement failures remain visible to Controller
// forbidden: overwrite active payload, discard state failure or launch a version GUI directly
// lifecycle: Controller serializes commands; bounded workers call native installation transactions
// tests: app_update_tests, managed_install_tests, update_archive_tests
// spec: docs/design/managed-installation-update.md
#include "ManagedAppUpdate.h"
#include "AppUpdateSource.h"
#include "UpdateArchive.h"
#include "platform/Distribution.h"
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QCryptographicHash>
#include <QTemporaryDir>
#include <QProcess>
namespace banapig {
QString ManagedAppUpdate::root(){return QString::fromStdWString(distribution::managedRoot(std::filesystem::path(QCoreApplication::applicationFilePath().toStdWString())).wstring());}
QString ManagedAppUpdate::entryExecutable(){auto r=root();return r.isEmpty()?QCoreApplication::applicationFilePath():QDir(r).filePath("Banapig.exe");}
Result ManagedAppUpdate::install(const QByteArray& bytes,const QJsonObject& release,const std::shared_ptr<std::atomic_bool>& cancelled){
 auto checked=AppUpdateSource::verifyArchive(bytes,release);if(!checked.ok)return checked;auto r=root();if(r.isEmpty())return Result::fail("This is not a versioned installation");
 auto path=std::filesystem::path(r.toStdWString());auto safe=distribution::safeTree(path/L"config/staging");if(!safe)return Result::fail(QString::fromStdString(safe.error));
 if(!QDir().mkpath(QDir(r).filePath("config/staging")))return Result::fail("Could not create the update staging directory");
 QTemporaryDir temp(QDir(r).filePath("config/staging/update-XXXXXX"));if(!temp.isValid())return Result::fail("Could not stage the update");
 auto cancel=[cancelled]{return cancelled&&cancelled->load();};auto extracted=UpdateArchive::extract(bytes,temp.path(),cancel);if(!extracted.ok)return extracted;
 auto source=std::filesystem::path(temp.path().toStdWString());auto digest=distribution::sha256(source/L"payload.manifest");auto v=release.value("version").toString();auto installed=distribution::stage(path,source,v.toStdString(),digest,cancel);
 if(!installed)return Result::fail("Update installation failed: "+QString::fromStdString(installed.error));
 return {true,{},{{"installed",true},{"version",v},{"release_url",release.value("release_url")}}};
}
Result ManagedAppUpdate::confirmStart(){auto r=root();if(r.isEmpty())return {};auto result=distribution::confirm(std::filesystem::path(r.toStdWString()),BANAPIG_VERSION);return result?Result{}:Result::fail(QString::fromStdString(result.error));}
Result ManagedAppUpdate::collectVersions(const std::shared_ptr<std::atomic_bool>& cancelled) {
 auto directory=root();if(directory.isEmpty())return {};
 auto result=distribution::collectVersions(std::filesystem::path(directory.toStdWString()),{},[cancelled]{return cancelled&&cancelled->load();});
 return result?Result{}:Result::fail("Old version cleanup deferred: "+QString::fromStdString(result.error));
}
Result ManagedAppUpdate::scheduleRestart(const QString& dataRoot){auto r=root();if(r.isEmpty())return Result::fail("This is not a versioned installation");
 // Detached helper only waits. Controller still owns normal recovery and exit.
 if(!QProcess::startDetached(QDir(r).filePath("BanapigUpdater.exe"),{"--restart-after",QString::number(QCoreApplication::applicationPid()),"--data-dir",dataRoot},r))return Result::fail("Could not start the updater; the update remains available after reopening");return {};
}
}
