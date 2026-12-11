#pragma once
#include "domain/LocalizedText.h"
#include <QMessageBox>
class QWidget;
namespace banapig::UiDialogs {
// Yes is affirmative and No is the default refusal; Escape keeps the standard reject role.
bool confirm(QWidget* parent,const LocalizedText& title,const LocalizedText& text,
             const QString& objectName={},QMessageBox::StandardButton defaultButton=QMessageBox::No);
}
