#pragma once
// CONTRACT owner=traffic-ledger layer=domain
// invariant: 今日累计是唯一跨重启事实；本次运行累计只属于当前进程，任何路径都不得把它当持久数据
// forbidden: 读取系统时钟或本机时区；在此做文件、网络、日志 I/O；推断流量来源语义（内核启动至今/会话累计）
// lifecycle: 启动 fromJson -> rollover(now)；每个采样 tick 先 rollover(now) 再 add()；退出前 toJson()
// tests: traffic_ledger_tests
// spec: docs/design/traffic-ledger.md

#include "Types.h"

#include <QDate>
#include <QDateTime>
#include <QJsonObject>
#include <QString>
#include <QtGlobal>
#include <array>
#include <limits>

namespace banapig {

// 账本的链路维度：只区分两条被计量的链路，不携带来源语义。
enum class TrafficLink : quint8 { Proxy = 0, Tunnel = 1 };

inline constexpr int kTrafficLinkCount = 2;
static_assert(static_cast<int>(TrafficLink::Tunnel) + 1 == kTrafficLinkCount);

// 稳定序列化键：JSON 字段名、日志与测试断言都用它，不随界面文案变化。
QString trafficLinkKey(TrafficLink link);

// 单链路读数：run* 是本次运行累计，today* 是今日累计（跨重启保留、跨日归零）。
struct TrafficLinkTotals {
    qint64 runUp = 0;
    qint64 runDown = 0;
    qint64 todayUp = 0;
    qint64 todayDown = 0;
    bool operator==(const TrafficLinkTotals&) const = default;
};

// 供 UI 直接取用的两条链路读数；直连不在账本内（不猜测来源）。
struct TrafficSnapshot {
    TrafficLinkTotals proxy;
    TrafficLinkTotals tunnel;

    // 非法链路返回全 0 读数，不抛异常。
    TrafficLinkTotals forLink(TrafficLink link) const;
    bool operator==(const TrafficSnapshot&) const = default;
};

// 流量日累计账本：纯值类型，时间一律由调用方注入，不持有句柄、无全局状态。
// 日界线取传入 QDateTime 自身的 date()，因此同一处接线必须始终用同一种时区构造 now（推荐本地时间）。
// 落盘格式见 toJson()/fromJson()：字节写成十进制字符串，因为 QJsonValue 的数字是 double，
// 超过 2^53 会丢字节；读取时也接受整数数字，写回时统一规范化成字符串。
class TrafficLedger {
public:
    static constexpr int kSchemaVersion = 1;
    static constexpr qint64 kMaxBytes = std::numeric_limits<qint64>::max();

    // 累加。负数增量、未知链路、尚未开日的账本都会被拒绝且不改动账面；
    // 超过 kMaxBytes 时饱和封顶而不是回绕。
    Result add(TrafficLink link, qint64 upBytes, qint64 downBytes);

    // 按 now.date() 判定跨日：日期变化时今日清零并采用新日期，同日幂等。
    // 不做时区换算（调用方传本地时间即可）；非法 QDateTime 被拒绝。
    // 跨日重开会清掉 fromJson 的降级标记（今日已归零，账本从此刻起可用）。
    Result rollover(const QDateTime& now);

    // 只读快照。now 与账本日期不同时 today* 返回 0（清理由 rollover 完成），run* 不受影响。
    TrafficSnapshot snapshot(const QDateTime& now) const;

    // 今日累计是唯一落盘事实；日期未开（从未 rollover）时写出空日期，fromJson 会拒绝该文档。
    QJsonObject toJson() const;
    // 结构性问题（缺字段、未知字段、版本不符、数值非法）一律返回空账本并记录 parseError，
    // 由调用方丢弃或重新开日；不抛异常。
    static TrafficLedger fromJson(const QJsonObject& object);

    bool hasDay() const noexcept { return day_.isValid(); }
    QDate day() const noexcept { return day_; }
    // 非空表示 fromJson 已降级为空账本，调用方不应把它当有效数据使用。
    QString parseError() const { return parseError_; }
    // 内部一致性：已开日、无解析错误、四个计数器都在 [0, kMaxBytes]。
    Result valid() const;

private:
    std::array<qint64, kTrafficLinkCount> runUp_{};
    std::array<qint64, kTrafficLinkCount> runDown_{};
    std::array<qint64, kTrafficLinkCount> todayUp_{};
    std::array<qint64, kTrafficLinkCount> todayDown_{};
    QDate day_;
    QString parseError_;
};

} // namespace banapig