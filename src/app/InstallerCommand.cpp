// CONTRACT owner=app layer=app
// invariant: verified own installation and exclusive instance lock precede native integration
// forbidden: initializing application recovery, accepting arbitrary roots or starting GUI/core/proxy
// lifecycle: QCoreApplication dispatches one bounded worker and exits with its result
// tests: installer_integration_tests, application_data_cleanup_tests, managed_install_tests
// spec: docs/design/managed-installation-update.md
#include "domain/LocalizedText.h"
#include "InstallerCommand.h"
#include "InstallerIntegration.h"
#include "ApplicationDataCleanup.h"
#include "platform/PlatformServices.h"
#include "platform/Distribution.h"
#include "common/Async.h"
#include <QCoreApplication>
#include <QDir>
#include <QLockFile>
#include <QSettings>
#include <QStandardPaths>
#include <string_view>
namespace banapig {
int runInstallerCommand(int argc,char** argv) {
    const bool clear=argc>=2&&std::string_view(argv[1])=="--installer-clear-data";
    const bool checkOnly=clear&&argc==3&&std::string_view(argv[2])=="--check";
    if(clear&&argc!=2&&!checkOnly)return 2;
    if(!clear&&argc!=4)return 2;
    const auto valid=[](const char* value){return std::string_view(value)=="-1"||std::string_view(value)=="0"||std::string_view(value)=="1";};
    if(!clear&&(!valid(argv[2])||!valid(argv[3])))return 2;
    const auto option=[](const char* value)->std::optional<bool>{if(std::string_view(value)=="-1")return {};return std::string_view(value)=="1";};
    const auto autoStart=clear?std::optional<bool>{}:option(argv[2]),protocol=clear?std::optional<bool>{}:option(argv[3]);
    QCoreApplication app(argc,argv);app.setApplicationName("Banapig");app.setOrganizationName("Banapig");
    const auto own=QCoreApplication::applicationFilePath();
    const auto dataBase=QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
    runTask(&app,[own,dataBase,autoStart,protocol,clear,checkOnly] {
        try {
            namespace fs=std::filesystem;
            const auto root=distribution::managedRoot(fs::path(own.toStdWString()));
            if(root.empty()||!distribution::safeTree(root))return Result::fail("The installation directory cannot be verified");
            const auto directory=QString::fromStdWString(root.wstring());
            QSettings proof(QDir(directory).filePath("config/install-proof.ini"),QSettings::IniFormat);
            const auto product=proof.value("Banapig/Product").toString();
            const bool test=product=="{41D7961B-A34F-6CE6-81DB-403CD89547FA}"||product=="{003E2BAE-68E9-63B6-6C00-4FED75228C96}";
            if(!test&&product!="{FF173DA5-8247-D0EF-18DA-C8421A93C6D1}"&&product!="{35136DB4-633A-D0D9-116E-2A375A3691D0}")return Result::fail("Installation ownership cannot be verified");
            const auto payload=fs::path(own.toStdWString()).parent_path();
            if(!distribution::verify(payload,payload.filename().string()))return Result::fail("The installation payload is incomplete");
            const auto data=test?QDir(directory).absoluteFilePath("../installer-data"):QDir(dataBase).filePath("Banapig");
            if(!distribution::safeTree(fs::path(data.toStdWString()))||!QDir().mkpath(data))return Result::fail("The data directory cannot be verified");
            QLockFile transaction(QDir(directory).filePath("config/integration.lock"));transaction.setStaleLockTime(0);
            if(!transaction.tryLock(0))return Result::fail("Installation entries are being processed");
            const auto platform=createInstallerPlatformServices(test);
            if(clear)return clearApplicationData(data,QDir(directory).filePath("config/data-removal.dat"),platform,checkOnly,[root]{
                const auto result=distribution::checkIdle(root,true);return Result{result.ok,QString::fromStdString(result.error),{}};
            });
            QLockFile instance(QDir(data).filePath("instance.lock"));instance.setStaleLockTime(0);
            if(!instance.tryLock(0))return Result::fail(localized("InstallerCommand","Exit the application completely first"));
            return reconcileInstallerIntegration(QDir(directory).filePath("config/installer-integration.dat"),
                QDir(directory).filePath("Banapig.exe"),autoStart,protocol,platform);
        }catch(...){return Result::fail(localized("InstallerCommand","Installation entries are incomplete; repair the installation"));}
    },[&app](const Result& result){app.exit(result.ok?0:1);});
    return app.exec();
}
}
