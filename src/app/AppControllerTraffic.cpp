// CONTRACT owner=app layer=app
// invariant: traffic counters remain scoped to observed sessions and persist bounded totals
// forbidden: combining a stale session sample with the current runtime
// lifecycle: Controller resets observations on generation changes and owns ledger writes
// tests: overview_traffic_tests, traffic_ledger_store_tests
// spec: docs/architecture.md
#include "AppControllerTraffic.h"

#include "AppController.h"
#include "common/Async.h"
#include "domain/TunnelMetrics.h"

#include <QJsonDocument>
#include <QJsonValue>
#include <QMutexLocker>

#include <cmath>
#include <utility>

namespace banapig {
namespace {

// 超过 60 秒的间隔不再产生“当前速率”：间隔跨了暂停、休眠或操作互斥期，
// 用它算出的平均值会误导界面；增量本身仍按计数器差值入账。
constexpr qint64 kMaxRateGapMs = 60000;

qint64 rateFromDelta(qint64 delta, qint64 gapMs) {
    if (delta <= 0 || gapMs <= 0 || gapMs > kMaxRateGapMs) return 0;
    const auto value = double(delta) * 1000.0 / double(gapMs);
    if (!std::isfinite(value) || value < 0) return 0;
    constexpr double kMax = 9223372036854775807.0;
    return value >= kMax ? TrafficLedger::kMaxBytes : static_cast<qint64>(value);
}

bool validBytes(qint64 value) { return value >= 0; }

} // namespace

TrafficAccounting::TrafficAccounting(QString dataRoot) : store_(std::move(dataRoot)) {}

Result TrafficAccounting::load(const QDateTime& now) {
    QMutexLocker lock(&mutex_);
    const auto result = store_.load(now);
    loaded_ = result.ok;
    rates_ = TrafficRates{};
    proxySampledAt_ = {};
    tunnelSampledAt_ = {};
    proxyUp_ = 0;
    proxyDown_ = 0;
    proxyKnown_ = false;
    peers_.clear();
    return result;
}

Result TrafficAccounting::flush() {
    QMutexLocker lock(&mutex_);
    if (!loaded_) return Result::fail("The traffic ledger has not been loaded");
    return store_.flush();
}

Result TrafficAccounting::sample(const TrafficRawSample& raw, const QDateTime& now) {
    QMutexLocker lock(&mutex_);
    if (!loaded_) return Result::fail("The traffic ledger has not been loaded");
    if (store_.corrupt()) return Result::fail(store_.error());
    if (raw.proxy.available) {
        const auto result = commitProxy(raw.proxy, now);
        if (!result.ok) return result;
    }
    if (raw.tunnel.available) {
        const auto result = commitTunnel(raw.tunnel, now);
        if (!result.ok) return result;
    }
    return {};
}

Result TrafficAccounting::commitProxy(const TrafficProxySample& sample, const QDateTime& now) {
    if (!validBytes(sample.uploadTotal) || !validBytes(sample.downloadTotal)) {
        return Result::fail("Invalid proxy traffic counters");
    }
    qint64 deltaUp = 0;
    qint64 deltaDown = 0;
    if (!proxyKnown_) {
        // 本次进程/本次内核会话的第一个样本：内核计数从 0 起算，当前累计就是本次运行已经发生的流量。
        // 只建立基准一次，不把“上次进程”的数值带进来。
        proxyKnown_ = true;
        deltaUp = sample.uploadTotal;
        deltaDown = sample.downloadTotal;
        rates_.proxyKnown = false;
    } else if (sample.uploadTotal < proxyUp_ || sample.downloadTotal < proxyDown_) {
        // 计数器回退：内核重启或计数被清零。新会话的当前累计同样是本次运行发生的流量，
        // 按新基准记入；已经入账的旧会话字节不会再加一次。
        deltaUp = sample.uploadTotal;
        deltaDown = sample.downloadTotal;
        rates_.proxyKnown = false;
    } else {
        deltaUp = sample.uploadTotal - proxyUp_;
        deltaDown = sample.downloadTotal - proxyDown_;
        const auto gapMs = proxySampledAt_.isValid() ? proxySampledAt_.msecsTo(now) : -1;
        rates_.proxyKnown = gapMs > 0 && gapMs <= kMaxRateGapMs;
        rates_.proxyUp = rateFromDelta(deltaUp, gapMs);
        rates_.proxyDown = rateFromDelta(deltaDown, gapMs);
    }
    proxyUp_ = sample.uploadTotal;
    proxyDown_ = sample.downloadTotal;
    proxySampledAt_ = now;
    return store_.add(TrafficLink::Proxy, deltaUp, deltaDown, now);
}

Result TrafficAccounting::commitTunnel(const TrafficTunnelSample& sample, const QDateTime& now) {
    qint64 deltaUp = 0;
    qint64 deltaDown = 0;
    qint64 continuingUp = 0;
    qint64 continuingDown = 0;
    bool continuing = false;
    bool resetSeen = false;
    QHash<int, QPair<qint64, qint64>> next;
    next.reserve(sample.peers.size());
    for (const auto& peer : sample.peers) {
        if (!validBytes(peer.rxBytes) || !validBytes(peer.txBytes)) {
            return Result::fail("Invalid tunnel traffic counters");
        }
        // 同一 Peer 在观察里重复出现时只取首条，避免把同一计数加两次。
        if (next.contains(peer.peerId)) continue;
        const QPair<qint64, qint64> current{peer.rxBytes, peer.txBytes};
        if (const auto previous = peers_.constFind(peer.peerId); previous != peers_.constEnd()) {
            if (peer.rxBytes < previous->first || peer.txBytes < previous->second) {
                // 该 Peer 的计数器回退（重新建链）：新会话的当前累计记入本次运行，旧基线不再参与。
                deltaDown += peer.rxBytes;
                deltaUp += peer.txBytes;
                resetSeen = true;
            } else {
                const auto rx = peer.rxBytes - previous->first;
                const auto tx = peer.txBytes - previous->second;
                deltaDown += rx;
                deltaUp += tx;
                continuingDown += rx;
                continuingUp += tx;
                continuing = true;
            }
        } else {
            // 首次见到的 Peer：计数从 0 起算，当前累计就是本次运行已经发生的隧道流量。
            deltaDown += peer.rxBytes;
            deltaUp += peer.txBytes;
        }
        next.insert(peer.peerId, current);
    }
    peers_ = next;

    if (continuing && !resetSeen) {
        const auto gapMs = tunnelSampledAt_.isValid() ? tunnelSampledAt_.msecsTo(now) : -1;
        rates_.tunnelKnown = gapMs > 0 && gapMs <= kMaxRateGapMs;
        rates_.tunnelDown = rateFromDelta(continuingDown, gapMs);
        rates_.tunnelUp = rateFromDelta(continuingUp, gapMs);
    } else {
        rates_.tunnelKnown = false;
    }
    tunnelSampledAt_ = now;
    return store_.add(TrafficLink::Tunnel, deltaUp, deltaDown, now);
}

TrafficSnapshot TrafficAccounting::snapshot(const QDateTime& now) const {
    QMutexLocker lock(&mutex_);
    return store_.ledger().snapshot(now);
}

TrafficRates TrafficAccounting::rates() const {
    QMutexLocker lock(&mutex_);
    return rates_;
}

QDateTime TrafficAccounting::lastSampleAt() const {
    QMutexLocker lock(&mutex_);
    if (!proxySampledAt_.isValid()) return tunnelSampledAt_;
    if (!tunnelSampledAt_.isValid()) return proxySampledAt_;
    return proxySampledAt_ >= tunnelSampledAt_ ? proxySampledAt_ : tunnelSampledAt_;
}

bool TrafficAccounting::loaded() const {
    QMutexLocker lock(&mutex_);
    return loaded_;
}

bool TrafficAccounting::corrupt() const {
    QMutexLocker lock(&mutex_);
    return store_.corrupt();
}

QString TrafficAccounting::error() const {
    QMutexLocker lock(&mutex_);
    return store_.error();
}

bool TrafficAccounting::dirty() const {
    QMutexLocker lock(&mutex_);
    return store_.dirty();
}

QByteArray TrafficAccounting::serializedLedger() const {
    QMutexLocker lock(&mutex_);
    if (!store_.ledger().hasDay()) return {};
    return QJsonDocument(store_.ledger().toJson()).toJson(QJsonDocument::Compact);
}

void TrafficAccounting::resetProxy() {
    QMutexLocker lock(&mutex_);
    rates_.proxyKnown = false;
    rates_.proxyUp = 0;
    rates_.proxyDown = 0;
    proxySampledAt_ = {};
    proxyUp_ = 0;
    proxyDown_ = 0;
    proxyKnown_ = false;
}

void TrafficAccounting::resetTunnel() {
    QMutexLocker lock(&mutex_);
    rates_.tunnelKnown = false;
    rates_.tunnelUp = 0;
    rates_.tunnelDown = 0;
    tunnelSampledAt_ = {};
    peers_.clear();
}

void TrafficAccounting::markProxyStopped() {
    QMutexLocker lock(&mutex_);
    rates_.proxyKnown = false;
    rates_.proxyUp = 0;
    rates_.proxyDown = 0;
    proxySampledAt_ = {};
}

} // namespace banapig

