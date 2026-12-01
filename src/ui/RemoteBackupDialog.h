#pragma once
#include "domain/Types.h"
namespace banapig { class AppController; }
#include "TaskDialog.h"
#include "OperationClaim.h"
class QLineEdit; class QComboBox; class QSpinBox; class QCheckBox; class QPushButton; class QLabel; class QTableWidget;
namespace banapig {
class RemoteBackupDialog final:public TaskDialog {
    Q_OBJECT
public:
    RemoteBackupDialog(AppController* controller,QWidget* parent=nullptr);
private:
    QJsonObject draft() const; void updateActions(); void loadSaved();
    AppController* controller_; QJsonObject saved_,displayed_; bool saving_=false,listing_=false; OperationClaim claim_;
    QLineEdit *url_,*user_,*password_,*backupPassword_,*confirm_;
    QComboBox* route_; QSpinBox* hours_; QCheckBox *enabled_,*private_;
    QPushButton *save_,*clear_,*upload_,*list_,*download_,*cancel_; QLabel *hint_,*last_,*empty_;
    QTableWidget* files_;
};
}
