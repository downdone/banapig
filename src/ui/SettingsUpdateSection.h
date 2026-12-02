#pragma once
#include "TaskSection.h"
namespace banapig {
class AppController;
class SettingsUpdateSection final : public TaskSection {
public:
    explicit SettingsUpdateSection(AppController*,QWidget* parent=nullptr);
};
}
