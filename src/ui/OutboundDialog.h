#pragma once
#include "domain/Types.h"
#include "domain/LocalizedText.h"
#include <QMap>
namespace banapig { class AppController; }
#include "TaskDialog.h"
class QPushButton; class QComboBox; class QPlainTextEdit; class QLabel; class QTabWidget; class QTableWidget;
namespace banapig {
class OutboundDialog final : public TaskDialog {
    Q_OBJECT
public:
    explicit OutboundDialog(AppController* controller,QWidget* parent=nullptr);
    ~OutboundDialog() override;
private:
    void updateView();
    void refreshPresentation();
    void showServiceEvidence();
    // 单项重测只替换当前行：诊断对象在 prepare() 时清空 result_，
    // 对话框自己保存已完成的每项结果，收到本轮结果后按服务 id 覆盖。
    void mergeServiceRow(const QJsonValue& row);
    void clearServiceRows();
    QJsonArray serviceRows_;
    QMap<QString,LocalizedText> serviceSources_;
    bool retesting_=false;
    QPointer<QDialog> serviceEvidence_;
    AppController* controller_;
    QComboBox* route_;
    QPushButton *start_,*cancel_;
    QLabel* value_;
    QPlainTextEdit* details_;
    QTabWidget* tabs_;
    QTableWidget* services_;
    QPushButton *retest_,*evidence_;
    QLabel* serviceHint_;
};
}
