// Authoring-only SVG rasterizer; QtSvg is not a product dependency.
#include <QGuiApplication>
#include <QSvgRenderer>
#include <QImage>
#include <QPainter>
int main(int argc,char** argv) {
    QGuiApplication app(argc,argv);
    if (argc!=5) return 2;
    QSvgRenderer svg(QString::fromLocal8Bit(argv[1]));
    if (!svg.isValid()) return 3;
    QImage image(QSize(QByteArray(argv[3]).toInt(),QByteArray(argv[4]).toInt()),QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent); QPainter painter(&image); svg.render(&painter); painter.end();
    return image.save(QString::fromLocal8Bit(argv[2]))?0:4;
}
