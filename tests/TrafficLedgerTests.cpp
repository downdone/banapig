#include "domain/TrafficLedger.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QJsonValue>
#include <QPair>
#include <QTest>
#include <QTimeZone>

using namespace banapig;

namespace {

// 固定偏移时区：测试结果不依赖本机时区，也不依赖系统 tzdata。
QDateTime at(const QDate& day, const QTime& time, int offsetSeconds) {
    return QDateTime(day, time, QTimeZone::fromSecondsAheadOfUtc(offsetSeconds));
}

constexpr int kShanghai = 8 * 3600;
constexpr int kNewYork = -5 * 3600;

// 用远未来/远过去的日期，任何"偷偷读系统时间"的实现都会对不上。
QDateTime sampleDay() {
    return at(QDate(2031, 3, 1), QTime(9, 0), kShanghai);
}

QDateTime nextDay() {
    return at(QDate(2031, 3, 2), QTime(0, 1), kShanghai);
}

TrafficLedger ledgerOn(const QDateTime& now) {
    TrafficLedger ledger;
    ledger.rollover(now);
    return ledger;
}

} // namespace

class TrafficLedgerTests : public QObject {
    Q_OBJECT

private slots:
    void sameDayAddsAccumulatePerLink() {
        auto ledger = ledgerOn(sampleDay());
        QVERIFY(ledger.add(TrafficLink::Proxy, 100, 200).ok);
        QVERIFY(ledger.add(TrafficLink::Proxy, 50, 25).ok);
        QVERIFY(ledger.add(TrafficLink::Tunnel, 7, 8).ok);

        const auto snapshot = ledger.snapshot(sampleDay());
        QCOMPARE(snapshot.proxy.runUp, 150LL);
        QCOMPARE(snapshot.proxy.runDown, 225LL);
        QCOMPARE(snapshot.proxy.todayUp, 150LL);
        QCOMPARE(snapshot.proxy.todayDown, 225LL);
        QCOMPARE(snapshot.tunnel.runUp, 7LL);
        QCOMPARE(snapshot.tunnel.runDown, 8LL);
        QCOMPARE(snapshot.tunnel.todayUp, 7LL);
        QCOMPARE(snapshot.tunnel.todayDown, 8LL);
        // 两条链路独立累加，不求和。
        QCOMPARE(snapshot.forLink(TrafficLink::Proxy), snapshot.proxy);
        QCOMPARE(snapshot.forLink(TrafficLink::Tunnel), snapshot.tunnel);
    }

    void rolloverZeroesTodayButKeepsRun() {
        auto ledger = ledgerOn(sampleDay());
        QVERIFY(ledger.add(TrafficLink::Proxy, 100, 200).ok);
        QVERIFY(ledger.add(TrafficLink::Tunnel, 10, 20).ok);

        QVERIFY(ledger.rollover(nextDay()).ok);
        QCOMPARE(ledger.day(), nextDay().date());
        auto snapshot = ledger.snapshot(nextDay());
        QCOMPARE(snapshot.proxy.todayUp, 0LL);
        QCOMPARE(snapshot.proxy.todayDown, 0LL);
        QCOMPARE(snapshot.tunnel.todayUp, 0LL);
        QCOMPARE(snapshot.tunnel.todayDown, 0LL);
        // 本次运行累计不受跨日影响。
        QCOMPARE(snapshot.proxy.runUp, 100LL);
        QCOMPARE(snapshot.proxy.runDown, 200LL);
        QCOMPARE(snapshot.tunnel.runUp, 10LL);
        QCOMPARE(snapshot.tunnel.runDown, 20LL);

        // 新的一天从零开始累加。
        QVERIFY(ledger.add(TrafficLink::Proxy, 1, 2).ok);
        snapshot = ledger.snapshot(nextDay());
        QCOMPARE(snapshot.proxy.todayUp, 1LL);
        QCOMPARE(snapshot.proxy.todayDown, 2LL);
        QCOMPARE(snapshot.proxy.runUp, 101LL);
        QCOMPARE(snapshot.proxy.runDown, 202LL);
    }

