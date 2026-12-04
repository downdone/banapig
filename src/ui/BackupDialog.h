#pragma once
#include "domain/Types.h"
namespace banapig { class AppController; class TaskColumns; }
#include "TaskDialog.h"
#include "OperationClaim.h"

class QListWidget; class QLineEdit; class QCheckBox; class QLabel; class QPushButton; class QPlainTextEdit;
namespace banapig {
class BackupDialog final : public TaskDialog {
    Q_OBJECT
public:
    BackupDialog(AppController* controller, bool restore, QWidget* parent = nullptr);
    void setBackupPath(const QString& path);
protected:
    bool eventFilter(QObject*,QEvent*) override;
private:
    void updateActions();
    AppController* controller_;
    bool restore_, previewing_ = false, submitted_ = false;
    bool selectionSizingPending_=false;
    OperationClaim claim_;
    QString digest_;
    QLineEdit *path_, *password_, *confirm_;
    QCheckBox *profiles_, *settings_;
    QLabel* hint_;
    QLabel* contents_;
    QLabel* emptyState_;
    QListWidget* selection_;
    QWidget* selectionPanel_;
    TaskColumns* columns_;
    QStringList previewNames_;
    QPushButton *selectAll_, *selectNone_;
    QPushButton *preview_, *submit_;
};
}
