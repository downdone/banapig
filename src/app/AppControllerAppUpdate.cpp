// CONTRACT owner=app layer=app
// invariant: version installation is immutable; acknowledgement failures remain visible to Controller
// forbidden: overwrite active payload, discard state failure or launch a version GUI directly
// lifecycle: Controller serializes commands; bounded workers call native installation transactions
// tests: app_update_tests, managed_install_tests, update_archive_tests
// spec: docs/design/managed-installation-update.md
#include "AppController.h"
#include "AppUpdateSchedule.h"
#include "common/Async.h"
#include "ManagedAppUpdate.h"

namespace banapig {
void AppController::checkAppUpdate(Completion done) {
    if (state_.exiting || state_.busy || state_.readOnly || appUpdate_.busy()) { done(Result::fail("当前不能检查应用更新")); return; }
    if(appUpdateSchedule_)appUpdateSchedule_->noteManualAttempt();
    appUpdate_.check(QStringLiteral(BANAPIG_VERSION),[this,done=std::move(done)](Result result) mutable {
        if(!state_.exiting&&result.ok&&!result.data.value("up_to_date").toBool())emit applicationUpdateAvailable(result.data.value("version").toString());
        done(result);
    },managedInstallation());
}

void AppController::downloadAppUpdate(Completion done) {
    if (state_.exiting || state_.readOnly || appUpdate_.release().isEmpty()) { done(Result::fail("请先检查应用版本")); return; }
    if (!begin("正在下载应用更新")) { done(Result::fail("当前操作尚未结束")); return; }
    const auto token=++appUpdateGeneration_;
    const auto root=root_;
    appUpdateCancel_=std::make_shared<std::atomic_bool>(false);
    const auto cancellation=appUpdateCancel_;
    const bool managed=managedInstallation();
    appUpdate_.download([this,token,root,cancellation,managed,done=std::move(done)](Result result,QByteArray bytes) mutable {
        if (token!=appUpdateGeneration_ || state_.exiting) { finish(Result::fail("应用更新已取消")); done(Result::fail("应用更新已取消")); return; }
        if (!result.ok) { finish(result); done(result); return; }
        runTask(this,[root,cancellation,managed,release=result.data,bytes=std::move(bytes)]() mutable {
            return managed?ManagedAppUpdate::install(bytes,release,cancellation):AppUpdateSource::stageArchive(bytes,release,root);
        },[this,token,done=std::move(done)](Result staged) mutable {
            if ((token!=appUpdateGeneration_ || state_.exiting) && !staged.data.value("installed").toBool()) staged=Result::fail("应用更新已取消；当前应用保持不变");
            if (staged.ok) appUpdateCandidate_=staged.data;
            finish(staged); if(staged.ok)emit applicationUpdatePrepared(); done(staged);
        });
    });
}

bool AppController::managedInstallation() const { return !ManagedAppUpdate::root().isEmpty(); }
void AppController::restartAppUpdate(Completion done) {
    if (state_.exiting || state_.busy || state_.readOnly || !appUpdateCandidate_.value("installed").toBool()) { done(Result::fail("当前不能重启更新")); return; }
    auto result=ManagedAppUpdate::scheduleRestart(root_); done(result); if (result.ok) requestExit();
}
void AppController::cancelAppUpdate() {
    ++appUpdateGeneration_;
    if (appUpdateCancel_) appUpdateCancel_->store(true);
    appUpdate_.cancel();
}
}
