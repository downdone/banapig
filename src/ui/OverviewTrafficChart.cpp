// CONTRACT owner=ui layer=ui
// invariant: both links share the snapshot time axis and a plot of at least two control heights
// forbidden: stretching each sample index across the axis or painting fabricated traffic
// lifecycle: passive snapshots only; theme changes remeasure the axis without sampling
// tests: overview_traffic_tests, appearance_tests
// spec: docs/adr/0093-overview-quick-controls.md
#include "UiText.h"
#include <QCoreApplication>
#include "OverviewTrafficChart.h"
#include "OverviewTrafficPanel.h"
#include "ActivityTableModel.h"
#include "UiTheme.h"
#include <QPainter>
#include <QPainterPath>
#include <algorithm>
namespace banapig {
OverviewTrafficChart::OverviewTrafficChart(QWidget* parent):QWidget(parent) {
    setObjectName("overviewTrafficChart");
    setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Preferred);
    UiText::set(this,"accessibleName",localized("OverviewTrafficChart","Traffic over the last two minutes: solid gold for proxy, dash-dot berry for tunnel, on one time axis"));
    setCompact(false);
    connect(UiTheme::notifier(),&UiTheme::AppearanceNotifier::changed,this,[this]{setCompact(compact_);});
}
QSize OverviewTrafficChart::minimumSizeHint() const {
    return {0,UiTheme::RowControl*2+QFontMetrics(UiTheme::textFont(UiTheme::TextRole::Caption)).height()+UiTheme::Spacing3};
}
void OverviewTrafficChart::setCompact(bool enabled) {
    compact_=enabled;setFixedHeight(enabled?minimumSizeHint().height():UiTheme::RowBar*3);update();
}
void OverviewTrafficChart::setSeries(const QVector<TrafficChartSample>& proxy,const QVector<TrafficChartSample>& tunnel,const QDateTime& sampledAt) {
    proxy_=proxy;tunnel_=tunnel;sampledAt_=sampledAt;setAccessibleDescription(sampledAt.toLocalTime().toString("HH:mm:ss"));update();
}
QRectF OverviewTrafficChart::plotRect() const {
    const QFontMetrics metrics(UiTheme::textFont(UiTheme::TextRole::Caption));
    qreal maximum=0;for(const auto& series:{proxy_,tunnel_})for(const auto& sample:series)maximum=std::max(maximum,sample.bytesPerSecond);
    const int left=metrics.horizontalAdvance(ActivityTableModel::formatBytes(maximum)+"/s")+UiTheme::Spacing2;
    return {qreal(left),qreal(UiTheme::Spacing2),qreal(qMax(0,width()-left-UiTheme::Spacing3)),qreal(qMax(0,height()-metrics.height()-UiTheme::Spacing3))};
}
void OverviewTrafficChart::paintEvent(QPaintEvent*) {
    QPainter p(this);p.setRenderHint(QPainter::Antialiasing);p.setFont(UiTheme::textFont(UiTheme::TextRole::Caption));
    const auto plot=plotRect();if(plot.width()<=0||plot.height()<=0)return;
    p.setPen(Qt::NoPen);p.setBrush(QColor(UiTheme::Window));p.drawRect(plot);
    QDateTime latest=sampledAt_;if(!latest.isValid())for(const auto& series:{proxy_,tunnel_})if(!series.isEmpty()&&(!latest.isValid()||series.last().at>latest))latest=series.last().at;
    if(!latest.isValid()){
        p.setPen(QColor(UiTheme::Secondary));p.drawText(plot,Qt::AlignCenter,QCoreApplication::translate("OverviewTrafficChart","No traffic yet"));return;
    }
    const auto start=latest.addSecs(-120);
    bool known=false;qreal maximum=0;for(const auto& series:{proxy_,tunnel_})for(const auto& sample:series)if(sample.at>=start&&sample.at<=latest){known=true;maximum=std::max(maximum,sample.bytesPerSecond);}
    const qreal scale=maximum>0?maximum:1;
    for(int tick=0;tick<3;++tick){
        const qreal y=plot.top()+plot.height()*tick/2;p.setPen(QPen(QColor(UiTheme::Separator),UiTheme::BorderStroke,Qt::DotLine));p.drawLine(QPointF(plot.left(),y),QPointF(plot.right(),y));
        if(known&&tick!=1&&(maximum>0||tick==2)){p.setPen(QColor(UiTheme::Secondary));p.drawText(QRectF(0,y-p.fontMetrics().height()/2,plot.left()-UiTheme::Spacing2,p.fontMetrics().height()),Qt::AlignRight|Qt::AlignVCenter,ActivityTableModel::formatBytes(maximum*(2-tick)/2)+"/s");}
    }
    // 两条链路必须按同一真实时间映射，不能各自把样本索引拉满横轴。
    const auto paint=[&](const QVector<TrafficChartSample>& series,TrafficLink link){
        QPolygonF points;for(const auto& sample:series)if(sample.at>=start&&sample.at<=latest)points.append(QPointF(plot.left()+plot.width()*start.msecsTo(sample.at)/120000.0,plot.bottom()-plot.height()*sample.bytesPerSecond/scale));
        if(points.isEmpty())return;const auto style=OverviewTrafficPanel::seriesStyle(link);
        p.save();p.setClipRect(plot.adjusted(-UiTheme::Spacing1,-UiTheme::Spacing1,UiTheme::Spacing1,UiTheme::Spacing1));
        QPainterPath line;line.moveTo(points.first());
        for(int i=1;i<points.size();++i){const auto a=points[i-1],b=points[i];const qreal mid=(a.x()+b.x())/2;line.cubicTo(QPointF(mid,a.y()),QPointF(mid,b.y()),b);}
        if(points.size()>1){QPainterPath area=line;area.lineTo(points.last().x(),plot.bottom());area.lineTo(points.first().x(),plot.bottom());area.closeSubpath();
            QLinearGradient fill(plot.topLeft(),plot.bottomLeft());auto color=style.color;color.setAlpha(UiTheme::isDark()?65:48);fill.setColorAt(0,color);color.setAlpha(0);fill.setColorAt(1,color);p.fillPath(area,fill);
            p.setBrush(Qt::NoBrush);p.setPen(QPen(style.color,UiTheme::EmphasisStroke,style.line,Qt::RoundCap,Qt::RoundJoin));p.drawPath(line);}
        p.setBrush(QColor(UiTheme::Surface));p.setPen(QPen(style.color,UiTheme::EmphasisStroke));
        if(style.marker==OverviewTrafficPanel::Marker::Circle)p.drawEllipse(points.last(),UiTheme::Spacing1,UiTheme::Spacing1);
        else p.drawRoundedRect(QRectF(points.last().x()-UiTheme::Spacing1,points.last().y()-UiTheme::Spacing1,UiTheme::Spacing2,UiTheme::Spacing2),UiTheme::ChartMarkerCorner,UiTheme::ChartMarkerCorner);
        p.restore();
    };
    paint(proxy_,TrafficLink::Proxy);paint(tunnel_,TrafficLink::Tunnel);
    if(!known){p.setPen(QColor(UiTheme::Secondary));p.drawText(plot,Qt::AlignCenter,QCoreApplication::translate("OverviewTrafficChart","No traffic yet"));}
    p.setPen(QColor(UiTheme::Secondary));
    const QRectF axis(plot.left(),plot.bottom()+UiTheme::Spacing1,plot.width(),p.fontMetrics().height());
    p.drawText(axis,Qt::AlignLeft|Qt::AlignVCenter,start.toLocalTime().toString("HH:mm:ss"));
    p.drawText(axis,Qt::AlignHCenter|Qt::AlignVCenter,start.addSecs(60).toLocalTime().toString("HH:mm:ss"));
    p.drawText(axis,Qt::AlignRight|Qt::AlignVCenter,latest.toLocalTime().toString("HH:mm:ss"));
}
}
