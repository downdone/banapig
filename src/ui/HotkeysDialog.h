#pragma once
#include "domain/Types.h"
namespace banapig { class AppController; }
#include "TaskDialog.h"
namespace banapig {
class HotkeysDialog final : public TaskDialog {
    Q_OBJECT
public:
    explicit HotkeysDialog(AppController* controller,QWidget* parent=nullptr,bool inlineMode=false);
};
}
