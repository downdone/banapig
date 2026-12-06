#include "FormLayout.h"
#pragma once
#include "UiTheme.h"
#include "WindowUiFactories.h"
#include <QComboBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>
namespace banapig {
// Pure input surface; RuleOverlayDialog owns validation and the overlay draft.
class RuleBuilderPanel final : public QWidget {
    Q_OBJECT
public:
    explicit RuleBuilderPanel(QWidget* parent=nullptr);
    void setError(const QString& message) {error_->setText(message);error_->setVisible(!message.isEmpty());}
    QComboBox *type,*target;
    QLineEdit* value;
    QPushButton *prepend,*append;
private:
    QLabel* error_;
    QLabel *title_,*typeLabel_,*valueLabel_,*targetLabel_;
    void retranslate();
    void updateExample();
protected:
    void changeEvent(QEvent* event) override;
};
}
