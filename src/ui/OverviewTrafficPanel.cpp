#include "OverviewTrafficPanel.h"
#include "OverviewTrafficChart.h"

#include "ActivityTableModel.h"
#include "UiTheme.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QSizePolicy>
#include <QVBoxLayout>

#include <algorithm>

namespace banapig {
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
    explicit SeriesSwatch(TrafficLink link, QWidget* parent = nullptr)
        : QWidget(parent), link_(link) {
        setFixedSize(UiTheme::Spacing5, UiTheme::Spacing2);
        setAccessibleName(OverviewTrafficPanel::seriesStyle(link_).marker == OverviewTrafficPanel::Marker::Circle
                              ? QStringLiteral("实线圆点")
                              : QStringLiteral("点划线方点"));
    }

protected:
    void paintEvent(QPaintEvent*) override {
        const auto style=OverviewTrafficPanel::seriesStyle(link_);
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(QPen(style.color, UiTheme::EmphasisStroke, style.line, Qt::RoundCap, Qt::RoundJoin));
        const auto middle = qreal(height()) / 2.0;
        painter.drawLine(QPointF(0, middle), QPointF(width(), middle));
        const QPointF center(qreal(width()) / 2.0, middle);
        painter.setBrush(style.color);
        painter.setPen(Qt::NoPen);
        if (style.marker == OverviewTrafficPanel::Marker::Circle) {
            painter.drawEllipse(center, 2.0, 2.0);
        } else {
            painter.drawRect(QRectF(center.x() - 2.0, center.y() - 2.0, 4.0, 4.0));
        }
    }

private:
    TrafficLink link_;
};

QLabel* caption(const QString& objectName) {
    auto* label = new QLabel;
    label->setObjectName(objectName);
    label->setProperty("secondary", true);
    UiTheme::applyTextRole(label,UiTheme::TextRole::Caption);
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
    layout->setContentsMargins(UiTheme::PanelInset, UiTheme::PanelInset, UiTheme::PanelInset, UiTheme::PanelInset);
    layout->setSpacing(UiTheme::Spacing2);

    auto* header = new QHBoxLayout;header_=header;
    header->setSpacing(UiTheme::Spacing2);
    auto* title = new QLabel(QStringLiteral("链路流量"));heading_=title;
    title->setObjectName(QStringLiteral("sectionTitle"));
    UiTheme::applyTextRole(title,UiTheme::TextRole::Section);
    header->addWidget(title);
    header->addStretch(1);
    sampledAt_ = new QLabel(QString());
    sampledAt_->setObjectName(QStringLiteral("trafficSampledAt"));
    sampledAt_->setProperty("secondary", true);
    UiTheme::applyTextRole(sampledAt_,UiTheme::TextRole::Caption);
    header->addWidget(sampledAt_);
    layout->addLayout(header);

    auto* links = new QHBoxLayout;
    links->setSpacing(UiTheme::Spacing3);
    const auto addLink = [this, links](TrafficLink link, const QString& name, QLabel*& rate, QLabel*& direction, QLabel*& run, QLabel*& today) {
        auto* column = new QVBoxLayout;
        column->setSpacing(UiTheme::Spacing1);
        auto* legend = new QHBoxLayout;
        legend->setSpacing(UiTheme::Spacing1);
        auto* swatch = new SeriesSwatch(link);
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
        rate->setProperty("metricValue", true);UiTheme::applyTextRole(rate,UiTheme::TextRole::Metric);
        UiTheme::applyTextRole(rate,UiTheme::TextRole::Metric);
        rate->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Preferred);
        column->addLayout(legend);
        column->addWidget(rate);
        direction=caption(link==TrafficLink::Proxy?"trafficProxyDirection":"trafficTunnelDirection");
        column->addWidget(direction);

        run = caption(link == TrafficLink::Proxy ? QStringLiteral("trafficProxyRun")
                                                 : QStringLiteral("trafficTunnelRun"));
        today = caption(link == TrafficLink::Proxy ? QStringLiteral("trafficProxyToday")
                                                   : QStringLiteral("trafficTunnelToday"));
        column->addWidget(run);
        column->addWidget(today);
        links->addLayout(column, 1);
    };
    addLink(TrafficLink::Proxy, QStringLiteral("本地代理"), proxyRate_, proxyDirection_, proxyRun_, proxyToday_);
    addLink(TrafficLink::Tunnel, QStringLiteral("分流隧道"), tunnelRate_, tunnelDirection_, tunnelRun_, tunnelToday_);
    layout->addLayout(links);

    empty_ = new QLabel;
    empty_->setObjectName(QStringLiteral("trafficEmptyState"));
    empty_->setAccessibleName(QStringLiteral("流量空态说明"));
    empty_->setProperty("secondary", true);
    empty_->setWordWrap(true);
    empty_->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    empty_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    layout->addWidget(empty_);

    chart_ = new OverviewTrafficChart;
    layout->addWidget(chart_);

    connect(UiTheme::notifier(), &UiTheme::AppearanceNotifier::changed, this, [this] {
        chart_->update();
        for (auto* swatch : swatches_) swatch->update();
        update();
    });

    refreshText();
    setDensity(0);
}
void OverviewTrafficPanel::setSummaryOnly(){
    if(density_==3)return;
    layout()->removeWidget(chart_);delete header_->takeAt(1);header_->insertWidget(1,chart_,1);
    static_cast<OverviewTrafficChart*>(chart_)->setCompact(true);setDensity(3);
}
void OverviewTrafficPanel::setDensity(int level){
    if(density_==level)return;density_=level;const int inset=level>=2?UiTheme::Spacing1:level?UiTheme::Spacing2:UiTheme::PanelInset;
    layout()->setContentsMargins(inset,inset,inset,inset);layout()->setSpacing(level?UiTheme::Spacing1:UiTheme::Spacing2);
    chart_->setFixedHeight(level==3?UiTheme::RowControl:level?UiTheme::RowBar+UiTheme::Spacing4:UiTheme::RowBar*2);refreshText();refreshVisibility();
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
    static_cast<OverviewTrafficChart*>(chart_)->setSeries(proxySeries_, tunnelSeries_);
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
        // 品牌编码独立于健康/警告语义；线型与末端形状保持双编码。
        style.color = QColor(UiTheme::overviewColors().proxy);
        style.line = Qt::SolidLine;
        style.marker = Marker::Circle;
    } else {
        style.color = QColor(UiTheme::overviewColors().tunnel);
        style.line = Qt::DashDotLine;
        style.marker = Marker::Square;
    }
    return style;
}

