#pragma once
// CONTRACT owner=traffic-ledger-store layer=app
// invariant: 唯一落盘事实是 dataRoot/traffic-ledger.json 的今日累计；本次运行累计永不落盘；损坏文件在 reset 前不得被覆盖
// forbidden: 读取系统时钟或本机时区；联网；依赖 UI；把账本写进 state.dat、订阅目录或 dataRoot 之外的路径
// lifecycle: 启动 load(now)；采样 tick 先 add(link,up,down,now) 再按节流 flush()；退出前 save()；损坏时先 reset(now)
// tests: traffic_ledger_store_tests
// spec: docs/design/traffic-ledger.md

#include "domain/TrafficLedger.h"

#include <QDateTime>
#include <QString>
#include <QtGlobal>

namespace banapig {

// 流量账本的持久化层：把 domain 的纯值账本落到数据目录根下的 traffic-ledger.json。
// 时间一律由调用方注入，本类不读系统时钟；save() 不做隐式 rollover，跨日由调用方在采样 tick 里完成。
// 文件名是常量、路径只由 dataRoot 拼出，因此本类没有"账本路径"入参，也就不存在 .. 或绝对路径的注入面。
// 损坏/无法读取的文件只报告不覆盖：load 失败后 add()/save()/flush() 全部拒绝，直到 reset(now) 明确丢弃。
// 纯类，不持句柄、无信号；调用方（控制器）负责在合适的有界 worker 上调用，避免在 GUI 线程做大文件读写。
class TrafficLedgerStore {
public:
    // 正常账本只有几百字节；上限用来拒绝被替换成的大文件，避免整份读进内存。
    static constexpr qint64 kMaxFileBytes = 64 * 1024;

    static QString fileName();

    explicit TrafficLedgerStore(QString dataRoot);

    // 读文件 -> fromJson -> rollover(now)。文件不存在视为空账本成功（不创建文件）。
    // 损坏、超大、无法读取：返回失败、账本保持空且未开日、原文件一字不动。
    // 已开日但日期不是今天时只做内存 rollover（今日归零），不写盘。
    Result load(const QDateTime& now);

    // 仅当 valid() 时原子写；失败不改动原文件，dirty 保持为真以便重试。
    // 不 rollover：写出的就是当前内存账本的日期，跨日归一由调用方负责。
    Result save();

    // 内部先 rollover(now) 再 add，成功后标记 dirty；供采样 tick 使用。
    Result add(TrafficLink link, qint64 upBytes, qint64 downBytes, const QDateTime& now);

    // 节流出口：只在 dirty 时 save()，否则直接成功且不碰磁盘。
    Result flush();

    // 显式丢弃当前内存账本（含损坏状态）：清空后以 now 重新开日并允许下一次 save 覆盖旧文件。
    // 这是唯一解除"损坏不覆盖"的入口。
    Result reset(const QDateTime& now);

    const TrafficLedger& ledger() const noexcept { return ledger_; }
    QString filePath() const;
    const QString& dataRoot() const noexcept { return dataRoot_; }
    bool dirty() const noexcept { return dirty_; }
    // load 因文件损坏而失败后为真；reset 才解除。
    bool corrupt() const noexcept { return corrupt_; }
    // 最近一次损坏/失败原因，供调用方在 reset 前向用户解释。
    QString error() const { return error_; }

private:
    Result refuseWhenCorrupt() const;
    Result validateDataRoot() const;

    QString dataRoot_;
    TrafficLedger ledger_;
    QString error_;
    bool dirty_ = false;
    bool corrupt_ = false;
};

} // namespace banapig