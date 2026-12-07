#include "domain/LocalizedText.h"
#include <QCoreApplication>
// CONTRACT owner=domain layer=domain
// invariant: persisted totals distinguish session resets and calendar-day boundaries
// forbidden: counting negative counter resets as traffic or silently corrupting old totals
// lifecycle: pure ledger transition validates persisted values before aggregation
// tests: traffic_ledger_tests, traffic_ledger_store_tests
// spec: docs/architecture.md
#include "TrafficLedger.h"

#include <QJsonValue>
#include <QStringList>
#include <array>
#include <cmath>
#include <cstddef>

namespace banapig {
namespace {

constexpr const char* kUnknownField = QT_TRANSLATE_NOOP("TrafficLedger","Traffic ledger contains unknown fields");
constexpr const char* kSchema = QT_TRANSLATE_NOOP("TrafficLedger","Unsupported traffic ledger version");
constexpr const char* kMissingDay = QT_TRANSLATE_NOOP("TrafficLedger","Traffic ledger is missing a date");
constexpr const char* kBadDay = QT_TRANSLATE_NOOP("TrafficLedger","Invalid traffic ledger date format");
constexpr const char* kMissingLink = QT_TRANSLATE_NOOP("TrafficLedger","Traffic ledger is missing link counters");
constexpr const char* kBadLink = QT_TRANSLATE_NOOP("TrafficLedger","Invalid traffic ledger link fields");
constexpr const char* kBadBytes = QT_TRANSLATE_NOOP("TrafficLedger","Invalid traffic ledger byte count");

// 2^63：double 无法精确表达 kMaxBytes，判断越界只能用这个上界。
constexpr double kMaxBytesExclusive = 9223372036854775808.0;

int linkIndex(TrafficLink link) noexcept {
    switch (link) {
    case TrafficLink::Proxy: return 0;
    case TrafficLink::Tunnel: return 1;
    }
    return -1;
}

// 饱和加法：累计只增不减，封顶比回绕更接近事实；上限即 2^63-1。
qint64 saturatingAdd(qint64 current, qint64 delta) noexcept {
    if (delta <= 0) return current;
    if (current > TrafficLedger::kMaxBytes - delta) return TrafficLedger::kMaxBytes;
    return current + delta;
}

bool hasOnlyKeys(const QJsonObject& object, const QStringList& allowed) {
    for (auto it = object.begin(); it != object.end(); ++it) {
        if (!allowed.contains(it.key())) return false;
    }
    return true;
}

// toJson 只写十进制字符串：QJsonValue 的数字是 double，超过 2^53 会丢字节。
// 读取时也接受整数数字（2^53 以上只能取到 double 能表达的近似值），绝不接受负数、小数与越界值。
bool parseBytes(const QJsonValue& value, qint64& out) {
    if (value.isString()) {
        const QString text = value.toString();
        if (text.isEmpty() || text.size() > 19) return false;
        for (const auto character : text) {
            const ushort code = character.unicode();
            if (code < '0' || code > '9') return false;
        }
        bool ok = false;
        const qint64 parsed = text.toLongLong(&ok);
        if (!ok || parsed < 0) return false;
        out = parsed;
        return true;
    }
    if (value.isDouble()) {
        const double number = value.toDouble();
        if (!std::isfinite(number) || number < 0 || number != std::floor(number)) return false;
        // 2^53 起 double 已无法精确表达；只接受字符串，避免静默舍入。
        if (number >= 9007199254740992.0) return false;
        if (number >= kMaxBytesExclusive) return false;
        // 2^53 以上的整数已经无法由 double 精确表达；仍然接受，但写回时会规范化成字符串。
        out = static_cast<qint64>(number);
        return true;
    }
    return false;
}

QJsonObject counterJson(qint64 up, qint64 down) {
    return QJsonObject{{"up", QString::number(up)}, {"down", QString::number(down)}};
}

} // namespace

QString trafficLinkKey(TrafficLink link) {
    switch (link) {
    case TrafficLink::Proxy: return QStringLiteral("proxy");
    case TrafficLink::Tunnel: return QStringLiteral("tunnel");
    }
    return QStringLiteral("unknown");
}

TrafficLinkTotals TrafficSnapshot::forLink(TrafficLink link) const {
    switch (link) {
    case TrafficLink::Proxy: return proxy;
    case TrafficLink::Tunnel: return tunnel;
    }
    return {};
}

Result TrafficLedger::add(TrafficLink link, qint64 upBytes, qint64 downBytes) {
    const int index = linkIndex(link);
    if (index < 0) return Result::fail(localized("TrafficLedger","Unknown traffic link"));
    if (upBytes < 0 || downBytes < 0) return Result::fail(localized("TrafficLedger","Traffic increments cannot be negative"));
    if (!hasDay()) return Result::fail(localized("TrafficLedger","The ledger has no day; call rollover first"));
    runUp_[index] = saturatingAdd(runUp_[index], upBytes);
    runDown_[index] = saturatingAdd(runDown_[index], downBytes);
    todayUp_[index] = saturatingAdd(todayUp_[index], upBytes);
    todayDown_[index] = saturatingAdd(todayDown_[index], downBytes);
    return {};
}

Result TrafficLedger::rollover(const QDateTime& now) {
    if (!now.isValid()) return Result::fail(localized("TrafficLedger","Invalid time"));
    const QDate day = now.date();
    if (!day.isValid()) return Result::fail(localized("TrafficLedger","Invalid time"));
    // 同日幂等：采样每个 tick 都可以调用，只有日期真正变化才清零。
    // 任何日期变化（含时钟回拨、切时区）都清零：今日累计只对"当前日期"有效。
    if (day == day_) return {};
    day_ = day;
    todayUp_.fill(0);
    todayDown_.fill(0);
    // 跨日重开也把 fromJson 的降级标记清掉：今日已经归零，账本从此刻起可用。
    parseFailure_={};
    return {};
}

TrafficSnapshot TrafficLedger::snapshot(const QDateTime& now) const {
    const bool sameDay = now.isValid() && hasDay() && now.date() == day_;
    const auto totals = [this, sameDay](int index) {
        TrafficLinkTotals link;
        link.runUp = runUp_[static_cast<std::size_t>(index)];
        link.runDown = runDown_[static_cast<std::size_t>(index)];
        link.todayUp = sameDay ? todayUp_[static_cast<std::size_t>(index)] : 0;
        link.todayDown = sameDay ? todayDown_[static_cast<std::size_t>(index)] : 0;
        return link;
    };
    TrafficSnapshot out;
    out.proxy = totals(static_cast<int>(TrafficLink::Proxy));
    out.tunnel = totals(static_cast<int>(TrafficLink::Tunnel));
    return out;
}

QJsonObject TrafficLedger::toJson() const {
    const QString day = day_.isValid() ? day_.toString(QStringLiteral("yyyy-MM-dd")) : QString();
    const auto linkJson = [this](TrafficLink link) {
        const auto index = static_cast<std::size_t>(linkIndex(link));
        return counterJson(todayUp_[index], todayDown_[index]);
    };
    return QJsonObject{{"schema", kSchemaVersion},
                       {"date", day},
                       {trafficLinkKey(TrafficLink::Proxy), linkJson(TrafficLink::Proxy)},
                       {trafficLinkKey(TrafficLink::Tunnel), linkJson(TrafficLink::Tunnel)}};
}

TrafficLedger TrafficLedger::fromJson(const QJsonObject& object) {
    TrafficLedger empty;
    const auto reject = [&empty](const char* message) {
        empty.parseFailure_=Result::fail(localized("TrafficLedger",message));
        return empty;
    };
    if (!hasOnlyKeys(object, {QStringLiteral("schema"), QStringLiteral("date"),
                              QStringLiteral("proxy"), QStringLiteral("tunnel")})) {
        return reject(kUnknownField);
    }
    const QJsonValue schema = object.value(QStringLiteral("schema"));
    if (!schema.isDouble() || schema.toDouble() != static_cast<double>(kSchemaVersion)) {
        return reject(kSchema);
    }
    const QString format = QStringLiteral("yyyy-MM-dd");
    const QJsonValue dateValue = object.value(QStringLiteral("date"));
    if (!dateValue.isString()) return reject(kMissingDay);
    const QString dateText = dateValue.toString();
    const QDate day = QDate::fromString(dateText, format);
    if (!day.isValid() || day.toString(format) != dateText) return reject(kBadDay);

    std::array<qint64, kTrafficLinkCount> up{};
    std::array<qint64, kTrafficLinkCount> down{};
    for (int index = 0; index < kTrafficLinkCount; ++index) {
        const QJsonValue value = object.value(trafficLinkKey(static_cast<TrafficLink>(index)));
        if (!value.isObject()) return reject(kMissingLink);
        const QJsonObject counters = value.toObject();
        if (counters.size() != 2 ||
            !hasOnlyKeys(counters, {QStringLiteral("up"), QStringLiteral("down")})) {
            return reject(kBadLink);
        }
        if (!parseBytes(counters.value(QStringLiteral("up")), up[static_cast<std::size_t>(index)]) ||
            !parseBytes(counters.value(QStringLiteral("down")), down[static_cast<std::size_t>(index)])) {
            return reject(kBadBytes);
        }
    }

    TrafficLedger ledger;
    ledger.day_ = day;
    ledger.todayUp_ = up;
    ledger.todayDown_ = down;
    return ledger;
}

QString TrafficLedger::parseError() const {return parseFailure_.ok?QString():parseFailure_.errorMessage().render();}

Result TrafficLedger::valid() const {
    if (!parseFailure_.ok) return parseFailure_;
    if (!day_.isValid()) return Result::fail(localized("TrafficLedger","The ledger has no day"));
    for (std::size_t index = 0; index < static_cast<std::size_t>(kTrafficLinkCount); ++index) {
        // qint64 的上界即 kMaxBytes，写入路径已封顶；这里只防负数/内部损坏。
        if (runUp_[index] < 0 || runDown_[index] < 0 || todayUp_[index] < 0 || todayDown_[index] < 0) {
            return Result::fail(localized("TrafficLedger","Ledger byte counts are out of range"));
        }
    }
    return {};
}

} // namespace banapig