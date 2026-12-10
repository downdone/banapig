#include "UiIcons.h"
#include "UiTheme.h"
#include <QApplication>
#include <QPainter>
#include <QPainterPath>
#include <QHash>
#include <QGuiApplication>
#include <QScreen>
#include <QSet>
#include <algorithm>
#include <utility>
#include <cmath>
#include <QtMath>

static void initializeServices() { Q_INIT_RESOURCE(services); }
namespace banapig::UiIcons {
namespace {
// 缓存与 test-only 覆盖点只服务 UI 线程：UiIcons 的全部调用点都在 src/ui，没有 worker 线程。
QHash<QString,QIcon> cache;
quint64 generation=0;
qreal testDpr=0;
QList<qreal> testScales;

// 只按实际存在的屏幕缩放生成位图：每次建缓存时重算，不再冻结在首次调用。
// 固定 7 档会在单屏机器上白白多生成 6 份，而 QIcon 缺档时会自动缩放。
QList<qreal> screenScales() {
    if (!testScales.isEmpty()) return testScales;
    QSet<int> percent{100};
    for (const auto* screen:QGuiApplication::screens()) percent.insert(qRound(screen->devicePixelRatio()*100.0));
    QList<qreal> values;
    for (const int value:percent) values.append(value/100.0);
    std::sort(values.begin(),values.end());
    return values;
}

// VI 2.0: one outline renderer, 24-grid, rounded 1.7-DIP strokes.
void drawGlyph(QPainter& p,Glyph glyph,const QColor& ink,qreal stroke) {
    p.setPen(QPen(ink,stroke,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
    p.setBrush(Qt::NoBrush); QPainterPath path;
    switch(glyph) {
    case Glyph::Info: p.drawEllipse(QRectF(3,3,18,18)); p.drawPoint(QPointF(12,7.5)); p.drawLine(QPointF(12,11),QPointF(12,16.5)); break;
    case Glyph::Globe: p.drawEllipse(QRectF(3,3,18,18)); p.drawEllipse(QRectF(8,3,8,18)); p.drawLine(3,12,21,12); break;
    case Glyph::Play: path.moveTo(8,5); path.lineTo(19,12); path.lineTo(8,19); path.closeSubpath(); break;
    case Glyph::Pause: p.drawLine(8,5,8,19);p.drawLine(16,5,16,19);break;
    case Glyph::Clear: path.moveTo(6,8);path.lineTo(7,20);path.quadTo(12,22,17,20);path.lineTo(18,8);p.drawLine(4,6,20,6);path.moveTo(9,6);path.lineTo(9,3);path.lineTo(15,3);path.lineTo(15,6);p.drawLine(10,10,10,17);p.drawLine(14,10,14,17);break;
    case Glyph::Clock: p.drawEllipse(QRectF(3,3,18,18));path.moveTo(12,6);path.lineTo(12,12);path.lineTo(16,14);break;
    case Glyph::Locate: p.drawEllipse(QRectF(6,6,12,12));p.drawEllipse(QRectF(10,10,4,4));p.drawLine(12,3,12,6);p.drawLine(12,18,12,21);p.drawLine(3,12,6,12);p.drawLine(18,12,21,12);break;
    case Glyph::Search: p.drawEllipse(QRectF(4,4,12,12));p.drawLine(15,15,20,20);break;
    case Glyph::Refresh: path.moveTo(19,8);path.cubicTo(17,3,10,2,6,6);path.cubicTo(1,11,4,20,11,20);path.cubicTo(15,21,19,18,20,14);path.moveTo(19,3);path.lineTo(19,8);path.lineTo(14,8);break;
    case Glyph::Plus: p.drawLine(12,5,12,19);p.drawLine(5,12,19,12);break;
    case Glyph::Minus: case Glyph::WindowMinimize:p.drawLine(6,12,18,12);break;
    case Glyph::Folder:path.moveTo(3,7);path.quadTo(3,5,5,5);path.lineTo(9,5);path.lineTo(12,8);path.lineTo(19,8);path.quadTo(21,8,21,10);path.lineTo(21,18);path.quadTo(21,20,19,20);path.lineTo(5,20);path.quadTo(3,20,3,18);path.closeSubpath();break;
    case Glyph::Settings:{for(int tooth=0;tooth<8;++tooth)for(int j=0;j<4;++j){const double angle=qDegreesToRadians(tooth*45.0+(j==0?-15:j==1?-9:j==2?9:15));const double r=j==1||j==2?10:8;const QPointF v(12+r*std::cos(angle),12+r*std::sin(angle));if(tooth==0&&j==0)path.moveTo(v);else path.lineTo(v);}path.closeSubpath();p.drawEllipse(QRectF(9,9,6,6));break;}
    case Glyph::Copy:p.drawRoundedRect(QRectF(8,8,12,13),UiTheme::IconCorner,UiTheme::IconCorner);path.moveTo(5,16);path.lineTo(4,16);path.lineTo(4,4);path.lineTo(15,4);break;
    case Glyph::WindowMaximize:p.drawRoundedRect(QRectF(6,6,12,12),UiTheme::IconCorner,UiTheme::IconCorner);break;
    case Glyph::WindowRestore:path.moveTo(9,6);path.lineTo(18,6);path.lineTo(18,15);p.drawRoundedRect(QRectF(6,9,9,9),UiTheme::IconCorner,UiTheme::IconCorner);break;
    case Glyph::Close:p.drawLine(6,6,18,18);p.drawLine(6,18,18,6);break;
    case Glyph::Save:path.moveTo(5,3);path.lineTo(17,3);path.lineTo(21,7);path.lineTo(21,20);path.quadTo(21,21,20,21);path.lineTo(4,21);path.lineTo(4,4);path.closeSubpath();p.drawRoundedRect(QRectF(8,3,8,6),UiTheme::IconCorner,UiTheme::IconCorner);p.drawRoundedRect(QRectF(8,14,9,7),UiTheme::IconCorner,UiTheme::IconCorner);break;
    case Glyph::Home:path.moveTo(3,11);path.lineTo(12,3);path.lineTo(21,11);path.moveTo(6,10);path.lineTo(6,20);path.quadTo(6,21,7,21);path.lineTo(10,21);path.lineTo(10,15);path.lineTo(14,15);path.lineTo(14,21);path.lineTo(17,21);path.quadTo(18,21,18,20);path.lineTo(18,10);break;
    case Glyph::Chart:path.moveTo(3,13);path.lineTo(7,13);path.lineTo(10,5);path.lineTo(14,20);path.lineTo(17,10);path.lineTo(19,13);path.lineTo(21,13);break;
    case Glyph::Import:p.drawLine(12,3,12,15);path.moveTo(7,10);path.lineTo(12,15);path.lineTo(17,10);path.moveTo(4,16);path.lineTo(4,20);path.quadTo(4,21,5,21);path.lineTo(19,21);path.quadTo(20,21,20,20);path.lineTo(20,16);break;
    case Glyph::List:p.drawLine(4,6,20,6);p.drawLine(4,12,20,12);p.drawLine(4,18,15,18);break;
    case Glyph::Sidebar:p.drawRoundedRect(QRectF(3,5,18,14),UiTheme::IconCorner,UiTheme::IconCorner);p.drawLine(9,5,9,19);break;
    case Glyph::Link:path.moveTo(10,8);path.lineTo(14,4);path.cubicTo(18,0.5,23.5,6,20,10);path.lineTo(16,14);path.moveTo(8,10);path.lineTo(4,14);path.cubicTo(.5,18,6,23.5,10,20);path.lineTo(14,16);p.drawLine(8,16,16,8);break;
    case Glyph::Route:p.drawEllipse(QRectF(3,16,5,5));p.drawEllipse(QRectF(16,3,5,5));path.moveTo(5.5,16);path.lineTo(5.5,10);path.quadTo(5.5,5.5,10,5.5);path.lineTo(16,5.5);path.moveTo(11,15);path.lineTo(15,19);path.lineTo(20,14);break;
    case Glyph::Rocket:p.drawEllipse(QRectF(3,3,18,18));path.moveTo(15.5,8.5);path.lineTo(13.5,13.5);path.lineTo(8.5,15.5);path.lineTo(10.5,10.5);path.closeSubpath();break;
    case Glyph::Gauge:path.moveTo(5,19);path.cubicTo(-1,12,4,3,12,3);path.cubicTo(20,3,25,12,19,19);p.drawLine(12,14,17,9);p.drawEllipse(QPointF(12,14),1.3,1.3);break;
    case Glyph::Layers:path.moveTo(12,3);path.lineTo(21,8);path.lineTo(12,13);path.lineTo(3,8);path.closeSubpath();path.moveTo(3,12);path.lineTo(12,17);path.lineTo(21,12);path.moveTo(3,16);path.lineTo(12,21);path.lineTo(21,16);break;
    case Glyph::Sliders:p.drawLine(4,7,6,7);p.drawLine(12,7,20,7);p.drawEllipse(QPointF(9,7),3,3);p.drawLine(4,17,12,17);p.drawLine(18,17,20,17);p.drawEllipse(QPointF(15,17),3,3);break;
    case Glyph::Check:path.moveTo(5,12);path.lineTo(10,17);path.lineTo(20,7);break;
    case Glyph::ChevronRight:path.moveTo(9,6);path.lineTo(15,12);path.lineTo(9,18);break;
    case Glyph::ChevronLeft:path.moveTo(15,6);path.lineTo(9,12);path.lineTo(15,18);break;
    case Glyph::ChevronDown:path.moveTo(6,9);path.lineTo(12,15);path.lineTo(18,9);break;
    case Glyph::ChevronUp:path.moveTo(6,15);path.lineTo(12,9);path.lineTo(18,15);break;
    case Glyph::ArrowRight:p.drawLine(4,12,20,12);path.moveTo(14,6);path.lineTo(20,12);path.lineTo(14,18);break;
    case Glyph::Moon:path.moveTo(19,15);path.cubicTo(9,18,6,9,10,3);path.cubicTo(0,5,1,20,11,21);path.cubicTo(15,21,18,19,19,15);break;
    case Glyph::Grip:p.setPen(Qt::NoPen);p.setBrush(ink);for(const int x:{8,16})for(const int y:{5,12,19})p.drawEllipse(QPointF(x,y),1.2,1.2);break;
    case Glyph::Square:p.drawRoundedRect(QRectF(5,5,14,14),UiTheme::IconCorner,UiTheme::IconCorner);break;
    case Glyph::TextSize:p.drawLine(3,5,13,5);p.drawLine(8,5,8,20);p.drawLine(5,20,11,20);p.drawLine(15,10,22,10);p.drawLine(18.5,10,18.5,20);break;
    case Glyph::Window:case Glyph::WindowHidden:
        p.drawRoundedRect(QRectF(3,4,18,16),UiTheme::IconCorner,UiTheme::IconCorner);p.drawLine(3,8,21,8);
        if(glyph==Glyph::WindowHidden){p.drawLine(9,14,16,14);path.moveTo(13,11);path.lineTo(16,14);path.lineTo(13,17);}break;
    case Glyph::Tray:path.moveTo(3,7);path.lineTo(3,20);path.lineTo(21,20);path.lineTo(21,7);p.drawLine(3,13,8,13);path.moveTo(8,13);path.lineTo(10,16);path.lineTo(14,16);path.lineTo(16,13);path.lineTo(21,13);break;
    case Glyph::Keyboard:p.drawRoundedRect(QRectF(2,5,20,14),UiTheme::IconCorner,UiTheme::IconCorner);for(int x:{6,10,14,18}){p.drawPoint(QPointF(x,9));p.drawPoint(QPointF(x,12));}p.drawLine(8,16,16,16);break;
    case Glyph::Archive:p.drawRoundedRect(QRectF(4,7,16,14),UiTheme::IconCorner,UiTheme::IconCorner);p.drawRect(QRectF(3,3,18,4));p.drawLine(9,12,15,12);break;
    case Glyph::Cloud:path.moveTo(6,19);path.cubicTo(-1,18,1,10,6,10);path.cubicTo(6,1,19,1,19,11);path.cubicTo(25,12,23,19,18,19);path.closeSubpath();break;
    case Glyph::Chip:p.drawRoundedRect(QRectF(6,6,12,12),UiTheme::IconCorner,UiTheme::IconCorner);p.drawRect(QRectF(9,9,6,6));for(int v:{8,12,16}){p.drawLine(v,2,v,6);p.drawLine(v,18,v,22);p.drawLine(2,v,6,v);p.drawLine(18,v,22,v);}break;
    case Glyph::Dashboard:for(int x:{3,14})for(int y:{3,14})p.drawRoundedRect(QRectF(x,y,7,7),UiTheme::IconCorner,UiTheme::IconCorner);break;
    case Glyph::Pulse:path.moveTo(2,13);path.lineTo(7,13);path.lineTo(10,6);path.lineTo(14,18);path.lineTo(17,10);path.lineTo(22,10);break;
    case Glyph::FileSliders:p.drawRoundedRect(QRectF(5,2,14,20),UiTheme::IconCorner,UiTheme::IconCorner);p.drawLine(8,9,16,9);p.drawLine(8,16,16,16);p.drawEllipse(QRectF(9,7,3,4));p.drawEllipse(QRectF(12,14,3,4));break;
    case Glyph::Network:path.moveTo(12,7);path.lineTo(12,12);path.lineTo(5,12);path.lineTo(5,17);path.moveTo(12,12);path.lineTo(19,12);path.lineTo(19,17);for(auto pt:{QPointF(12,5),QPointF(5,19),QPointF(19,19)})p.drawEllipse(pt,2,2);break;
    case Glyph::GlobePulse:p.drawEllipse(QRectF(4,2,16,16));p.drawEllipse(QRectF(9,2,6,16));p.drawLine(4,10,20,10);path.moveTo(2,21);path.lineTo(7,21);path.lineTo(9,18);path.lineTo(12,22);path.lineTo(15,20);path.lineTo(22,20);break;
    case Glyph::LogLines:p.drawRoundedRect(QRectF(4,2,16,20),UiTheme::IconCorner,UiTheme::IconCorner);for(int y:{7,12,17})p.drawLine(8,y,16,y);break;
    case Glyph::More:p.setPen(Qt::NoPen);p.setBrush(ink);for(const int x:{5,12,19})p.drawEllipse(QPointF(x,12),1.3,1.3);break;
    }
    p.drawPath(path);
}

QIcon iconForScales(Glyph glyph,const QString& color,const QList<qreal>& scales) {
    QIcon result;
    for (const auto mode:{QIcon::Normal,QIcon::Disabled}) for (const qreal dpr:scales) {
        // Keep strokes in logical 24-DIP coordinates and rasterize for the
        // actual screen scale instead of scaling a single bitmap everywhere.
        const int side=qRound(24*dpr);
        QPixmap image(side,side); image.setDevicePixelRatio(dpr); image.fill(Qt::transparent);
        QPainter p(&image);
        paint(p,glyph,QRectF(0,0,24,24),QColor(mode==QIcon::Disabled?UiTheme::Disabled:color.isEmpty()?QString(UiTheme::Secondary):color));
        p.end(); result.addPixmap(image,mode);
    }
    return result;
}
} // namespace

void paint(QPainter& painter,Glyph glyph,const QRectF& bounds,const QColor& color,qreal opticalStroke) {
    if (bounds.isEmpty()) return;
    painter.save(); painter.setRenderHint(QPainter::Antialiasing);
    painter.translate(bounds.topLeft()); painter.scale(bounds.width()/24.0,bounds.height()/24.0);
    drawGlyph(painter,glyph,color,opticalStroke>0?opticalStroke*24.0/bounds.width():UiTheme::IconStroke); painter.restore();
}
QIcon service(const QString& id) {
    static const bool initialized=[] { initializeServices(); return true; }(); Q_UNUSED(initialized);
    const QIcon result(":/services/"+id+".png");
    if (result.isNull()) return icon(Glyph::Globe);
    if (!UiTheme::isDark() || (id!="chatgpt" && id!="github" && id!="x")) return result;
    const auto key=QString("service-%1-%2").arg(id,UiTheme::Ink);
    if (const auto it=cache.constFind(key); it!=cache.cend()) return *it;
    QPixmap mask(":/services/"+id+".png");
    QPainter painter(&mask); painter.setCompositionMode(QPainter::CompositionMode_SourceIn);
    painter.fillRect(mask.rect(),QColor(UiTheme::Ink)); painter.end();
    const QIcon themed(mask); cache.insert(key,themed); return themed;
}
QIcon icon(Glyph glyph,const QString& color) {
    // Delegates request these icons while scrolling; keep each theme variant
    // once per effective DPR instead of repainting six raster sizes per visible row.
    const int percent=qRound(currentDevicePixelRatio()*100.0);
    const QString key=QString::number(int(glyph))+QChar::Null+(color.isEmpty()?QString(UiTheme::Secondary):color)
        +QChar::Null+QString(UiTheme::Disabled)+QChar::Null+QString(UiTheme::Surface)
        +QChar::Null+QString::number(percent);
    if (const auto it=cache.constFind(key); it!=cache.cend()) return *it;
    QIcon result=iconForScales(glyph,color,screenScales());
    cache.insert(key,result);
    return result;
}
QIcon navigation(Glyph glyph,NavigationTone tone){
    namespace style=design::ShadowrocketStyle;
    // N2：导航采用与设置分类徽标相同的配方（24 圆角方块/6 半径/4 内缩/白色 16px 图形）。
    // 高对比保留线稿回退，避免实色块在强制对比模式下压过选中态。
    const bool hc=UiTheme::highContrast();
    const auto fill=QString::fromLatin1(style::navigationBadge[int(tone)]);
    const auto key=QString("navigation-%1-%2-%3-%4-%5").arg(int(glyph)).arg(fill).arg(UiTheme::Disabled).arg(hc).arg(qRound(currentDevicePixelRatio()*100));
    if(const auto it=cache.constFind(key);it!=cache.cend())return *it;
    QIcon result;const int size=style::navigationIconSize;
    for(const auto state:{QIcon::Off,QIcon::On})for(const auto mode:{QIcon::Normal,QIcon::Disabled})for(const auto dpr:screenScales()){
        QPixmap image(qRound(size*dpr),qRound(size*dpr));image.setDevicePixelRatio(dpr);image.fill(Qt::transparent);
        QPainter painter(&image);painter.setRenderHint(QPainter::Antialiasing);
        if(hc){
            const auto ink=mode==QIcon::Disabled?QString(UiTheme::Disabled):state==QIcon::On?QString(UiTheme::Focus):QString(UiTheme::Ink);
            paint(painter,glyph,QRectF(0,0,size,size),QColor(ink),style::navigationIconStroke);
        }else{
            // 静止态统一中性，只有当前项反相着色；菜单/分类仍保留各自的实色徽标。
            const auto background=QColor(mode==QIcon::Disabled?QString(UiTheme::Control):state==QIcon::On?fill:QString(UiTheme::Control));
            const auto ink=mode==QIcon::Disabled?QString(UiTheme::Disabled):state==QIcon::On?QString(style::iconTileInk):QString(UiTheme::Secondary);
            painter.setPen(Qt::NoPen);painter.setBrush(background);
            painter.drawRoundedRect(QRectF(0,0,size,size),style::categoryBadgeRadius,style::categoryBadgeRadius);
            paint(painter,glyph,QRectF(style::iconTileInset,style::iconTileInset,size-2*style::iconTileInset,size-2*style::iconTileInset),QColor(ink),style::categoryBadgeStroke);
        }
        painter.end();result.addPixmap(image,mode,state);
    }
    cache.insert(key,result);return result;
}
QIcon badge(Glyph glyph,BadgeTone tone) {
    namespace style=design::ShadowrocketStyle;
    const int size=style::iconTileSize;
    const auto color=QString::fromLatin1((UiTheme::isDark()?style::categoryBadgeDark:style::categoryBadgeLight)[int(tone)]);
    const auto key=QString("badge-%1-%2-%3-%4-%5").arg(int(glyph)).arg(color).arg(UiTheme::Disabled).arg(UiTheme::highContrast()).arg(qRound(currentDevicePixelRatio()*100));
    if(const auto it=cache.constFind(key);it!=cache.cend())return *it;
    QIcon result;
    for(const auto mode:{QIcon::Normal,QIcon::Disabled})for(const auto dpr:screenScales()){
        QPixmap image(qRound(size*dpr),qRound(size*dpr));image.setDevicePixelRatio(dpr);image.fill(Qt::transparent);
        QPainter p(&image);p.setRenderHint(QPainter::Antialiasing);
        if(UiTheme::highContrast())paint(p,glyph,QRectF(style::iconTileInset,style::iconTileInset,size-2*style::iconTileInset,size-2*style::iconTileInset),QColor(mode==QIcon::Disabled?UiTheme::Disabled:UiTheme::Ink),style::categoryBadgeStroke);
        else{
            p.setPen(Qt::NoPen);p.setBrush(QColor(mode==QIcon::Disabled?QString(UiTheme::Disabled):color));
            p.drawRoundedRect(QRectF(0,0,size,size),style::categoryBadgeRadius,style::categoryBadgeRadius);
            paint(p,glyph,QRectF(style::iconTileInset,style::iconTileInset,size-2*style::iconTileInset,size-2*style::iconTileInset),QColor(style::iconTileInk),style::categoryBadgeStroke);
        }
        p.end();result.addPixmap(image,mode);
    }
    cache.insert(key,result);return result;
}
QIcon tile(Glyph glyph,int extent) {
    namespace style=design::ShadowrocketStyle;
    const int tileSize=qBound(style::icons.small,extent>0?extent:style::iconTileSize,UiTheme::CompactButtonWidth);
    int accent=0;
    switch (glyph) {
    case Glyph::Link: case Glyph::Home: accent=1; break;
    case Glyph::Sliders: case Glyph::Layers: case Glyph::Moon: accent=2; break;
    case Glyph::List: case Glyph::Gauge: accent=3; break;
    case Glyph::Settings: case Glyph::More: accent=4; break;
    case Glyph::Route: case Glyph::Check: accent=5; break;
    default: break;
    }
    const auto color=QString::fromLatin1(style::iconTileColors[accent]);
    const auto key=QString("tile-%1-%2-%3-%4-%5").arg(int(glyph)).arg(color).arg(UiTheme::Disabled)
        .arg(qRound(currentDevicePixelRatio()*100)).arg(tileSize);
    if (const auto it=cache.constFind(key); it!=cache.cend()) return *it;
    QIcon result;
    for (const auto mode:{QIcon::Normal,QIcon::Disabled}) for (const auto dpr:screenScales()) {
        QPixmap image(qRound(tileSize*dpr),qRound(tileSize*dpr));
        image.setDevicePixelRatio(dpr); image.fill(Qt::transparent);
        QPainter painter(&image); painter.setRenderHint(QPainter::Antialiasing); painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(mode==QIcon::Normal?color:QString(UiTheme::Disabled)));
        painter.drawRoundedRect(QRectF(0,0,tileSize,tileSize),tileSize/2.0,tileSize/2.0);
        const auto inset=tileSize*style::iconTileInset/style::iconTileSize;
        icon(glyph,style::iconTileInk).paint(&painter,QRect(inset,inset,tileSize-2*inset,tileSize-2*inset));
        painter.end(); result.addPixmap(image,mode);
    }
    cache.insert(key,result); return result;
}
qreal currentDevicePixelRatio() { return testDpr>0 ? testDpr : qApp->devicePixelRatio(); }
void invalidate() { cache.clear(); ++generation; }
quint64 cacheGeneration() { return generation; }
namespace Testing {
void setDprOverride(qreal dpr) { testDpr=dpr; }
void setScreenScalesOverride(QList<qreal> scales) { testScales=std::move(scales); }
void clear() { testDpr=0; testScales.clear(); invalidate(); }
}
}
