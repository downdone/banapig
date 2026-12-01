#include "OverviewBrandHeader.h"
#include "BrandSignature.h"
#include "UiTheme.h"
#include <QLabel>
#include <QPainter>
#include <QPainterPath>
#include <QVBoxLayout>
namespace banapig {
OverviewBrandHeader::OverviewBrandHeader(QWidget* parent):QWidget(parent) {
    setObjectName("overviewBrandHeader");
    setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Preferred);
    auto* layout=new QVBoxLayout(this);
    layout->setContentsMargins(UiTheme::Spacing5,UiTheme::Spacing4,UiTheme::Spacing5,UiTheme::Spacing4);
    layout->setSpacing(UiTheme::Spacing1);
    auto* signature=makeBrandSignature(this,UiTheme::Spacing5*3,"overviewBrandWordmark");
    signature->setMaximumWidth(UiTheme::Spacing6*12);
    layout->addWidget(signature,0,Qt::AlignLeft);
    auto* promise=new QLabel(QStringLiteral("代理与隧道，一个窗口管好。"),this);
    UiTheme::applyTextRole(promise,UiTheme::TextRole::Caption);
    promise->setProperty("secondary",true);
    layout->addWidget(promise);
    connect(UiTheme::notifier(),&UiTheme::AppearanceNotifier::changed,this,[this]{update();});
}
void OverviewBrandHeader::paintEvent(QPaintEvent*) {
    const auto colors=UiTheme::overviewColors();
    QPainter p(this);p.setRenderHint(QPainter::Antialiasing);
    const auto halfHairline=qreal(UiTheme::SpacingLineTight)/2;
    const QRectF bounds=QRectF(rect()).adjusted(halfHairline,halfHairline,-halfHairline,-halfHairline);
    QLinearGradient wash(bounds.topLeft(),bounds.bottomRight());
    wash.setColorAt(0,QColor(colors.cream));wash.setColorAt(0.58,QColor(UiTheme::Surface));wash.setColorAt(1,QColor(colors.blush));
    p.setBrush(wash);p.setPen(QColor(UiTheme::Separator));
    const auto radius=design::ShadowrocketStyle::radius.panel;
    p.drawRoundedRect(bounds,radius,radius);
    p.setClipRect(QRectF(width()*0.68,0,width()*0.32,height()));
    for(int i=0;i<2;++i) {
        QColor color(i==0?colors.proxy:colors.tunnel);color.setAlpha(UiTheme::isDark()?65:38);
        QPainterPath arc;const qreal x=width()*0.70+i*UiTheme::Spacing5;
        arc.moveTo(x,height()+UiTheme::Spacing4);
        arc.cubicTo(x+UiTheme::Spacing6*2,height()*0.55,x+UiTheme::Spacing6*2,-UiTheme::Spacing5,width()+UiTheme::Spacing6,-UiTheme::Spacing4);
        p.setBrush(Qt::NoBrush);p.setPen(QPen(color,UiTheme::Spacing3,Qt::SolidLine,Qt::RoundCap));p.drawPath(arc);
    }
}
}
