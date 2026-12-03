// CONTRACT owner=app layer=app
// invariant: only an owned matching registration may be rolled back; incomplete recovery stays durable
// forbidden: deleting foreign integration or treating partial native writes as success
// lifecycle: bounded worker under the installer command's instance and integration locks
// tests: installer_integration_tests
// spec: docs/design/managed-installation-update.md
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
    if(record.entry!=executable)return Result::fail("安装入口恢复记录无效，请保留记录并修复安装");
    for(int kind=1;kind>=0;--kind) {
        const bool old=before[kind],target=desired[kind];
        if(old==target)continue;
        const auto current=inspect(platform,executable,kind);
        if(!current.ok||!current.data.value("enabled").isBool()||current.data.value("conflict").toBool())return Result::fail("安装入口已被其他设置修改；恢复记录已保留");
        if(current.data.value("enabled").toBool()==old)continue;
        const auto restored=write(platform,executable,kind,old);
        if(!restored.ok)return Result::fail("安装入口恢复未完成；请重试安装，恢复记录已保留");
        const auto observed=inspect(platform,executable,kind);
        if(!observed.ok||!observed.data.value("enabled").isBool()||observed.data.value("conflict").toBool()||observed.data.value("enabled").toBool()!=old)
            return Result::fail("安装入口恢复无法确认；恢复记录已保留");
    }
    return QFile::remove(journal)?Result{}:Result::fail("无法完成安装入口恢复记录清理，请重试");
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
        if(!current.ok||!current.data.value("enabled").isBool())return Result::fail("无法确认当前安装入口，请重试");
        desired[kind]=options[kind].value_or(current.data.value("enabled").toBool());
        if(current.data.value("conflict").toBool()&&desired[kind])
            return Result::fail("入口由其他程序或目录管理；请先在应用设置中处理归属");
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
            return rollback.ok?Result::fail("安装入口未能保存，已恢复原设置；请重试或取消对应选项"):rollback;
        }
    }
    return QFile::remove(journal)?Result{}:Result::fail("安装入口已写入，但完成记录未能清理；请重试安装");
}
}
