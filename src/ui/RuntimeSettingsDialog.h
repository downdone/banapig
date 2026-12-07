#pragma once
// CONTRACT owner=ui layer=ui
// invariant: one confirmed draft owns one settings command and its completion
// forbidden: submitting stale settings or accepting an unrelated command receipt
// lifecycle: parent-owned modal editor; failure retains input; pending close is guarded
// tests: appearance_prefs_tests, settings_value_tests, ui_components
// spec: docs/adr/0086-settings-immediate-or-confirmed.md
#include "TaskDialog.h"
#include "OperationClaim.h"
#include "domain/Types.h"
class QVBoxLayout;class QLabel;class QDialogButtonBox;
namespace banapig {
class AppController;
class RuntimeSettingsDialog final:public TaskDialog {
public:
    RuntimeSettingsDialog(AppController*,QWidget* parent=nullptr);
    void submit();
    bool ownsReceipt() const { return saving_ && claim_.active(); }
private:
    void bind(std::function<Settings()> draft);
    void refresh();
    AppController* controller_;Settings initial_;std::function<Settings()> draft_;
    QWidget* fieldsBody_;QVBoxLayout* fields_;QLabel* error_;QDialogButtonBox* actions_;
    OperationClaim claim_;bool saving_=false;
    LocalizedText failureReason_;
};
}
