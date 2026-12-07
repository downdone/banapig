#pragma once
#include "domain/Types.h"
namespace banapig { class AppController; }
#include "TaskDialog.h"
#include "OperationClaim.h"
#include <optional>

class QCheckBox; class QPlainTextEdit; class QLineEdit; class QComboBox; class QPushButton; class QLabel; class QTabWidget;
namespace banapig {
class YamlFormEditor;
class DnsDialog final : public TaskDialog {
    Q_OBJECT
public:
    DnsDialog(AppController* controller, const QString& profileId, QWidget* parent = nullptr);
    ~DnsDialog() override;
signals:
    void compactModeChanged();
protected:
    void showEvent(QShowEvent* event) override;
private:
    void updateActions();
    void renderAnswer();
    void updateSourceHint();
    void setHint(const QString& text, const QString& tone = QString());
    void inspectSource();
    AppController* controller_;
    QString id_, saved_, sourceError_;
    LocalizedText saveError_;
    std::optional<Result> queryResult_;
    QJsonObject expected_;
    bool savedEnabled_ = false, saving_ = false;
    bool focusPlaced_ = false;
    OperationClaim claim_;
    bool inspected_ = false, observedOverridden_ = false;
    quint64 queryToken_ = 0;
    QCheckBox* enabled_;
    YamlFormEditor* fields_;
    QPlainTextEdit *editor_, *source_, *effective_, *answer_, *inherited_;
    QLineEdit* name_;
    QComboBox* type_;
    QPushButton *save_, *query_, *inherit_, *retry_;
    QLabel* hint_;
    QTabWidget* tabs_;
};
}
