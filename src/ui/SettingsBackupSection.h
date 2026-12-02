#pragma once
#include "TaskSection.h"
namespace banapig {
class AppController;
class SettingsBackupSection final:public TaskSection {
    Q_OBJECT
public:
    explicit SettingsBackupSection(AppController*,QWidget* parent=nullptr);
signals:
    void taskRequested(const QString& task);
};
}
