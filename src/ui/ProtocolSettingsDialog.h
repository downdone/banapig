#pragma once
#include "domain/Types.h"
namespace banapig { class AppController; }
#include "TaskDialog.h"
#include "OperationClaim.h"
class QLabel; class QPushButton;
namespace banapig {
class ProtocolSettingsDialog final:public TaskDialog {
    Q_OBJECT
public:
    ProtocolSettingsDialog(AppController* controller,QWidget* parent=nullptr,bool inlineMode=false);
private:
    void refresh(const QString& feedback={});
    AppController* controller_; QLabel* status_; QPushButton *enable_,*disable_; OperationClaim claim_; bool saving_=false,reading_=false;
};
}