    // 采样每个 tick 都会调用 rollover；同一天必须幂等，不能清掉已累计的今日数据。
    void rolloverIsIdempotentWithinTheSameDay() {
        auto ledger = ledgerOn(sampleDay());
        QVERIFY(ledger.add(TrafficLink::Proxy, 5, 6).ok);

        const auto laterSameDay = at(QDate(2031, 3, 1), QTime(23, 59, 59), kShanghai);
        QVERIFY(ledger.rollover(laterSameDay).ok);
        QCOMPARE(ledger.day(), QDate(2031, 3, 1));
        QCOMPARE(ledger.snapshot(laterSameDay).proxy.todayUp, 5LL);

        // 同一时刻的 UTC 表达仍是同一天，不清零。
        QVERIFY(ledger.rollover(laterSameDay.toUTC()).ok);
        QCOMPARE(ledger.snapshot(laterSameDay).proxy.todayUp, 5LL);
    }

    // 跨日边界只按传入 QDateTime 自身的日历日判断：既不换算 UTC，也不读本机时区。
    void rolloverFollowsInjectedDateNotHostOrUtc() {
        const auto beijingLate = at(QDate(2031, 3, 1), QTime(23, 59), kShanghai);
        const auto beijingAfterMidnight = at(QDate(2031, 3, 2), QTime(0, 1), kShanghai);
        // 这两个时刻在 UTC 里是同一天：按 UTC 判日的实现不会跨日。
        QCOMPARE(beijingLate.toUTC().date(), QDate(2031, 3, 1));
        QCOMPARE(beijingAfterMidnight.toUTC().date(), QDate(2031, 3, 1));
        // 这个时刻在 +08:00 本机已是 3/2，但传入值自身是 3/1：账本只认传入值。
        const auto newYorkLate = at(QDate(2031, 3, 1), QTime(23, 0), kNewYork);
        QCOMPARE(newYorkLate.toUTC().date(), QDate(2031, 3, 2));

        auto ledger = ledgerOn(beijingLate);
        QVERIFY(ledger.add(TrafficLink::Proxy, 9, 9).ok);
        QVERIFY(ledger.rollover(newYorkLate).ok);
        QCOMPARE(ledger.day(), QDate(2031, 3, 1));
        QCOMPARE(ledger.snapshot(beijingLate).proxy.todayUp, 9LL);

        QVERIFY(ledger.rollover(beijingAfterMidnight).ok);
        QCOMPARE(ledger.day(), QDate(2031, 3, 2));
        QCOMPARE(ledger.snapshot(beijingAfterMidnight).proxy.todayUp, 0LL);
        QCOMPARE(ledger.snapshot(beijingAfterMidnight).proxy.runUp, 9LL);
    }

    // 只读：跨日之后、rollover 之前读取，今日读数按 0 返回，且不会自行改账。
    void snapshotHidesYesterdayUntilRollover() {
        auto ledger = ledgerOn(sampleDay());
        QVERIFY(ledger.add(TrafficLink::Proxy, 40, 2).ok);

        const auto afterMidnight = ledger.snapshot(nextDay());
        QCOMPARE(afterMidnight.proxy.todayUp, 0LL);
        QCOMPARE(afterMidnight.proxy.todayDown, 0LL);
        QCOMPARE(afterMidnight.proxy.runUp, 40LL);
        QCOMPARE(ledger.day(), sampleDay().date());
        QCOMPARE(ledger.snapshot(sampleDay()).proxy.todayUp, 40LL);
    }

    void addRejectsNegativeUnknownAndUnopenedLedger() {
        auto ledger = ledgerOn(sampleDay());
        QVERIFY(ledger.add(TrafficLink::Proxy, 10, 10).ok);
        const auto before = ledger.snapshot(sampleDay());
        QVERIFY(!ledger.add(TrafficLink::Proxy, -1, 0).ok);
        QVERIFY(!ledger.add(TrafficLink::Proxy, 0, -1).ok);
        QVERIFY(!ledger.add(static_cast<TrafficLink>(77), 1, 1).ok);
        // 拒绝路径不得改动账面。
        QVERIFY(ledger.snapshot(sampleDay()) == before);

        TrafficLedger unopened;
        QVERIFY(!unopened.hasDay());
        QVERIFY(!unopened.valid().ok);
        QVERIFY(!unopened.add(TrafficLink::Proxy, 1, 1).ok);
        QVERIFY(!unopened.hasDay());
        QVERIFY(!unopened.valid().ok);
    }

