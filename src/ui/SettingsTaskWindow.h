#pragma once
#include <functional>
#include <QString>
class QWidget;class QDialog;
namespace banapig {
// Reuse the integrated guarded shell; editors keep their own command and draft ownership.
void openSettingsEditor(QWidget* owner,const QString& key,const QString& title,std::function<QDialog*()> create);
}
