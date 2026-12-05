#pragma once
// 总览流量面板：只读展示代理/隧道两条序列、当前速率、本次与今日累计。
// 组件不持有控制器、不发起任何命令、不创建定时器；数据由总览装配在采样信号里推送。
// 空态区分「未启动」与「已启动但尚无采样」；没有样本时不画任何曲线（包括 0 线）。
// 双序列用颜色 + 线型/标记双编码，符合 ADR 0061 的“不得只靠颜色”约束。

#include "domain/TrafficLedger.h"
#include "OverviewTrafficChart.h"

#include <QColor>
#include <QDateTime>
#include <QFrame>
#include <QVector>
#include <Qt>

class QLabel;
class QVBoxLayout;
class QHBoxLayout;

namespace banapig {
namespace design {struct OverviewLayout;}

class OverviewTrafficPanel final : public QFrame {
public:
    enum class EmptyState { NotStarted, AwaitingSample, Ready };
    enum class Marker { Circle, Square };

    struct SeriesStyle {
        QColor color;
        Qt::PenStyle line = Qt::SolidLine;
        Marker marker = Marker::Circle;
    };

    struct Data {
        TrafficSnapshot totals;
        qint64 proxyUpRate = 0;
        qint64 proxyDownRate = 0;
        qint64 tunnelUpRate = 0;
        qint64 tunnelDownRate = 0;
        bool proxyRateKnown = false;
        bool tunnelRateKnown = false;
        bool proxyRunning = false;
        bool tunnelRunning = false;
        QDateTime sampledAt;
    };

    explicit OverviewTrafficPanel(QWidget* parent = nullptr);

    // 每次采样 tick 调用一次。只更新展示，不触发控制命令。
    void setData(const Data& data);
    void setSummaryOnly();
    void setShortScreen(bool enabled);
    void setLayoutDensity(const design::OverviewLayout& density);
    void setChartHeight(int height);
    int chartHeight() const;
    int minimumChartHeight() const;
    const Data& data() const { return data_; }

    EmptyState emptyState() const;
    int sampleCount(TrafficLink link) const;
    bool hasSeries(TrafficLink link) const;
    static SeriesStyle seriesStyle(TrafficLink link);

private:
    void refreshText();
    void refreshVisibility();
    void appendSample(QVector<TrafficChartSample>& series, qint64 bytesPerSecond);
    const QVector<TrafficChartSample>& seriesFor(TrafficLink link) const;

    bool summary_=false,shortScreen_=false;
    QLabel* heading_=nullptr;
    QVector<QLabel*> legends_;
    QVector<QVBoxLayout*> columns_;
    QVector<QHBoxLayout*> legendRows_;
    QWidget* linksHost_=nullptr;
    Data data_;
    QVector<TrafficChartSample> proxySeries_;
    QVector<TrafficChartSample> tunnelSeries_;
    QLabel* proxyRate_ = nullptr;
    QLabel* tunnelRate_ = nullptr;
    QLabel* proxyDirection_ = nullptr;
    QLabel* tunnelDirection_ = nullptr;
    QLabel* proxyRun_ = nullptr;
    QLabel* tunnelRun_ = nullptr;
    QLabel* proxyToday_ = nullptr;
    QLabel* tunnelToday_ = nullptr;
    QLabel* sampledAt_ = nullptr;
    QLabel* empty_ = nullptr;
    QWidget* chart_ = nullptr;
    QVector<QWidget*> swatches_;
};

} // namespace banapig
