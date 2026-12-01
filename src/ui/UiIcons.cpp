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

// 纯渲染：档位由调用方给出，不读全局状态（cache 与测试覆盖都不经过这里）。
QIcon iconForScales(Glyph glyph,const QString& color,const QList<qreal>& scales) {
    QIcon result;
    for (const auto mode:{QIcon::Normal,QIcon::Disabled}) for (const qreal dpr:scales) {
        // Keep strokes in logical 24-DIP coordinates and rasterize for the
        // actual screen scale instead of scaling a single bitmap everywhere.
        const int side=qRound(24*dpr);
        QPixmap image(side,side); image.setDevicePixelRatio(dpr); image.fill(Qt::transparent);
        QPainter p(&image); p.setRenderHint(QPainter::Antialiasing); p.setPen(QPen(QColor(mode==QIcon::Disabled?UiTheme::Disabled:color.isEmpty()?QString(UiTheme::Secondary):color),UiTheme::IconStroke,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
        QPainterPath path;
        switch(glyph) {
        case Glyph::Info: p.drawEllipse(QRectF(3,3,18,18)); p.drawPoint(12,7); p.drawLine(12,11,12,17); break;
        case Glyph::Globe: p.drawEllipse(QRectF(3,3,18,18)); p.drawEllipse(QRectF(8,3,8,18)); p.drawLine(3,12,21,12); break;
        case Glyph::Play: path.moveTo(8,4); path.lineTo(20,12); path.lineTo(8,20); path.closeSubpath(); p.setBrush(p.pen().color()); break;
        case Glyph::Clear: p.drawRoundedRect(QRectF(6,7,12,14),UiTheme::IconCorner,UiTheme::IconCorner); p.drawLine(4,6,20,6); path.moveTo(9,5); path.lineTo(9,3); path.lineTo(15,3); path.lineTo(15,5); p.drawLine(10,10,10,17); p.drawLine(14,10,14,17); break;
        case Glyph::Clock: p.drawEllipse(QRectF(3,3,18,18)); path.moveTo(12,6); path.lineTo(12,12); path.lineTo(16,14); break;
        case Glyph::Locate: p.drawEllipse(QRectF(6,6,12,12)); p.drawEllipse(QRectF(10,10,4,4)); p.drawLine(12,2,12,6); p.drawLine(12,18,12,22); p.drawLine(2,12,6,12); p.drawLine(18,12,22,12); break;
        case Glyph::Search: p.drawEllipse(QRectF(3,3,13,13)); p.drawLine(15,15,21,21); break;
        case Glyph::Refresh: p.drawArc(QRectF(4,4,16,16),35*16,290*16); path.moveTo(19,3); path.lineTo(20,8); path.lineTo(15,8); break;
        case Glyph::Plus: p.drawLine(12,5,12,19); p.drawLine(5,12,19,12); break;
        case Glyph::Folder: path.moveTo(3,6); path.lineTo(9,6); path.lineTo(12,9); path.lineTo(21,9); path.lineTo(21,20); path.lineTo(3,20); path.closeSubpath(); break;
        case Glyph::Settings: p.drawEllipse(QRectF(5,5,14,14)); p.drawEllipse(QRectF(10,10,4,4)); for (int angle=0;angle<360;angle+=45) { p.save(); p.translate(12,12); p.rotate(angle); p.drawLine(0,7,0,10); p.restore(); } break;
        case Glyph::Copy: p.drawRoundedRect(QRectF(8,7,12,14),UiTheme::IconCorner,UiTheme::IconCorner); path.moveTo(5,17); path.lineTo(3,17); path.lineTo(3,3); path.lineTo(15,3); break;
        case Glyph::WindowMinimize: p.drawLine(6,12,18,12); break;
        case Glyph::WindowMaximize: p.drawRect(QRectF(6,6,12,12)); break;
        case Glyph::WindowRestore: path.moveTo(9,6); path.lineTo(18,6); path.lineTo(18,15); path.moveTo(6,9); path.lineTo(15,9); path.lineTo(15,18); path.lineTo(6,18); path.closeSubpath(); break;
        case Glyph::Close: p.drawLine(6,6,18,18); p.drawLine(6,18,18,6); break;
        case Glyph::Save: path.moveTo(4,3); path.lineTo(17,3); path.lineTo(21,7); path.lineTo(21,21); path.lineTo(4,21); path.closeSubpath(); p.drawRect(QRectF(8,3,8,6)); p.drawRect(QRectF(8,14,9,7)); break;
        // 分区图标（6.2c 合并后导航与页面共用同一绘制器）。
        case Glyph::Home: path.moveTo(3,11); path.lineTo(12,3); path.lineTo(21,11); path.moveTo(6,9); path.lineTo(6,21); path.lineTo(10,21); path.lineTo(10,15); path.lineTo(14,15); path.lineTo(14,21); path.lineTo(18,21); path.lineTo(18,9); break;
        case Glyph::Chart: path.moveTo(2,12); path.lineTo(6,12); path.lineTo(9,3); path.lineTo(13,21); path.lineTo(16,9); path.lineTo(18,12); path.lineTo(22,12); break;
        case Glyph::Import: p.drawLine(12,3,12,15); path.moveTo(7,10); path.lineTo(12,15); path.lineTo(17,10); path.moveTo(4,16); path.lineTo(4,21); path.lineTo(20,21); path.lineTo(20,16); break;
        case Glyph::List: p.drawLine(4,6,20,6); p.drawLine(4,12,20,12); p.drawLine(4,18,14,18); break;
        case Glyph::Sidebar: p.drawRoundedRect(QRectF(3,5,18,14),UiTheme::IconCorner,UiTheme::IconCorner); p.drawLine(9,5,9,19); break;
        case Glyph::Link:
            path.moveTo(11,7); path.lineTo(15,3); path.cubicTo(19,-1,25,5,21,9); path.lineTo(17,13);
            path.moveTo(7,11); path.lineTo(3,15); path.cubicTo(-1,19,5,25,9,21); path.lineTo(13,17);
            path.moveTo(8,16); path.lineTo(16,8); break;
        // K 版：原型 ICON 词典里首页与标题行用到的形状（坐标直接取自原型的 24×24 视框）。
        case Glyph::Route: p.drawEllipse(QRectF(4,16,4,4)); p.drawEllipse(QRectF(16,4,4,4)); path.moveTo(6,16); path.lineTo(6,11); path.arcTo(QRectF(6,6,10,10),180,-90); path.lineTo(16,6); path.moveTo(11,15); path.lineTo(15,19); path.lineTo(19,15); break;
        case Glyph::Rocket: path.moveTo(4,16); path.cubicTo(4,10,10,4,20,3); path.cubicTo(20,13,13,19,7,19); p.drawPath(path); path=QPainterPath(); path.moveTo(4,16); path.lineTo(2,22); path.lineTo(8,20); p.drawPath(path); path=QPainterPath(); path.moveTo(10,8); path.lineTo(16,14); p.drawPath(path); p.drawEllipse(QPointF(15,9),1.6,1.6); break;
        case Glyph::Gauge: { QPainterPath arc; arc.moveTo(4.2,18); arc.arcTo(QRectF(2,1.74,20,20),218.8,-257.6); p.drawPath(arc); path.moveTo(12,14); path.lineTo(17,9); p.drawEllipse(QPointF(12,14),1.2,1.2); break; }
        case Glyph::Layers: path.moveTo(12,2); path.lineTo(21,7); path.lineTo(12,12); path.lineTo(3,7); path.closeSubpath(); path.moveTo(3,12); path.lineTo(12,17); path.lineTo(21,12); path.moveTo(3,17); path.lineTo(12,22); path.lineTo(21,17); break;
        case Glyph::Sliders: p.drawLine(4,7,20,7); p.drawLine(4,17,20,17); p.save(); p.setBrush(QColor(UiTheme::Surface)); p.drawEllipse(QPointF(8,7),3,3); p.drawEllipse(QPointF(16,17),3,3); p.restore(); break;
        case Glyph::Check: path.moveTo(5,12); path.lineTo(10,17); path.lineTo(20,7); break;
        case Glyph::ChevronRight: path.moveTo(9,18); path.lineTo(15,12); path.lineTo(9,6); break;
        case Glyph::ChevronDown: path.moveTo(6,9); path.lineTo(12,15); path.lineTo(18,9); break;
        case Glyph::Moon: path.moveTo(20,15.3); path.arcTo(QRectF(3.5,3.5,17,17),-20,-230); path.lineTo(20,15.3); break;
        case Glyph::More: p.save(); p.setPen(Qt::NoPen); p.setBrush(QColor(color.isEmpty()?QString(UiTheme::Secondary):color)); p.drawEllipse(QPointF(5,12),1.5,1.5); p.drawEllipse(QPointF(12,12),1.5,1.5); p.drawEllipse(QPointF(19,12),1.5,1.5); p.restore(); break;
        }
        p.drawPath(path); result.addPixmap(image,mode);
    }
    return result;
}
} // namespace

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
QIcon tile(Glyph glyph) {
    namespace style=design::ShadowrocketStyle;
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
    const auto key=QString("tile-%1-%2-%3-%4").arg(int(glyph)).arg(color).arg(UiTheme::Disabled)
        .arg(qRound(currentDevicePixelRatio()*100));
    if (const auto it=cache.constFind(key); it!=cache.cend()) return *it;
    QIcon result;
    for (const auto mode:{QIcon::Normal,QIcon::Disabled}) for (const auto dpr:screenScales()) {
        QPixmap image(qRound(style::iconTileSize*dpr),qRound(style::iconTileSize*dpr));
        image.setDevicePixelRatio(dpr); image.fill(Qt::transparent);
        QPainter painter(&image); painter.setRenderHint(QPainter::Antialiasing); painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(mode==QIcon::Normal?color:QString(UiTheme::Disabled)));
        painter.drawRoundedRect(QRectF(0,0,style::iconTileSize,style::iconTileSize),style::iconTileSize/2,style::iconTileSize/2);
        const auto inset=style::iconTileInset;
        icon(glyph,style::iconTileInk).paint(&painter,QRect(inset,inset,style::iconTileSize-2*inset,style::iconTileSize-2*inset));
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