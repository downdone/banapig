#pragma once
#include "domain/LocalizedText.h"
#include <QObject>
class QLabel;
class QWidget;

namespace banapig::UiText {
// Explicit presentation properties only; editable contents remain owned by their editor.
bool set(QObject* target,const char* property,LocalizedText value);
QLabel* label(LocalizedText value,QWidget* parent=nullptr);
}
