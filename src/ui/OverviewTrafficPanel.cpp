#include "OverviewTrafficPanel.h"

#include "ActivityTableModel.h"
#include "UiTheme.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QSizePolicy>
#include <QVBoxLayout>

#include <algorithm>

namespace mlash {
namespace {

QString rateText(qint64 up, qint64 down, bool known) {
    if (!known) return QStringLiteral("—");
    return QStringLiteral("↑ %1/s  ↓ %2/s")
        .arg(ActivityTableModel::formatBytes(double(up)), ActivityTableModel::formatBytes(double(down)));
}

QString totalsText(const TrafficLinkTotals& totals, bool today) {
    const auto up = today ? totals.todayUp : totals.runUp;
    const auto down = today ? totals.todayDown : totals.runDown;
    return QStringLiteral("%1 ↑ %2 · ↓ %3")
        .arg(today ? QStringLiteral("今日") : QStringLiteral("本次"),
             ActivityTableModel::formatBytes(double(up)), ActivityTableModel::formatBytes(double(down)));
}

// 图例色块：同时画出线型与标记，确保“不只是颜色”在最小的图例里也成立。
class SeriesSwatch final : public QWidget {
public:
    explicit SeriesSwatch(OverviewTrafficPanel::SeriesStyle style, QWidget* parent = nullptr)
        : QWidget(parent), style_(style) {
        setFixedSize(UiTheme::Spacing5, UiTheme::Spacing2);
        setAccessibleName(style.marker == OverviewTrafficPanel::Marker::Circle
                              ? QStringLiteral("实线圆点")
                              : QStringLiteral("点划线方点"));
    }

protected:
    void paintEvent(QPaintEvent*) override {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(QPen(style_.color, 2.0, style_.line, Qt::RoundCap, Qt::RoundJoin));
        const auto middle = qreal(height()) / 2.0;
        painter.drawLine(QPointF(0, middle), QPointF(width(), middle));
        const QPointF center(qreal(width()) / 2.0, middle);
        painter.setBrush(style_.color);
        painter.setPen(Qt::NoPen);
        if (style_.marker == OverviewTrafficPanel::Marker::Circle) {
            painter.drawEllipse(center, 2.0, 2.0);
        } else {
            painter.drawRect(QRectF(center.x() - 2.0, center.y() - 2.0, 4.0, 4.0));
        }
    }

private:
    OverviewTrafficPanel::SeriesStyle style_;
};

// 只读曲线：没有样本时不绘制任何内容（包括 0 线）；有样本时按最大值自适应。
class TrafficSeriesChart final : public QWidget {
public:
    explicit TrafficSeriesChart(QWidget* parent = nullptr) : QWidget(parent) {
        setObjectName(QStringLiteral("overviewTrafficChart"));
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
        // 840×560 下高度被压缩到约四档间距；高度仍可随可用空间增长，但不设固定上限。
        setMinimumHeight(UiTheme::Spacing5 * 4);
        setAccessibleName(QStringLiteral("最近流量曲线：代理实线圆点，隧道点划线方点"));
    }

    void setSeries(const QVector<qreal>& proxy, const QVector<qreal>& tunnel) {
        proxy_ = proxy;
        tunnel_ = tunnel;
        update();
    }

