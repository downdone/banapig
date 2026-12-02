// CONTRACT owner=platform layer=platform
// invariant: own-window appearance and resize style are applied and observed without changing geometry
// forbidden: window regions, per-pixel alpha or global desktop modifications
// lifecycle: native window show/recreation/state changes; unsupported attributes return false
// tests: appearance_tests, window_resize_tests
// spec: docs/design/banapig-vi.md
#include "WindowChromeNative.h"
#include <windows.h>
#include <windowsx.h>
#include <dwmapi.h>

namespace banapig::WindowsWindowChrome {
bool prepareResizableFrame(quintptr windowId) {
    const auto window=reinterpret_cast<HWND>(windowId);
    if(!IsWindow(window))return false;
    const auto style=GetWindowLongPtrW(window,GWL_STYLE);
    if(!(style&WS_THICKFRAME)) {
        SetWindowLongPtrW(window,GWL_STYLE,style|WS_THICKFRAME);
        if(!SetWindowPos(window,nullptr,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE|SWP_FRAMECHANGED))return false;
    }
    return (GetWindowLongPtrW(window,GWL_STYLE)&WS_THICKFRAME)!=0;
}
bool setRoundedCorners(quintptr windowId,bool enabled) {
    const auto window=reinterpret_cast<HWND>(windowId);
    if(!IsWindow(window))return false;
    // DWMWA_WINDOW_CORNER_PREFERENCE / DWMWCP_ROUND, Windows 11 SDK values.
    const DWORD preference=enabled?2:1;DWORD observed=0;
    return SUCCEEDED(DwmSetWindowAttribute(window,33,&preference,sizeof(preference))) &&
        SUCCEEDED(DwmGetWindowAttribute(window,33,&observed,sizeof(observed))) && observed==preference;
}
bool showSystemMenu(quintptr windowId,int x,int y) {
    const auto window=reinterpret_cast<HWND>(windowId);
    if (!IsWindow(window)) return false;
    const auto menu=GetSystemMenu(window,FALSE); if (!menu) return false;
    const bool maximized=IsZoomed(window), minimized=IsIconic(window);
    const auto enable=[menu](UINT item,bool enabled) { EnableMenuItem(menu,item,MF_BYCOMMAND|(enabled?MF_ENABLED:MF_GRAYED)); };
    enable(SC_RESTORE,maximized||minimized); enable(SC_MOVE,!maximized&&!minimized); enable(SC_SIZE,!maximized&&!minimized);
    enable(SC_MAXIMIZE,!maximized); enable(SC_MINIMIZE,!minimized);
    const auto command=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_RIGHTBUTTON,x,y,0,window,nullptr);
    if (command) PostMessageW(window,WM_SYSCOMMAND,command,0);
    return true;
}
bool handleFrameEvent(void* message,qintptr* result,bool resizeAllowed) {
    auto* native=static_cast<MSG*>(message);
    // Keep the system resize capability without reintroducing a native title/frame.
    if(native->message==WM_NCCALCSIZE && native->wParam) { *result=0;return true; }
    if (native->message!=WM_NCHITTEST || !resizeAllowed || IsZoomed(native->hwnd)) return false;
    RECT bounds{}; if (!GetWindowRect(native->hwnd,&bounds)) return false;
    const int border=MulDiv(7,int(GetDpiForWindow(native->hwnd)),96);
    const int x=GET_X_LPARAM(native->lParam),y=GET_Y_LPARAM(native->lParam);
    const bool left=x>=bounds.left && x<bounds.left+border;
    const bool right=x<=bounds.right && x>bounds.right-border;
    const bool top=y>=bounds.top && y<bounds.top+border;
    const bool bottom=y<=bounds.bottom && y>bounds.bottom-border;
    if (top&&left) *result=HTTOPLEFT;
    else if (top&&right) *result=HTTOPRIGHT;
    else if (bottom&&left) *result=HTBOTTOMLEFT;
    else if (bottom&&right) *result=HTBOTTOMRIGHT;
    else if (left) *result=HTLEFT;
    else if (right) *result=HTRIGHT;
    else if (top) *result=HTTOP;
    else if (bottom) *result=HTBOTTOM;
    else return false;
    return true;
}
}
