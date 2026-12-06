#pragma once
#include "domain/LocalizedText.h"
#include <QObject>
class QLabel;
class QWidget;
class QAction;
class QMenu;

namespace banapig::UiText {
// Explicit presentation properties only; editable contents remain owned by their editor.
bool set(QObject* target,const char* property,LocalizedText value);
QLabel* label(LocalizedText value,QWidget* parent=nullptr);
QAction* action(QMenu* menu,LocalizedText value);
}