    bool hasData() const { return !proxy_.isEmpty() || !tunnel_.isEmpty(); }
    int seriesCount() const { return int(!proxy_.isEmpty()) + int(!tunnel_.isEmpty()); }

protected:
    void paintEvent(QPaintEvent*) override {
        if (!hasData()) return;
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        const auto inset = qreal(UiTheme::Spacing2);
        const auto drawableWidth = qreal(width()) - 2 * inset;
        const auto drawableHeight = qreal(height()) - 2 * inset;
        if (drawableWidth <= 0 || drawableHeight <= 0) return;

        qreal maximum = 0;
        for (const auto& value : proxy_) maximum = std::max(maximum, value);
        for (const auto& value : tunnel_) maximum = std::max(maximum, value);
        // 有样本但全是 0：画贴合底部的真实 0 值线，而不是伪造的“无数据”。
        const qreal scale = maximum > 0 ? maximum : 1.0;
        const auto paint = [&](const QVector<qreal>& series, TrafficLink link) {
            if (series.isEmpty()) return;
            const auto style = OverviewTrafficPanel::seriesStyle(link);
            painter.setPen(QPen(style.color, 2.0, style.line, Qt::RoundCap, Qt::RoundJoin));
            painter.setBrush(Qt::NoBrush);
            QPolygonF points;
            points.reserve(series.size());
            const auto step = series.size() > 1 ? drawableWidth / qreal(series.size() - 1) : 0.0;
            for (int index = 0; index < series.size(); ++index) {
                const auto x = series.size() > 1 ? inset + step * index : inset + drawableWidth;
                const auto y = inset + drawableHeight - (series[index] / scale) * drawableHeight;
                points.append(QPointF(x, y));
            }
            if (points.size() > 1) painter.drawPolyline(points);
            painter.setBrush(style.color);
            painter.setPen(Qt::NoPen);
            for (const auto& point : points) {
                if (style.marker == OverviewTrafficPanel::Marker::Circle) {
                    painter.drawEllipse(point, 2.0, 2.0);
                } else {
                    painter.drawRect(QRectF(point.x() - 2.0, point.y() - 2.0, 4.0, 4.0));
                }
            }
        };
        paint(proxy_, TrafficLink::Proxy);
        paint(tunnel_, TrafficLink::Tunnel);
    }

private:
    QVector<qreal> proxy_;
    QVector<qreal> tunnel_;
};

QLabel* caption(const QString& objectName) {
    auto* label = new QLabel;
    label->setObjectName(objectName);
    label->setProperty("secondary", true);
    label->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    return label;
}

} // namespace

OverviewTrafficPanel::OverviewTrafficPanel(QWidget* parent) : QFrame(parent) {
    setObjectName(QStringLiteral("overviewTrafficPanel"));
    setFrameShape(QFrame::NoFrame);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    setAccessibleName(QStringLiteral("实时流量（只读）"));

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(UiTheme::ContentInset, UiTheme::Spacing2, UiTheme::ContentInset, UiTheme::Spacing2);
    layout->setSpacing(UiTheme::Spacing2);

    auto* header = new QHBoxLayout;
    header->setSpacing(UiTheme::Spacing2);
    auto* title = new QLabel(QStringLiteral("实时流量"));
    title->setObjectName(QStringLiteral("sectionTitle"));
    header->addWidget(title);
    header->addStretch(1);
    sampledAt_ = new QLabel(QStringLiteral("尚无采样"));
    sampledAt_->setObjectName(QStringLiteral("trafficSampledAt"));
    sampledAt_->setProperty("secondary", true);
    header->addWidget(sampledAt_);
    layout->addLayout(header);

    auto* links = new QHBoxLayout;
    links->setSpacing(UiTheme::Spacing3);
    const auto addLink = [this, links](TrafficLink link, const QString& name, QLabel*& rate, QLabel*& run, QLabel*& today) {
        auto* column = new QVBoxLayout;
        column->setSpacing(UiTheme::Spacing1);
        auto* legend = new QHBoxLayout;
        legend->setSpacing(UiTheme::Spacing1);
        auto* swatch = new SeriesSwatch(seriesStyle(link));
        swatches_.append(swatch);
        legend->addWidget(swatch);
        auto* legendText = new QLabel(name);
        legendText->setObjectName(link == TrafficLink::Proxy ? QStringLiteral("trafficProxyLegend")
                                                             : QStringLiteral("trafficTunnelLegend"));
        legend->addWidget(legendText);
        legend->addStretch(1);
        rate = new QLabel;
        rate->setObjectName(link == TrafficLink::Proxy ? QStringLiteral("trafficProxyRate")
                                                       : QStringLiteral("trafficTunnelRate"));
        rate->setProperty("metricValue", true);
        rate->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        legend->addWidget(rate);
        column->addLayout(legend);

        run = caption(link == TrafficLink::Proxy ? QStringLiteral("trafficProxyRun")
                                                 : QStringLiteral("trafficTunnelRun"));
        today = caption(link == TrafficLink::Proxy ? QStringLiteral("trafficProxyToday")
                                                   : QStringLiteral("trafficTunnelToday"));
        column->addWidget(run);
        column->addWidget(today);
        links->addLayout(column, 1);
    };
    addLink(TrafficLink::Proxy, QStringLiteral("本地代理"), proxyRate_, proxyRun_, proxyToday_);
    addLink(TrafficLink::Tunnel, QStringLiteral("分流隧道"), tunnelRate_, tunnelRun_, tunnelToday_);
    layout->addLayout(links);

    empty_ = new QLabel;
    empty_->setObjectName(QStringLiteral("trafficEmptyState"));
    empty_->setAccessibleName(QStringLiteral("流量空态说明"));
    empty_->setProperty("secondary", true);
    empty_->setWordWrap(true);
    empty_->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    empty_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    layout->addWidget(empty_);

    chart_ = new TrafficSeriesChart;
    layout->addWidget(chart_, 1);

    connect(UiTheme::notifier(), &UiTheme::AppearanceNotifier::changed, this, [this] {
        chart_->update();
        for (auto* swatch : swatches_) swatch->update();
        update();
    });

    refreshText();
    refreshVisibility();
}

void OverviewTrafficPanel::setData(const Data& data) {
    data_ = data;
    if (!data_.proxyRunning) {
        proxySeries_.clear();
    } else if (data_.proxyRateKnown) {
        appendSample(proxySeries_, data_.proxyUpRate + data_.proxyDownRate);
    }
    if (!data_.tunnelRunning) {
        tunnelSeries_.clear();
    } else if (data_.tunnelRateKnown) {
        appendSample(tunnelSeries_, data_.tunnelUpRate + data_.tunnelDownRate);
    }
    refreshText();
    refreshVisibility();
    static_cast<TrafficSeriesChart*>(chart_)->setSeries(proxySeries_, tunnelSeries_);
}

OverviewTrafficPanel::EmptyState OverviewTrafficPanel::emptyState() const {
    if (!proxySeries_.isEmpty() || !tunnelSeries_.isEmpty()) return EmptyState::Ready;
    return data_.proxyRunning || data_.tunnelRunning ? EmptyState::AwaitingSample : EmptyState::NotStarted;
}

int OverviewTrafficPanel::sampleCount(TrafficLink link) const { return seriesFor(link).size(); }

bool OverviewTrafficPanel::hasSeries(TrafficLink link) const { return !seriesFor(link).isEmpty(); }

OverviewTrafficPanel::SeriesStyle OverviewTrafficPanel::seriesStyle(TrafficLink link) {
    SeriesStyle style;
    if (link == TrafficLink::Proxy) {
        // 代理：品牌色 + 实线 + 圆点；隧道：警告色 + 点划线 + 方点。
        style.color = QColor(UiTheme::Brand);
        style.line = Qt::SolidLine;
        style.marker = Marker::Circle;
    } else {
        style.color = QColor(UiTheme::Warning);
        style.line = Qt::DashDotLine;
        style.marker = Marker::Square;
    }
    return style;
}

void OverviewTrafficPanel::refreshText() {
    proxyRate_->setText(rateText(data_.proxyUpRate, data_.proxyDownRate, data_.proxyRateKnown));
    tunnelRate_->setText(rateText(data_.tunnelUpRate, data_.tunnelDownRate, data_.tunnelRateKnown));
    proxyRun_->setText(totalsText(data_.totals.proxy, false));
    tunnelRun_->setText(totalsText(data_.totals.tunnel, false));
    proxyToday_->setText(totalsText(data_.totals.proxy, true));
    tunnelToday_->setText(totalsText(data_.totals.tunnel, true));
    sampledAt_->setText(data_.sampledAt.isValid()
                            ? QStringLiteral("采样 %1").arg(data_.sampledAt.toLocalTime().toString(QStringLiteral("HH:mm:ss")))
                            : QStringLiteral("尚无采样"));
}

void OverviewTrafficPanel::refreshVisibility() {
    const auto state = emptyState();
    empty_->setVisible(state != EmptyState::Ready);
    chart_->setVisible(state == EmptyState::Ready);
    if (state == EmptyState::NotStarted) {
        empty_->setText(QStringLiteral("启动本地代理或分流隧道后显示实时流量"));
    } else if (state == EmptyState::AwaitingSample) {
        empty_->setText(QStringLiteral("链路已启动，等待下一次流量采样"));
    }
    empty_->setToolTip(QStringLiteral("代理与隧道分别计数、不相加；Windows 直连未统计"));
}

void OverviewTrafficPanel::appendSample(QVector<qreal>& series, qint64 bytesPerSecond) {
    series.append(qreal(std::max<qint64>(0, bytesPerSecond)));
    while (series.size() > 60) series.removeFirst();
}

const QVector<qreal>& OverviewTrafficPanel::seriesFor(TrafficLink link) const {
    return link == TrafficLink::Proxy ? proxySeries_ : tunnelSeries_;
}

} // namespace mlash