// CONTRACT owner=ui layer=ui
// invariant: UI-thread-only cache contains at most two fixed-resolution color planes
// forbidden: desktop capture, native backdrop mutation, timers, foreground blur
// lifecycle: two theme slots replaced on palette change; no widget or OS handle retained
// tests: appearance_tests, ui_components
// spec: docs/design/banapig-ui-ux-program.md
#include "FrostedMaterial.h"
#include "UiTheme.h"
#include <QPainter>
#include <QPainterPath>
#include <QRadialGradient>
#include <array>
namespace banapig::FrostedMaterial {
namespace {
struct Plane {QString key;QImage image;};std::array<Plane,2> planes;
const QImage& image(){
    namespace s=design::ShadowrocketStyle;
    auto& slot=planes[UiTheme::isDark()?1:0];
    const auto colors=UiTheme::isDark()?s::navigationDark:s::navigationLight;
    const auto key=QString(UiTheme::Sidebar)+colors.cool+colors.warm+colors.blush;
    if(slot.key==key&&!slot.image.isNull())return slot.image;
    const QSize size(s::materialWidth,s::materialHeight);
    QImage field(size,QImage::Format_ARGB32_Premultiplied);field.fill(QColor(colors.cool));
    {QPainter p(&field);const std::array<const char*,3> tones{colors.cool,colors.blush,colors.warm};
        for(int i=0;i<3;++i){QRadialGradient g(QPointF(size.width()*(i==1?.9:.25),size.height()*(.15+i*.4)),size.width());
            QColor color(tones[i]);g.setColorAt(0,color);color.setAlpha(0);g.setColorAt(1,color);p.fillRect(field.rect(),g);}}
    // Downsample/upscale softens the bounded background only; resize never allocates a window-sized blur.
    slot.image=field.scaled(size/8,Qt::IgnoreAspectRatio,Qt::SmoothTransformation).scaled(size,Qt::IgnoreAspectRatio,Qt::SmoothTransformation);
    {QPainter p(&slot.image);QColor tint(UiTheme::Sidebar);tint.setAlphaF(UiTheme::isDark()?s::materialDarkOpacity:s::materialLightOpacity);p.fillRect(slot.image.rect(),tint);}
    slot.key=key;return slot.image;
}
}
void paint(QPainter& p,const QRectF& bounds,int radius,bool sidebar){
    p.save();QPainterPath clip;clip.addRoundedRect(bounds,radius,radius);p.setClipPath(clip,Qt::IntersectClip);
    if(UiTheme::highContrast())p.fillRect(bounds,QColor(sidebar?UiTheme::Sidebar:UiTheme::Surface));
    else {p.setRenderHint(QPainter::SmoothPixmapTransform);p.drawImage(bounds,image());if(!sidebar){QColor tint(UiTheme::Surface);tint.setAlphaF(design::ShadowrocketStyle::materialMenuOpacity);p.fillRect(bounds,tint);}}
    p.restore();
}
int cachedBytes(){int bytes=0;for(const auto& slot:planes)bytes+=int(slot.image.sizeInBytes());return bytes;}
void Surface::paintEvent(QPaintEvent*) {
    QPainter p(this);
    paint(p,rect(),0,true);
    p.setPen(QColor(UiTheme::Border));
    p.drawLine(width()-1,0,width()-1,height());
}
}
