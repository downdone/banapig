#pragma once
#include "domain/Types.h"
namespace banapig { class AppController; }
#include "TaskDialog.h"
#include "OperationClaim.h"
#include <optional>
class QTableWidget; class QLabel; class QPushButton; class QComboBox;
namespace banapig {
class GeoDataDialog final : public TaskDialog {
    Q_OBJECT
public:
    explicit GeoDataDialog(AppController* controller,QWidget* parent=nullptr);
private:
    void reload();
    void renderInspection();
    void updateActions();
    AppController* controller_;
    QTableWidget* table_;
    QLabel* hint_;
    QPushButton *refresh_,*update_,*import_;
    QComboBox* file_;
    OperationClaim claim_;
    bool loading_=false,writing_=false;
    std::optional<Result> inspection_;
};
}
