#include "domain/LocalizedText.h"
// CONTRACT owner=app layer=app
// invariant: downloaded candidate, active and last-good snapshots remain distinct
// forbidden: overwriting source or active content during candidate preparation
// lifecycle: worker preparation is bound to the current operation before publication
// tests: engine, geo_dependency_tests, ui_components
// spec: docs/architecture.md
#include "profile/YamlFields.h"
#include "domain/Validation.h"
#include "profile/ProxyImpact.h"
#include "profile/VersionChanges.h"
#include "domain/RuleDraft.h"
#include "domain/ProviderEdits.h"
#include "profile/ProviderPolicy.h"
#include "profile/NodeLinks.h"
#include "AppController.h"
#include "AutomaticDownload.h"
#include "platform/ProxyCoordinator.h"
#include "profile/ProfileStore.h"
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
#include <QSet>
#include <yaml-cpp/yaml.h>
#include <QRegularExpression>
#include <QNetworkReply>


namespace banapig {
void AppController::stageSource(Profile profile, QByteArray source) {
    rememberPrivateSource(profile);
    const auto generation = state_.generation; const auto store = store_; const auto settings = settings_;
    const auto port = chooseApiPort(); const auto secret = createSecret();
    if (port<=0) { finish(Result::fail(localized("AppControllerProfiles","Local ephemeral ports are exhausted; close programs using local loopback ports and retry"))); return; }
    runTask(this, [store, profile, source, settings, port, secret]() mutable {
        profile.sourceHash = QString::fromLatin1(QCryptographicHash::hash(source, QCryptographicHash::Sha256).toHex());
        profile.lastUpdateAttempt = QDateTime::currentDateTimeUtc().toString(Qt::ISODate); profile.updateError.clear();
        return store->prepare(profile, source, settings, port, secret);
    },
        [this, generation](PreparedProfile prepared) {
            if (generation != state_.generation) return;
            checkPrepared(prepared, [this](PreparedProfile checked) {
                if (!checked.result.ok) { finish(checked.result); return; }
                auto next = profiles_; const int i = profileIndex(checked.profile.id);
                if (i < 0) next.append(checked.profile); else next[i] = checked.profile;
                auto settings = settings_;
                if (settings.activeProfile.isEmpty() && i < 0) settings.activeProfile = checked.profile.id;
                saveSnapshot(settings, next, [this](Result r) { finish(r); if (r.ok) QTimer::singleShot(0,this,[this] { ensureLocalRuntime(); }); });
            });
        });
}

void AppController::importUrl(const QString& name, const QUrl& url, const DownloadPolicy& policy) {
    const OperationScope operation(this, OperationId::ProfileImport);
    if (!policy.valid()) { refuseOperation(Result::fail(localized("AppControllerProfiles","Invalid download policy: timeout must be 5-120 seconds and User-Agent must be single-line ASCII"))); return; }
    if (!begin(localized("AppControllerProfiles","Downloading the subscription"))) return;
    Profile profile; profile.id = newId(); profile.name = name.trimmed().isEmpty() ? url.host() : name.trimmed().left(120);
    profile.sourceType = "url"; profile.source = url.toString(QUrl::FullyEncoded);
    profile.download = policy;
    downloadProfileSource(profile, url, [this, profile](Result r, QByteArray bytes) mutable { if (!r.ok) finish(r); else { profile.subscriptionInfo = r.data.value("subscription_info").toObject(); stageSource(profile, bytes); } });
}

void AppController::importFile(const QString& name, const QString& path, const QString& replaceId) {
    const OperationScope operation(this, OperationId::ProfileImport);
    if (!begin(localized("AppControllerProfiles","Importing a local profile"))) return;
    struct Input { Result result; QByteArray bytes; bool wireGuard = false, yaml = false; };
    runTask(this, [path] {
        Input input;
        input.result = readFile(path, input.bytes);
        if (!input.result.ok) return input;
        const auto suffix = QFileInfo(path).suffix().toLower();
        input.wireGuard = hasWireGuardHeader(input.bytes);
        input.yaml = !input.wireGuard && (suffix == "yaml" || suffix == "yml");
        if (!input.wireGuard && suffix == "conf") {
            if (input.bytes.size() <= WireGuardConfig::sourceLimit) {
                try { input.yaml = YAML::Load(input.bytes.toStdString()).IsMap(); }
                catch (const YAML::Exception&) { }
            }
            input.wireGuard = !input.yaml;
        }
        return input;
    }, [this, name, path, replaceId](Input input) {
        const QFileInfo file(path);
        if (!input.result.ok) {
            if (QStringList{"yaml","yml"}.contains(file.suffix().toLower()) && profileIndex(replaceId) >= 0)
                sourceUpdateId_ = replaceId;
            finish(input.result);
            return;
        }
        const auto displayName = (name.trimmed().isEmpty() ? file.completeBaseName() : name.trimmed()).left(120);
        if (input.wireGuard) {
            const auto existing = std::find_if(wireGuardProfiles_.cbegin(), wireGuardProfiles_.cend(),
                [&](const auto& profile) { return profile.id == replaceId; });
            if (!replaceId.isEmpty() && existing == wireGuardProfiles_.cend()) {
                finish(Result::fail(localized("AppControllerProfiles","Choose a file matching the original profile type")));
                return;
            }
            storeWireGuardCandidate(existing == wireGuardProfiles_.cend() ? displayName : existing->name,
                std::move(input.bytes), replaceId, existing == wireGuardProfiles_.cend() ? QString{} : existing->candidate);
            return;
        }
        if (!input.yaml) {
            finish(Result::fail(localized("AppControllerProfiles","Choose a Mihomo YAML or WireGuard CONF file"))); return;
        }
        const int i = profileIndex(replaceId);
        if (!replaceId.isEmpty() && i < 0) { finish(Result::fail(localized("AppControllerProfiles","Choose a file matching the original profile type"))); return; }
        Profile profile;
        if (i >= 0) profile = profiles_[i]; else { profile.id = newId(); profile.name = displayName; }
        profile.sourceType = "file"; profile.source = path;
        profile.subscriptionInfo = {}; sourceUpdateId_ = replaceId;
        stageSource(profile, std::move(input.bytes));
    });
}

void AppController::previewWireGuardText(const QByteArray& source, Completion done) {
    if (source.isEmpty() || source.size() > WireGuardConfig::sourceLimit) {
        cancelWireGuardPreview();
        done(Result::fail(localized("AppControllerProfiles","WireGuard configuration must be nonempty and within 128 KiB")));
        return;
    }
    previewWireGuardSource({}, source, std::move(done));
}

void AppController::previewWireGuardFile(const QString& path, Completion done) {
    if (path.isEmpty()) { cancelWireGuardPreview(); done(Result::fail(localized("AppControllerProfiles","Choose a WireGuard configuration file"))); return; }
    previewWireGuardSource(path, {}, std::move(done));
}

void AppController::previewWireGuardSource(QString path, QByteArray source, Completion done) {
    if (state_.exiting || wireGuardPreviewPending_) { done(Result::fail(localized("AppControllerProfiles","Cannot preview the WireGuard configuration right now"))); return; }
    cancelWireGuardPreview();
    const auto epoch = wireGuardPreviewEpoch_;
    wireGuardPreviewPending_ = true;
    struct Preview { Result result; QByteArray bytes; };
    runTask(this, [path = std::move(path), source = std::move(source)]() mutable {
        if (!path.isEmpty()) {
            const Result unreadable{false,QCoreApplication::translate("AppControllerProfiles","The configuration file is unreadable"),{{"file_read_failed",true}}};
            QFile file(path);
            if (!file.open(QIODevice::ReadOnly)) return Preview{unreadable,{}};
            source=file.read(WireGuardConfig::sourceLimit+1);
            if (file.error()!=QFileDevice::NoError) {
                source.fill('\0');
                return Preview{unreadable,{}};
            }
            const bool native=hasWireGuardHeader(QByteArrayView(source).first(qMin(source.size(),WireGuardConfig::sourceLimit)));
            if (!native) {
                const auto suffix=QFileInfo(path).suffix().toLower();
                bool mihomo=suffix=="yaml"||suffix=="yml";
                if (!mihomo&&suffix=="conf"&&source.size()<=WireGuardConfig::sourceLimit) {
                    try { mihomo=YAML::Load(source.toStdString()).IsMap(); }
                    catch (const YAML::Exception&) { }
                }
                if (mihomo) { source.fill('\0'); return Preview{{true,{},{{"kind","mihomo"}}},{}}; }
            }
        }
        WireGuardConfig config;
        auto result = parseWireGuard(source, config);
        if (!result.ok) { source.fill('\0'); return Preview{std::move(result), {}}; }
        const auto dns=checkWireGuardSplitDns(config);
        if(!dns.ok)result.data["connection_warning"]=dns.error;
        return Preview{std::move(result), std::move(source)};
    }, [this, epoch, done = std::move(done)](Preview preview) {
        wireGuardPreviewPending_ = false;
        if (state_.exiting || epoch != wireGuardPreviewEpoch_) {
            preview.bytes.fill('\0');
            done(Result::fail(localized("AppControllerProfiles","WireGuard preview cancelled")));
            return;
        }
        if (preview.result.ok && !preview.bytes.isEmpty()) {
            constexpr int lifetimeMs = 120000;
            wireGuardPreviewBytes_ = std::move(preview.bytes);
            wireGuardPreviewToken_ = newId();
            wireGuardPreviewDeadline_ = QDeadlineTimer(lifetimeMs);
            preview.result.data["preview_token"] = wireGuardPreviewToken_;
            QTimer::singleShot(lifetimeMs, this, [this, epoch] {
                if (epoch == wireGuardPreviewEpoch_) cancelWireGuardPreview();
            });
        }
        if (preview.result.data.value("file_read_failed").toBool())
            reportOperation(preview.result,OperationId::ProfileImport);
        done(std::move(preview.result));
    });
}

void AppController::saveWireGuardPreview(const QString& name, const QString& token,
                                        const QString& id, const QString& expectedCandidate) {
    const OperationScope operation(this, OperationId::ProfileImport);
    if (!begin(localized("AppControllerProfiles","Saving the WireGuard profile"))) return;
    if (token.isEmpty() || token != wireGuardPreviewToken_ || wireGuardPreviewDeadline_.hasExpired()) {
        if (wireGuardPreviewDeadline_.hasExpired()) cancelWireGuardPreview();
        finish(Result::fail(localized("AppControllerProfiles","The WireGuard preview expired; preview it again")));
        return;
    }
    auto bytes = std::move(wireGuardPreviewBytes_);
    cancelWireGuardPreview();
    storeWireGuardCandidate(name.trimmed().isEmpty() ? QString(QCoreApplication::translate("AppControllerProfiles","WireGuard tunnel")) : name, std::move(bytes), id, expectedCandidate);
}

void AppController::cancelWireGuardPreview() {
    ++wireGuardPreviewEpoch_;
    wireGuardPreviewToken_.clear();
    wireGuardPreviewBytes_.fill('\0');
    wireGuardPreviewBytes_.clear();
}

void AppController::storeWireGuardCandidate(const QString& name, QByteArray source, const QString& id,
                                            const QString& expectedCandidate) {
    if (!wireGuardStoreError_.isEmpty()) { finish(Result::fail(wireGuardStoreError_)); return; }
    if (source.size() > WireGuardConfig::sourceLimit) { finish(Result::fail(localized("AppControllerProfiles","WireGuard configuration exceeds 128 KiB"))); return; }
    const auto store = wireGuardStore_;
    runTask(this, [store, name, source = std::move(source), id, expectedCandidate]() mutable {
        auto saved = store->saveCandidate(name, source, id, expectedCandidate);
        source.fill('\0');
        return saved;
    }, [this](WireGuardCatalog saved) {
        if (!saved.result.ok) { finish(saved.result); return; }
        wireGuardProfiles_ = std::move(saved.profiles);
        emit profilesChanged();
        finish(Result::notice(localized("AppControllerProfiles","WireGuard profile saved")));
    });
}

void AppController::previewNodeLinks(const QString& text,const QStringList& reserved,Completion done) {
    if (nodeLinksPreviewPending_||state_.exiting) { done(Result::fail(localized("NodeLinkParser","Node links are being checked or the application is exiting. Try again later"))); return; }
    if (text.size()>64*1024||reserved.size()>20000) { done(Result::fail(localized("NodeLinkParser","Node links or reserved names exceed the limit"))); return; }
    nodeLinksPreviewPending_=true;
    runTask(this,[text,reserved] { return NodeLinks::parse(text,reserved); },[this,done=std::move(done)](Result result) mutable {
        nodeLinksPreviewPending_=false; done(state_.exiting?Result::fail(localized("NodeLinkParser","Exiting; preview discarded")):std::move(result));
    });
}

void AppController::importNodeLinks(const QString& name,const QString& text) {
    const OperationScope operation(this, OperationId::ProfileImport);
    if (text.size()>64*1024) { refuseOperation(Result::fail(localized("AppControllerProfiles","Node links exceed 64 KiB"))); return; }
    if (!begin(localized("AppControllerProfiles","Validating node links"))) return;
    Profile profile; profile.id=newId(); profile.name=name.trimmed().isEmpty()?QString(QCoreApplication::translate("AppControllerProfiles","Node links")):name.trimmed().left(120); profile.sourceType="file";
    runTask(this,[text] { return NodeLinks::parse(text); },[this,profile](Result result) {
        if (!result.ok) { finish(result); return; }
        stageSource(profile,result.data.value("yaml").toString().toUtf8());
    });
}

void AppController::downloadProfileSource(const Profile& profile, const QUrl& url, std::function<void(Result, QByteArray)> done, qint64 maximumBytes) {
    rememberPrivateSource(profile);
    if(profile.download.route=="auto") {
        automaticDownload(this,profile.download,state_.ready&&core_.processId()>0,
            [this,profile,url,maximumBytes](const DownloadPolicy& policy,auto complete) {
                auto request=profile;request.download=policy;
                if(policy.route=="auto")downloader_->download(url,std::move(complete),policy,0,maximumBytes);
                else downloadProfileSource(request,url,std::move(complete),maximumBytes);
            },std::move(done));return;
    }
    // 只有 core 路由需要应用内核；system/custom 由下载器自行处理代理。
    if (profile.download.route != "core") { downloader_->download(url, std::move(done), profile.download,0,maximumBytes); return; }
    if (!state_.ready || core_.processId() <= 0) { done({false,QCoreApplication::translate("AppControllerProfiles","The core is not running; start the proxy or choose the system/custom proxy download route"),{{"route_unavailable",true}}}, {}); return; }
    const auto generation = state_.generation; const auto platform = platform_; const auto pid = core_.processId(); const int port = settings_.mixedPort;
    runTask(this, [platform, pid, port] { return platform->ownsTcpPort(pid, port); }, [this, profile, url, port, generation, maximumBytes, done = std::move(done)](Result observed) mutable {
        if (generation != state_.generation || !state_.ready || !observed.ok || !observed.data.value("owned").toBool()) { done({false,QCoreApplication::translate("AppControllerProfiles","The local proxy identity could not be confirmed; no subscription request was sent"),{{"route_unavailable",true}}}, {}); return; }
        downloader_->download(url, std::move(done), profile.download, port,maximumBytes);
    });
}

void AppController::updateProfile(const QString& id) {
    const OperationScope operation(this, OperationId::ProfileUpdate);
    refreshSource(id, false);
}
QString AppController::profileUpdateId() const { return sourceUpdateId_; }

void AppController::updateProfilesBatch(const QStringList& ids) {
    const OperationScope operation(this, OperationId::ProfileBatch);
    // 批量回执按 ProfileBatch 归属落到订阅页聚合提示；逐项进度另经 profileBatchChanged 更新。
    QStringList unique;
    for (const auto& id:ids) { if (profileIndex(id)<0 || unique.size()>=256) { refuseOperation(Result::fail(localized("AppControllerProfiles","The batch contains invalid subscriptions or exceeds 256 items"))); return; } if (!unique.contains(id)) unique.append(id); }
    if (unique.isEmpty() || !begin(localized("AppControllerProfiles","Batch updating subscription candidates"))) return;
    profileBatchActive_=true; profileBatchCancelled_=false; profileBatchQueue_=unique;
    profileBatch_={{"active",true},{"cancel_requested",false},{"ids",QJsonArray::fromStringList(unique)},
                   {"total",unique.size()},{"results",QJsonArray{}}}; emit profileBatchChanged();
    QTimer::singleShot(0,this,&AppController::runProfileBatch);
}

void AppController::cancelProfileBatch() {
    if (!profileBatchActive_ || profileBatchCancelled_) return;
    profileBatchCancelled_=true; profileBatch_["cancel_requested"]=true; emit profileBatchChanged();
}

void AppController::runProfileBatch() {
    if (!profileBatchActive_ || !profileBatchCurrent_.isEmpty()) return;
    if (profileBatchCancelled_ || exitPending_ || profileBatchQueue_.isEmpty()) {
        profileBatch_["active"]=false; profileBatch_["skipped"]=profileBatchQueue_.size(); profileBatch_["cancelled"]=profileBatchCancelled_||exitPending_; profileBatchQueue_.clear(); profileBatchActive_=false;
        const auto rows=profileBatch_.value("results").toArray(); int failed=0; for (const auto& row:rows) if (!row.toObject().value("ok").toBool()) ++failed;
        backgroundOperation_=false; emit profileBatchChanged(); transactionOperation_=OperationId::ProfileBatch; finish(Result::notice(localized("AppControllerProfiles","Subscription update finished: %1 checked, %2 failed, %3 skipped").arg(rows.size()).arg(failed).arg(profileBatch_.value("skipped").toInt()))); return;
    }
    profileBatchCurrent_=profileBatchQueue_.takeFirst(); profileBatch_["current"]=profileBatchCurrent_; emit profileBatchChanged();
    profileBatchDispatch_=true; refreshSource(profileBatchCurrent_,true); profileBatchDispatch_=false;
}

QJsonObject AppController::profileMaintenance(const QString& id) const {
    const auto i=profileIndex(id); if (i<0) return {}; const auto& p=profiles_[i];
    auto value=maintenance_.status(id); value["name"]=p.name; value["source"]=p.source; value["source_type"]=p.sourceType; value["automatic"]=p.autoUpdate; value["hours"]=p.updateIntervalHours; value["download"]=p.download.toJson(); return value;
}

void AppController::editProfileSource(const QString& id,const QString& name,const QString& source,bool automatic,int hours,const DownloadPolicy& policy,const QJsonObject& expected) {
    const auto i=profileIndex(id); if (i<0) { reportOperation(Result::fail(localized("AppControllerProfiles","The subscription no longer exists")),OperationId::Unspecified); return; }
    const auto current=profileMaintenance(id);
    for (const auto& key:{"name","source","source_type","automatic","hours","download"}) if (expected.value(key)!=current.value(key)) { reportOperation(Result::fail(localized("AppControllerProfiles","Subscription settings changed; reopen the editor")),OperationId::Unspecified); return; }
    const auto input=source.trimmed();
    const bool localSnapshot=profiles_[i].sourceType=="file"&&profiles_[i].source.isEmpty()&&input.isEmpty()&&!automatic;
    if (name.trimmed().isEmpty() || name.size()>120 || (input.isEmpty()&&!localSnapshot) || input.size()>4096 || hours<1 || hours>168 || !policy.valid()) { reportOperation(Result::fail(localized("AppControllerProfiles","Check the name, source, update interval and download settings")),OperationId::Unspecified); return; }
    if (profiles_[i].sourceType=="file" && !localSnapshot && !QStringList{"yml","yaml"}.contains(QFileInfo(input).suffix().toLower())) { reportOperation(Result::fail(localized("AppControllerProfiles","A local source must be a YAML file")),OperationId::Unspecified); return; }
    if (!begin(localized("AppControllerProfiles","Saving subscription source and maintenance settings"))) return;
    auto profile=profiles_[i]; profile.name=name.trimmed(); profile.source=input; profile.autoUpdate=automatic; profile.updateIntervalHours=hours; profile.download=policy;
    if (input==profiles_[i].source) { auto next=profiles_; next[i]=profile; saveSnapshot(settings_,next,[this](Result r) { finish(r); }); return; }
    rememberPrivateSource(profile); profile.subscriptionInfo={};
    if (profile.sourceType=="url") { downloadProfileSource(profile,QUrl(input),[this,profile](Result r,QByteArray bytes) mutable { if (!r.ok) finish(r); else { profile.subscriptionInfo=r.data.value("subscription_info").toObject(); stageSource(profile,bytes); } }); return; }
    struct Input { Result result; QByteArray bytes; };
    runTask(this,[input] { Input r; r.result=readFile(input,r.bytes); return r; },[this,profile](Input r) { if (!r.result.ok) finish(r.result); else stageSource(profile,r.bytes); });
}

void AppController::moveProfile(const QString& id,int direction) {
    const auto i=profileIndex(id),target=i+direction;
    if(i<0||qAbs(direction)!=1||target<0||target>=profiles_.size())return;
    QStringList expected;for(const auto& profile:profiles_)expected.append(profile.id);
    auto next=expected;next.move(i,target);reorderProfiles(next,expected);
}
void AppController::reorderProfiles(const QStringList& ids,const QStringList& expected) {
    QStringList actual;for(const auto& profile:profiles_)actual.append(profile.id);
    if(expected!=actual||ids.size()!=actual.size()||QSet<QString>(ids.cbegin(),ids.cend())!=QSet<QString>(actual.cbegin(),actual.cend())) {
        refuseOperation(Result::fail(localized("AppControllerProfiles","The profile list changed; retry reordering")));return;
    }
    if(ids==actual)return;
    if(!beginPreferences(localized("AppControllerProfiles","Reordering profiles")))return;
    QVector<Profile> next;next.reserve(profiles_.size());for(const auto& id:ids)next.append(profiles_[profileIndex(id)]);
    saveSnapshot(settings_,next,[this](Result result) {finish(result);});
}

void AppController::refreshSource(const QString& id, bool background) {
    const OperationScope operation(this, OperationId::ProfileUpdate);
    const int i = profileIndex(id);
    if (i < 0) { refuseOperation(Result::fail(localized("AppControllerProfiles","The subscription does not exist"))); return; }
    if (!begin(localized("AppControllerProfiles","Updating the subscription candidate; the running version is unchanged"), background)) return;
    sourceUpdateId_ = id;
    publish();
    auto profile = profiles_[i];
    if (profile.source.isEmpty()) { finish(Result::fail(localized("AppControllerProfiles","The local snapshot has no external source; edit nodes or choose a different source file"))); return; }
    if (profile.sourceType == "file") {
        struct Input { Result result; QByteArray bytes; bool unchanged = false; };
        runTask(this, [profile] {
            Input input; input.result = readFile(profile.source, input.bytes);
            input.unchanged = input.result.ok && QString::fromLatin1(QCryptographicHash::hash(input.bytes, QCryptographicHash::Sha256).toHex()) == profile.sourceHash;
            return input;
        }, [this, profile, background](Input input) {
            if (!input.result.ok) { finish(input.result); return; }
            if (!input.unchanged) { stageSource(profile, input.bytes); return; }
            if (background && !profileBatchActive_ && profile.updateError.isEmpty()) { finish({}); return; }
            auto next = profiles_; const int i = profileIndex(profile.id); next[i].updateError.clear(); next[i].lastUpdateAttempt=QDateTime::currentDateTimeUtc().toString(Qt::ISODate);
            saveSnapshot(settings_, next, [this](Result r) { finish(r); });
        }); return;
    }
    downloadProfileSource(profile, QUrl(profile.source), [this, profile](Result r, QByteArray source) mutable { if (!r.ok) finish(r); else { profile.subscriptionInfo = r.data.value("subscription_info").toObject(); stageSource(profile, source); } });
}

void AppController::updateProfilePolicy(const QString& id, bool automatic, int intervalHours, std::optional<DownloadPolicy> policy) {
    const int i = profileIndex(id);
    if (i < 0 || intervalHours < 1 || intervalHours > 168) { reportOperation(Result::fail(localized("AppControllerProfiles","The update interval must be 1-168 hours")),OperationId::Unspecified); return; }
    if (policy && !policy->valid()) { reportOperation(Result::fail(localized("AppControllerProfiles","Invalid download policy: timeout must be 5-120 seconds and User-Agent must be single-line ASCII")),OperationId::Unspecified); return; }
    if (automatic&&profiles_[i].source.isEmpty()) { reportOperation(Result::fail(localized("AppControllerProfiles","The local snapshot has no external source; automatic updates cannot be enabled")),OperationId::Unspecified); return; }
    if (!begin(localized("AppControllerProfiles","Saving the subscription update policy"))) return;
    auto next = profiles_; next[i].autoUpdate = automatic; next[i].updateIntervalHours = intervalHours;
    if (policy) next[i].download = *policy;
    saveSnapshot(settings_, next, [this](Result r) { finish(r); });
}

void AppController::runMaintenance() {
    if (smoke_ || readOnly_ || state_.busy || state_.exiting || exitPending_) return;
    const auto id = maintenance_.takeDue(); if (!id.isEmpty()) refreshSource(id, true); else runRemoteMaintenance();
}

void AppController::inspectProfileCompatibility(const QString& id, Completion done) {
    const int index = profileIndex(id);
    if (index < 0 || compatibilityPending_ || state_.exiting) { done(Result::fail(localized("AppControllerProfiles","The subscription is unavailable or a report is being generated"))); return; }
    const auto profile = profiles_[index];
    const auto path = store_->versionRoot(id, profile.candidate.isEmpty() ? profile.active : profile.candidate);
    if (path.isEmpty()) { done(Result::fail(localized("AppControllerProfiles","There is no profile version to inspect"))); return; }
    compatibilityPending_ = true;
    const auto settings = settings_; const auto generation = state_.generation;
    runTask(this, [path, profile, settings] {
        QByteArray source; auto read = readFile(path + "/source.yaml", source); if (!read.ok) return read;
        return ConfigBuilder::buildProfile(source, settings, settings.mixedPort == 19090 ? 19091 : 19090, QString(64, 'x'), profile).result;
    }, [this, generation, done = std::move(done)](Result report) mutable {
        compatibilityPending_ = false;
        done(generation == state_.generation && !state_.exiting ? report : Result::fail(localized("AppControllerProfiles","The profile changed; inspect it again")));
    });
}

void AppController::inspectProviders(const QString& id, Completion done, bool runningVersion) {
    const int index = profileIndex(id);
    if (index < 0 || providersPending_ || state_.exiting) { done(Result::fail(localized("AppControllerProfiles","The subscription is unavailable or its provider list is being read"))); return; }
    providersPending_ = true; const auto profile = profiles_[index]; const auto settings = settings_; const auto store = store_; const auto generation = state_.generation;
    const auto version = runningVersion ? profile.active : profile.candidate.isEmpty() ? profile.active : profile.candidate;
    runTask(this, [store, profile, version, settings] { return store->inspectProviders(profile, version, settings); }, [this, id, generation, version, runningVersion, done = std::move(done)](Result result) mutable {
        providersPending_ = false;
        if (generation != state_.generation || state_.exiting) { done(Result::fail(localized("AppControllerProfiles","The profile changed; refresh the list"))); return; }
        auto rows = result.data.value("providers").toArray();
        const int profileIndexValue=profileIndex(id); if (!runningVersion&&result.ok&&profileIndexValue>=0) { const auto policies=profiles_[profileIndexValue].providerPolicies; for (auto it=policies.begin();it!=policies.end();++it) { bool found=false; for (const auto& value:rows) found|=value.toObject().value("id")==it.key(); if (!found) rows.append(QJsonObject{{"id",it.key()},{"name",QCoreApplication::translate("AppControllerProfiles","Unreferenced policy \u00b7 ")+it.key().mid(10,8)},{"type","orphan"},{"status",QCoreApplication::translate("AppControllerProfiles","Not in the candidate; the policy can be removed")}}); } }
        for (int i = 0; i < rows.size(); ++i) { auto row = rows[i].toObject(); const auto key = id + '/' + row.value("id").toString(); const auto error = runningVersion ? QString() : providerErrors_.value(key, providerErrors_.value(id + "/kind:" + row.value("kind").toString(), providerErrors_.value(id + "/*"))); if (!error.isEmpty()) row["error"] = error; const auto index=profileIndex(id); const auto policy=index>=0?profiles_[index].providerPolicies.value(row.value("id").toString()).toObject():QJsonObject{}; const auto attempt=providerAttempts_.value(key); row["policy"]=policy; row["maintenance"]=attempt; row["next_update"]=providerNextDue(policy,row.value("updated_utc").toString(),attempt).toString(Qt::ISODate); rows[i] = row; }
        result.data["providers"] = rows; result.data["version"]=version; result.data["scope"]=runningVersion?"active":"candidate"; done(result);
    });
}

void AppController::inspectProfileChanges(const QString& id, Completion done) {
    const int index=profileIndex(id); if (index<0||state_.exiting||profileChangesPending_) { done(Result::fail(localized("AppControllerProfiles","The subscription is unavailable or a version comparison is pending; retry later"))); return; }
    profileChangesPending_=true; const auto profile=profiles_[index]; const auto store=store_; const auto generation=state_.generation;
    runTask(this,[store,profile] { return VersionChanges::inspect(*store,profile); },[this,id,profile,generation,done=std::move(done)](Result result) mutable { profileChangesPending_=false; const auto index=profileIndex(id); if (state_.exiting||generation!=state_.generation||index<0||profiles_[index].active!=profile.active||profiles_[index].candidate!=profile.candidate) done(Result::fail(localized("AppControllerProfiles","The version changed; compare it again"))); else done(result); });
}

void AppController::refreshProviders(const QString& id, const QString& providerId,bool background) {
    const int index = profileIndex(id); if (index < 0 || providerId.isEmpty()) { reportOperation(Result::fail(localized("AppControllerProfiles","Select a subscription and a remote provider")),OperationId::Unspecified); return; }
    if (!begin(localized("AppControllerProfiles","Refreshing provider candidates; the running snapshot is unchanged"),background)) return;
    if (providerAttempts_.size()>=1024) providerAttempts_.erase(providerAttempts_.begin()); auto attempt=providerAttempts_.value(id+'/'+providerId); attempt["last_attempt"]=QDateTime::currentDateTimeUtc().toString(Qt::ISODate); providerAttempts_[id+'/'+providerId]=attempt;
    const auto profile = profiles_[index]; const auto store = store_; const auto settings = settings_; const int port = chooseApiPort(); const auto secret = createSecret();
    if (port<=0) { finish(Result::fail(localized("AppControllerProfiles","Local ephemeral ports are exhausted; close programs using local loopback ports and retry"))); return; }
    runTask(this, [store, profile, settings, port, secret, providerId] { return store->prepareExisting(profile, profile.candidate, settings, port, secret, true, {providerId}); }, [this, id, providerId](PreparedProfile prepared) {
        QStringList requested; for (const auto& value:prepared.result.data.value("providers").toArray()) { const auto key=value.toObject().value("path").toString(); requested.append(key); if (providerAttempts_.size()>=1024&&!providerAttempts_.contains(id+'/'+key)) providerAttempts_.erase(providerAttempts_.begin()); auto attempt=providerAttempts_.value(id+'/'+key); attempt["last_attempt"]=QDateTime::currentDateTimeUtc().toString(Qt::ISODate); providerAttempts_[id+'/'+key]=attempt; }
        checkPrepared(prepared, [this, id, providerId,requested](PreparedProfile checked) {
            if (!checked.result.ok) {
                if (providerErrors_.size() >= 256) providerErrors_.clear();
                providerErrors_[id + '/' + providerId] = diagnostics_.sanitize(checked.result.error).left(512); if (requested.isEmpty()) completeProviderRefresh(id,providerId,checked.result); else for (const auto& key:requested) completeProviderRefresh(id,key,checked.result); finish(checked.result); return;
            }
            auto next = profiles_; const int index = profileIndex(id); if (index < 0) { finish(Result::fail(localized("AppControllerProfiles","The subscription changed"))); return; } next[index] = checked.profile;
            saveSnapshot(settings_, next, [this, id, providerId,requested](Result result) {
                if (requested.isEmpty()) completeProviderRefresh(id,providerId,result); else for (const auto& key:requested) completeProviderRefresh(id,key,result);
                if (result.ok) { for (const auto& key:requested) providerErrors_.remove(id+'/'+key); if (providerId == "*") { const auto keys = providerErrors_.keys(); for (const auto& key : keys) if (key.startsWith(id + '/')) providerErrors_.remove(key); } else providerErrors_.remove(id + '/' + providerId); }
                finish(result);
            });
        });
    });
}

void AppController::completeProviderRefresh(const QString& id,const QString& providerId,const Result& result) {
    auto attempt=providerAttempts_.value(id+'/'+providerId); const auto now=QDateTime::currentDateTimeUtc();
    if (result.ok) { attempt["failures"]=0; attempt.remove("retry_at"); attempt.remove("error"); }
    else { const int failures=qMin(5,attempt.value("failures").toInt()+1); attempt["failures"]=failures; attempt["retry_at"]=now.addSecs(qMin(3600,300*(1<<(failures-1)))).toString(Qt::ISODate); attempt["error"]=diagnostics_.sanitize(result.error).left(512); }
    providerAttempts_[id+'/'+providerId]=attempt;

}

void AppController::updateProviderPolicy(const QString& id,const QString& providerId,const QJsonObject& policy,const QJsonValue& expected) {
    const OperationScope operation(this, OperationId::ProviderPolicySave);
    const int index=profileIndex(id); if (index<0) { refuseOperation(Result::fail(localized("AppControllerProfiles","The subscription does not exist"))); return; } const auto previous=profiles_[index].providerPolicies.value(providerId).toObject();
    if (!expected.isUndefined()&&(!expected.isObject()||expected.toObject()!=previous)) { refuseOperation(Result::fail(localized("AppControllerProfiles","The provider policy changed; reopen it"))); return; }
    auto policies=profiles_[index].providerPolicies; if (policy.isEmpty()) policies.remove(providerId); else policies[providerId]=policy; auto checked=validateProviderPolicies({{providerId,policy}}); if (checked.ok) checked=validateProviderPolicies(policies); if (!checked.ok) { refuseOperation(checked); return; }
    if (!beginPreferences(localized("AppControllerProfiles","Saving the provider download and update policy"))) return; const auto profile=profiles_[index]; const auto store=store_; const auto settings=settings_;
    runTask(this,[store,profile,settings,providerId,policy] { if (policy.isEmpty()) return Result{}; const auto inspected=store->inspectProviders(profile,profile.candidate,settings); if (!inspected.ok) return inspected; for (const auto& value:inspected.data.value("providers").toArray()) { const auto row=value.toObject(); if (row.value("id")==providerId&&row.value("type")=="http") return Result{}; } return Result::fail(localized("AppControllerProfiles","This remote provider is absent from the candidate; its old policy can be explicitly removed")); },[this,id,policies,providerId](Result result) { if (!result.ok) { finish(result); return; } auto next=profiles_; const int index=profileIndex(id); if (index<0) { finish(Result::fail(localized("AppControllerProfiles","The subscription does not exist"))); return; } next[index].providerPolicies=policies; saveSnapshot(settings_,next,[this,id,providerId](Result saved) { if (saved.ok) providerAttempts_.remove(id+'/'+providerId); finish(saved); }); });
}

void AppController::configureProviderMaintenance() {
    bool automatic=false; for (const auto& profile:profiles_) for (auto it=profile.providerPolicies.begin();it!=profile.providerPolicies.end();++it) automatic|=it.value().toObject().value("automatic").toBool();
    if (!smoke_&&!readOnly_&&!startupSuppressed_&&!state_.exiting&&(automatic||appUpdateSchedule_)) { if (!providerTimer_.isActive()) { providerTimer_.start(); QTimer::singleShot(0,this,&AppController::runProviderMaintenance); } } else providerTimer_.stop();
}

void AppController::runProviderMaintenance() {
    if (smoke_||readOnly_||startupSuppressed_||state_.busy||state_.exiting||exitPending_||providerSchedulePending_) return;
    providerSchedulePending_=true; const auto profiles=profiles_; const auto settings=settings_; const auto store=store_; const auto attempts=providerAttempts_; const auto cursor=providerScheduleCursor_; const auto generation=state_.generation;
    runTask(this,[store,profiles,settings,attempts,cursor] { return findDueProvider(*store,profiles,settings,attempts,cursor); },[this,generation](Result result) { providerSchedulePending_=false; if (!result.ok||result.data.isEmpty()||generation!=state_.generation||state_.busy||state_.exiting||exitPending_||!providerTimer_.isActive()) return; const auto id=result.data.value("profile").toString(),provider=result.data.value("provider").toString(); const int index=profileIndex(id); if (index<0||profiles_[index].candidate!=result.data.value("candidate").toString()||profiles_[index].providerPolicies.value(provider).toObject()!=result.data.value("policy").toObject()) return; providerScheduleCursor_=result.data.value("cursor").toInt(); refreshProviders(id,provider,true); });
}

void AppController::rememberPrivateSource(const Profile& profile) {
    QStringList urls;
    if (profile.sourceType=="url") urls.append(profile.source);
    for (auto it=profile.ruleProviderEdits.begin();it!=profile.ruleProviderEdits.end();++it) {
        const auto source=it.value().toObject().value("url").toString();
        if (!source.isEmpty()) urls.append(source);
    }
    const auto groups=profile.nodePreferences.value("groups").toObject();
    for (auto it=groups.begin();it!=groups.end();++it) {
        const auto source=it.value().toObject().value("test_url").toString();
        if (!source.isEmpty()) urls.append(source);
    }
    QStringList values;
    for (const auto& source:urls) {
        const QUrl url(source);
        values.append(source);
        values.append(url.toString());
        values.append(QUrl::fromPercentEncoding(source.toUtf8()));
        for (const auto& pair:QUrlQuery(url).queryItems(QUrl::FullyDecoded))
            if (pair.second.size()>=4) values.append(pair.second);
    }
    diagnostics_.setSecrets(values);
}

void AppController::renameProfile(const QString& id, const QString& name) {
    if (std::any_of(wireGuardProfiles_.begin(),wireGuardProfiles_.end(),[&](const auto& profile) { return profile.id==id; })) {
        if (!begin(localized("AppControllerProfiles","Renaming the WireGuard profile"))) return;
        const auto store=wireGuardStore_;
        runTask(this,[store,id,name] { return store->updateProfile(id,name); },[this](WireGuardCatalog saved) {
            if (saved.result.ok) { wireGuardProfiles_=std::move(saved.profiles); emit profilesChanged(); }
            finish(saved.result);
        });
        return;
    }
    const int i = profileIndex(id); if (i < 0 || name.trimmed().isEmpty()) return;
    if (!begin(localized("AppControllerProfiles","Renaming the subscription"))) return;
    auto next = profiles_; next[i].name = name.trimmed().left(120); saveSnapshot(settings_, next, [this](Result r) { finish(r); });
}

void AppController::deleteProfile(const QString& id) {
    if (std::any_of(wireGuardProfiles_.begin(),wireGuardProfiles_.end(),[&](const auto& profile) { return profile.id==id; })) {
        if (sessionGate().blocks(SessionIntent::ProfileDelete)) { refuseOperation(Result::fail(sessionGate().reason(SessionIntent::ProfileDelete)),"CLEANUP_REQUIRED"); return; }
        if (!begin(localized("AppControllerProfiles","Deleting the WireGuard profile"))) return;
        const auto store=wireGuardStore_;
        runTask(this,[store,id] { return store->updateProfile(id,std::nullopt); },[this](WireGuardCatalog saved) {
            if (saved.result.ok) { wireGuardProfiles_=std::move(saved.profiles); emit profilesChanged(); }
            finish(saved.result);
        });
        return;
    }
    const int i = profileIndex(id); if (i < 0) return;
    if (!begin(localized("AppControllerProfiles","Deleting the subscription"))) return;
    protectMajorChange([this,id,i] {
    auto next = profiles_; next.removeAt(i);
    auto settings = settings_;
    const bool active = id == settings.activeProfile;
    if (active) { settings.activeProfile.clear(); settings.desiredProxy = false; }
    const auto commit = [this, id, settings, next] {
        saveSnapshot(settings, next, [this, id](Result r) {
            if (!r.ok) { finish(r); return; } const auto store = store_;
            runTask(this, [store, id] { return store->removeProfile(id); }, [this](Result result) { finish(result); });
        });
    };
    if (!active) { commit(); return; }
    const auto proxy = proxy_;
    runTask(this, [proxy] { return proxy->release(); }, [this, commit](Result r) {
        applyProxyObservation(r); if (!r.ok && !r.data.value("conflict").toBool()) { finish(r); return; }
        core_.stop([this, commit](Result r) { if (!r.ok) { finish(r); return; } proxies_ = {}; emit proxiesChanged(); commit(); });
    });
    });
}

}
