#pragma once
namespace banapig { class AppController; }
#include "TaskDialog.h"
#include "OperationClaim.h"
class QPushButton; class QLabel; class QTableWidget;
namespace banapig {
class LocalBackupDialog final : public TaskDialog {
    Q_OBJECT
public:
    explicit LocalBackupDialog(AppController* controller,QWidget* parent=nullptr);
private:
    void updateActions();
    void refresh();
    void renderRows();
    AppController* controller_;
    bool working_=false,listing_=false,showingLoading_=false;
    OperationClaim claim_;
    QPushButton *run_,*refresh_,*restore_;
    QLabel* hint_;
    QLabel* empty_;
    QTableWidget* files_;
};
}
