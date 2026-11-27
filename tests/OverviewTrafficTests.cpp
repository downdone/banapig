#include "app/AppController.h"
#include "app/AppControllerTraffic.h"
#include "app/TrafficLedgerStore.h"
#include "domain/TrafficLedger.h"
#include "platform/GlobalHotkeys.h"
#include "profile/SubscriptionDownloader.h"
#include "profile/WebDavClient.h"

#include <QAbstractButton>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QLabel>
#include <QScrollArea>
#include <QScrollBar>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QTimeZone>

#include <memory>

using namespace mlash;

namespace {

// 固定偏移时区：测试不读本机时区，也不依赖系统 tzdata。
QDateTime at(const QDate& day, const QTime& time, int offsetSeconds) {
    return QDateTime(day, time, QTimeZone::fromSecondsAheadOfUtc(offsetSeconds));
}

constexpr int kShanghai = 8 * 3600;

QDateTime dayOne() { return at(QDate(2031, 3, 1), QTime(9, 0), kShanghai); }
QDateTime dayOneLater(int seconds) { return dayOne().addSecs(seconds); }
QDateTime dayTwo() { return at(QDate(2031, 3, 2), QTime(0, 30), kShanghai); }

QByteArray readAll(const QString& path) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) return {};
    return file.readAll();
}

bool writeAll(const QString& path, const QByteArray& bytes) {
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) return false;
    return file.write(bytes) == bytes.size();
}

TrafficRawSample proxySample(qint64 up, qint64 down) {
    TrafficRawSample raw;
    raw.proxy = TrafficProxySample{true, up, down};
    return raw;
}

TrafficRawSample tunnelSample(std::initializer_list<TrafficTunnelPeerSample> peers) {
    TrafficRawSample raw;
    raw.tunnel.available = true;
    raw.tunnel.peers = QVector<TrafficTunnelPeerSample>(peers);
    return raw;
}

} // namespace

class OverviewTrafficTests : public QObject {
    Q_OBJECT

private slots:
    void init() {
        dir_ = std::make_unique<QTemporaryDir>();
        QVERIFY(dir_->isValid());
    }

    void cleanup() { dir_.reset(); }

    // 每条链路只吃自己的累计计数器：TUN 与独立隧道可能观测同一字节，两条序列不合并、不相加。
    void incrementsStayPerLinkAndOverlapIsNotSummed() {
        TrafficAccounting accounting(root());
        QVERIFY(accounting.load(dayOne()).ok);

        QVERIFY(accounting.sample(proxySample(100, 200), dayOne()).ok);
        auto snapshot = accounting.snapshot(dayOne());
        QCOMPARE(snapshot.proxy.runUp, 100LL);
        QCOMPARE(snapshot.proxy.runDown, 200LL);
        QCOMPARE(snapshot.proxy.todayUp, 100LL);
        QCOMPARE(snapshot.tunnel.runUp, 0LL);

        // 同一次 tick 两条链路都在增长：各自入账，代理不把隧道增量算进来。
        TrafficRawSample raw = proxySample(250, 260);
        raw.tunnel.available = true;
        raw.tunnel.peers = {{1, 500, 300}};
        QVERIFY(accounting.sample(raw, dayOneLater(2)).ok);
        snapshot = accounting.snapshot(dayOneLater(2));
        QCOMPARE(snapshot.proxy.runUp, 250LL);
        QCOMPARE(snapshot.proxy.runDown, 260LL);
        // 隧道 rx 是下载、tx 是上传。
        QCOMPARE(snapshot.tunnel.runDown, 500LL);
        QCOMPARE(snapshot.tunnel.runUp, 300LL);

        // 重叠场景：代理与隧道看到同一批字节；代理仍只增加自己的差值。
        raw = proxySample(400, 500);
        raw.tunnel.available = true;
        raw.tunnel.peers = {{1, 750, 450}};
        QVERIFY(accounting.sample(raw, dayOneLater(4)).ok);
        snapshot = accounting.snapshot(dayOneLater(4));
        QCOMPARE(snapshot.proxy.runUp, 400LL);
        QCOMPARE(snapshot.proxy.runDown, 500LL);
        QCOMPARE(snapshot.tunnel.runDown, 750LL);
        QCOMPARE(snapshot.tunnel.runUp, 450LL);
        // 不存在“合计”字段：任何一侧都不等于两链路之和。
        QVERIFY(snapshot.proxy.runUp != snapshot.tunnel.runUp + 400LL);
        QVERIFY(snapshot.tunnel.runDown != snapshot.proxy.runDown + 750LL);
    }

