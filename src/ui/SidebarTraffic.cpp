#include "SidebarTraffic.h"

#include "UiIcons.h"
#include "UiTheme.h"
#include <QCoreApplication>
#include <QLayout>
#include <QPainter>
#include <QPainterPath>
#include <algorithm>

namespace banapig {
namespace {
QString today() { return QCoreApplication::translate("OverviewTrafficPanel","Today"); }
int sparklineHeight(const QVector<TrafficChartSample>& trend) {
    return trend.size()>1&&trend.first().at<trend.last().at?design::ShadowrocketStyle::sidebarSparklineHeight:0;
}
}
SidebarTraffic::SidebarTraffic(QWidget* parent):QToolButton(parent) {
    setObjectName("sidebarTrafficDetails");
    setFocusPolicy(Qt::StrongFocus);
    setCursor(Qt::PointingHandCursor);
    setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Fixed);
    setAttribute(Qt::WA_Hover);
}

void SidebarTraffic::setCompact(bool compact,int rowHeight) {
    compact_=compact;
    const auto caption=QFontMetrics(UiTheme::textFont(UiTheme::TextRole::Caption));
    const int textHeight=QFontMetrics(UiTheme::navigationFont(true)).height();
    const int gap=UiTheme::densitySpacing().footerGap;
    const int before=height();
    setFixedHeight(compact?rowHeight:2*gap+textHeight+3*caption.height()+2*UiTheme::Spacing1+sparklineHeight(tunnel_?tunnelTrend_:proxyTrend_));
    if(height()!=before && parentWidget() && parentWidget()->layout()) parentWidget()->layout()->activate();
    update();
}

void SidebarTraffic::setReadings(bool tunnel,QString title,QString up,QString down,QString daily,QString dailyDetails) {
    const bool linkChanged=tunnel_!=tunnel;
    tunnel_=tunnel;
    title_=std::move(title);
    up_=std::move(up);
    down_=std::move(down);
    daily_=std::move(daily);
    const auto values=QStringLiteral("↑ %1   ↓ %2\n%3").arg(up_,down_,dailyDetails);
    setAccessibleName(title_);
    setAccessibleDescription(values);
    setToolTip(title_+QStringLiteral("\n")+values);
    if (linkChanged&&!compact_) setCompact(false,height());
    update();
}

void SidebarTraffic::setTrends(const QVector<TrafficChartSample>& proxy,const QVector<TrafficChartSample>& tunnel) {
    const int previousHeight=sparklineHeight(tunnel_?tunnelTrend_:proxyTrend_);
    proxyTrend_=proxy;
    tunnelTrend_=tunnel;
    if (!compact_&&previousHeight!=sparklineHeight(tunnel_?tunnelTrend_:proxyTrend_)) setCompact(false,height());
    update();
}

