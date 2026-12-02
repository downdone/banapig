#pragma once
// CONTRACT owner=ui layer=ui
// invariant: saved_ is the displayed comparison baseline; a local draft survives external updates
// forbidden: substituting an intent for saved state or completing an unclaimed operation
// lifecycle: UI-thread state only; Controller owns asynchronous persistence and OS changes
// tests: proxy_bypass_tests, flat_workspace_tests
// spec: docs/design/settings-information-architecture.md
#include "domain/Types.h"
namespace banapig { class AppController; }
#include "TaskDialog.h"
#include "OperationClaim.h"
class QPlainTextEdit; class QPushButton; class QLabel;
namespace banapig {
class ProxyBypassDialog final:public TaskDialog {
    Q_OBJECT
public:
    ProxyBypassDialog(AppController* controller,QWidget* parent=nullptr,bool inlineMode=false);
private:
    void updateActions();
    void observedSettingsChanged();
    AppController* controller_; QString saved_; bool saving_=false;
    OperationClaim claim_;
    QPlainTextEdit* editor_; QPushButton *save_,*defaults_; QLabel* hint_;
};
}
