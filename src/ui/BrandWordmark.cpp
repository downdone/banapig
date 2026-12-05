#include "BrandWordmark.h"
#include <QFile>
#include <QPainter>
#include <QPainterPath>
#include <QRegularExpression>
#include <QXmlStreamReader>
namespace banapig {
namespace {
struct Artwork { QVector<QPainterPath> contours;QPainterPath dot;qreal stroke=0;bool valid=false; };
Artwork load(){
    Artwork art;QFile file(":/brand/banapig-wordmark-dark.svg");if(!file.open(QIODevice::ReadOnly))return art;
    QXmlStreamReader xml(file.readAll());
    const QRegularExpression token(QStringLiteral(R"([MCV]|[-+]?[0-9]*\.?[0-9]+)"));
    while(!xml.atEnd()){
        xml.readNext();if(!xml.isStartElement())continue;
        const auto a=xml.attributes();
        if(xml.name()=="g")art.stroke=a.value("stroke-width").toDouble();
        else if(xml.name()=="path"){
            QStringList values;auto matches=token.globalMatch(a.value("d").toString());while(matches.hasNext())values.append(matches.next().captured());
            QPainterPath path;int i=0;
            // This is deliberately the finite approved M/V/C geometry, never a general external SVG reader.
            while(i<values.size()){
                const auto op=values[i++];const int count=op=="C"?6:op=="M"?2:op=="V"?1:0;
                if(!count||i+count>values.size())return {};
                double n[6]{};for(int j=0;j<count;++j){bool ok=false;n[j]=values[i++].toDouble(&ok);if(!ok)return {};}
                if(op=="M")path.moveTo(n[0],n[1]);else if(op=="V")path.lineTo(path.currentPosition().x(),n[0]);else path.cubicTo(n[0],n[1],n[2],n[3],n[4],n[5]);
            }
            if(path.isEmpty())return {};
            art.contours.append(path);
        }else if(xml.name()=="rect"){
            const auto radius=a.value("rx").toDouble();art.dot.addRoundedRect(QRectF(a.value("x").toDouble(),a.value("y").toDouble(),a.value("width").toDouble(),a.value("height").toDouble()),radius,radius);
        }else if(xml.name()!="svg")return {};
    }
    art.valid=!xml.hasError()&&art.contours.size()==7&&art.stroke>0&&!art.dot.isEmpty();return art;
}
}
bool paintBrandWordmark(QPainter& painter,const QRectF& bounds,const QColor& ink){
    static const Artwork art=load();if(!art.valid)return false;
    painter.save();painter.setRenderHint(QPainter::Antialiasing);painter.translate(bounds.topLeft());painter.scale(bounds.width()/318.0,bounds.height()/92.0);
    painter.setPen(QPen(ink,art.stroke,Qt::SolidLine,Qt::FlatCap,Qt::RoundJoin));painter.setBrush(Qt::NoBrush);
    for(const auto& path:art.contours)painter.drawPath(path);
    painter.fillPath(art.dot,ink);painter.restore();return true;
}
}
