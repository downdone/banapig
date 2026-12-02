#pragma once
#include <QtGlobal>

namespace banapig::WindowsWindowChrome {
// The only Win32-facing part of the integrated frameless window.
bool showSystemMenu(quintptr windowId,int x,int y);
bool setRoundedCorners(quintptr windowId,bool enabled);
bool prepareResizableFrame(quintptr windowId);
bool handleFrameEvent(void* message,qintptr* result,bool resizeAllowed);
}
