#pragma once
#include "SettingsGroup.h"
namespace banapig {
class AppController;
class SettingsBackupSection final:public SettingsGroup {
    Q_OBJECT
public:
    explicit SettingsBackupSection(AppController*,QWidget* parent=nullptr);
signals:
    void taskRequested(const QString& task);
};
}
