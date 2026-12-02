#pragma once
#include <QRect>
#include <QVector>
#include <QtGlobal>
namespace banapig::test {
struct WindowFrameProbe { bool resizable=false; bool nativeCaption=false; QRect bounds; QVector<int> hits; };
WindowFrameProbe probeWindowFrame(quintptr windowId);
}
