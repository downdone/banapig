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
    setFixedHeight(UiTheme::Spacing6*6);
    setAccessibleName(QStringLiteral("最近流量曲线：代理金黄实线圆点，隧道莓粉点划线方点"));
}
void OverviewTrafficChart::setSeries(const QVector<qreal>& proxy,const QVector<qreal>& tunnel) {
    proxy_=proxy;tunnel_=tunnel;update();
}
void OverviewTrafficChart::paintEvent(QPaintEvent*) {
    if(proxy_.isEmpty()&&tunnel_.isEmpty())return;
    QPainter p(this);p.setRenderHint(QPainter::Antialiasing);
    p.setFont(UiTheme::textFont(UiTheme::TextRole::Caption));
    qreal maximum=0;
    for(const auto& series:{proxy_,tunnel_})for(auto v:series)maximum=std::max(maximum,v);
    const qreal left=compact_?UiTheme::Spacing2:std::max(UiTheme::Spacing6+UiTheme::Spacing5,p.fontMetrics().horizontalAdvance(ActivityTableModel::formatBytes(maximum)+"/s")+UiTheme::Spacing2);
    const qreal top=compact_?UiTheme::Spacing2:UiTheme::Spacing3;
    const QRectF plot(left,top,width()-left-UiTheme::Spacing3,height()-top-(compact_?UiTheme::Spacing2:UiTheme::Spacing5));
    if(plot.width()<=0||plot.height()<=0)return;
    for(int tick=0;!compact_&&tick<3;++tick) {
        const qreal y=plot.top()+plot.height()*tick/2;
        QColor grid(UiTheme::Separator);grid.setAlpha(tick==2?220:140);
        p.setPen(QPen(grid,UiTheme::BorderStroke,Qt::DotLine));p.drawLine(QPointF(plot.left(),y),QPointF(plot.right(),y));
        if(maximum>0||tick==2) {
            p.setPen(QColor(UiTheme::Secondary));
            p.drawText(QRectF(0,y-p.fontMetrics().height()/2,left-UiTheme::Spacing2,p.fontMetrics().height()),Qt::AlignRight|Qt::AlignVCenter,ActivityTableModel::formatBytes(maximum*(2-tick)/2)+"/s");
        }
    }
    const auto paint=[&](const QVector<qreal>& series,TrafficLink link) {
        if(series.isEmpty())return;
        const auto style=OverviewTrafficPanel::seriesStyle(link);
        const qreal scale=maximum>0?maximum:1;
        QPolygonF points;
        for(int i=0;i<series.size();++i)points.append(QPointF(series.size()>1?plot.left()+plot.width()*i/(series.size()-1):plot.right(),plot.bottom()-plot.height()*series[i]/scale));
        QPainterPath line;line.moveTo(points.first());
        for(int i=1;i<points.size();++i) {
            const auto a=points[i-1],b=points[i];const qreal mid=(a.x()+b.x())/2;
            // Horizontal tangents keep interpolation inside each real sample range.
            line.cubicTo(QPointF(mid,a.y()),QPointF(mid,b.y()),b);
        }
        if(points.size()>1) {
            QPainterPath area=line;area.lineTo(points.last().x(),plot.bottom());area.lineTo(points.first().x(),plot.bottom());area.closeSubpath();
            QLinearGradient fill(plot.topLeft(),plot.bottomLeft());auto color=style.color;
            color.setAlpha(UiTheme::isDark()?65:48);fill.setColorAt(0,color);color.setAlpha(0);fill.setColorAt(1,color);
            p.fillPath(area,fill);
            p.setBrush(Qt::NoBrush);p.setPen(QPen(style.color,UiTheme::EmphasisStroke,style.line,Qt::RoundCap,Qt::RoundJoin));p.drawPath(line);
        }
        auto glow=style.color;glow.setAlpha(30);p.setPen(Qt::NoPen);p.setBrush(glow);
        p.drawEllipse(points.last(),UiTheme::Spacing2,UiTheme::Spacing2);
        p.setBrush(QColor(UiTheme::Surface));p.setPen(QPen(style.color,UiTheme::EmphasisStroke));
        if(style.marker==OverviewTrafficPanel::Marker::Circle)p.drawEllipse(points.last(),UiTheme::Spacing1,UiTheme::Spacing1);
        else p.drawRoundedRect(QRectF(points.last().x()-UiTheme::Spacing1,points.last().y()-UiTheme::Spacing1,UiTheme::Spacing2,UiTheme::Spacing2),UiTheme::ChartMarkerCorner,UiTheme::ChartMarkerCorner);
    };
    paint(proxy_,TrafficLink::Proxy);paint(tunnel_,TrafficLink::Tunnel);
    if(compact_)return;
    p.setPen(QColor(UiTheme::Secondary));
    const QRectF axis(plot.left(),plot.bottom()+UiTheme::Spacing1,plot.width(),UiTheme::Spacing5-UiTheme::Spacing1);
    p.drawText(axis,Qt::AlignLeft|Qt::AlignBottom,"较早");p.drawText(axis,Qt::AlignRight|Qt::AlignBottom,"最新");
}
}