void OverviewTrafficPanel::refreshText() {
    proxyRate_->setText(data_.proxyRateKnown?ActivityTableModel::formatBytes(double(data_.proxyUpRate+data_.proxyDownRate))+"/s":"—");
    proxyDirection_->setText(rateText(data_.proxyUpRate,data_.proxyDownRate,data_.proxyRateKnown));
    proxyDirection_->setVisible(data_.proxyRateKnown);
    tunnelRate_->setText(data_.tunnelRateKnown?ActivityTableModel::formatBytes(double(data_.tunnelUpRate+data_.tunnelDownRate))+"/s":"—");
    tunnelDirection_->setText(rateText(data_.tunnelUpRate,data_.tunnelDownRate,data_.tunnelRateKnown));
    tunnelDirection_->setVisible(data_.tunnelRateKnown);
    proxyRun_->setText(totalsText(data_.totals.proxy, false));
    tunnelRun_->setText(totalsText(data_.totals.tunnel, false));
    proxyToday_->setText(totalsText(data_.totals.proxy, true));
    tunnelToday_->setText(totalsText(data_.totals.tunnel, true));
    if(density_==3){
        const auto today=[](const TrafficLinkTotals& totals,bool running){
            if(!running&&!totals.todayUp&&!totals.todayDown)return QString("未连接");
            return QString("上传 %1 · 下载 %2").arg(ActivityTableModel::formatBytes(totals.todayUp),ActivityTableModel::formatBytes(totals.todayDown));
        };
        proxyToday_->setText(today(data_.totals.proxy,data_.proxyRunning));tunnelToday_->setText(today(data_.totals.tunnel,data_.tunnelRunning));
    }
    sampledAt_->setText(data_.sampledAt.isValid()
                            ? QStringLiteral("%1").arg(data_.sampledAt.toLocalTime().toString(QStringLiteral("HH:mm:ss")))
                            : QString());
}

void OverviewTrafficPanel::refreshVisibility() {
    const auto state = emptyState();
    heading_->setText(density_==3?QString("今日流量"):QString("链路流量"));heading_->setVisible(density_<2||density_==3);
    for(auto* swatch:swatches_)swatch->show();sampledAt_->setVisible((density_<2||density_==3)&&data_.sampledAt.isValid());
    for(auto* label:{proxyRate_,tunnelRate_,proxyRun_,tunnelRun_})label->setVisible(density_==0);
    proxyDirection_->setVisible(density_==0&&data_.proxyRateKnown);tunnelDirection_->setVisible(density_==0&&data_.tunnelRateKnown);
    empty_->setVisible(density_==0&&state!=EmptyState::Ready);
    chart_->setVisible((density_<2||density_==3)&&state==EmptyState::Ready);
    if (state == EmptyState::NotStarted) {
        empty_->setText(QStringLiteral("暂无流量"));
    } else if (state == EmptyState::AwaitingSample) {
        empty_->setText(QStringLiteral("等待采样"));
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

} // namespace banapig
