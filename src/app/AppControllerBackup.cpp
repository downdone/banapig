// CONTRACT owner=app layer=app
// invariant: backup commits compare the expected plan and retain prior encrypted state on failure
// forbidden: logging credentials or restoring an unvalidated archive
// lifecycle: bounded workers return to the owning Controller transaction
// tests: backup_tests, remote_backup_tests
// spec: docs/architecture.md
#include "domain/LocalizedText.h"
#include "AppController.h"
#include "RuntimeStop.h"
#include "profile/ProfileStore.h"
#include "profile/WebDavClient.h"
#include "common/Async.h"
#include "common/AtomicFile.h"
#include "profile/BackupArchive.h"
#include "profile/RemoteBackup.h"
#include "profile/LocalBackup.h"
#include <QDir>
#include <QFileInfo>
#include <QCoreApplication>
#include <QTcpServer>

namespace banapig {
void AppController::updateLocalBackupConfig(const QJsonObject& config,const QJsonObject& expected) {
    const OperationScope operation(this, OperationId::LocalBackupConfig);
    if (localBackupUserFields(settings_.localBackup)!=localBackupUserFields(expected)) {
        refuseOperation(Result::fail(localized("AppControllerBackup","Local backup settings changed in another window; reopen it. Your draft was kept"))); return;
    }
    const auto checked=validateLocalBackup(config);
    if (!checked.ok) { refuseOperation(checked); return; }
    if (!beginPreferences(localized("AppControllerBackup","Saving local backup schedule"))) return;
    auto next=settings_; next.localBackup=localBackupUserFields(config);
    if (!next.localBackup.isEmpty()) {
        next.localBackup["next_due_utc"]=QDateTime::currentDateTimeUtc().addSecs(next.localBackup.value("interval_hours").toInt()*3600).toString(Qt::ISODate);
        if (settings_.localBackup.contains("last_success_utc")) next.localBackup["last_success_utc"]=settings_.localBackup.value("last_success_utc");
    }
    saveSnapshot(next,profiles_,[this](Result result) {
        if (result.ok) {
            diagnostics_.setSecrets({settings_.localBackup.value("password").toString()}); localBackupRetryAfter_={};
            if (!smoke_&&!startupSuppressed_&&!settings_.localBackup.isEmpty()) localBackupTimer_.start(); else localBackupTimer_.stop();
        }
        finish(result);
    });
}
void AppController::runLocalMaintenance() {
    const auto now=QDateTime::currentDateTimeUtc();
    if (smoke_||startupSuppressed_||readOnly_||state_.busy||state_.exiting||exitPending_ ||
        (localBackupRetryAfter_.isValid()&&now<localBackupRetryAfter_) || !LocalBackup::due(settings_.localBackup,now)) return;
    startLocalBackup(true);
}
void AppController::startLocalBackup(bool scheduled) {
    const OperationScope operation(this, OperationId::Backup);
    if (settings_.localBackup.isEmpty()) { if (!scheduled) refuseOperation(Result::fail(localized("AppControllerBackup","Save the local backup settings first"))); return; }
    if (!beginPreferences(localized("AppControllerBackup","Creating a local encrypted backup"),scheduled)) return;
    const auto store=store_; const auto settings=settings_; const auto profiles=profiles_;
    runTask(this,[store,settings,profiles,scheduled] { return LocalBackup::create(*store,settings,profiles,scheduled?"scheduled":"manual"); },[this](Result result) {
        const auto now=QDateTime::currentDateTimeUtc(); localBackupRetryAfter_=now.addSecs(result.ok?60:900);
        if (!result.ok) { finish(result); return; }
        auto next=settings_;
        next.localBackup["last_success_utc"]=now.toString(Qt::ISODate);
        next.localBackup["next_due_utc"]=now.addSecs(next.localBackup.value("interval_hours").toInt()*3600).toString(Qt::ISODate);
        saveSnapshot(next,profiles_,[this](Result saved) {
            if (!saved.ok) localBackupRetryAfter_=QDateTime::currentDateTimeUtc().addSecs(900);
            finish(saved.ok?Result::notice(localized("AppControllerBackup","Local backup created and verified")):Result::fail(localized("AppControllerBackup","The local backup was kept, but its schedule could not be saved; retry later")));
        });
    });
}
void AppController::inspectLocalBackups(Completion done) {
    if (state_.busy||state_.exiting||localBackupInspectPending_) { done(Result::fail(localized("AppControllerBackup","The current operation has not finished; refresh later"))); return; }
    localBackupInspectPending_=true; const auto store=store_;
    runTask(this,[store] { return LocalBackup::list(*store); },[this,done=std::move(done)](Result result) mutable {
        localBackupInspectPending_=false; done(result);
    });
}
void AppController::protectMajorChange(std::function<void()> action) {
    if (changeBackupDone_ || !settings_.localBackup.value("before_changes").toBool()) { action(); return; }
    const auto store=store_; const auto settings=settings_; const auto profiles=profiles_;
    runTask(this,[store,settings,profiles] { return LocalBackup::create(*store,settings,profiles,"before-change"); },
        [this,action=std::move(action)](Result result) mutable {
            if (!result.ok) { finish(Result::fail("The backup before this change failed; the change was not made: "+result.error)); return; }
            if (exitPending_||state_.exiting) { finish(Result::fail(localized("AppControllerBackup","The backup was kept; the change did not continue before exit"))); return; }
            changeBackupDone_=true; action();
        });
}
void AppController::exportBackup(const QString& path, const QString& password, bool includeProfiles) {
    const OperationScope operation(this, OperationId::BackupExport);
    if (!begin(localized("AppControllerBackup","Encrypting subscriptions and preferences for backup"))) return;
    const auto store = store_; const auto settings = settings_; const auto profiles = profiles_;
    runTask(this, [store, settings, profiles, path, password, includeProfiles] { return BackupArchive::create(*store, settings, profiles, path, password, includeProfiles); }, [this](Result result) { finish(result); });
}

void AppController::previewBackup(const QString& path, const QString& password, Completion done) {
    if (backupPreviewPending_ || state_.busy || state_.exiting) { done(Result::fail(localized("AppControllerBackup","The current operation has not finished"))); return; }
    backupPreviewPending_ = true; const auto generation = state_.generation;
    runTask(this, [path, password] { return BackupArchive::inspect(path, password); }, [this, generation, done = std::move(done)](Result result) mutable { backupPreviewPending_ = false; done(generation == state_.generation && !state_.exiting ? result : Result::fail(localized("AppControllerBackup","The state changed; preview the backup again"))); });
}

void AppController::restoreBackup(const QString& path, const QString& password, const QString& expectedHash, bool restoreSettings, const QJsonValue& selectedProfiles) {
    const OperationScope operation(this, OperationId::Restore);
    if (!begin(localized("AppControllerBackup","Validating and restoring the backup; existing subscriptions are kept"))) return;
    protectMajorChange([this,path,password,expectedHash,restoreSettings,selectedProfiles] {
    const auto store = store_; const auto platform = platform_; const auto settings = settings_; const auto profiles = profiles_;
    runTask(this, [store, platform, settings, profiles, path, password, expectedHash, restoreSettings, selectedProfiles] { return BackupArchive::prepareRestore(*store, platform, settings, profiles, path, password, expectedHash, restoreSettings, selectedProfiles); }, [this, store](BackupRestore restored) {
        if (!restored.snapshot.result.ok) { finish(restored.snapshot.result); return; }
        restored.snapshot.settings.desiredProxy=false;
        const auto cleanup=[this,store,ids=restored.createdProfiles](Result failure){
            runTask(this,[store,ids,failure]{for(const auto& id:ids)store->removeProfile(id);return failure;},[this](Result result){finish(result);});
        };
        const auto commit=[this,restored,cleanup]{
            saveSnapshot(restored.snapshot.settings,restored.snapshot.profiles,[this,cleanup](Result saved){if(saved.ok)finish(saved);else cleanup(saved);});
        };
        if(state_.core==CoreState::Stopped&&state_.proxy!=ProxyState::Owned){commit();return;}
        // Validate the complete candidate before disrupting connections; only this Restore owns the completion.
        stopOwnedRuntime(this,proxy_,&core_,[this](const Result& result){applyProxyObservation(result);},[this,commit,cleanup](RuntimeStopResult stopped){
            if(!stopped.result.ok){cleanup(stopped.result);return;}proxies_={};emit proxiesChanged();
            auto next=settings_;next.desiredProxy=false;
            saveSnapshot(next,profiles_,[commit,cleanup](Result saved){if(saved.ok)commit();else cleanup(saved);});
        });
    });
    });
}

void AppController::rememberRemoteSecrets() { const auto config=settings_.remoteBackup; diagnostics_.setSecrets({config.value("password").toString(),config.value("backup_password").toString(),config.value("username").toString(),config.value("url").toString()}); }

void AppController::updateRemoteBackupConfig(const QJsonObject& config,const QJsonObject& expected) {
    const OperationScope operation(this, OperationId::RemoteBackupConfig);
    if (remoteBackupUserFields(settings_.remoteBackup)!=remoteBackupUserFields(expected)) { refuseOperation(Result::fail(localized("AppControllerBackup","Remote backup settings changed in another window; reopen it. Your draft was kept"))); return; } auto nextConfig=remoteBackupUserFields(config); const auto checked=validateRemoteBackup(nextConfig); if (!checked.ok) { refuseOperation(checked); return; } if (!beginPreferences(localized("AppControllerBackup","Encrypting and saving remote backup settings"))) return;
    if (!nextConfig.isEmpty()) { nextConfig["next_due_utc"]=QDateTime::currentDateTimeUtc().addSecs(nextConfig.value("interval_hours").toInt(24)*3600).toString(Qt::ISODate); if (nextConfig.value("url")==settings_.remoteBackup.value("url")) nextConfig["last_success_utc"]=settings_.remoteBackup.value("last_success_utc").toString(); }
    auto next=settings_; next.remoteBackup=nextConfig; saveSnapshot(next,profiles_,[this](Result result) { if (result.ok) { rememberRemoteSecrets(); remoteRetryAfter_={}; if (!smoke_&&!startupSuppressed_&&settings_.remoteBackup.value("enabled").toBool()) remoteTimer_.start(); else remoteTimer_.stop(); remoteBackupStatus_={}; emit remoteBackupChanged(); } finish(result); });
}

void AppController::runRemoteMaintenance() { if (!remoteInitialized_||smoke_||startupSuppressed_||readOnly_||state_.busy||state_.exiting||exitPending_||!settings_.remoteBackup.value("enabled").toBool()) return; const auto now=QDateTime::currentDateTimeUtc(),due=QDateTime::fromString(settings_.remoteBackup.value("next_due_utc").toString(),Qt::ISODate); if (due.isValid()&&now>=due&&(!remoteRetryAfter_.isValid()||now>=remoteRetryAfter_)) startRemoteBackup(true); }

void AppController::remoteRoute(const QJsonObject& config,std::function<void(Result,int)> done) {
    if (config.value("route").toString("direct")=="direct") { done({},0); return; } if (!state_.ready||core_.processId()<=0) { done(Result::fail("The backup proxy core is not ready; direct fallback is disabled"),0); return; } const auto platform=platform_; const auto pid=core_.processId(); const auto port=settings_.mixedPort; const auto generation=state_.generation;
    runTask(this,[platform,pid,port] { return platform->ownsTcpPort(pid,port); },[this,generation,port,done=std::move(done)](Result result) mutable { if (!result.ok||!result.data.value("owned").toBool()||generation!=state_.generation||!state_.ready||remoteCancelled_||exitPending_) done(Result::fail("The backup proxy port identity or task is no longer valid; no request was sent"),0); else done({},port); });
}

void AppController::startRemoteBackup(bool scheduled) {
    const OperationScope operation(this, OperationId::Backup);
    const auto config=settings_.remoteBackup; const auto checked=validateRemoteBackup(config); if (!checked.ok||config.isEmpty()) { if (!scheduled) refuseOperation(Result::fail(checked.ok?QCoreApplication::translate("AppControllerBackup","Configure the WebDAV connection and backup password first"):checked.error)); return; } if (!beginPreferences(localized("AppControllerBackup","Creating and uploading an encrypted backup"),scheduled)) return; remoteActive_=true; remoteCancelled_=remoteMetadata_=false; remoteBackupStatus_={{"busy",true},{"cancellable",true},{"message",QCoreApplication::translate("AppControllerBackup","Creating a local encrypted backup\u2026")}}; emit remoteBackupChanged(); const auto store=store_; const auto settings=settings_; const auto profiles=profiles_;
    runTask(this,[store,settings,profiles] { return createRemoteBackup(*store,settings,profiles); },[this,config](RemoteBackupPayload payload) { if (!payload.result.ok||remoteCancelled_||exitPending_) { completeRemoteUpload(payload.result.ok?Result{false,QCoreApplication::translate("AppControllerBackup","Remote backup cancelled"),{{"cancelled",true}}}:payload.result,payload.path); return; } remoteBackupStatus_["message"]=QCoreApplication::translate("AppControllerBackup","Uploading and verifying the remote version\u2026"); emit remoteBackupChanged(); remoteRoute(config,[this,config,payload](Result route,int port) { if (!route.ok||remoteCancelled_||exitPending_) { completeRemoteUpload(route.ok?Result{false,QCoreApplication::translate("AppControllerBackup","Remote backup cancelled"),{{"cancelled",true}}}:route,payload.path); return; } remoteClient_->upload(config,port,payload.name,payload.bytes,[this,path=payload.path](Result result,QByteArray) { completeRemoteUpload(result,path); }); }); });
}

void AppController::completeRemoteUpload(Result result,const QString& localPath) {
    remoteMetadata_=true; remoteBackupStatus_["cancellable"]=false; remoteBackupStatus_["local_path"]=localPath; emit remoteBackupChanged(); const auto now=QDateTime::currentDateTimeUtc(); auto next=settings_; if (!next.remoteBackup.isEmpty()) { next.remoteBackup["next_due_utc"]=now.addSecs(result.ok?next.remoteBackup.value("interval_hours").toInt(24)*3600:900).toString(Qt::ISODate); if (result.ok) next.remoteBackup["last_success_utc"]=now.toString(Qt::ISODate); } remoteRetryAfter_=now.addSecs(result.ok?60:900); saveSnapshot(next,profiles_,[this,result](Result saved) { if (!saved.ok) remoteRetryAfter_=QDateTime::currentDateTimeUtc().addSecs(900); finishRemoteOperation(saved.ok?result:Result::fail(result.ok?QCoreApplication::translate("AppControllerBackup","The remote backup was committed, but its local schedule could not be saved; the local backup was kept"):result.error+"; could not save the local retry schedule")); });
}

void AppController::finishRemoteOperation(Result result) { remoteActive_=remoteMetadata_=false; remoteBackupStatus_["busy"]=false; remoteBackupStatus_["cancellable"]=false; remoteBackupStatus_["message"]=result.ok?QString(QCoreApplication::translate("AppControllerBackup","Remote operation completed")):result.error; remoteBackupStatus_["cancelled"]=result.data.value("cancelled"); if (result.ok) for (auto item=result.data.begin();item!=result.data.end();++item) remoteBackupStatus_[item.key()]=item.value(); emit remoteBackupChanged(); if (result.data.value("cancelled").toBool()) finish(Result::notice(localized("AppControllerBackup","Remote operation cancelled"))); else finish(result); }

void AppController::cancelRemoteBackup() { if (!remoteActive_||remoteMetadata_) return; remoteCancelled_=true; remoteBackupStatus_["message"]=QCoreApplication::translate("AppControllerBackup","Cancelling the remote operation\u2026"); emit remoteBackupChanged(); remoteClient_->cancel(); }

void AppController::inspectRemoteBackups(Completion done) {
    if (settings_.remoteBackup.isEmpty()||state_.busy||state_.exiting||state_.readOnly) { done(Result::fail(localized("AppControllerBackup","Save the connection settings and wait for the current operation to finish"))); return; } if (!beginPreferences(localized("AppControllerBackup","Reading the WebDAV backup directory"))) { done(Result::fail(localized("AppControllerBackup","Cannot read the remote directory right now"))); return; } remoteActive_=true; remoteCancelled_=remoteMetadata_=false; remoteBackupStatus_={{"busy",true},{"cancellable",true},{"message",QCoreApplication::translate("AppControllerBackup","Processing the remote request\u2026")}}; emit remoteBackupChanged(); const auto config=settings_.remoteBackup;
    remoteRoute(config,[this,config,done=std::move(done)](Result route,int port) mutable { if (!route.ok) { finishRemoteOperation(route); done(route); return; } remoteClient_->list(config,port,[this,done=std::move(done)](Result result,QByteArray) mutable { finishRemoteOperation(result); done(result); }); });
}

void AppController::downloadRemoteBackup(const QString& file,const QString& destination) {
    const OperationScope operation(this, OperationId::Restore);
    if (settings_.remoteBackup.isEmpty()||!remoteBackupFileName(file)) { refuseOperation(Result::fail(localized("AppControllerBackup","Select a valid remote backup"))); return; } if (!beginPreferences(localized("AppControllerBackup","Downloading and validating the encrypted backup"))) return; remoteActive_=true; remoteCancelled_=remoteMetadata_=false; remoteBackupStatus_={{"busy",true},{"cancellable",true},{"message",QCoreApplication::translate("AppControllerBackup","Processing the remote request\u2026")}}; emit remoteBackupChanged(); const auto config=settings_.remoteBackup; const auto store=store_;
    remoteRoute(config,[this,config,store,file,destination](Result route,int port) { if (!route.ok) { finishRemoteOperation(route); return; } remoteClient_->download(config,port,file,[this,store,config,destination](Result result,QByteArray bytes) { if (!result.ok||remoteCancelled_||exitPending_) { finishRemoteOperation(result.ok?Result{false,QCoreApplication::translate("AppControllerBackup","Download cancelled"),{{"cancelled",true}}}:result); return; } remoteMetadata_=true; remoteBackupStatus_["cancellable"]=false; emit remoteBackupChanged(); runTask(this,[store,config,destination,bytes=std::move(bytes)] { return saveRemoteBackupDownload(*store,bytes,config.value("backup_password").toString(),destination); },[this,destination](Result saved) { finishRemoteOperation(saved); if (saved.ok) emit remoteBackupDownloaded(destination); }); }); });
}

}
