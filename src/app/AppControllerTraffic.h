#pragma once
// 流量账本的控制器侧接线：把两条链路的累计计数器差分成单次增量，再写入 TrafficLedgerStore。
// 只做“差分 + 入账”，不读系统时钟（时间由调用方注入），不联网，不依赖 UI。
// 持久化不变量归 TrafficLedgerStore（见其 CONTRACT 与 traffic_ledger_store_tests）。

#include "domain/TrafficLedger.h"
#include "TrafficLedgerStore.h"

#include <QByteArray>
#include <QDateTime>
#include <QHash>
#include <QMutex>
#include <QPair>
#include <QString>
#include <QVector>

namespace banapig {

// 一次原始采样。两条链路分别可用：没有运行的内核/隧道不产生样本。
struct TrafficProxySample {
    bool available = false;
    qint64 uploadTotal = 0;   // mihomo /connections uploadTotal（内核启动至今）
    qint64 downloadTotal = 0; // mihomo /connections downloadTotal
};

struct TrafficTunnelPeerSample {
    int peerId = 0;
    qint64 rxBytes = 0; // 从 Peer 收到 → 下载
    qint64 txBytes = 0; // 发往 Peer → 上传
};

struct TrafficTunnelSample {
    bool available = false;
    QVector<TrafficTunnelPeerSample> peers;
};

struct TrafficRawSample {
    TrafficProxySample proxy;
    TrafficTunnelSample tunnel;
};

// 最近一次采样推导出的速率（字节/秒）。known=false 表示该链路没有可用基准
// （尚未采样、刚重置或计数器回退），界面应显示“—”而不是 0。
struct TrafficRates {
    qint64 proxyUp = 0;
    qint64 proxyDown = 0;
    qint64 tunnelUp = 0;
    qint64 tunnelDown = 0;
    bool proxyKnown = false;
    bool tunnelKnown = false;

    bool operator==(const TrafficRates&) const = default;
};

// 累计计数器 -> 单次增量，并维护两条链路各自的速率基准。
//
// 口径（与 docs/design/mihomo-wireguard-dual-engine.md「面板与统计口径」一致）：
// - 代理只吃 mihomo 的 uploadTotal/downloadTotal；隧道只吃 WireGuard 会话的 Peer 收发。
//   两条序列各自独立、绝不相加：TUN 与独立隧道可能观测到同一字节（串联路径），
//   合计数会把同一流量算两遍，因此这里不提供任何“合计”入口。
// - 计数器回退（内核/会话重启、Peer 重新建链）视为重新基准，本次增量 0；
//   不把回退或整个累计值当增量重复入账。
// - 隧道按 Peer 维护基线：一个 Peer 消失不吞掉其他 Peer 的增量。
// 本类只被控制器持有；内部互斥允许 GUI 线程采样与 worker 线程 flush 并发。
class TrafficAccounting {
public:
    explicit TrafficAccounting(QString dataRoot);

    // 文件 I/O；首次由有界 worker 调用，之后控制器只在需要时把 flush 放到 worker。
    Result load(const QDateTime& now);
    Result flush();

    // 采样 tick：store.add 内部先 rollover 再累加；无可用样本的链路不写账本。
    Result sample(const TrafficRawSample& raw, const QDateTime& now);

    TrafficSnapshot snapshot(const QDateTime& now) const;
    TrafficRates rates() const;
    // 两条链路里最近一次成功采样的时间；从未采样时无效。
    QDateTime lastSampleAt() const;
    bool loaded() const;
    bool corrupt() const;
    QString error() const;
    bool dirty() const;
    // 当前账本的规范 JSON（只读，不写盘）；用于避免重复写入相同内容。
    QByteArray serializedLedger() const;

    // 链路停止：丢弃该链路的速率与差分基准，避免把上次会话的累计差值带进新会话。
    void resetProxy();
    void resetTunnel();
    // 内核停止但可能马上重启：只清速率，保留差分基准；重启后计数回退路径会自动重新基准。
    void markProxyStopped();

private:
    Result commitProxy(const TrafficProxySample& sample, const QDateTime& now);
    Result commitTunnel(const TrafficTunnelSample& sample, const QDateTime& now);

    mutable QMutex mutex_;
    TrafficLedgerStore store_;
    TrafficRates rates_;
    QDateTime proxySampledAt_;
    QDateTime tunnelSampledAt_;
    qint64 proxyUp_ = 0;
    qint64 proxyDown_ = 0;
    bool proxyKnown_ = false;
    QHash<int, QPair<qint64, qint64>> peers_;
    bool loaded_ = false;
};

} // namespace banapig