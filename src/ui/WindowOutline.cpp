#include "WindowOutline.h"
#include "UiTheme.h"
#include <QEvent>
#include <QPainter>
#ifdef Q_OS_WIN
#include "platform/windows/WindowChromeNative.h"
#endif
namespace banapig {
WindowOutline::WindowOutline(QWidget* window):QWidget(window) {
    setObjectName("windowOutline");setAttribute(Qt::WA_TransparentForMouseEvents);setAttribute(Qt::WA_NoSystemBackground);setFocusPolicy(Qt::NoFocus);
    window->installEventFilter(this);setGeometry(window->rect());raise();
    connect(UiTheme::notifier(),&UiTheme::AppearanceNotifier::changed,this,[this]{update();});
}
bool WindowOutline::eventFilter(QObject* source,QEvent* event) {
    if(source==parentWidget()&&(event->type()==QEvent::WinIdChange||event->type()==QEvent::Resize||event->type()==QEvent::Show||event->type()==QEvent::WindowStateChange||event->type()==QEvent::WindowActivate||event->type()==QEvent::WindowDeactivate)) {
        setGeometry(parentWidget()->rect());raise();update();
#ifdef Q_OS_WIN
        if((event->type()==QEvent::Show||event->type()==QEvent::WinIdChange||event->type()==QEvent::WindowStateChange) && parentWidget()->testAttribute(Qt::WA_WState_Created))
            setProperty("nativeRoundedCorners",WindowsWindowChrome::setSmallRoundedCorners(parentWidget()->effectiveWinId(),!parentWidget()->isMaximized()&&!parentWidget()->isFullScreen()));
#endif
    }
    return false;
}
void WindowOutline::paintEvent(QPaintEvent*) {
    if(parentWidget()->isMaximized()||parentWidget()->isFullScreen())return;
    QPainter p(this);p.setRenderHint(QPainter::Antialiasing);
    auto color=QColor(UiTheme::isDark()?design::ShadowrocketStyle::windowEdgeDark:design::ShadowrocketStyle::windowEdgeLight);
    if(!parentWidget()->isActiveWindow())color.setAlpha(190);
    p.setPen(QPen(color,UiTheme::BorderStroke));p.setBrush(Qt::NoBrush);
    const auto inset=UiTheme::BorderStroke/2;p.drawRoundedRect(QRectF(rect()).adjusted(inset,inset,-inset,-inset),design::ShadowrocketStyle::windowCornerRadius,design::ShadowrocketStyle::windowCornerRadius);
}
}
