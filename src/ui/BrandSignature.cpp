#include "UiText.h"
#include <QCoreApplication>
#include "BrandSignature.h"
#include "UiTheme.h"
#include "UiIcons.h"
#include "BrandWordmark.h"
#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
QWidget* banapig::makeBrandSignature(QWidget* parent,int iconSize,const QString& wordmarkName) {
    auto* signature=new QWidget(parent);
    auto* layout=new QHBoxLayout(signature);
    layout->setContentsMargins(0,0,0,0); layout->setSpacing(UiTheme::Spacing2);
    auto* mark=new QLabel(signature); mark->setObjectName("brandMark");
    mark->setFixedSize(iconSize,iconSize); UiText::set(mark,"accessibleName",localized("BrandSignature","Banapig banana pig symbol"));
    layout->addWidget(mark);
    auto* wordmark=new QLabel(signature); wordmark->setObjectName(wordmarkName);
    UiText::set(wordmark,"accessibleName",localized("BrandSignature","banapig wordmark"));
    const auto redraw=[mark,wordmark,iconSize] {
        const auto markResource=iconSize<=design::ShadowrocketStyle::brandSymbolCompact
            ? ":/brand/banapig-icon-32.png" : ":/brand/banapig-symbol.png";
        mark->setPixmap(QIcon(markResource).pixmap(iconSize,iconSize));
        wordmark->setFont(UiTheme::brandFont());
        const int width=wordmark->objectName()=="sidebarBrand"?iconSize*5/2:iconSize*3;
        const int height=qRound(width*double(design::ShadowrocketStyle::brandWordmarkHeight)/design::ShadowrocketStyle::brandWordmarkWidth);
        const qreal dpr=UiIcons::currentDevicePixelRatio();
        QPixmap image(qRound(width*dpr),qRound(height*dpr));
        image.setDevicePixelRatio(dpr); image.fill(Qt::transparent);
        QPainter painter(&image); painter.setRenderHint(QPainter::SmoothPixmapTransform);
        const QPixmap source(UiTheme::isDark()?":/brand/banapig-wordmark-white.png":":/brand/banapig-wordmark-dark.png");
        if(!paintBrandWordmark(painter,QRectF(0,0,width,height),QColor(UiTheme::Ink)))painter.drawPixmap(QRect(0,0,width,height),source);
        painter.end();
        wordmark->setPixmap(image);
    };
    redraw();
    QObject::connect(UiTheme::notifier(),&UiTheme::AppearanceNotifier::changed,signature,redraw);
    layout->addWidget(wordmark,1);
    return signature;
}