namespace banapig {
namespace {

// mihomo /connections 的累计量是 JSON 数字；超过 2^53 的整数已无法精确表达，直接拒绝。
bool jsonByteTotal(const QJsonValue& value, qint64& out) {
    if (!value.isDouble()) return false;
    const auto number = value.toDouble();
    if (!std::isfinite(number) || number < 0 || number > 9007199254740991.0) return false;
    if (std::floor(number) != number) return false;
    out = static_cast<qint64>(number);
    return true;
}

// WireGuard Peer 的收发量是十进制字符串（uint64）。超过 qint64 时饱和到账本上限。
bool stringByteTotal(const QString& text, qint64& out) {
    if (text.isEmpty() || text.size() > 20) return false;
    for (const auto character : text) {
        const ushort code = character.unicode();
        if (code < '0' || code > '9') return false;
    }
    bool ok = false;
    const auto parsed = text.toULongLong(&ok);
    if (!ok) return false;
    out = parsed > quint64(TrafficLedger::kMaxBytes) ? TrafficLedger::kMaxBytes : static_cast<qint64>(parsed);
    return true;
}

TrafficTunnelSample tunnelSampleFromObservation(const TunnelDetail& detail) {
    TrafficTunnelSample sample;
    if (!detail.active) return sample;
    for (const auto& peer : detail.peers) {
        qint64 rx = 0;
        qint64 tx = 0;
        if (!stringByteTotal(peer.rxBytes, rx) || !stringByteTotal(peer.txBytes, tx)) continue;
        sample.peers.append(TrafficTunnelPeerSample{peer.peerId, rx, tx});
    }
    sample.available = !sample.peers.isEmpty();
    return sample;
}

} // namespace

TrafficSnapshot AppController::trafficSnapshot() const {
    if (!traffic_) return {};
    return traffic_->snapshot(QDateTime::currentDateTime());
}

TrafficRates AppController::trafficRates() const {
    return traffic_ ? traffic_->rates() : TrafficRates{};
}

QDateTime AppController::trafficSampledAt() const {
    return traffic_ ? traffic_->lastSampleAt() : QDateTime{};
}

bool AppController::trafficLedgerReady() const {
    return traffic_ && traffic_->loaded() && !traffic_->corrupt();
}

void AppController::applyTrafficSampleForTests(const TrafficRawSample& raw, const QDateTime& now) {
    commitTrafficSample(raw, now);
}

Result AppController::flushTrafficLedgerForTests() {
    if (!traffic_) return Result::fail("The traffic ledger has not been loaded");
    return traffic_->flush();
}

void AppController::sampleTrafficFromHomeMetrics() {
    if (!traffic_ || traffic_->corrupt() || trafficSamplingStopped_) return;
    const auto& snapshot = homeMetrics_.snapshot();
    qint64 up = 0;
    qint64 down = 0;
    if (!jsonByteTotal(snapshot.value(QStringLiteral("uploadTotal")), up) ||
        !jsonByteTotal(snapshot.value(QStringLiteral("downloadTotal")), down)) {
        return;
    }
    TrafficRawSample raw;
    raw.proxy = TrafficProxySample{true, up, down};
    commitTrafficSample(raw, QDateTime::currentDateTime());
}

void AppController::refreshProxyTrafficSample() {
    if (!traffic_ || traffic_->corrupt() || trafficSamplingStopped_) return;
    if (!state_.ready || state_.busy || state_.exiting || core_.state() != CoreState::Running) return;
    const auto generation = state_.generation;
    api_.connections([this, generation](Result result) {
        if (generation != state_.generation || !state_.ready || state_.busy || state_.exiting) return;
        if (!result.ok) return;
        qint64 up = 0;
        qint64 down = 0;
        if (!jsonByteTotal(result.data.value(QStringLiteral("uploadTotal")), up) ||
            !jsonByteTotal(result.data.value(QStringLiteral("downloadTotal")), down)) {
            return;
        }
        TrafficRawSample raw;
        raw.proxy = TrafficProxySample{true, up, down};
        commitTrafficSample(raw, QDateTime::currentDateTime());
    }, 1500);
}

void AppController::sampleTunnelTraffic() {
    if (!traffic_ || traffic_->corrupt() || trafficSamplingStopped_) return;
    const auto tunnel = tunnelSampleFromObservation(tunnelDetail());
    if (!tunnel.available) {
        // 停止或未握手：清掉速率基准；没有可见变化时不重复发信号。
        const bool hadRate = traffic_->rates().tunnelKnown;
        traffic_->resetTunnel();
        if (hadRate) emit trafficChanged();
        return;
    }
    TrafficRawSample raw;
    raw.tunnel = tunnel;
    commitTrafficSample(raw, QDateTime::currentDateTime());
}

void AppController::captureFinalTrafficSample() {
    if (!traffic_ || traffic_->corrupt() || trafficSamplingStopped_) return;
    TrafficRawSample raw;
    qint64 up = 0;
    qint64 down = 0;
    const auto& snapshot = homeMetrics_.snapshot();
    if (jsonByteTotal(snapshot.value(QStringLiteral("uploadTotal")), up) &&
        jsonByteTotal(snapshot.value(QStringLiteral("downloadTotal")), down)) {
        raw.proxy = TrafficProxySample{true, up, down};
    }
    raw.tunnel = tunnelSampleFromObservation(tunnelDetail());
    if (!raw.proxy.available && !raw.tunnel.available) return;
    commitTrafficSample(raw, QDateTime::currentDateTime());
}

void AppController::commitTrafficSample(const TrafficRawSample& raw, const QDateTime& now) {
    if (!traffic_ || traffic_->corrupt() || trafficSamplingStopped_) return;
    const auto result = traffic_->sample(raw, now);
    if (!result.ok) {
        reportTrafficErrorOnce(result.error);
        return;
    }
    emit trafficChanged();
    flushTrafficLedgerThrottled(false);
}

void AppController::flushTrafficLedgerThrottled(bool force) {
    if (!traffic_ || traffic_->corrupt()) {
        if (force && trafficExitPending_) finishExitAfterLedgerFlush();
        return;
    }
    if (trafficFlushPending_) return;
    if (!traffic_->dirty()) {
        if (force && trafficExitPending_) finishExitAfterLedgerFlush();
        return;
    }
    if (!force && trafficFlushClock_.isValid() && trafficFlushClock_.elapsed() < 60000) return;
    const auto payload = traffic_->serializedLedger();
    if (payload.isEmpty() || payload == trafficLastFlushed_) {
        if (force && trafficExitPending_) finishExitAfterLedgerFlush();
        return;
    }
    trafficFlushPending_ = true;
    const auto traffic = traffic_;
    runTask(this, [traffic, payload] {
        return std::pair{traffic->flush(), payload};
    }, [this](std::pair<Result, QByteArray> flushed) {
        trafficFlushPending_ = false;
        trafficFlushClock_.restart();
        if (flushed.first.ok) {
            trafficLastFlushed_ = flushed.second;
        } else {
            reportTrafficErrorOnce(flushed.first.error);
        }
        if (!trafficExitPending_) return;
        if (!flushed.first.ok) { finishExitAfterLedgerFlush(); return; }
        // 退出期间不再采样；若 flush 期间仍有新样本写入，再写一次后退出。
        flushTrafficLedgerThrottled(true);
    });
}

void AppController::flushTrafficLedgerBeforeExit() {
    if (!traffic_) { emit exitReady(); return; }
    // 停止采样前抓最后一次可见样本，避免丢掉最后一段已发生的流量。
    captureFinalTrafficSample();
    trafficSamplingStopped_ = true;
    trafficExitPending_ = true;
    flushTrafficLedgerThrottled(true);
}

void AppController::finishExitAfterLedgerFlush() {
    if (!trafficExitPending_) return;
    trafficExitPending_ = false;
    emit exitReady();
}

void AppController::reportTrafficErrorOnce(const QString& reason) {
    if (trafficErrorReported_) return;
    trafficErrorReported_ = true;
    trafficLedgerError_ = diagnostics_.sanitize(reason);
    if (trafficLedgerError_.isEmpty()) trafficLedgerError_ = "The traffic ledger is unavailable";
    diagnostics_.append("error", trafficLedgerError_);
    // 用户可见错误沿用现有操作反馈通道（状态栏 + 底栏告警），不新增弹窗。
    reportOperation(Result::fail(trafficLedgerError_),OperationId::Unspecified);
}

} // namespace banapig