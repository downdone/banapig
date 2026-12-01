#pragma once
#include "domain/Types.h"
#include "domain/WebsiteTargets.h"
namespace banapig { class AppController; }
#include "TaskDialog.h"
#include "OperationClaim.h"

class QTableWidget; class QLabel;
namespace banapig {
class WebsiteTargetsDialog final : public TaskDialog {
    Q_OBJECT
public:
    explicit WebsiteTargetsDialog(AppController* controller, QWidget* parent = nullptr);
private:
    void load(const QList<WebsiteTarget>& targets);
    QJsonArray definitions() const;
    void moveRow(int delta);
    AppController* controller_;
    QTableWidget* table_;
    QLabel* hint_;
    bool saving_ = false;
    OperationClaim claim_;
    QList<QWidget*> mutations_;
};
}
