#pragma once
#include "TaskDialog.h"
#include "FeedbackSync.h"
class QPushButton;
namespace banapig {
// Read-only issue rendering; the host owns recovery commands and navigation.
class AlarmDialog final : public TaskDialog {
public:
    AlarmDialog(const AlarmPresentation& issue, bool readOnly, QWidget* parent);
    QPushButton* recoveryButton() const { return recovery_; }
    QPushButton* directoryButton() const { return directory_; }
private:
    QPushButton* recovery_=nullptr;
    QPushButton* directory_=nullptr;
};
}
