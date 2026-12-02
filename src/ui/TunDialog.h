#pragma once
#include "domain/Types.h"
namespace banapig { class AppController; class PrivilegeServicePanel; }
#include "TaskDialog.h"
#include "OperationClaim.h"
class QLabel; class QPushButton; class QComboBox; class QCheckBox; class QPlainTextEdit; class QSpinBox;
namespace banapig {
class TunDialog final : public TaskDialog {
    Q_OBJECT
public:
    explicit TunDialog(AppController* controller,QWidget* parent=nullptr,bool inlineMode=false,PrivilegeServicePanel* sharedService=nullptr);
    void reject() override;
private:
    void reloadDraft();
    void inspect();
    void updateActions();
    Settings draft() const;
    void showInterfaces();
    AppController* controller_;
    QLabel *hint_,*validation_;
    PrivilegeServicePanel* servicePanel_;
    QPlainTextEdit *routes_;
    QSpinBox* mtu_;
    QComboBox* stack_;
    QCheckBox *enabled_,*strict_,*dnsHijack_;
    QPushButton *apply_,*cleanup_,*reset_=nullptr;
    Settings initial_;
    OperationClaim claim_;
    QJsonObject service_;
    bool inlineMode_=false;
    bool installed_=false,known_=false,waiting_=false,applyingOptions_=false,cleaning_=false;
};
}
