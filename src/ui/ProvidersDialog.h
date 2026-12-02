#pragma once
#include "TaskDialog.h"
class QComboBox;
namespace banapig {
class AppController;
class ProvidersDialog final : public TaskDialog {
public:
    ProvidersDialog(AppController* controller,const QString& profileId,const QString& kind={},QWidget* parent=nullptr);
    void setScope(const QString& kind);
private:
    QComboBox* scope_;
    AppController* controller_;
};
}
