#pragma once
#include "TaskDialog.h"
#include "domain/Types.h"
#include <functional>
#include <optional>
class QLabel;class QListWidget;class QPushButton;
namespace banapig {
class ProxyRemovalDialog final:public TaskDialog {
public:
    ProxyRemovalDialog(QString name,bool ownDialer,std::function<bool()> current,std::function<bool()> available,std::function<void()> stage,QWidget* parent=nullptr);
    // The caller delivers its guarded async result; language refresh never starts another query.
    void setImpact(Result result);
    void updateAvailability();
private:
    void render();
    QString name_;bool ownDialer_,stale_=false;
    std::function<bool()> current_,available_;
    std::optional<Result> impact_;
    QLabel *summary_,*boundary_;QListWidget* references_;QPushButton* stage_;
};
}
