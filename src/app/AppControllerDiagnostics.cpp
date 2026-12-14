// CONTRACT owner=app layer=app
// invariant: diagnostic snapshots are bounded and redacted before export
// forbidden: exporting raw subscriptions, credentials or source YAML
// lifecycle: Controller supplies immutable worker input and owns completion
// tests: feedback_routing_tests, engine, workflow_depth_tests
// spec: docs/architecture.md
#include "domain/LocalizedText.h"
#include "profile/YamlFields.h"
#include "domain/Validation.h"
#include "profile/ProxyImpact.h"
#include "profile/VersionChanges.h"
#include "domain/RuleDraft.h"
#include "domain/ProviderEdits.h"
#include "profile/ProviderPolicy.h"
#include "AppController.h"
#include "platform/ProxyCoordinator.h"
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
void AppController::updateDiagnosticStream() {
    const bool coreLogs=diagnosticsLevel_!="app"&&diagnosticsLevel_!="wireguard";
    // View filters never raise collection verbosity; debug requires an explicit capture session.
    const auto level=diagnosticsLevel_=="all"?settings_.logLevel:diagnosticsLevel_;
    api_.setLogsVisible(diagnosticsVisible_&&state_.ready&&coreLogs&&level!="silent",level);
}
void AppController::setDiagnosticsVisible(bool visible) { if (diagnosticsVisible_ == visible) return; diagnosticsVisible_ = visible; updateDiagnosticStream(); }
void AppController::setDiagnosticsLevel(const QString& level) {
    if (!QStringList{"all", "debug", "info", "warning", "error", "app","wireguard"}.contains(level) || level == diagnosticsLevel_) return;
    diagnosticsLevel_ = level; updateDiagnosticStream();
}
void AppController::clearLogView(const QString& sourceGroup) {
    if (sourceGroup == "proxy") diagnostics_.clearView({"core", "core-log"});
    else if (sourceGroup == "tunnel") diagnostics_.clearView({"wireguard"});
    else if (sourceGroup.isEmpty()) diagnostics_.clearView();
}
void AppController::exportDiagnostics(const QString& path) {
    if (QFileInfo(path).suffix().compare("json", Qt::CaseInsensitive) != 0) { reportOperation(Result::fail(localized("AppControllerDiagnostics","Select a .json diagnostic file")),OperationId::Unspecified); return; }
    const auto lastError = diagnostics_.sanitize(state_.lastError);
    if (!begin(localized("AppControllerDiagnostics","Exporting redacted diagnostics"), false, true)) return;
    const auto snapshot = diagnostics_.snapshot();
    const QJsonObject report{{"report_format",1},{"client_version",BANAPIG_VERSION},{"qt_version",QT_VERSION_STR},{"core_version",state_.coreVersion},
        {"core_state",coreStateText(state_.core)},{"core_ready",state_.ready},{"proxy_state",proxyStateText(state_.proxy)},
        {"mode",state_.mode},{"mixed_port",settings_.mixedPort},{"profile_count",profiles_.size()},{"read_only",readOnly_},
        {"auto_start_known",state_.autoStartKnown},{"auto_start_enabled",state_.autoStartEnabled},
        {"last_error",lastError},{"dropped_disk_log_lines",qint64(snapshot.droppedDiskLines)},{"secrets_truncated",snapshot.secretsTruncated},
        {"core_log_level",settings_.logLevel},{"log_capture_level",diagnosticsLevel_=="all"?settings_.logLevel:diagnosticsLevel_}};
    runTask(this, [path, report = report, snapshot]() mutable { QStringList logs; for (const auto& line : snapshot.lines) logs.append(Diagnostics::sanitize(line, snapshot.secrets)); report["logs"] = QJsonArray::fromStringList(logs); return writeAtomic(path, QJsonDocument(report).toJson()); }, [this](Result r) { finish(r); });
}
void AppController::closeConnection(const QString& id) {
    const OperationScope operation(this, OperationId::ConnectionClose);
    bool present = false; for (const auto& value : connections_) if (value.toObject().value("id").toString() == id) present = true;
    if (!connectionsCurrent() || !state_.ready || !isId(id) || !present) { refuseOperation(Result::fail(connectionsPaused_?QCoreApplication::translate("AppControllerDiagnostics","Connections are paused; resume and wait for a fresh snapshot before closing connections"):QCoreApplication::translate("AppControllerDiagnostics","The connection left the current snapshot; select it again"))); return; }
    if (!begin(localized("AppControllerDiagnostics","Closing selected connections"))) return;
    const auto token = connectionsGeneration_;
    api_.closeConnection(id, [this, id, token](Result written) {
        api_.connections( [this, id, token, written](Result observed) {
            if (!observed.ok) { finish(observed); return; }
            const auto field = observed.data.value("connections");
            if (!observed.data.contains("connections") || (!field.isArray() && !field.isNull())) { finish(Result::fail("Connection-close readback has an invalid format")); return; }
            const auto values = field.toArray(); bool present = false; for (const auto& value : values) if (value.toObject().value("id").toString() == id) present = true;
            if (connectionsVisible_ && token == connectionsGeneration_) { acceptConnectionSnapshot(observed.data); emit connectionsChanged(); }
            finish(!present ? Result{} : !written.ok ? written : Result::fail("Selected connections are still present in the core snapshot"));
        });
    });
}
void AppController::closeAllConnections() {
    const OperationScope operation(this, OperationId::ConnectionCloseAll);
    if (!connectionsCurrent() || !state_.ready || connections_.isEmpty()) { refuseOperation(Result::fail(connectionsPaused_?QCoreApplication::translate("AppControllerDiagnostics","Connections are paused; resume and wait for a fresh snapshot before closing connections"):QCoreApplication::translate("AppControllerDiagnostics","There are no active connections to close"))); return; }
    if (!begin(localized("AppControllerDiagnostics","Closing all active connections"))) return;
    const auto token=connectionsGeneration_; QSet<QString> before; for (const auto& value:connections_) before.insert(value.toObject().value("id").toString());
    api_.closeAllConnections([this,token,before](Result written) {
        api_.connections([this,token,before,written](Result observed) {
            if (!observed.ok || !observed.data.contains("connections") || (!observed.data.value("connections").isArray() && !observed.data.value("connections").isNull())) { finish(observed.ok?Result::fail("Close-all readback has an invalid format"):observed); return; }
            bool remaining=false; for (const auto& value:observed.data.value("connections").toArray()) { const auto id=value.toObject().value("id").toString(); if (!isId(id)) { finish(Result::fail("Close-all connection ID readback is malformed")); return; } if (before.contains(id)) remaining=true; }
            if (connectionsVisible_ && token==connectionsGeneration_) { acceptConnectionSnapshot(observed.data); emit connectionsChanged(); }
            finish(!remaining?Result{}:!written.ok?written:Result::fail("Some previous active connections are still open"));
        });
    });
}
void AppController::testNodes(const QStringList& names,const QString& group) {
    if (!state_.ready || state_.busy || state_.exiting || state_.readOnly || names.isEmpty() || testingNodes()) return;
    nodeDelayActive_=true;
    nodeDelayTests_.start(group,names,groupTestUrl(group));
}
void AppController::cancelTests() { nodeDelayTests_.cancel(); }
void AppController::startHomeGroupTests(const QString& group) {
    if (!state_.ready || state_.busy || state_.exiting || state_.readOnly || testingNodes() || groupDelayTests_.running()) return;
    QStringList candidates;
    if (group.isEmpty()) candidates=proxies_.keys();
    else for (const auto& value:proxies_.value(group).toObject().value("all").toArray()) candidates.append(value.toString());
    const QStringList builtins{"Direct","Reject","RejectDrop","Pass","Compatible"};
    QStringList members;
    for (const auto& name:candidates) {
        const auto proxy=proxies_.value(name).toObject();
        const auto type=proxy.value("type").toString();
        if (name.isEmpty() || name.size()>512 || proxy.isEmpty() || builtins.contains(type)) continue;
        if (group.isEmpty() && (type.isEmpty() || proxy.value("all").isArray())) continue;
        members.append(name);
    }
    if (members.isEmpty()) return;
    groupDelayTests_.start(group,members,groupTestUrl(group));
}
void AppController::cancelHomeGroupTests() { groupDelayTests_.cancel(); }
QJsonObject AppController::homeGroupTestStatus() const {
    return {{"group",groupDelayTests_.group()},{"running",groupDelayTests_.running()},
            {"completed",groupDelayTests_.completed()},{"total",groupDelayTests_.total()},
            {"cancelled",groupDelayTests_.cancelled()}};
}
QJsonObject AppController::trayNodeDelay(const QString& name,const QString& group) const {
    const auto url=groupTestUrl(group); const auto found=trayDelays_.constFind(name+QChar::Null+url);
    const bool cached=state_.ready && trayCacheGeneration_==state_.generation && found!=trayDelays_.cend(); const bool known=cached&&trayClock_.elapsed()-found->measured<60000;
    return {{"known",known},{"cached",cached},{"pending",trayTestUrl_==url&&(trayRequests_.contains(name) || trayQueue_.contains(name))},
        {"delay",cached?found->delay:-1},{"error",cached?found->error:QString()},{"measured_at",cached?found->time.toString(Qt::ISODateWithMs):QString()}};
}
void AppController::recordTrayDelay(const QString& name,int delay,const QString& error,const QString& url) {
    lastNodeTestUrl_=url.isEmpty()?settings_.testUrl:url; const auto key=name+QChar::Null+lastNodeTestUrl_;
    if (trayCacheGeneration_!=state_.generation) { trayDelays_.clear(); trayCacheGeneration_=state_.generation; }
    if (trayDelays_.size()>=500 && !trayDelays_.contains(key)) trayDelays_.clear();
    trayDelays_.insert(key,{delay,diagnostics_.sanitize(error),trayClock_.elapsed(),QDateTime::currentDateTimeUtc()}); emit trayDelaysChanged();
}
void AppController::cancelTrayTests() {
    const bool pending=!trayQueue_.isEmpty() || !trayRequests_.isEmpty();
    ++trayGeneration_; trayQueue_.clear(); const auto requests=trayRequests_; trayRequests_.clear();
    for (const auto& reply:requests) if (reply) reply->abort();
    if (pending) emit trayDelaysChanged();
}
void AppController::testTrayGroup(const QString& name,bool force) {
    cancelTrayTests();
    if (!state_.ready || state_.busy || state_.exiting || state_.readOnly) return;
    const auto group=proxies_.value(name).toObject(); if (!group.value("all").isArray()) return;
    trayTestUrl_=groupTestUrl(name);
    if (trayCacheGeneration_!=state_.generation) { trayDelays_.clear(); trayCacheGeneration_=state_.generation; }
    QSet<QString> seen;
    QStringList candidates;
    if (!force && group.value("all").toArray().contains(group.value("now"))) candidates.append(group.value("now").toString());
    for (const auto& member:group.value("all").toArray()) candidates.append(member.toString());
    for (const auto& node:candidates) {
        const auto proxy=proxies_.value(node).toObject();
        if (node.isEmpty() || node.size()>512 || proxy.isEmpty() || seen.contains(node) || QStringList{"Direct","Reject","RejectDrop","Pass"}.contains(proxy.value("type").toString())) continue;
        seen.insert(node); if (force) trayDelays_.remove(node+QChar::Null+trayTestUrl_);
        if (!trayNodeDelay(node,name).value("known").toBool()) trayQueue_.append(node);
        // Hover sampling is quick and bounded; the explicit full-group action
        // retains the existing 500-node ceiling and cancellation behavior.
        if (seen.size()>=(force?500:16)) break;
    }
    trayRunGeneration_=state_.generation; emit trayDelaysChanged(); runTrayDelayBatch();
}
void AppController::runTrayDelayBatch() {
    const auto token=trayGeneration_; const auto run=trayRunGeneration_;
    while (trayRequests_.size()<3 && !trayQueue_.isEmpty()) {
        const auto name=trayQueue_.takeFirst(); trayRequests_.insert(name,{});
        auto* reply=api_.delay(name,[this,name,token,run](Result result) {
            if (token!=trayGeneration_ || run!=state_.generation || !state_.ready || state_.exiting) return;
            trayRequests_.remove(name); const auto delay=result.data.value("delay").toInt(-1);
            const auto error=result.ok && delay>0?QString():result.error.isEmpty()?QString(QCoreApplication::translate("AppControllerDiagnostics","Test failed")):result.error;
            recordTrayDelay(name,result.ok && delay>0?delay:-1,error,trayTestUrl_); emit nodeDelay(name,result.ok && delay>0?delay:-1,error);
            QTimer::singleShot(0,this,[this,token] { if (token==trayGeneration_) runTrayDelayBatch(); });
        },5000,trayTestUrl_);
        if (trayRequests_.contains(name)) trayRequests_[name]=reply;
    }
}
}
