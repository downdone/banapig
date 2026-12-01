#pragma once
#include <QtGlobal>

namespace banapig::WindowsWindowChrome {
// The only Win32-facing part of the integrated frameless window.
bool showSystemMenu(quintptr windowId,int x,int y);
bool setSmallRoundedCorners(quintptr windowId,bool enabled);
bool resizeHitTest(void* message,qintptr* result);
}
