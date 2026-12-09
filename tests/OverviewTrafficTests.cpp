#include "common/Translation.h"
#include <QScopeGuard>
#include "app/AppController.h"
#include "app/AppControllerTraffic.h"
#include "app/TrafficLedgerStore.h"
#include "domain/TrafficLedger.h"
#include "platform/GlobalHotkeys.h"
#include "profile/SubscriptionDownloader.h"
#include "profile/WebDavClient.h"
#include "ui/OverviewTrafficPanel.h"
#include "ui/UiTheme.h"
#include "UiTestHelpers.h"

#include <QAbstractButton>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QLabel>
#include <QLineEdit>
#include <QScrollArea>
#include <QScrollBar>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QTimeZone>
#include <QTimer>
#include <QVBoxLayout>

#include <memory>

using namespace banapig;
static void initializeBrandFixture() { Q_INIT_RESOURCE(brand); }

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

OverviewTrafficPanel::Data panelData(bool proxyRunning, bool tunnelRunning, bool ratesKnown) {
    OverviewTrafficPanel::Data data;
    data.proxyRunning = proxyRunning;
    data.tunnelRunning = tunnelRunning;
    data.proxyRateKnown = ratesKnown;
    data.tunnelRateKnown = ratesKnown;
    data.proxyUpRate = 1024;
    data.proxyDownRate = 4096;
    data.tunnelUpRate = 512;
    data.tunnelDownRate = 2048;
    data.totals.proxy.runUp = 1536;
    data.totals.proxy.runDown = 8192;
    data.totals.proxy.todayUp = 10240;
    data.totals.proxy.todayDown = 20480;
    data.totals.tunnel.runUp = 4096;
    data.totals.tunnel.runDown = 2048;
    data.totals.tunnel.todayUp = 8192;
    data.totals.tunnel.todayDown = 4096;
    data.sampledAt = QDateTime::currentDateTime();
    return data;
}

// 把控件渲染到透明画布，返回实际绘制过的像素数：用于证明“无数据不画任何线”。
int paintedPixels(QWidget* widget) {
    if (!widget || widget->size().isEmpty()) return 0;
    QImage image(widget->size(), QImage::Format_ARGB32);
    image.fill(Qt::transparent);
    widget->render(&image, QPoint(), QRegion(), QWidget::DrawChildren);
    int painted = 0;
    for (int y = 0; y < image.height(); ++y) {
        const auto* line = reinterpret_cast<const QRgb*>(image.constScanLine(y));
        for (int x = 0; x < image.width(); ++x) {
            if (qAlpha(line[x]) != 0) ++painted;
        }
    }
    return painted;
}

} // namespace

class OverviewTrafficTests : public QObject {
    Q_OBJECT

private slots:
    void init() {
        QVERIFY(Translation::instance().setLanguage("zh_CN"));
        dir_ = std::make_unique<QTemporaryDir>();
        QVERIFY(dir_->isValid());
    }

    void cleanup() { dir_.reset(); }