    // 上限 2^63-1：饱和封顶，不回绕成小数。
    void addSaturatesAtTheLimit() {
        auto ledger = ledgerOn(sampleDay());
        QVERIFY(ledger.add(TrafficLink::Proxy, TrafficLedger::kMaxBytes - 10, 0).ok);
        QVERIFY(ledger.add(TrafficLink::Proxy, 100, 0).ok);
        const auto snapshot = ledger.snapshot(sampleDay());
        QCOMPARE(snapshot.proxy.runUp, TrafficLedger::kMaxBytes);
        QCOMPARE(snapshot.proxy.todayUp, TrafficLedger::kMaxBytes);
        QCOMPARE(snapshot.proxy.runDown, 0LL);
    }

    void jsonRoundTripIsStableAndExact() {
        auto ledger = ledgerOn(sampleDay());
        // 这两个值都超过 2^53：写成 JSON 数字会丢字节，必须写成十进制字符串。
        constexpr qint64 hugeUp = 9223372036854775807LL;
        constexpr qint64 hugeDown = 1234567890123456789LL;
        QVERIFY(ledger.add(TrafficLink::Proxy, hugeUp, hugeDown).ok);
        QVERIFY(ledger.add(TrafficLink::Tunnel, 42, 7).ok);

        const QJsonObject json = ledger.toJson();
        QCOMPARE(json.value("schema").toInt(), TrafficLedger::kSchemaVersion);
        QCOMPARE(json.value("date").toString(), QStringLiteral("2031-03-01"));
        QCOMPARE(json.value("proxy").toObject().value("up").toString(),
                 QStringLiteral("9223372036854775807"));
        QCOMPARE(json.value("proxy").toObject().value("down").toString(),
                 QStringLiteral("1234567890123456789"));
        QCOMPARE(json.value("tunnel").toObject().value("up").toString(), QStringLiteral("42"));
        QCOMPARE(json.value("tunnel").toObject().value("down").toString(), QStringLiteral("7"));

        const auto restored = TrafficLedger::fromJson(json);
        QVERIFY2(restored.parseError().isEmpty(), qPrintable(restored.parseError()));
        QVERIFY(restored.valid().ok);
        // 往返稳定：再写一次必须逐字段相同。
        QCOMPARE(restored.toJson(), json);
        QCOMPARE(restored.snapshot(sampleDay()).proxy.todayUp, hugeUp);
        QCOMPARE(restored.snapshot(sampleDay()).proxy.todayDown, hugeDown);
    }

    // 今日累计跨重启保留；本次运行累计属于进程，重启后从 0 开始。
    void jsonRestoresTodayButNotRun() {
        auto ledger = ledgerOn(sampleDay());
        QVERIFY(ledger.add(TrafficLink::Proxy, 500, 600).ok);
        QVERIFY(ledger.add(TrafficLink::Tunnel, 1, 2).ok);

        const auto restored = TrafficLedger::fromJson(ledger.toJson());
        QVERIFY(restored.valid().ok);
        const auto snapshot = restored.snapshot(sampleDay());
        QCOMPARE(snapshot.proxy.todayUp, 500LL);
        QCOMPARE(snapshot.proxy.todayDown, 600LL);
        QCOMPARE(snapshot.tunnel.todayUp, 1LL);
        QCOMPARE(snapshot.tunnel.todayDown, 2LL);
        QCOMPARE(snapshot.proxy.runUp, 0LL);
        QCOMPARE(snapshot.proxy.runDown, 0LL);
        QCOMPARE(snapshot.tunnel.runUp, 0LL);
        QCOMPARE(restored.day(), sampleDay().date());
    }