    // 计数器回退（内核/会话重启）按新会话重新基准：新累计记入，旧字节不重复、不丢失。
    void counterResetRebasesInsteadOfDoubleCounting() {
        TrafficAccounting accounting(root());
        QVERIFY(accounting.load(dayOne()).ok);
        QVERIFY(accounting.sample(proxySample(1000, 2000), dayOne()).ok);

        QVERIFY(accounting.sample(proxySample(10, 20), dayOneLater(2)).ok);
        auto snapshot = accounting.snapshot(dayOneLater(2));
        QCOMPARE(snapshot.proxy.runUp, 1010LL);
        QCOMPARE(snapshot.proxy.runDown, 2020LL);

        QVERIFY(accounting.sample(proxySample(60, 80), dayOneLater(4)).ok);
        snapshot = accounting.snapshot(dayOneLater(4));
        QCOMPARE(snapshot.proxy.runUp, 1060LL);
        QCOMPARE(snapshot.proxy.runDown, 2080LL);
    }

    // 隧道按 Peer 维护基线：一个 Peer 消失不吞掉另一个 Peer 的增量，新 Peer 从当前值起算。
    void tunnelPeersTrackTheirOwnBaselines() {
        TrafficAccounting accounting(root());
        QVERIFY(accounting.load(dayOne()).ok);

        TrafficRawSample raw;
        raw.tunnel.available = true;
        raw.tunnel.peers = {{1, 100, 200}, {2, 500, 600}};
        QVERIFY(accounting.sample(raw, dayOne()).ok);
        QCOMPARE(accounting.snapshot(dayOne()).tunnel.runDown, 600LL);
        QCOMPARE(accounting.snapshot(dayOne()).tunnel.runUp, 800LL);

        // Peer 2 下线：只结算 Peer 1 的增量，Peer 2 的 500/600 不被重复计数。
        raw.tunnel.peers = {{1, 150, 260}};
        QVERIFY(accounting.sample(raw, dayOneLater(2)).ok);
        auto snapshot = accounting.snapshot(dayOneLater(2));
        QCOMPARE(snapshot.tunnel.runDown, 650LL);
        QCOMPARE(snapshot.tunnel.runUp, 860LL);

        // 新 Peer 3 首次出现：它自己的计数从 0 起算，当前值属于本次运行，记入账本。
        raw.tunnel.peers = {{1, 150, 260}, {3, 900, 900}};
        QVERIFY(accounting.sample(raw, dayOneLater(4)).ok);
        snapshot = accounting.snapshot(dayOneLater(4));
        QCOMPARE(snapshot.tunnel.runDown, 1550LL);
        QCOMPARE(snapshot.tunnel.runUp, 1760LL);

        // Peer 1 重新建链、计数回退：只按新会话当前累计补记，不重复旧值。
        raw.tunnel.peers = {{1, 10, 20}, {3, 900, 900}};
        QVERIFY(accounting.sample(raw, dayOneLater(6)).ok);
        snapshot = accounting.snapshot(dayOneLater(6));
        QCOMPARE(snapshot.tunnel.runDown, 1560LL);
        QCOMPARE(snapshot.tunnel.runUp, 1780LL);
    }

    // 首次采样没有基准，速率未知；第二次起按注入的时间差计算，单位字节/秒。
    void ratesUseInjectedClock() {
        TrafficAccounting accounting(root());
        QVERIFY(accounting.load(dayOne()).ok);
        TrafficRawSample raw = proxySample(100, 200);
        raw.tunnel.available = true;
        raw.tunnel.peers = {{1, 0, 0}};
        QVERIFY(accounting.sample(raw, dayOne()).ok);
        QVERIFY(!accounting.rates().proxyKnown);
        QVERIFY(!accounting.rates().tunnelKnown);

        raw = proxySample(300, 600);
        raw.tunnel.available = true;
        raw.tunnel.peers = {{1, 100, 50}};
        QVERIFY(accounting.sample(raw, dayOneLater(2)).ok);
        const auto rates = accounting.rates();
        QVERIFY(rates.proxyKnown);
        QVERIFY(rates.tunnelKnown);
        QCOMPARE(rates.proxyUp, 100LL);
        QCOMPARE(rates.proxyDown, 200LL);
        QCOMPARE(rates.tunnelDown, 50LL);
        QCOMPARE(rates.tunnelUp, 25LL);

        // 链路停止后速率未知，不把上次速率当当前速率继续显示。
        accounting.resetProxy();
        QVERIFY(!accounting.rates().proxyKnown);
        QVERIFY(accounting.rates().tunnelKnown);
    }

