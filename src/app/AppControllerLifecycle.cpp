// CONTRACT owner=app layer=app
// invariant: exit waits for owned sessions and proxy recovery before releasing the application
// forbidden: dropping recovery intent or restoring an externally changed proxy
// lifecycle: shutdown invalidates pending generations and retains failed journals
// tests: engine, session_gate_tests, workflow_depth_tests
// spec: docs/architecture.md
#include "domain/LocalizedText.h"
#include "core/CoreVersionProbe.h"
#include "profile/YamlFields.h"
#include "profile/ProxyImpact.h"
#include "profile/VersionChanges.h"
#include "domain/RuleDraft.h"
#include "domain/Validation.h"
#include "domain/ProviderEdits.h"
#include "profile/ProviderPolicy.h"
#include "AppController.h"
#include "platform/ProxyCoordinator.h"
#include "profile/SubscriptionDownloader.h"
#include "common/Async.h"
#include "common/AtomicFile.h"
#include "profile/BackupArchive.h"
#include "profile/GeoData.h"
#include "domain/TunPolicy.h"
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDateTime>
#include <QJsonDocument>
#include <QUrlQuery>
#include <utility>
#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QRandomGenerator>
#include <QTcpServer>
#include <QNetworkProxy>
#include <QSet>
#include <yaml-cpp/yaml.h>
#include <QRegularExpression>
#include <QNetworkReply>

