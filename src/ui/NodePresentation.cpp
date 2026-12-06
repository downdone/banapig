#include "NodePresentation.h"
#include "UiIcons.h"
#include "UiTheme.h"
#include <QPainter>
#include <QRegularExpression>
#include <QImage>
#include <QCache>
#include <QHash>
#include <QCoreApplication>
#include <QFile>

static void initializeFlags() { Q_INIT_RESOURCE(flags); }

namespace banapig {
namespace {
struct Region { const char* code; const char* label; };
const Region regions[] = {
    {"HK",QT_TRANSLATE_NOOP("Regions","Hong Kong")},
    {"TW",QT_TRANSLATE_NOOP("Regions","Taiwan")},
    {"JP",QT_TRANSLATE_NOOP("Regions","Japan")},
    {"SG",QT_TRANSLATE_NOOP("Regions","Singapore")},
    {"US",QT_TRANSLATE_NOOP("Regions","United States")},
    {"GB",QT_TRANSLATE_NOOP("Regions","United Kingdom")},
    {"KR",QT_TRANSLATE_NOOP("Regions","South Korea")},
    {"DE",QT_TRANSLATE_NOOP("Regions","Germany")},
    {"FR",QT_TRANSLATE_NOOP("Regions","France")},
    {"CA",QT_TRANSLATE_NOOP("Regions","Canada")},
    {"AU",QT_TRANSLATE_NOOP("Regions","Australia")},
    {"NZ",QT_TRANSLATE_NOOP("Regions","New Zealand")},
    {"MY",QT_TRANSLATE_NOOP("Regions","Malaysia")},
    {"TH",QT_TRANSLATE_NOOP("Regions","Thailand")},
    {"VN",QT_TRANSLATE_NOOP("Regions","Vietnam")},
    {"ID",QT_TRANSLATE_NOOP("Regions","Indonesia")},
    {"IN",QT_TRANSLATE_NOOP("Regions","India")},
    {"PH",QT_TRANSLATE_NOOP("Regions","Philippines")},
    {"PK",QT_TRANSLATE_NOOP("Regions","Pakistan")},
    {"IL",QT_TRANSLATE_NOOP("Regions","Israel")},
    {"AE",QT_TRANSLATE_NOOP("Regions","United Arab Emirates")},
    {"EG",QT_TRANSLATE_NOOP("Regions","Egypt")},
    {"NG",QT_TRANSLATE_NOOP("Regions","Nigeria")},
    {"TR",QT_TRANSLATE_NOOP("Regions","Türkiye")},
    {"NL",QT_TRANSLATE_NOOP("Regions","Netherlands")},
    {"CH",QT_TRANSLATE_NOOP("Regions","Switzerland")},
    {"SE",QT_TRANSLATE_NOOP("Regions","Sweden")},
    {"RU",QT_TRANSLATE_NOOP("Regions","Russia")},
    {"BR",QT_TRANSLATE_NOOP("Regions","Brazil")},
    {"AR",QT_TRANSLATE_NOOP("Regions","Argentina")},
    {"ZA",QT_TRANSLATE_NOOP("Regions","South Africa")},
    {"MO",QT_TRANSLATE_NOOP("Regions","Macao")},
    {"CN",QT_TRANSLATE_NOOP("Regions","China")},
    {"ES",QT_TRANSLATE_NOOP("Regions","Spain")},
    {"IT",QT_TRANSLATE_NOOP("Regions","Italy")},
    {"HU",QT_TRANSLATE_NOOP("Regions","Hungary")},
    {"CL",QT_TRANSLATE_NOOP("Regions","Chile")},
    {"NO",QT_TRANSLATE_NOOP("Regions","Norway")},
    {"AT",QT_TRANSLATE_NOOP("Regions","Austria")},
    {"PL",QT_TRANSLATE_NOOP("Regions","Poland")},
    {"BE",QT_TRANSLATE_NOOP("Regions","Belgium")},
    {"FI",QT_TRANSLATE_NOOP("Regions","Finland")},
    {"DK",QT_TRANSLATE_NOOP("Regions","Denmark")},
    {"IE",QT_TRANSLATE_NOOP("Regions","Ireland")},
    {"PT",QT_TRANSLATE_NOOP("Regions","Portugal")},
    {"UA",QT_TRANSLATE_NOOP("Regions","Ukraine")},
    {"MA",QT_TRANSLATE_NOOP("Regions","Morocco")},
    {"RO",QT_TRANSLATE_NOOP("Regions","Romania")},
    {"CZ",QT_TRANSLATE_NOOP("Regions","Czechia")},
    {"MX",QT_TRANSLATE_NOOP("Regions","Mexico")},
    {"IS",QT_TRANSLATE_NOOP("Regions","Iceland")},
};
}
namespace {
// Names are transient subscription data; assets have a fixed, finite key space.
thread_local QCache<QString, NodeLocation> locations(1024);
NodeLocation identifyLocation(const QString& name) {
    const auto chars=name.toUcs4();
    for (qsizetype i=0;i+1<chars.size();++i) {
        if (chars[i]<0x1f1e6 || chars[i]>0x1f1ff || chars[i+1]<0x1f1e6 || chars[i+1]>0x1f1ff) continue;
        const QString code=QString(QChar(ushort('A'+chars[i]-0x1f1e6)))+QChar(ushort('A'+chars[i+1]-0x1f1e6));
        for (const auto& r:regions) if (code==QLatin1String(r.code)) return {code,QString::fromUtf8(r.label)};
    }
    struct Prepared { NodeLocation region; QRegularExpression hint; };
    static const QList<Prepared> prepared=[] {
        QList<Prepared> result;
        initializeFlags();QFile data(":/flags/region-aliases.tsv");
        if(!data.open(QIODevice::ReadOnly))return result;
        QHash<QString,QString> aliases;
        for(const auto& line:QString::fromUtf8(data.readAll()).split('\n',Qt::SkipEmptyParts))aliases.insert(line.section('\t',0,0),line.section('\t',1));
        for (const auto& r:regions) {
            QStringList patterns;
            for (const auto& alias:aliases.value(QLatin1String(r.code)).split('|')) {
                const bool latin=!alias.isEmpty() && alias.front().unicode()<128;
                patterns.append(latin?QString("(?<![\\p{L}\\p{N}])(?:%1)(?![\\p{L}\\p{N}])").arg(alias):alias);
            }
            patterns.append(QString("(?-i:(?<![\\p{L}\\p{N}])%1(?![\\p{L}\\p{N}]))").arg(QString::fromLatin1(r.code)));
            result.append({{QString::fromLatin1(r.code),QString::fromUtf8(r.label)},QRegularExpression(patterns.join('|'),QRegularExpression::CaseInsensitiveOption)});
        }
        return result;
    }();
    for (const auto& r:prepared) if (r.hint.match(name).hasMatch()) return r.region;
    return {};
}
}
NodeLocation NodePresentation::location(const QString& name) {
    const auto localized=[](NodeLocation value){
        if(!value.label.isEmpty())value.label=QCoreApplication::translate("Regions",value.label.toUtf8().constData());
        return value;
    };
    if(const auto* cached=locations.object(name))return localized(*cached);
    const auto result=identifyLocation(name);
    // Cache invariant identity/source only; translated labels must never enter this cache.
    if(name.size()<=512)locations.insert(name,new NodeLocation(result));
    return localized(result);
}
void NodePresentation::clearTransientCache() { locations.clear(); }
QString NodePresentation::iconKey(const QString& name, bool group) {
    const auto region=location(name);
    return !region.code.isEmpty()?region.code:group?QString("group"):name=="DIRECT"?QString("direct"):name=="REJECT" || name=="REJECT-DROP"?QString("reject"):QString("unknown");
}
QIcon NodePresentation::icon(const QString& name, bool group) {
    const auto region=location(name);
    const auto key=!region.code.isEmpty()?region.code:group?QString("group"):name=="DIRECT"?QString("direct"):name=="REJECT"||name=="REJECT-DROP"?QString("reject"):QString("unknown");
    if (region.code.isEmpty()) {
        static QCache<QString,QIcon> glyphs(16); const auto identity=key+QString(UiTheme::Secondary);
        if (const auto* cached=glyphs.object(identity)) return *cached;
        const auto icon=UiIcons::icon(group?UiIcons::Glyph::Layers:key=="reject"?UiIcons::Glyph::Close:key=="direct"?UiIcons::Glyph::Route:UiIcons::Glyph::Globe,UiTheme::Secondary); glyphs.insert(identity,new QIcon(icon)); return icon;
    }
    static QHash<QString,QIcon> assets;
    const auto assetKey=key+QChar::Null+QString(UiTheme::Secondary)+QChar::Null+QString(UiTheme::Control);
    if (const auto cached=assets.constFind(assetKey); cached!=assets.cend()) return cached.value();
    if (!region.code.isEmpty()) {
        static const bool initialized=[] { initializeFlags(); return true; }(); Q_UNUSED(initialized);
        QImage flag(":/flags/"+region.code+".png");
        if (!flag.isNull()) {
            QRect bounds;
            for (int y=0;y<flag.height();++y) for (int x=0;x<flag.width();++x) if (qAlpha(flag.pixel(x,y))>0) bounds=bounds.united(QRect(x,y,1,1));
            const QIcon icon(QPixmap::fromImage(flag.copy(bounds)));
            assets.insert(assetKey,icon);
            return icon;
        }
    }
    QPixmap pixmap(96,72); pixmap.fill(Qt::transparent); QPainter p(&pixmap); p.scale(4,4); p.setRenderHint(QPainter::Antialiasing);
    const QColor ink(UiTheme::Secondary);
    p.setPen(Qt::NoPen); p.setBrush(QColor(UiTheme::Control)); p.drawRoundedRect(QRectF(0,0,24,18),UiTheme::SmallRadius,UiTheme::SmallRadius); p.setPen(QPen(ink,UiTheme::IconStroke,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
    if (!region.code.isEmpty()) { p.setFont(UiTheme::badgeFont()); p.drawText(QRectF(0,0,24,18),Qt::AlignCenter,region.code); }
    else UiIcons::paint(p,group?UiIcons::Glyph::Layers:key=="direct"?UiIcons::Glyph::ArrowRight:key=="reject"?UiIcons::Glyph::Close:UiIcons::Glyph::Globe,QRectF(3,0,18,18),ink);
    p.end(); const QIcon icon(pixmap); assets.insert(assetKey,icon); return icon;
}
}