    // 重启只保留今日累计；本次运行累计归零，并在磁盘值上继续叠加。
    void restartKeepsTodayAndResetsRun() {
        {
            TrafficAccounting accounting(root());
            QVERIFY(accounting.load(dayOne()).ok);
            QVERIFY(accounting.sample(proxySample(1536, 8192), dayOne()).ok);
            QVERIFY(accounting.sample(tunnelSample({{1, 4096, 2048}}), dayOne()).ok);
            QVERIFY(accounting.flush().ok);
        }

        TrafficAccounting restarted(root());
        const auto loaded = restarted.load(dayOne());
        QVERIFY2(loaded.ok, qPrintable(loaded.error));
        auto snapshot = restarted.snapshot(dayOne());
        QCOMPARE(snapshot.proxy.todayUp, 1536LL);
        QCOMPARE(snapshot.proxy.todayDown, 8192LL);
        QCOMPARE(snapshot.tunnel.todayDown, 4096LL);
        QCOMPARE(snapshot.tunnel.todayUp, 2048LL);
        QCOMPARE(snapshot.proxy.runUp, 0LL);
        QCOMPARE(snapshot.tunnel.runUp, 0LL);

        QVERIFY(restarted.sample(proxySample(1, 2), dayOne()).ok);
        QVERIFY(restarted.flush().ok);
        TrafficAccounting third(root());
        QVERIFY(third.load(dayOne()).ok);
        snapshot = third.snapshot(dayOne());
        QCOMPARE(snapshot.proxy.todayUp, 1537LL);
        QCOMPARE(snapshot.proxy.runUp, 0LL);
    }

    // 损坏文件：降级为空账本、不崩溃；原文件保留，写入被拒绝。
    void corruptFileDegradesToEmptyLedger() {
        const QString path = QDir(root()).filePath(TrafficLedgerStore::fileName());
        const QByteArray corrupt = "{ not a ledger";
        QVERIFY(writeAll(path, corrupt));

        TrafficAccounting accounting(root());
        const auto loaded = accounting.load(dayOne());
        QVERIFY(!loaded.ok);
        QVERIFY(accounting.corrupt());
        QVERIFY(!accounting.error().isEmpty());
        QCOMPARE(accounting.snapshot(dayOne()), TrafficSnapshot{});
        QVERIFY(!accounting.sample(proxySample(1, 2), dayOne()).ok);
        QCOMPARE(accounting.snapshot(dayOne()), TrafficSnapshot{});
        QCOMPARE(readAll(path), corrupt);
    }

    // AppController 启动时加载账本；损坏时只上报一次用户可见错误，并保持空账本。
    void appControllerReportsCorruptLedgerOnce() {
        const QString path = QDir(root()).filePath(TrafficLedgerStore::fileName());
        QVERIFY(writeAll(path, QByteArrayLiteral("{ damaged")));

        AppController controller(root(), true);
        QSignalSpy initialized(&controller, &AppController::initialized);
        QSignalSpy finished(&controller, &AppController::operationFinished);
        controller.initialize();
        QTRY_COMPARE_WITH_TIMEOUT(initialized.size(), 1, 15000);
        QCoreApplication::processEvents();

        QVERIFY(!controller.trafficLedgerError().isEmpty());
        QCOMPARE(controller.trafficSnapshot(), TrafficSnapshot{});
        int ledgerFailures = 0;
        for (const auto& arguments : finished) {
            if (arguments.value(1).toString().contains(QStringLiteral("流量账本"))) ++ledgerFailures;
        }
        QCOMPARE(ledgerFailures, 1);
        QCOMPARE(readAll(path), QByteArrayLiteral("{ damaged"));
    }

    // AppController 走与生产相同的入账路径；重启后 today 保留、run 归零由账本持久化保证。
    void appControllerSamplesAndPersistsThroughExitFlush() {
        const auto now = QDateTime::currentDateTime();
        {
            AppController controller(root(), true);
            QSignalSpy initialized(&controller, &AppController::initialized);
            controller.initialize();
            QTRY_COMPARE_WITH_TIMEOUT(initialized.size(), 1, 15000);
            QCOMPARE(controller.trafficSnapshot(), TrafficSnapshot{});

            TrafficRawSample raw = proxySample(1536, 8192);
            raw.tunnel.available = true;
            raw.tunnel.peers = {{1, 4096, 2048}};
            controller.applyTrafficSampleForTests(raw, now);
            auto snapshot = controller.trafficSnapshot();
            QCOMPARE(snapshot.proxy.runUp, 1536LL);
            QCOMPARE(snapshot.proxy.todayDown, 8192LL);
            QCOMPARE(snapshot.tunnel.runDown, 4096LL);
            QVERIFY(controller.flushTrafficLedgerForTests().ok);
        }

        AppController restarted(root(), true);
        QSignalSpy initialized(&restarted, &AppController::initialized);
        restarted.initialize();
        QTRY_COMPARE_WITH_TIMEOUT(initialized.size(), 1, 15000);
        const auto snapshot = restarted.trafficSnapshot();
        QCOMPARE(snapshot.proxy.todayUp, 1536LL);
        QCOMPARE(snapshot.proxy.todayDown, 8192LL);
        QCOMPARE(snapshot.tunnel.todayDown, 4096LL);
        QCOMPARE(snapshot.proxy.runUp, 0LL);
        QCOMPARE(snapshot.tunnel.runUp, 0LL);
    }

private:
    QString root() const { return dir_->path(); }

    std::unique_ptr<QTemporaryDir> dir_;
};

QTEST_MAIN(OverviewTrafficTests)
#include "OverviewTrafficTests.moc"
