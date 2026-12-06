#pragma once
#include "domain/Types.h"
namespace banapig { class AppController; }
#include "TaskDialog.h"
#include <functional>

class QTableWidget; class QLabel; class QStackedWidget; class QPushButton; class QLineEdit;
namespace banapig {
class RuleOverlayDialog final : public TaskDialog {
    Q_OBJECT
public:
    RuleOverlayDialog(AppController* controller, const QString& profileId, QWidget* parent = nullptr,const QJsonObject& draft={});
protected:
    void showEvent(QShowEvent* event) override;
    void changeEvent(QEvent* event) override;
private:
    QTableWidget* editableTable(const QString& name, const QStringList& rules);
    void appendRule(QTableWidget* table, const QString& rule);
    QStringList rules(QTableWidget* table) const;
    void moveRow(QTableWidget* table, int delta);
    void updateSave();
    void setHint(const QString& text, const QString& tone = QString());
    void rebuildProviderDefinitions();
    void editProviderDefinition(bool adding);
    AppController* controller_;
    QString id_;
    std::function<void()> retranslate_;
    QStringList savedDisabled_;
    QStringList savedPrepend_, savedAppend_;
    QTableWidget *prepend_, *append_, *source_;
    QLineEdit* value_ = nullptr;
    bool focusPlaced_ = false;
    QStackedWidget* tables_;
    QLabel* hint_;
    QPushButton* save_;
    bool saving_ = false, loaded_ = false;
    QList<QWidget*> mutations_;
    QJsonObject expected_;
    QStringList targets_,providers_;
    QString sourceHint_;
    QString operationError_;
    QJsonObject providerEdits_,savedProviderEdits_,sourceProviderDefinitions_;
    QTableWidget* providerDefinitions_;
    QList<QWidget*> providerActions_;
    int sourceRuleCount_=0;
};
}
