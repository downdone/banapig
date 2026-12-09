// CONTRACT owner=app layer=app
// invariant: only an owned matching registration may be rolled back; incomplete recovery stays durable
// forbidden: deleting foreign integration or treating partial native writes as success
// lifecycle: bounded worker under the installer command's instance and integration locks
// tests: installer_integration_tests
// spec: docs/design/managed-installation-update.md
#include <QCoreApplication>
#include "domain/LocalizedText.h"
#include "InstallerIntegration.h"
#include "platform/PlatformServices.h"
#include "storage/InstallerJournal.h"
#include <QFile>
namespace banapig {
namespace {
Result inspect(const std::shared_ptr<PlatformServices>& platform,const QString& executable,int kind) {
    return kind==0?platform->readAutoStart(executable):platform->readUrlProtocol(executable);
}
Result write(const std::shared_ptr<PlatformServices>& platform,const QString& executable,int kind,bool value) {
    return kind==0?platform->autoStart(value,executable):platform->setUrlProtocol(value,executable);
}
Result recover(const IntegrationIntent& record,const QString& journal,const QString& executable,
    const std::shared_ptr<PlatformServices>& platform) {
    const auto& before=record.before;const auto& desired=record.desired;
    if(record.entry!=executable)return Result::fail(localized("InstallerIntegration","Invalid installation entry recovery record; retain it and repair the installation"));
    for(int kind=1;kind>=0;--kind) {
        const bool old=before[kind],target=desired[kind];
        if(old==target)continue;
        const auto current=inspect(platform,executable,kind);
        if(!current.ok||!current.data.value("enabled").isBool()||current.data.value("conflict").toBool())return Result::fail(localized("InstallerIntegration","Installation entries were changed externally; the recovery record was retained"));
        if(current.data.value("enabled").toBool()==old)continue;
        const auto restored=write(platform,executable,kind,old);
        if(!restored.ok)return Result::fail(localized("InstallerIntegration","Installation entry recovery is incomplete; retry installing. The recovery record was retained"));
        const auto observed=inspect(platform,executable,kind);
        if(!observed.ok||!observed.data.value("enabled").isBool()||observed.data.value("conflict").toBool()||observed.data.value("enabled").toBool()!=old)
            return Result::fail(localized("InstallerIntegration","Installation entry recovery cannot be confirmed; the recovery record was retained"));
    }
    return QFile::remove(journal)?Result{}:Result::fail(localized("InstallerIntegration","Could not remove the installation entry recovery record; retry"));
}
}
Result reconcileInstallerIntegration(const QString& journal,const QString& executable,
    std::optional<bool> autoStart,std::optional<bool> protocol,const std::shared_ptr<PlatformServices>& platform) {
    QString pending;const auto resolved=resolveInstallerJournal(journal,pending);if(!resolved.ok)return resolved;
    if(QFile::exists(pending)) {
        IntegrationIntent intent;const auto read=readIntegrationIntent(pending,executable,intent);if(!read.ok)return read;
        const auto recovered=recover(intent,pending,executable,platform);if(!recovered.ok)return recovered;
    }
    std::array<bool,2> desired{},before{};const std::optional<bool> options[]{autoStart,protocol};
    for(int kind=0;kind<2;++kind) {
        const auto current=inspect(platform,executable,kind);
        if(!current.ok||!current.data.value("enabled").isBool())return Result::fail(localized("InstallerIntegration","Could not verify current installation entries; retry"));
        desired[kind]=options[kind].value_or(current.data.value("enabled").toBool());
        if(current.data.value("conflict").toBool()&&desired[kind])
            return Result::fail(localized("InstallerIntegration","Another program or directory owns this entry; resolve its ownership in Settings first"));
        before[kind]=current.data.value("enabled").toBool();
    }
    if(before==desired)return {};
    const IntegrationIntent record{executable,before,desired};
    const auto persisted=writeIntegrationIntent(journal,record);if(!persisted.ok)return persisted;
    for(int kind=0;kind<2;++kind) {
        if(before[kind]==desired[kind])continue;
        const auto written=write(platform,executable,kind,desired[kind]);
        const auto observed=inspect(platform,executable,kind);
        if(!written.ok||!observed.ok||!observed.data.value("enabled").isBool()||observed.data.value("conflict").toBool()||observed.data.value("enabled").toBool()!=desired[kind]) {
            const auto rollback=recover(record,journal,executable,platform);
            return rollback.ok?Result::fail(localized("InstallerIntegration","Installation entries could not be saved; original settings were restored. Retry or deselect the option")):rollback;
        }
    }
    return QFile::remove(journal)?Result{}:Result::fail(localized("InstallerIntegration","Installation entries were written but their completion record could not be removed; retry installing"));
}
}
