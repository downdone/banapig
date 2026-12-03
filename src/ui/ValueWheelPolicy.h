#pragma once
class QWidget;
class QWheelEvent;
namespace banapig {
// Value changes require an explicit keyboard/click action; scrolling belongs to the viewport.
bool filterValueWheel(QWidget* target, QWheelEvent* event);
}