    // 未知/缺字段不能抛异常：一律降级为空账本 + parseError，由调用方丢弃或重新开日。
    void jsonDegradesSafelyOnUnknownOrMissingFields() {
        const auto good = ledgerOn(sampleDay()).toJson();
        QVector<QJsonObject> invalid;
        // 未知顶层字段与未知链路字段。
        {
            auto value = good;
            value.insert("direct", QJsonObject{});
            invalid.append(value);
        }
        {
            auto value = good;
            auto proxy = value.value("proxy").toObject();
            proxy.insert("run_up", 1);
            value.insert("proxy", proxy);
            invalid.append(value);
        }
        // 缺字段。
        {
            auto value = good;
            value.remove("schema");
            invalid.append(value);
        }
        {
            auto value = good;
            value.remove("date");
            invalid.append(value);
        }
        {
            auto value = good;
            value.remove("proxy");
            invalid.append(value);
        }
        {
            auto value = good;
            value.remove("tunnel");
            invalid.append(value);
        }
        {
            auto value = good;
            auto proxy = value.value("proxy").toObject();
            proxy.remove("down");
            value.insert("proxy", proxy);
            invalid.append(value);
        }
        // 版本、日期与类型不符。
        {
            auto value = good;
            value.insert("schema", 2);
            invalid.append(value);
        }
        {
            auto value = good;
            value.insert("date", QStringLiteral("2031-3-1"));
            invalid.append(value);
        }
        {
            auto value = good;
            value.insert("date", QStringLiteral("2031-02-30"));
            invalid.append(value);
        }
        {
            auto value = good;
            value.insert("date", QJsonValue::Null);
            invalid.append(value);
        }
        invalid.append(QJsonObject());

        for (const auto& value : invalid) {
            auto parsed = TrafficLedger::fromJson(value);
            QVERIFY(!parsed.parseError().isEmpty());
            QVERIFY(!parsed.valid().ok);
            QVERIFY(!parsed.hasDay());
            // 降级账本不能记账，也不会带出任何读数。
            QVERIFY(!parsed.add(TrafficLink::Proxy, 1, 1).ok);
            QCOMPARE(parsed.snapshot(sampleDay()), TrafficSnapshot{});
        }
        // 未开日的账本写出的空日期文档同样会被拒绝（生命周期要求先 rollover 再持久化）。
        QVERIFY(!TrafficLedger::fromJson(TrafficLedger{}.toJson()).valid().ok);
        // 降级账本在 rollover 后恢复可用：今日从零开始，标记清空。
        auto recovered = TrafficLedger::fromJson(QJsonObject{});
        QVERIFY(!recovered.valid().ok);
        QVERIFY(recovered.rollover(sampleDay()).ok);
        QVERIFY(recovered.valid().ok);
        QVERIFY(recovered.parseError().isEmpty());
        QVERIFY(recovered.add(TrafficLink::Proxy, 1, 1).ok);
        QCOMPARE(recovered.snapshot(sampleDay()).proxy.todayUp, 1LL);
    }

    void jsonRejectsInvalidCounters() {
        const auto good = ledgerOn(sampleDay()).toJson();
        const auto withCounter = [&good](const QString& link, const QString& field, const QJsonValue& value) {
            QJsonObject object = good;
            QJsonObject counters = object.value(link).toObject();
            counters.insert(field, value);
            object.insert(link, counters);
            return object;
        };
        const QVector<QPair<QJsonValue, const char*>> rejected{
            {-5, "负数数字"},
            {QStringLiteral("-5"), "负数字符串"},
            {1.5, "非整数数字"},
            {QStringLiteral("1.5"), "非整数字符串"},
            {QStringLiteral("9223372036854775808"), "超过 2^63-1 的字符串"},
            {1e19, "超过 2^63-1 的数字"},
            {QStringLiteral("12abc"), "非数字字符串"},
            {QStringLiteral(""), "空字符串"},
            {true, "布尔"},
            {QJsonArray{}, "数组"},
            {QJsonValue::Null, "空值"},
        };
        for (const auto& [value, reason] : rejected) {
            const auto parsed = TrafficLedger::fromJson(withCounter("proxy", "up", value));
            QVERIFY2(!parsed.parseError().isEmpty(), reason);
            QVERIFY2(!parsed.valid().ok, reason);
            QVERIFY2(!parsed.hasDay(), reason);
        }
        // 合法写法：≤2^53 的整数字面量被接受，写回时规范化为十进制字符串。
        const auto fromNumber = TrafficLedger::fromJson(withCounter("proxy", "up", 42));
        QVERIFY(fromNumber.valid().ok);
        QCOMPARE(fromNumber.snapshot(sampleDay()).proxy.todayUp, 42LL);
        QCOMPARE(fromNumber.toJson().value("proxy").toObject().value("up").toString(),
                 QStringLiteral("42"));
    }

