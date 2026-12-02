#include "ThemedIcon.h"
#include "UiTheme.h"
#include <QIconEngine>
#include <QPainter>
namespace banapig {
namespace {
class ThemedIconEngine final : public QIconEngine {
public:
    explicit ThemedIconEngine(UiIcons::Glyph glyph):glyph_(glyph) {}
    QIconEngine* clone() const override { return new ThemedIconEngine(glyph_); }
    bool isNull() override { return false; }
    void paint(QPainter* painter,const QRect& rect,QIcon::Mode mode,QIcon::State state) override {
        const int extent=qMin(qMin(rect.width(),rect.height()),design::ShadowrocketStyle::icons.body);
        QRect optical(QPoint(),QSize(extent,extent));optical.moveCenter(rect.center());
        UiIcons::icon(glyph_).paint(painter,optical,Qt::AlignCenter,mode,state);
    }
    QPixmap pixmap(const QSize& size,QIcon::Mode mode,QIcon::State state) override {
        return scaledPixmap(size,mode,state,1);
    }
    QPixmap scaledPixmap(const QSize& size,QIcon::Mode mode,QIcon::State state,qreal scale) override {
        QPixmap result(size*scale);result.setDevicePixelRatio(scale);result.fill(Qt::transparent);
        QPainter painter(&result);paint(&painter,QRect(QPoint(),size),mode,state);return result;
    }
private:
    UiIcons::Glyph glyph_;
};
}
QIcon themedIcon(UiIcons::Glyph glyph) { return QIcon(new ThemedIconEngine(glyph)); }
}
