// CONTRACT owner=app layer=app
// invariant: preflight binds a candidate to the selected trusted executable and current operation
// forbidden: replacing the running executable before a successful controlled activation
// lifecycle: owned worker results are checked before candidate publication
// tests: core_update_tests, core_history_tests, official_core_tests
// spec: docs/architecture.md
#include "domain/LocalizedText.h"
#include "core/CoreVersionProbe.h"
#include "AppController.h"
#include "domain/Validation.h"
#include "profile/ProfileStore.h"
#include "domain/TunPolicy.h"
#include "common/Async.h"
#include "common/AtomicFile.h"
#include "profile/BackupArchive.h"
#include "profile/RemoteBackup.h"
#include "profile/LocalBackup.h"
#include <QDir>
#include <QFileInfo>
#include <QCoreApplication>
#include <QTcpServer>
#include <QDateTime>
#include <algorithm>

namespace banapig {
void AppController::checkOfficialCore(Completion done) {
    if (state_.busy||state_.exiting||state_.readOnly) { done(Result::fail(localized("AppControllerCoreUpdate","Cannot check core versions right now"))); return; }
    officialCore_.check(std::move(done));
}
void AppController::downloadOfficialCore(Completion done) {
    if (officialCore_.release().isEmpty()||officialCore_.busy()) { done(Result::fail(localized("AppControllerCoreUpdate","Check the official stable release first"))); return; }
    if (!begin(localized("AppControllerCoreUpdate","Downloading and validating the official core"))) { done(Result::fail(localized("AppControllerCoreUpdate","The current operation has not finished"))); return; }
    const auto token=++corePreviewGeneration_; const auto store=store_;
    officialCore_.download([this,token,store,done=std::move(done)](Result result,QByteArray bytes) mutable {
        if (!result.ok) { finish(result); done(result); return; }
        runTask(this,[store,release=result.data,bytes=std::move(bytes)] {
            QByteArray executable; const auto checked=OfficialCoreSource::unpack(bytes,release,executable);
            return checked.ok?CoreUpdate::stageBytes(*store,executable):checked;
        },[this,token,expected=result.data.value("version").toString(),done=std::move(done)](Result staged) mutable {
            if (token!=corePreviewGeneration_||exitPending_) staged=Result::fail(localized("AppControllerCoreUpdate","Official core preflight cancelled; the current core was kept"));
            if (!staged.ok) { finish(staged); done(staged); return; }
            finish(Result::notice(localized("AppControllerCoreUpdate","Official download verified; checking an independent copy")));
            previewCoreUpdate(staged.data.value("path").toString(),std::move(done),expected);
        });
    });
}
void AppController::previewCoreUpdate(const QString& file,Completion done,const QString& expectedVersion,const QString& source) {
    if (state_.busy||state_.exiting||state_.readOnly) { done(Result::fail(localized("AppControllerCoreUpdate","Cannot check the core right now"))); return; } if (!begin(localized("AppControllerCoreUpdate","Checking a local core copy"))) { done(Result::fail(localized("AppControllerCoreUpdate","The current operation has not finished"))); return; }
    corePreview_={}; const auto token=++corePreviewGeneration_; const auto store=store_;
    auto complete=[this,done=std::move(done)](Result result) mutable { finish(result); done(result); };
    runTask(this,[store,file] { return CoreUpdate::stage(*store,file); },[this,token,store,complete,expectedVersion,source](Result staged) mutable {
        if (!staged.ok||token!=corePreviewGeneration_||exitPending_) { complete(staged.ok?Result::fail(localized("AppControllerCoreUpdate","Core preflight cancelled")):staged); return; }
        coreVersionProbe_->inspect(staged.data.value("path").toString(),[this,token,store,staged,complete,expectedVersion,source](Result version) mutable { if (!version.ok||token!=corePreviewGeneration_||exitPending_) { complete(version.ok?Result::fail(localized("AppControllerCoreUpdate","Core preflight cancelled")):version); return; }
            if (!expectedVersion.isEmpty()&&version.data.value("version").toString()!=expectedVersion) { complete(Result::fail(localized("AppControllerCoreUpdate","The executable version differs from the official asset declaration; application was blocked"))); return; }
        runTask(this,[store,staged] { return CoreUpdate::verify(store->root(),staged.data); },[this,token,staged,version,complete,expectedVersion,source](Result checked) mutable { if (!checked.ok||token!=corePreviewGeneration_||exitPending_) { complete(checked.ok?Result::fail(localized("AppControllerCoreUpdate","Core preflight cancelled")):checked); return; } corePreview_=staged.data; corePreview_["version"]=version.data.value("version"); corePreview_["source"]=source.isEmpty()?(expectedVersion.isEmpty()?QString("local"):QString("official")):source; corePreview_["token"]=newId(); complete({true,{},corePreview_}); });
        });
    });
}

void AppController::cancelCoreUpdatePreview() { ++corePreviewGeneration_; corePreview_={}; coreVersionProbe_->cancel(); officialCore_.cancel(); }

void AppController::cleanCoreCopies() {
    const OperationScope operation(this,OperationId::CoreUpdate);
    if (!begin(localized("AppControllerCoreUpdate","Cleaning up unused core copies"))) return; const auto store=store_; auto keep=QStringList{settings_.corePath,settings_.previousCorePath,corePreview_.value("path").toString()}; auto history=settings_.coreHistory; for (const auto& entry:history) keep.append(entry.path);
    runTask(this,[store,keep] { return CoreUpdate::clean(*store,keep); },[this,history](Result result) mutable {
        if (!result.ok) { finish(result); return; }
        // Only forget history whose copy is actually gone; anything kept stays selectable.
        history.erase(std::remove_if(history.begin(),history.end(),[](const CoreHistoryEntry& entry){ return !QFileInfo::exists(entry.path); }),history.end());
        if (history==settings_.coreHistory) { finish(result); return; }
        auto next=settings_; next.coreHistory=history; saveSnapshot(next,profiles_,[this,result](Result saved) { if (saved.ok) saved.data["removed"]=result.data.value("removed"); finish(saved); });
    });
}

void AppController::applyCoreUpdate(const QString& token) {
    const OperationScope operation(this, OperationId::CoreUpdate);
    if (token.isEmpty()||corePreview_.value("token").toString()!=token) { refuseOperation(Result::fail(localized("AppControllerCoreUpdate","Run core preflight again to confirm the version and hash"))); return; } if (settings_.tunEnabled&&corePreview_.value("sha256").toString()!=QString::fromLatin1(TunCoreSha256)) { refuseOperation(Result::fail(localized("AppControllerCoreUpdate","TUN supports only the bundled core. Disable TUN before applying another core; the service's pinned hash does not change automatically."))); return; } if (!begin(localized("AppControllerCoreUpdate","Validating and applying the core copy"))) return; const auto record=corePreview_; corePreview_={}; const auto store=store_; const auto previous=settings_; const bool running=core_.state()==CoreState::Running;
    protectMajorChange([this,store,record,previous,running] {
    runTask(this,[store,record,previous,running] { auto result=CoreUpdate::verify(store->root(),record); if (!result.ok) return result; const auto old=CoreUpdate::stage(*store,previous.corePath); if (!old.ok&&running) return Result::fail("Could not retain the current core copy: "+old.error); result.data=record; result.data["previous_path"]=old.ok&&old.data.value("path")!=record.value("path")?old.data.value("path"):QJsonValue(previous.previousCorePath); return result; },[this,store,running,previous](Result staged) {
        if (!staged.ok||exitPending_) { finish(staged.ok?Result::fail(localized("AppControllerCoreUpdate","Core update cancelled")):staged); return; } auto next=previous; next.corePath=staged.data.value("path").toString(); next.previousCorePath=staged.data.value("previous_path").toString(); next.coreHistory=appendedCoreHistory(previous.coreHistory,CoreHistoryEntry{staged.data.value("sha256").toString(),staged.data.value("version").toString(),next.corePath,staged.data.value("source").toString("rollback"),QDateTime::currentDateTimeUtc().toString(Qt::ISODate),qint64(staged.data.value("bytes").toDouble())}); const auto record=staged.data; const int index=profileIndex(settings_.activeProfile); const auto secret=createSecret(); const int port=chooseApiPort();
        if (port<=0) { finish(Result::fail(localized("AppControllerCoreUpdate","Local ephemeral ports are exhausted; close programs using local loopback ports and retry"))); return; }
        const auto validate=[this,store,next,record,running](PreparedProfile prepared) {
            if (!prepared.result.ok) { finish(prepared.result); return; }
            diagnostics_.setSecrets(prepared.secrets);
            checkPrepared(prepared,[this,store,next,record,running](PreparedProfile checked) mutable {
                const auto work=checked.workPath; const bool temporary=checked.profile.id.isEmpty();
                runTask(this,[store,record,work,temporary] { const auto verified=CoreUpdate::verify(store->root(),record); if (temporary) { const auto info=QFileInfo(work); const auto base=QFileInfo(store->root()).canonicalFilePath(); const auto canonical=info.canonicalFilePath(); if (!base.isEmpty()&&!info.isSymLink()&&info.fileName().startsWith("core-check-")&&QFileInfo(canonical).absolutePath().compare(base,Qt::CaseInsensitive)==0) QDir(canonical).removeRecursively(); } return verified; },[this,next,record,running,checked](Result stable) mutable {
                    if (!checked.result.ok||!stable.ok||exitPending_) { finish(!checked.result.ok?checked.result:!stable.ok?stable:Result::fail(localized("AppControllerCoreUpdate","Core update cancelled"))); return; }
                    if (!running) { saveSnapshot(next,profiles_,[this](Result saved) { finish(saved); }); return; }
                    const int index=profileIndex(checked.profile.id); if (index<0) { finish(Result::fail(localized("AppControllerCoreUpdate","The running subscription changed"))); return; } if (profiles_[index].candidate!=profiles_[index].active) checked.profile.candidate=profiles_[index].candidate; checked.expectedCoreVersion=record.value("version").toString(); transact(checked,next);
                });
            },next.corePath);
        };
        if (index>=0) { const auto profile=profiles_[index]; const auto version=profile.active.isEmpty()?profile.candidate:profile.active; const auto runtime=activationSettings(next,ActivationRuntime::PreserveObserved); runTask(this,[store,profile,version,runtime,port,secret] { return store->prepareExisting(profile,version,runtime,port,secret); },validate); }
        else runTask(this,[store,secret,port] { PreparedProfile prepared; prepared.workPath=store->root()+"/core-check-"+newId(); prepared.configPath=prepared.workPath+"/config.yaml"; prepared.secret=secret; prepared.apiPort=port; prepared.result=store->createPrivateDirectory(prepared.workPath); if (prepared.result.ok) prepared.result=writeAtomic(prepared.configPath,"mixed-port: 0\nallow-lan: false\nproxies: []\nrules: ['MATCH,DIRECT']\n"); return prepared; },validate);
    });
    });
}

}
