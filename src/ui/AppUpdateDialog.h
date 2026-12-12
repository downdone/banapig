#pragma once
// CONTRACT owner=ui layer=ui
// invariant: one retained editor owns its update callbacks and displays only available actions
// forbidden: replacing running files or staging updates outside Controller commands
// lifecycle: QPointer guards completion; destruction cancels its pending update operation
// tests: flat_workspace_tests, ui_components, app_update_tests
// spec: docs/design/settings-information-architecture.md
#include "TaskDialog.h"
#include <QJsonObject>
#include <QUrl>
#include <functional>
#include <QStringList>
class QLabel; class QPushButton;class QProgressBar;
namespace banapig {
class AppController;
struct Result;
class AppUpdateDialog final : public TaskDialog {
    Q_OBJECT
public:
    using UrlOpener=std::function<bool(const QUrl&)>;
    explicit AppUpdateDialog(AppController* controller,QWidget* parent=nullptr,UrlOpener opener={});
    ~AppUpdateDialog() override;
private:
    void check();
    void download();
    void openCandidate();
    void showCandidate(const QJsonObject& candidate);
    void syncActionVisibility();
    void setStatus(const char* source,const QStringList& arguments={});
    void showFailure(const char* source,const Result& result);
    void renderStatus();
    const char* statusSource_="Not checked yet";
    QStringList statusArguments_;
    bool detailIsInstructions_=false;
    AppController* controller_;
    UrlOpener openUrl_;
    QJsonObject available_;
    QLabel *status_,*detail_;
    QPushButton *check_,*release_,*cancel_;
    QProgressBar* progress_;
    bool working_=false,candidateReady_=false,cancelRequested_=false;
};
}
