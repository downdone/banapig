#pragma once
// CONTRACT owner=ui layer=ui
// invariant: this is the sole editor for one backup plan; only its configuration receipt settles saving
// forbidden: backup transport or storage in UI, exposing credentials in summaries, replacing dirty observed drafts
// lifecycle: parent owns callbacks and secrets; explicit discard reloads current values; pending work blocks dismissal
// tests: backup_tests, remote_backup_tests, flat_workspace_tests
// spec: docs/design/settings-information-architecture.md
#include "TaskDialog.h"
#include "OperationClaim.h"
#include "domain/BackupPlanValue.h"
#include <QMap>
class QLineEdit;class QSpinBox;class QCheckBox;class QComboBox;class QPushButton;class QLabel;class QDialogButtonBox;
namespace banapig {
class AppController;class SettingsDisclosure;
class BackupPlanEditor final:public TaskDialog {
    Q_OBJECT
public:
    using Kind=BackupPlanValue::Kind;
    BackupPlanEditor(AppController*,Kind,QWidget* parent=nullptr);
    void useConfirmationWindow();
signals:
    void historyRequested();
private:
    bool hasChanges()const;
    BackupPlanValue current()const;
    BackupPlanValue draft()const;
    void loadSaved();
    void refresh();
    void submit(const BackupPlanValue&);
    AppController* controller_;Kind kind_;BackupPlanValue saved_,displayed_;
    QMap<QString,QLineEdit*> text_;
    QCheckBox *enabled_,*option_;
    QSpinBox *hours_,*retain_=nullptr;
    QComboBox* route_=nullptr;
    QPushButton *save_,*discard_,*clear_,*run_,*history_;
    QLabel *hint_,*last_;
    QDialogButtonBox* actions_;
    SettingsDisclosure* details_;
    OperationClaim claim_;bool saving_=false,loading_=false;
};
}
