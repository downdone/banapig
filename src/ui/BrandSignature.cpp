#include "BrandSignature.h"
#include "UiTheme.h"
#include "UiIcons.h"
#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
QWidget* banapig::makeBrandSignature(QWidget* parent,int iconSize,const QString& wordmarkName) {
    auto* signature=new QWidget(parent);
    auto* layout=new QHBoxLayout(signature);
    layout->setContentsMargins(0,0,0,0); layout->setSpacing(UiTheme::Spacing2);
    auto* mark=new QLabel(signature); mark->setObjectName("brandMark");
    mark->setFixedSize(iconSize,iconSize); mark->setAccessibleName(QStringLiteral("Banapig 香蕉猪标志"));
    layout->addWidget(mark);
    auto* wordmark=new QLabel(signature); wordmark->setObjectName(wordmarkName);
    wordmark->setAccessibleName(QStringLiteral("banapig · 蕉小猪"));
    const auto redraw=[mark,wordmark,iconSize] {
        mark->setPixmap(QIcon(":/brand/banapig-symbol.png").pixmap(iconSize,iconSize));
        wordmark->setFont(UiTheme::brandFont());
        const int width=qRound(iconSize*3.0*UiTheme::textScale()/100.0);
        const int height=qRound(width*92.0/350.0);
        const qreal dpr=UiIcons::currentDevicePixelRatio();
        QPixmap image(qRound(width*dpr),qRound(height*dpr));
        image.setDevicePixelRatio(dpr); image.fill(Qt::transparent);
        QPainter painter(&image); painter.setRenderHint(QPainter::SmoothPixmapTransform);
        const QPixmap source(UiTheme::isDark()?":/brand/banapig-wordmark-white.png":":/brand/banapig-wordmark-dark.png");
        painter.drawPixmap(QRect(0,0,width,height),source); painter.end();
        wordmark->setPixmap(image);
    };
    redraw();
    QObject::connect(UiTheme::notifier(),&UiTheme::AppearanceNotifier::changed,signature,redraw);
    layout->addWidget(wordmark,1);
    return signature;
}
