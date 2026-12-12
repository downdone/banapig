// CONTRACT owner=ui layer=ui
// invariant: each link keeps at most 60 monotonic real timestamped samples; totals are never combined
// forbidden: network requests, control commands, timers, or synthetic samples
// lifecycle: real sample ticks update buffers; stopping or clock rollback retires the affected history
// tests: overview_traffic_tests, appearance_tests
// spec: docs/adr/0093-overview-quick-controls.md
#include "common/TranslationScope.h"
#include <QCoreApplication>
#include "UiText.h"
#include "OverviewTrafficPanel.h"
#include "OverviewTrafficChart.h"
#include "design/OverviewLayout.h"

#include "ActivityTableModel.h"
#include "UiTheme.h"
#include "WrapLayout.h"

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
        .arg(today ? QCoreApplication::translate("OverviewTrafficPanel","Today") : QCoreApplication::translate("OverviewTrafficPanel","This session"),
             ActivityTableModel::formatBytes(double(up)), ActivityTableModel::formatBytes(double(down)));
}

// 图例色块：同时画出线型与标记，确保“不只是颜色”在最小的图例里也成立。
class SeriesSwatch final : public QWidget {
public:
    explicit SeriesSwatch(TrafficLink link, QWidget* parent = nullptr)
        : QWidget(parent), link_(link) {
        setFixedSize(UiTheme::Spacing5, UiTheme::Spacing2);
        // The line/marker description is a presentation binding, not a constructor snapshot.
        UiText::set(this, "accessibleName",
                    OverviewTrafficPanel::seriesStyle(link_).marker == OverviewTrafficPanel::Marker::Circle
                        ? localized("OverviewTrafficPanel","Solid line with round markers")
                        : localized("OverviewTrafficPanel","Dash-dot line with square markers"));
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
    UiText::set(this,"accessibleName",localized("OverviewTrafficPanel","Live traffic (read-only)"));

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(UiTheme::PanelInset, UiTheme::PanelInset, UiTheme::PanelInset, UiTheme::PanelInset);
    layout->setSpacing(UiTheme::Spacing2);

    auto* header = new QHBoxLayout;
    header->setSpacing(UiTheme::Spacing2);
    auto* title = new QLabel;heading_=title;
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

    linksHost_=new QWidget;
    auto* links = new QHBoxLayout(linksHost_);links->setContentsMargins(0,0,0,0);
    links->setSpacing(UiTheme::Spacing3);
    const auto addLink = [this, links](TrafficLink link, LocalizedText name, QLabel*& rate, QLabel*& direction, QLabel*& run, QLabel*& today) {
        auto* column = new QVBoxLayout;columns_.append(column);
        column->setSpacing(UiTheme::Spacing1);
        auto* legend = new QHBoxLayout;legendRows_.append(legend);
        legend->setSpacing(UiTheme::Spacing1);
        auto* swatch = new SeriesSwatch(link);
        swatches_.append(swatch);
        legend->addWidget(swatch);
        auto* legendText = UiText::label(name);legends_.append(legendText);
        legendText->setObjectName(link == TrafficLink::Proxy ? QStringLiteral("trafficProxyLegend")
                                                             : QStringLiteral("trafficTunnelLegend"));
        legend->addWidget(legendText);
        rate = new QLabel;
        rate->setObjectName(link == TrafficLink::Proxy ? QStringLiteral("trafficProxyRate")
                                                       : QStringLiteral("trafficTunnelRate"));
        rate->setProperty("metricValue", true);UiTheme::applyTextRole(rate,UiTheme::TextRole::Metric);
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
    addLink(TrafficLink::Proxy, localized("OverviewTrafficPanel","Local proxy"), proxyRate_, proxyDirection_, proxyRun_, proxyToday_);
    addLink(TrafficLink::Tunnel, localized("OverviewTrafficPanel","Split tunnel"), tunnelRate_, tunnelDirection_, tunnelRun_, tunnelToday_);
    layout->addWidget(linksHost_);

    empty_ = new QLabel;
    empty_->setObjectName(QStringLiteral("trafficEmptyState"));
    UiText::set(empty_,"accessibleName",localized("OverviewTrafficPanel","Traffic empty state"));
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

    // Language changes repaint existing observations; they do not start work.
    auto* language=new TranslationScope(this);language->bind(this,[this]{refreshText();refreshVisibility();chart_->update();});
    refreshText();
    refreshVisibility();
}
void OverviewTrafficPanel::setSummaryOnly(){
    if(summary_)return;
    summary_=true;
    auto* strip=new QWidget;strip->setObjectName("overviewTrafficSummary");
    auto* groups=new WrapLayout(strip);groups->setSpacing(UiTheme::Spacing5);
    const QList<QLabel*> totals{proxyToday_,tunnelToday_};
    for(int i=0;i<legendRows_.size();++i){
        // Reuse the original swatch/name/value; summary and full views cannot drift apart.
        auto* row=legendRows_[i];columns_[i]->removeItem(row);columns_[i]->removeWidget(totals[i]);
        auto* group=new QWidget;group->setSizePolicy(QSizePolicy::Maximum,QSizePolicy::Preferred);
        group->setLayout(row);row->setContentsMargins(0,0,0,0);row->addSpacing(UiTheme::Spacing2);
        totals[i]->setSizePolicy(QSizePolicy::Maximum,QSizePolicy::Preferred);row->addWidget(totals[i]);
        groups->addWidget(group);
    }
    static_cast<QVBoxLayout*>(layout())->insertWidget(1,strip);linksHost_->hide();
    setShortScreen(shortScreen_);refreshText();refreshVisibility();
}
void OverviewTrafficPanel::setShortScreen(bool enabled){
    shortScreen_=enabled;
    const int inset=enabled?UiTheme::Spacing3:UiTheme::Spacing5;
    layout()->setContentsMargins(inset,inset,inset,inset);layout()->setSpacing(enabled?UiTheme::Spacing1:UiTheme::Spacing2);
    static_cast<OverviewTrafficChart*>(chart_)->setCompact(enabled);
    for(auto* column:columns_)column->setSpacing(enabled?UiTheme::SpacingHairline:UiTheme::Spacing1);
    for(auto* legend:legends_)UiTheme::applyTextRole(legend,enabled?UiTheme::TextRole::Caption:UiTheme::TextRole::Body);
    refreshText();refreshVisibility();
}

void OverviewTrafficPanel::setLayoutDensity(const design::OverviewLayout& density){
    setShortScreen(density.compact);
    layout()->setContentsMargins(density.inset,density.inset,density.inset,density.inset);
}
void OverviewTrafficPanel::setChartHeight(int height){chart_->setFixedHeight(qMax(height,minimumChartHeight()));}
int OverviewTrafficPanel::chartHeight()const{return chart_->height();}
int OverviewTrafficPanel::minimumChartHeight()const{return chart_->minimumSizeHint().height();}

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
    static_cast<OverviewTrafficChart*>(chart_)->setSeries(proxySeries_, tunnelSeries_,data_.sampledAt);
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
    if(summary_){
        const auto today=[this](const TrafficLinkTotals& totals,bool running,TrafficLink link){
            if(!totals.todayUp&&!totals.todayDown){
                if(!running)return link==TrafficLink::Proxy?QCoreApplication::translate("OverviewTrafficPanel","Not started"):QCoreApplication::translate("OverviewTrafficPanel","Not connected");
                if(!hasSeries(link))return QCoreApplication::translate("OverviewTrafficPanel","Waiting for samples");
            }
            return QString(shortScreen_?QCoreApplication::translate("OverviewTrafficPanel","Today ↑ %1 · ↓ %2"):QCoreApplication::translate("OverviewTrafficPanel","Upload %1 · Download %2")).arg(ActivityTableModel::formatBytes(totals.todayUp),ActivityTableModel::formatBytes(totals.todayDown));
        };
        proxyToday_->setText(today(data_.totals.proxy,data_.proxyRunning,TrafficLink::Proxy));tunnelToday_->setText(today(data_.totals.tunnel,data_.tunnelRunning,TrafficLink::Tunnel));
    }
    sampledAt_->setText(data_.sampledAt.isValid()
                            ? QStringLiteral("%1").arg(data_.sampledAt.toLocalTime().toString(QStringLiteral("HH:mm:ss")))
                            : QString());
}

void OverviewTrafficPanel::refreshVisibility() {
    const auto state = emptyState();
    heading_->setText(summary_?QCoreApplication::translate("OverviewTrafficPanel","Traffic trend"):QCoreApplication::translate("OverviewTrafficPanel","Link traffic"));heading_->show();
    for(auto* swatch:swatches_)swatch->show();sampledAt_->setVisible(!summary_&&data_.sampledAt.isValid());
    for(auto* label:{proxyRate_,tunnelRate_,proxyRun_,tunnelRun_})label->setVisible(!summary_);
    proxyDirection_->setVisible(!summary_&&data_.proxyRateKnown);tunnelDirection_->setVisible(!summary_&&data_.tunnelRateKnown);
    empty_->setVisible(!summary_&&state!=EmptyState::Ready);
    chart_->setVisible(summary_||state==EmptyState::Ready);
    if (state == EmptyState::NotStarted) {
        UiText::set(empty_,"text",localized("OverviewTrafficPanel","No traffic yet"));
    } else if (state == EmptyState::AwaitingSample) {
        UiText::set(empty_,"text",localized("OverviewTrafficPanel","Waiting for samples"));
    }
    UiText::set(empty_,"toolTip",localized("OverviewTrafficPanel","Proxy and tunnel counters are separate and are not added together; Windows direct traffic is excluded"));
}

void OverviewTrafficPanel::appendSample(QVector<TrafficChartSample>& series, qint64 bytesPerSecond) {
    if(!data_.sampledAt.isValid())return;
    const TrafficChartSample sample{data_.sampledAt,qreal(std::max<qint64>(0,bytesPerSecond))};
    // 同一采样回执只占一个时间点；时钟回拨时清除旧轴，避免倒序连线。
    if(!series.isEmpty()&&sample.at<series.last().at)series.clear();
    if(!series.isEmpty()&&sample.at==series.last().at)series.last()=sample;
    else series.append(sample);
    while (series.size() > 60) series.removeFirst();
}

const QVector<TrafficChartSample>& OverviewTrafficPanel::seriesFor(TrafficLink link) const {
    return link == TrafficLink::Proxy ? proxySeries_ : tunnelSeries_;
}

} // namespace banapig
