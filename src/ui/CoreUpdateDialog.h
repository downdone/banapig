// CONTRACT owner=ui layer=ui
// invariant: preview tokens bind explicit candidates; only the claimed core-update receipt settles apply or cleanup
// forbidden: consuming unrelated receipts, changing active files directly, or bypassing preflight
// lifecycle: parent guards callbacks; pending apply and cleanup block dismissal; destruction cancels its preview
// tests: core_update_tests, core_history_tests, core_update_ui, flat_workspace_tests
// spec: docs/design/settings-information-architecture.md
#pragma once
#include "domain/Types.h"
namespace banapig { class AppController; class TaskSection; }
#include "TaskDialog.h"
#include "OperationClaim.h"
class QAction;class QLineEdit; class QPushButton; class QLabel; class QTableWidget;
namespace banapig {
class CoreUpdateDialog final:public TaskDialog {
    Q_OBJECT
public:
    CoreUpdateDialog(AppController* controller,QWidget* parent=nullptr);
    ~CoreUpdateDialog() override;
    bool ownsReceipt() const { return claim_.active(); }
private:
    void inspect(); void updateActions(); void presentPreview(Result result); void rebuildHistory();void renderHistory();
    OperationClaim claim_;
    TaskSection* technical_;QLabel* emptyHistory_;
    AppController* controller_; QString token_; bool previewing_=false,saving_=false,cleaning_=false,officialChecked_=false;
    QLineEdit* path_; QPushButton *browse_,*preview_,*apply_,*rollback_,*cancel_,*checkOfficial_,*downloadOfficial_,*useHistory_; QAction* clean_;QLabel* details_; QLabel* hint_; QTableWidget* history_;
};
}