void SidebarTraffic::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const auto frame=QRectF(rect()).adjusted(UiTheme::SpacingHairline,UiTheme::SpacingHairline,-UiTheme::SpacingHairline,-UiTheme::SpacingHairline);
    const bool keyboard=hasFocus()&&property("keyboardFocus").toBool();
    const auto linkColors=UiTheme::overviewColors();
    const QColor ink(UiTheme::Ink);
    const QColor secondary(UiTheme::Secondary);
    const QColor rule(UiTheme::Separator);
    const QColor signal(UiTheme::highContrast()?UiTheme::Ink:tunnel_?linkColors.tunnel:linkColors.proxy);
    if (keyboard||isDown()||underMouse()) {
        p.setPen(keyboard?QPen(QColor(UiTheme::Focus),UiTheme::EmphasisStroke):QPen(Qt::NoPen));
        p.setBrush(isDown()||underMouse()?QBrush(QColor(isDown()?UiTheme::Pressed:UiTheme::Hover)):QBrush(Qt::NoBrush));
        p.drawRoundedRect(frame,UiTheme::ControlRadius,UiTheme::ControlRadius);
    }

    using G=UiIcons::Glyph;
    const int icon=design::ShadowrocketStyle::icons.nav;
    if (compact_) {
        UiIcons::paint(p,G::Pulse,QRectF(QPointF((width()-icon)/2.0,(height()-icon)/2.0),QSizeF(icon,icon)),signal);
        return;
    }

    const int inset=UiTheme::Spacing2;
    const int right=width()-inset;
    p.setPen(rule);
    p.drawLine(inset,0,right,0);
    p.drawLine(inset,height()-UiTheme::SpacingHairline,right,height()-UiTheme::SpacingHairline);
    int y=UiTheme::densitySpacing().footerGap;
    p.setFont(UiTheme::navigationFont(true));
    const int heading=p.fontMetrics().height();
    const int iconY=y+(heading-icon)/2;
    UiIcons::paint(p,G::Pulse,QRectF(inset,iconY,icon,icon),signal);
    UiIcons::paint(p,G::ChevronRight,QRectF(right-icon,iconY,icon,icon),secondary);
    const int start=inset+icon+UiTheme::Spacing1;
    const QRect label(start,y,right-icon-start,heading);
    p.setPen(ink);
    p.drawText(label,Qt::AlignVCenter,p.fontMetrics().elidedText(title_,Qt::ElideRight,label.width()));
    y+=heading+UiTheme::Spacing1;

    p.setFont(UiTheme::textFont(UiTheme::TextRole::Caption));
    const int line=p.fontMetrics().height();
    const auto drawReading=[&](const QString& label,const QString& reading) {
        p.setPen(secondary);
        const int labelWidth=p.fontMetrics().horizontalAdvance(label);
        p.drawText(QRect(inset,y,labelWidth,line),Qt::AlignVCenter,label);
        const int valueStart=inset+labelWidth+UiTheme::Spacing1;
        p.setPen(ink);
        p.drawText(QRect(valueStart,y,right-valueStart,line),Qt::AlignRight|Qt::AlignVCenter,
                   p.fontMetrics().elidedText(reading,Qt::ElideRight,right-valueStart));
        y+=line;
    };
    const auto up=QStringLiteral("↑ %1").arg(up_);
    const auto down=QStringLiteral("↓ %1").arg(down_);
    if (p.fontMetrics().horizontalAdvance(up)+p.fontMetrics().horizontalAdvance(down)+UiTheme::Spacing2<=right-inset) {
        p.setPen(ink);
        const QRect rateRow(inset,y,right-inset,line);
        p.drawText(rateRow,Qt::AlignLeft|Qt::AlignVCenter,up);
        p.drawText(rateRow,Qt::AlignRight|Qt::AlignVCenter,down);
        y+=line;
    } else {
        drawReading(QStringLiteral("↑"),up_);
        drawReading(QStringLiteral("↓"),down_);
    }
    const auto& trend=tunnel_?tunnelTrend_:proxyTrend_;
    const auto duration=trend.size()<2?0:trend.first().at.msecsTo(trend.last().at);
    const int plotTop=y+UiTheme::Spacing1;
    const int sparkHeight=sparklineHeight(trend);
    if (duration>0) {
        const auto max=std::max_element(trend.begin(),trend.end(),[](const auto& a,const auto& b) {
            return a.bytesPerSecond<b.bytesPerSecond;
        });
        const qreal peak=qMax(qreal(1),max->bytesPerSecond);
        QPainterPath path;
        for (qsizetype i=0;i<trend.size();++i) {
            const auto& sample=trend.at(i);
            const QPointF dot(inset+(right-inset)*qreal(trend.first().at.msecsTo(sample.at))/duration,
                plotTop+sparkHeight*(1-sample.bytesPerSecond/peak));
            if (i==0) path.moveTo(dot);
            else path.lineTo(dot);
        }
        p.setPen(QPen(signal,UiTheme::BorderStroke));
        p.setBrush(Qt::NoBrush);
        p.drawPath(path);
    }
    y=plotTop+sparkHeight+UiTheme::Spacing1;
    drawReading(today(),daily_);
}
}
