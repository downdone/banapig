#pragma once
#include <QWidget>
#include "domain/Types.h"
#include "OperationClaim.h"
class QLabel;class QPushButton;class QPlainTextEdit;class QAction;class QToolButton;
namespace banapig {
class AppController;
class PrivilegeServicePanel final : public QWidget {
    Q_OBJECT
public:
    enum class Scope { Proxy, WireGuard, Shared };
    PrivilegeServicePanel(AppController*,Scope,QWidget* parent=nullptr);
    void inspect();
    void useTaskPresentation();
signals:
    void observed(const Result& result);
private:
    void updateActions();
    void execute(OperationId,bool install=true);
    void renderDetails();
    Result observation_;
    AppController* controller_;Scope scope_;
    QLabel *status_=nullptr,*hint_=nullptr,*authorization_=nullptr;
    QLabel* details_=nullptr;
    QWidget* primaryActions_=nullptr;
    bool taskPresentation_=false;
    QPushButton *install_=nullptr,*repair_=nullptr,*refresh_=nullptr,*cleanup_=nullptr;
    QAction *repairAction_=nullptr,*removeAction_=nullptr,*verifyAction_=nullptr,*detailsAction_=nullptr;
    QToolButton* more_=nullptr;
    OperationClaim claim_;QString observationError_;
    bool running_=false,proxyCapable_=false,wireGuardCapable_=false;
    bool known_=false,installed_=false,loading_=false,waiting_=false;
};
}
