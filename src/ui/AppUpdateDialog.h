#pragma once
// CONTRACT owner=ui layer=ui
// invariant: one retained editor owns its update callbacks and displays only available actions
// forbidden: replacing running files or staging updates outside Controller commands
// lifecycle: QPointer guards completion; destruction cancels its pending update operation
// tests: flat_workspace_tests, ui_components, app_update_tests
// spec: docs/design/settings-information-architecture.md
#include "TaskDialog.h"
#include <QJsonObject>
class QLabel; class QPushButton;
namespace banapig {
class AppController;
class AppUpdateDialog final : public TaskDialog {
    Q_OBJECT
public:
    explicit AppUpdateDialog(AppController* controller,QWidget* parent=nullptr);
    ~AppUpdateDialog() override;
private:
    void check();
    void download();
    void showCandidate(const QJsonObject& candidate);
    void syncActionVisibility();
    AppController* controller_;
    QJsonObject available_;
    QLabel *status_,*detail_;
    QPushButton *check_,*download_,*open_,*release_,*cancel_;
    bool working_=false;
};
}
