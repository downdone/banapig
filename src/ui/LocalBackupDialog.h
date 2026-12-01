#pragma once
#include "domain/Types.h"
namespace banapig { class AppController; }
#include "TaskDialog.h"
#include "OperationClaim.h"
class QCheckBox; class QSpinBox; class QLineEdit; class QPushButton; class QLabel; class QTableWidget;
namespace banapig {
class LocalBackupDialog final : public TaskDialog {
    Q_OBJECT
public:
    explicit LocalBackupDialog(AppController* controller,QWidget* parent=nullptr);
private:
    QJsonObject draft() const;
    void updateActions();
    void refresh();
    AppController* controller_;
    QJsonObject saved_,displayed_;
    bool saving_=false,working_=false,listing_=false;
    OperationClaim claim_;
    QCheckBox *enabled_,*before_;
    QSpinBox *hours_,*retain_;
    QLineEdit *password_,*confirm_;
    QPushButton *save_,*clear_,*run_,*refresh_,*restore_;
    QLabel* hint_;
    QLabel* empty_;
    QTableWidget* files_;
};
}
