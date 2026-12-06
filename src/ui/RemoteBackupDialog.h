#pragma once
namespace banapig { class AppController; }
#include "TaskDialog.h"
class QPushButton; class QLabel; class QTableWidget;
namespace banapig {
class RemoteBackupDialog final:public TaskDialog {
    Q_OBJECT
public:
    RemoteBackupDialog(AppController* controller,QWidget* parent=nullptr);
private:
    void renderRows();
    void updateActions();
    AppController* controller_;bool listing_=false;
    QPushButton *upload_,*list_,*download_,*cancel_;QLabel *hint_,*empty_;
    QTableWidget* files_;
};
}