    void trafficSurfaceVisualMatrix() {
        initializeBrandFixture();
        for(const auto& theme:QStringList{"light","dark"})for(int scale:{100,120})for(int width:{1040,560}) {
            UiTheme::setPreferences(theme,scale);
            QWidget host;auto* layout=new QVBoxLayout(&host);
            auto* panel=new OverviewTrafficPanel(&host);layout->addWidget(panel);layout->addStretch();
            host.resize(width,640);host.show();
            const int speeds[]{14,19,17,36,25,45,40,64,42,31,48,53,28,36,24,32};
            for(int i=0;i<32;++i){auto d=panelData(true,true,true);d.sampledAt=dayOneLater(i*4);d.proxyDownRate=speeds[i%16]*16000;d.tunnelDownRate=speeds[(i+6)%16]*7000;panel->setData(d);}
            QTest::qWait(20);
            QVERIFY(host.width()<=width);QVERIFY(panel->minimumSizeHint().width()<=width);
            if(const auto output=qEnvironmentVariable("BANAPIG_UI_SCREENSHOTS");!output.isEmpty()) {
                QDir().mkpath(output);QVERIFY(host.grab().save(output+QString("/overview-traffic-%1-%2-%3.png").arg(theme).arg(scale).arg(width)));
            }
        }
        UiTheme::setPreferences("system",100);
    }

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
        // 只断定“恰有一次失败回执”这一稳定事实；错误文案归目录，不绑定具体语言。
        int ledgerFailures = 0;
        for (const auto& arguments : finished) {
            if (!arguments.value(0).toBool()) ++ledgerFailures;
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

    // 空态区分“未启动”和“已启动但无采样”；无样本时曲线控件不绘制任何像素（不画 0 线）。
    void panelEmptyStateDistinguishesNotStartedAndAwaitingSample() {
        OverviewTrafficPanel panel;
        panel.resize(720, 320);
        panel.show();
        QTest::qWait(0);
        auto* empty = banapig::test::requireChild<QLabel>(&panel, "trafficEmptyState");
        auto* chart = banapig::test::requireChild<QWidget>(&panel, "overviewTrafficChart");
        QCOMPARE(panel.emptyState(), OverviewTrafficPanel::EmptyState::NotStarted);
        QVERIFY(empty->isVisible());
        QVERIFY(empty->text().contains(QStringLiteral("暂无流量")));
        QVERIFY(!chart->isVisible());
        QVERIFY(!panel.hasSeries(TrafficLink::Proxy));QVERIFY(!panel.hasSeries(TrafficLink::Tunnel));

        panel.setData(panelData(true, false, false));
        QCOMPARE(panel.emptyState(), OverviewTrafficPanel::EmptyState::AwaitingSample);
        QVERIFY(empty->isVisible());
        QVERIFY(empty->text().contains(QStringLiteral("等待")));
        QVERIFY(!chart->isVisible());
        QCOMPARE(panel.sampleCount(TrafficLink::Proxy), 0);
        QVERIFY(!panel.hasSeries(TrafficLink::Proxy));QVERIFY(!panel.hasSeries(TrafficLink::Tunnel));

        panel.setData(panelData(true, false, true));
        QCOMPARE(panel.emptyState(), OverviewTrafficPanel::EmptyState::Ready);
        QVERIFY(!empty->isVisible());
        QVERIFY(chart->isVisible());
        QVERIFY(panel.sampleCount(TrafficLink::Proxy) > 0);
        QVERIFY(paintedPixels(chart) > 0);
    }

    // 两条序列同时出现；颜色之外线型与标记也必须不同（ADR 0061）。
    void panelRendersTwoSeriesWithColorAndShapeEncoding() {
        OverviewTrafficPanel panel;
        panel.resize(840, 360);
        panel.show();
        const auto data = panelData(true, true, true);
        for (int tick = 0; tick < 3; ++tick) {auto sample=data;sample.sampledAt=data.sampledAt.addSecs(tick*2);panel.setData(sample);}
        QTest::qWait(0);

        QCOMPARE(panel.emptyState(), OverviewTrafficPanel::EmptyState::Ready);
        QCOMPARE(panel.sampleCount(TrafficLink::Proxy), 3);
        QCOMPARE(panel.sampleCount(TrafficLink::Tunnel), 3);
        {
            const auto restore=qScopeGuard([]{Translation::instance().setLanguage("zh_CN");});
            auto* legend=banapig::test::requireChild<QLabel>(&panel,"trafficProxyLegend");QVERIFY(legend);
            auto* totals=banapig::test::requireChild<QLabel>(&panel,"trafficProxyRun");QVERIFY(totals);
            const auto sampledAt=panel.data().sampledAt;
            QVERIFY(Translation::instance().setLanguage("en"));QCoreApplication::processEvents();QCoreApplication::processEvents();
            QCOMPARE(legend->text(),QString("Local proxy"));QVERIFY(totals->text().contains("This session"));
            QCOMPARE(panel.data().sampledAt,sampledAt);QCOMPARE(panel.sampleCount(TrafficLink::Proxy),3);QCOMPARE(panel.sampleCount(TrafficLink::Tunnel),3);
            QVERIFY(Translation::instance().setLanguage("zh_CN"));QCoreApplication::processEvents();QCoreApplication::processEvents();QCOMPARE(legend->text(),QString("本地代理"));QVERIFY(totals->text().contains("本次"));
            QCOMPARE(panel.sampleCount(TrafficLink::Proxy),3);QCOMPARE(panel.sampleCount(TrafficLink::Tunnel),3);
        }
        QVERIFY(panel.hasSeries(TrafficLink::Proxy));
        QVERIFY(panel.hasSeries(TrafficLink::Tunnel));

        auto* chart = banapig::test::requireChild<QWidget>(&panel, "overviewTrafficChart");
        QVERIFY(paintedPixels(chart) > 0);
        QCOMPARE(banapig::test::requireChild<QLabel>(&panel, "trafficProxyRate")->text(),QStringLiteral("5.0 KiB/s"));
        QVERIFY(banapig::test::requireChild<QLabel>(&panel,"trafficProxyDirection")->text().contains(QStringLiteral("4.0 KiB/s")));
        QVERIFY(banapig::test::requireChild<QLabel>(&panel, "trafficTunnelRate")->text().contains(QStringLiteral("/s")));
        QVERIFY(banapig::test::requireChild<QLabel>(&panel, "trafficProxyRun")->text().contains(QStringLiteral("本次")));
        QVERIFY(banapig::test::requireChild<QLabel>(&panel, "trafficTunnelToday")->text().contains(QStringLiteral("今日")));

        const auto proxyStyle = OverviewTrafficPanel::seriesStyle(TrafficLink::Proxy);
        const auto tunnelStyle = OverviewTrafficPanel::seriesStyle(TrafficLink::Tunnel);
        QVERIFY(proxyStyle.color != tunnelStyle.color);
        QVERIFY(proxyStyle.line != tunnelStyle.line);
        QVERIFY(proxyStyle.marker != tunnelStyle.marker);
    }

    void laterTunnelSamplesDoNotStretchAcrossEarlierProxyTime() {
        OverviewTrafficChart chart;chart.setCompact(true);chart.resize(620,chart.minimumSizeHint().height());chart.show();
        const auto now=dayOneLater(120);
        chart.setSeries({{now.addSecs(-120),1024},{now,1024}},{{now.addSecs(-30),512},{now,512}});
        const auto image=chart.grab().toImage().convertToFormat(QImage::Format_ARGB32);const auto ratio=chart.devicePixelRatioF();
        const auto tunnel=OverviewTrafficPanel::seriesStyle(TrafficLink::Tunnel).color;
        int first=image.width();for(int y=0;y<image.height();++y)for(int x=0;x<image.width();++x)if(image.pixelColor(x,y)==tunnel)first=qMin(first,x);
        QVERIFY(first<image.width());QVERIFY(first/ratio>chart.plotRect().center().x());
    }

    void homeSummaryKeepsEachLegendBesideItsOwnTotals() {
        OverviewTrafficPanel panel;panel.setSummaryOnly();panel.setData(panelData(true,true,true));
        panel.resize(1100,300);panel.show();QTest::qWait(10);
        auto* proxy=banapig::test::requireChild<QLabel>(&panel,"trafficProxyLegend");
        auto* total=banapig::test::requireChild<QLabel>(&panel,"trafficProxyToday");
        auto* tunnel=banapig::test::requireChild<QLabel>(&panel,"trafficTunnelLegend");
        const auto bounds=[&panel](QWidget* widget){return QRect(widget->mapTo(&panel,QPoint()),widget->size());};
        QVERIFY(qAbs(bounds(proxy).center().y()-bounds(total).center().y())<=1);
        QVERIFY(bounds(total).left()>bounds(proxy).right());
        QVERIFY(bounds(tunnel).left()>bounds(total).right());
        QVERIFY(bounds(tunnel).left()<panel.width()/2);
        // Narrow presentation may wrap whole evidence groups, never detach a total from its link.
        panel.resize(480,300);QTest::qWait(10);
        QVERIFY(qAbs(bounds(proxy).center().y()-bounds(total).center().y())<=1);
        QVERIFY(panel.rect().contains(bounds(total)));
        QVERIFY(panel.rect().contains(bounds(tunnel)));
    }

    void homeChartOwnsReadablePlotAndActualTimeSamples() {
        OverviewTrafficPanel panel;panel.setSummaryOnly();panel.setShortScreen(true);panel.resize(620,260);panel.show();
        auto data=panelData(true,true,true);data.sampledAt=dayOne();panel.setData(data);panel.setData(data);
        QCOMPARE(panel.sampleCount(TrafficLink::Proxy),1);
        data.sampledAt=dayOneLater(15);panel.setData(data);QCOMPARE(panel.sampleCount(TrafficLink::Proxy),2);
        auto* chart=dynamic_cast<OverviewTrafficChart*>(banapig::test::requireChild<QWidget>(&panel,"overviewTrafficChart"));
        for(const auto& theme:QStringList{"light","dark"})for(int scale:{100,120}){
            UiTheme::setPreferences(theme,scale);QTest::qWait(10);
            QVERIFY(chart->plotRect().height()>=UiTheme::RowControl*2);
            auto* legend=banapig::test::requireChild<QLabel>(&panel,"trafficProxyLegend");
            QVERIFY(chart->y()>legend->mapTo(&panel,legend->rect().bottomLeft()).y());
        }
        // 相同回执不制造等间隔样本；回拨时旧时间轴退出。
        data.sampledAt=dayOne().addSecs(-1);panel.setData(data);QCOMPARE(panel.sampleCount(TrafficLink::Proxy),1);
        UiTheme::setPreferences("system",100);
    }

    // 只读：面板里没有可触发控制命令的按钮，也没有自建定时器。
    void panelIsReadOnlyAndStartsNoTimer() {
        OverviewTrafficPanel panel;
        panel.setData(panelData(true, true, true));
        QVERIFY(panel.findChildren<QAbstractButton*>().isEmpty());
        QVERIFY(panel.findChildren<QTimer*>().isEmpty());
        // 只有一个图表控件是自绘的，不存在输入框或命令入口。
        QVERIFY(panel.findChildren<QLineEdit*>().isEmpty());
    }

    // 840 宽不出现横向滚动：面板的布局最小宽度不超过视口，滚动条最大值为 0。
    void panelFitsEightFortyWithoutHorizontalScroll() {
        auto* panel = new OverviewTrafficPanel;
        QScrollArea scroll;
        scroll.setWidgetResizable(true);
        scroll.setWidget(panel);
        scroll.resize(840, 560);
        scroll.show();
        auto data = panelData(true, true, true);
        data.proxyUpRate = 987654321;
        data.proxyDownRate = 987654321;
        data.tunnelUpRate = 987654321;
        data.tunnelDownRate = 987654321;
        data.totals.proxy.todayUp = 987654321987LL;
        data.totals.proxy.todayDown = 987654321987LL;
        panel->setData(data);
        QTest::qWait(0);
        QCOMPARE(scroll.horizontalScrollBar()->maximum(), 0);
        QVERIFY(panel->minimumSizeHint().width() <= 840);
        QVERIFY(panel->sizeHint().width() <= 840);
    }

// P4.2：840 宽与 120% 字号下流量图高度必须压缩到可读窗口内（仍能画线），
    // 而不是把面板撑满整屏或缩成不可读的细条。
    void panelKeepsReadableCompressedChartAtEightForty() {
        auto* host = new QWidget;
        auto* layout = new QVBoxLayout(host);
        layout->setContentsMargins(0, 0, 0, 0);
        auto* panel = new OverviewTrafficPanel;
        layout->addWidget(panel);
        layout->addStretch(1);
        host->resize(840, 560);
        host->show();
        const auto data = panelData(true, true, true);
        for (int tick = 0; tick < 4; ++tick) panel->setData(data);
        QTest::qWait(20);
        auto* chart = banapig::test::requireChild<QWidget>(panel, "overviewTrafficChart");
        const int readable = UiTheme::Spacing5 * 4;
        const int compressed = UiTheme::Spacing5 * 10;
        for (const auto& theme : QStringList{"light", "dark"}) for (const int scale : {100, 120}) {
            UiTheme::setPreferences(theme, scale);
            host->resize(840, 560);
            QTest::qWait(20);
            QVERIFY(chart->isVisible());
            QVERIFY2(chart->height() >= readable,
                     qUtf8Printable(QStringLiteral("%1/%2 chart %3 < %4").arg(theme).arg(scale).arg(chart->height()).arg(readable)));
            QVERIFY2(chart->height() <= compressed,
                     qUtf8Printable(QStringLiteral("%1/%2 chart %3 > %4").arg(theme).arg(scale).arg(chart->height()).arg(compressed)));
            QVERIFY(chart->width() <= panel->width());
            QVERIFY(paintedPixels(chart) > 0);
        }
        UiTheme::setPreferences("system", 100);
        delete host;
    }

private:
    QString root() const { return dir_->path(); }

    std::unique_ptr<QTemporaryDir> dir_;
};

QTEST_MAIN(OverviewTrafficTests)
#include "OverviewTrafficTests.moc"
