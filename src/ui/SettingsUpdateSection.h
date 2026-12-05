#pragma once
#include "SettingsGroup.h"
namespace banapig {
class AppController;
class SettingsUpdateSection final : public SettingsGroup {
public:
    explicit SettingsUpdateSection(AppController*,QWidget* parent=nullptr);
};
}
