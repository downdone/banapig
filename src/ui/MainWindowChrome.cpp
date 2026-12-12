#include "MainWindow.h"
#include <QTabBar>
#include "UiTheme.h"
#include "app/AppController.h"
#include "design/ShadowrocketStyle.h"
#include <QEvent>
#include <QContextMenuEvent>
#include <QLabel>
#include <QListView>
#include <QMouseEvent>
#include <QPointer>
#include <QStackedWidget>
#include <QToolButton>
#include <QWindow>
#ifdef Q_OS_WIN
#include "platform/windows/WindowChromeNative.h"
#endif

namespace banapig {
bool MainWindow::event(QEvent* event) {
#ifdef Q_OS_WIN
    // DeferredDelete can destroy this inside the base handler; unrelated events return directly.
    const bool frameEvent=event->type()==QEvent::Show || event->type()==QEvent::WinIdChange;
    if (!frameEvent) return QMainWindow::event(event);
    const QPointer<MainWindow> alive(this);
    const bool handled=QMainWindow::event(event);
    if(alive && integratedChrome_ && testAttribute(Qt::WA_WState_Created))
        setProperty("nativeResizeReady",WindowsWindowChrome::prepareResizableFrame(effectiveWinId()));
    return handled;
#else
    return QMainWindow::event(event);
#endif
}
void MainWindow::applyWindowChrome() {
#ifdef Q_OS_WIN
    const bool desired=true;
#else
    const bool desired=false;
#endif
    integratedChrome_=desired;
    const int slotWidth=desired?chromeControls_->sizeHint().width()+UiTheme::Spacing4+UiTheme::MinimumTarget:design::ShadowrocketStyle::geometry.topbarActionSlotWidth;
    chromeTrailing_->setFixedWidth(slotWidth);
    chromeControls_->setVisible(desired);
    if (bool(windowFlags() & Qt::FramelessWindowHint)==desired) return;
    const auto oldGeometry=geometry(); const bool maximized=isMaximized(); const bool visible=isVisible();
    setWindowFlag(Qt::FramelessWindowHint,desired);
    if (visible) { maximized?showMaximized():showNormal(); if (!maximized) setGeometry(oldGeometry); }
}

bool MainWindow::eventFilter(QObject* watched,QEvent* event) {
    if (workspaceCategories_&&watched==workspaceCategories_&&event->type()==QEvent::Wheel) {
        event->ignore();
        return true;
    }
    if (profiles_ && watched==profiles_ && event->type()==QEvent::KeyPress) {
        profiles_->setProperty("keyboardFocus",true); profiles_->viewport()->update();
    }
    if (profiles_ && watched==profiles_->viewport() && event->type()==QEvent::MouseButtonPress) {
        profiles_->setProperty("keyboardFocus",false); profiles_->viewport()->update();
    }
    if (profiles_ && watched==profiles_->viewport() && event->type()==QEvent::Resize) updateProfileGrid();
    if (integratedChrome_ && (watched==chromeDragArea_ || watched==topbarTitle_ || watched->property("windowDragRegion").toBool())) {
#ifdef Q_OS_WIN
        if (event->type()==QEvent::ContextMenu) {
            const auto position=static_cast<QContextMenuEvent*>(event)->globalPos();
            return WindowsWindowChrome::showSystemMenu(winId(),position.x(),position.y());
        }
#endif
        if (event->type()==QEvent::MouseButtonDblClick) {
            auto* mouse=static_cast<QMouseEvent*>(event);
            if (mouse->button()==Qt::LeftButton) { isMaximized()?showNormal():showMaximized(); return true; }
        }
        if (event->type()==QEvent::MouseButtonPress) {
            auto* mouse=static_cast<QMouseEvent*>(event);
            if (mouse->button()==Qt::LeftButton && windowHandle()) { windowHandle()->startSystemMove(); return true; }
        }
    }
    return QMainWindow::eventFilter(watched,event);
}

bool MainWindow::nativeEvent(const QByteArray& eventType,void* message,qintptr* result) {
#ifdef Q_OS_WIN
    if (integratedChrome_ && WindowsWindowChrome::handleFrameEvent(message,result,!isMaximized()&&!isFullScreen())) return true;
#endif
    return QMainWindow::nativeEvent(eventType,message,result);
}
}