namespace banapig {
void AppController::handleCrash(const QString& error) {
    if (state_.exiting) return;
    state_.ready = false; proxies_ = {}; emit proxiesChanged();
    if (state_.busy) { crashPending_ = true; crashError_ = error; return; }
    if (!begin(localized("AppControllerLifecycle","The core failed; restoring the system proxy"))) return;
    const auto proxy = proxy_;
    runTask(this, [proxy] { return proxy->release(); }, [this, error](Result restored) {
        applyProxyObservation(restored);
        core_.stop([this, error, restored](Result stopped) {
            finish(Result::fail(error + (restored.ok ? "; system proxy checked/restored" : "; proxy recovery failed: " + restored.error)+(stopped.ok?QString():"; core/TUN stop is unconfirmed: "+stopped.error)));
            if (stopped.ok&&restored.ok && restartAttempts_ < 2 && !settings_.activeProfile.isEmpty() && !exitPending_) {
                ++restartAttempts_;
                QTimer::singleShot(1000, this, [this] {
                    if (state_.busy || state_.exiting || core_.state() == CoreState::Running) return;
                    const int i = profileIndex(settings_.activeProfile);
                    if (i >= 0 && begin(localized("AppControllerLifecycle","Restarting the core within the retry limit"))) prepareActivation(profiles_[i], profiles_[i].active, settings_,true,ActivationRuntime::LocalTools);
                });
            }
        });
    });
}
QString AppController::websiteNode(const QString& groupOrNode) const {
    if (!state_.ready) {
        const auto& directory=nodeDirectory(); const auto entry=directory.entries.constFind(groupOrNode);
        return directory.available && directory.profileId==state_.activeProfile && entry!=directory.entries.cend()
            && !entry->group && !QStringList{"Reject","RejectDrop","Pass"}.contains(entry->type)?groupOrNode:QString();
    }
    QString node=groupOrNode; QSet<QString> visited;
    for (int hop=0;hop<16 && !visited.contains(node);++hop) {
        visited.insert(node); const auto item=proxies_.value(node).toObject(); if (item.isEmpty()) return {};
        if (!item.value("all").isArray()) return QStringList{"Reject","RejectDrop","Pass"}.contains(item.value("type").toString())?QString():node;
        if (!QStringList{"Selector","URLTest","Fallback"}.contains(item.value("type").toString())) return {};
        node=item.value("now").toString(); if (node.isEmpty()) return {};
    }
    return {};
}
void AppController::setWebsiteTestsVisible(bool visible) { if (websiteTestsVisible_==visible) return; websiteTestsVisible_=visible; if (!visible) cancelWebsiteTests(); }
void AppController::startWebsiteTests(const QString& node,const QString& targetId) {
    bool targetKnown=targetId.isEmpty();
    for(const auto& target:websiteTests_.targets()) targetKnown|=target.id==targetId;
    if(!targetKnown) { refuseOperation(Result::fail(localized("AppControllerLifecycle","The test target does not exist")));return; }
    if (!websiteTestsVisible_ || state_.busy || state_.exiting || state_.readOnly || websiteNode(node)!=node || node.isEmpty()) {
        reportOperation(Result::fail(localized("AppControllerLifecycle","Select a test node in the current profile, or wait for the current operation to finish")),OperationId::Unspecified); return;
    }
    if (state_.ready) { websiteTests_.start(node,targetId); return; }
    websiteRequest_=WebsiteTestRequest{newId(),state_.activeProfile,node,targetId};
    const auto requestId=websiteRequest_->id;
    QTimer::singleShot(120000,this,[this,requestId] {
        if (!websiteRequest_ || websiteRequest_->id!=requestId) return;
        websiteRequest_.reset(); reportOperation(Result::fail(localized("AppControllerLifecycle","Test preparation timed out; retry"))); publish();
    });
    ensureLocalRuntime(true);
}
void AppController::selectWebsiteTestNode(const QString& node) {
    if (!websiteTestsVisible_ || state_.exiting || websiteNode(node)!=node || node.isEmpty()) return;
    websiteRequest_.reset();
    websiteTests_.selectNode(node);
}
void AppController::cancelWebsiteTests() { const bool pending=websiteRequest_.has_value(); websiteRequest_.reset(); websiteTests_.cancel(); if (pending) publish(); }
void AppController::clearWebsiteTests() { cancelWebsiteTests(); websiteTests_.clear(); }
void AppController::updateWebsiteTargets(const QJsonArray& targets) {
    const OperationScope operation(this, OperationId::WebsiteTargetsSave);
    const auto valid = WebsiteTests::validateTargets(targets); if (!valid.ok) { refuseOperation(valid); return; }
    if (!begin(localized("AppControllerLifecycle","Saving test targets"))) return;
    auto next = settings_; next.websiteTargets = targets; saveSnapshot(next,profiles_,[this](Result result) { finish(result); });
}
void AppController::requestExit() {
    if (state_.exiting) return;
    cancelWebsiteTests();
    cancelTests();
    groupDelayTests_.cancel();
    if (state_.busy) {
        cancelProfileBatch();
        exitPending_ = true; officialCore_.cancel(); downloader_->cancel(); core_.cancelValidation(); coreVersionProbe_->cancel(); cancelRemoteBackup();
        return;
    }
    if (sessionGate().leaseHeld) {
        if (!begin(localized("AppControllerLifecycle","Confirming WireGuard route cleanup"),false,true)) return;
        wireGuard_.stop([this](Result clean) {
            finish(clean);
            if (clean.ok) QTimer::singleShot(0,this,&AppController::requestExit);
        });
        return;
    }
    cancelTrayTests(); websiteTests_.clear(); state_.exiting = true; state_.busy = true; ++state_.generation; health_.stop(); api_.cancelAll(); downloader_->cancel();
    maintenance_.setEnabled(false); providerTimer_.stop();
    publish(); emit operationStarted(Result::notice(localized("AppControllerLifecycle","Restoring the proxy and exiting")));
    const auto proxy = proxy_;
    runTask(this, [proxy] { return proxy->release(); }, [this](Result r) {
        applyProxyObservation(r);
        if (!r.ok && !r.data.value("conflict").toBool()) {
            state_.exiting = false;
            if (core_.state() == CoreState::Running && !smoke_) health_.start(15000);
            maintenance_.setEnabled(!smoke_ && !readOnly_); configureProviderMaintenance(); updateDiagnosticStream();
            finish(Result::fail("Recovery before exit failed; runtime state was kept: " + r.error)); return;
        }
        if (!r.ok) diagnostics_.append("error", "Exit recovery: " + r.errorMessage().renderEnglish());
        core_.stop([this](Result r) {
            if (!r.ok) { state_.exiting=false; maintenance_.setEnabled(!smoke_&&!readOnly_); configureProviderMaintenance(); finish(Result::fail("Core/TUN cleanup before exit is unconfirmed; retry. The recovery marker was kept: "+r.error)); return; }
            // 退出前落盘账本（含最后一次采样），完成后再通知界面退出。
            flushTrafficLedgerBeforeExit();
        });
    });
}
}