    void linkKeysAreStableAndDistinct() {
        QCOMPARE(trafficLinkKey(TrafficLink::Proxy), QStringLiteral("proxy"));
        QCOMPARE(trafficLinkKey(TrafficLink::Tunnel), QStringLiteral("tunnel"));
        QVERIFY(trafficLinkKey(TrafficLink::Proxy) != trafficLinkKey(TrafficLink::Tunnel));
        QCOMPARE(kTrafficLinkCount, 2);
        // 未知链路的安全读数与安全键，不崩溃。
        QCOMPARE(TrafficSnapshot{}.forLink(static_cast<TrafficLink>(200)), TrafficLinkTotals{});
        QVERIFY(!trafficLinkKey(static_cast<TrafficLink>(200)).isEmpty());
    }

    void invalidTimeIsRejected() {
        auto ledger = ledgerOn(sampleDay());
        QVERIFY(ledger.add(TrafficLink::Proxy, 3, 4).ok);
        QVERIFY(!ledger.rollover(QDateTime()).ok);
        QCOMPARE(ledger.day(), QDate(2031, 3, 1));
        QCOMPARE(ledger.snapshot(sampleDay()).proxy.todayUp, 3LL);
        // 无效时间的快照不崩溃：无法确认是哪一天，今日读数按 0，运行累计照常。
        QCOMPARE(ledger.snapshot(QDateTime()).proxy.todayUp, 0LL);
        QCOMPARE(ledger.snapshot(QDateTime()).proxy.runUp, 3LL);
    }

    // 日期回拨：今日累计清零（今日只对当前日期有效）。
    void rolloverBackwardsClearsToday() {
        TrafficLedger ledger;
        const QDateTime day1(QDate(2031, 3, 2), QTime(12, 0), QTimeZone::UTC);
        const QDateTime day0(QDate(2031, 3, 1), QTime(12, 0), QTimeZone::UTC);
        QVERIFY(ledger.rollover(day1).ok);
        QVERIFY(ledger.add(TrafficLink::Proxy, 10, 20).ok);
        QCOMPARE(ledger.snapshot(day1).proxy.todayUp, qint64(10));
        QVERIFY(ledger.rollover(day0).ok);
        TrafficSnapshot back = ledger.snapshot(day0);
        QCOMPARE(back.proxy.todayUp, qint64(0));
        QCOMPARE(back.proxy.runUp, qint64(10));
    }

    // 漏调 rollover 的 add 落在旧日期桶：snapshot 对新日期显示 0，rollover 后清空。
    void addWithoutRolloverStaysInPreviousDay() {
        TrafficLedger ledger;
        const QDateTime day1(QDate(2031, 3, 2), QTime(12, 0), QTimeZone::UTC);
        const QDateTime day2(QDate(2031, 3, 3), QTime(12, 0), QTimeZone::UTC);
        QVERIFY(ledger.rollover(day1).ok);
        QVERIFY(ledger.add(TrafficLink::Proxy, 5, 5).ok);
        QCOMPARE(ledger.snapshot(day2).proxy.todayUp, qint64(0));
        QVERIFY(ledger.add(TrafficLink::Proxy, 5, 5).ok);
        QCOMPARE(ledger.snapshot(day2).proxy.todayUp, qint64(0));
        QCOMPARE(ledger.snapshot(day2).proxy.runUp, qint64(10));
        QVERIFY(ledger.rollover(day2).ok);
        QCOMPARE(ledger.snapshot(day2).proxy.todayUp, qint64(0));
    }

    // 超过 2^53 的 JSON 数字拒绝（必须用字符串表达）。
    void jsonRejectsUnsafeNumericCounters() {
        QJsonObject doc{{"schema", 1}, {"date", "2031-03-02"},
                        {"proxy", QJsonObject{{"up", 9007199254740993.0}, {"down", "1"}}},
                        {"tunnel", QJsonObject{{"up", "0"}, {"down", "0"}}}};
        TrafficLedger ledger = TrafficLedger::fromJson(doc);
        QVERIFY(!ledger.valid().ok);
        QCOMPARE(ledger.snapshot(QDateTime(QDate(2031, 3, 2), QTime(12, 0), QTimeZone::UTC)).proxy.todayUp, qint64(0));
    }
};

QTEST_MAIN(TrafficLedgerTests)
#include "TrafficLedgerTests.moc"