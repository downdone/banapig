#pragma once
#include "FormField.h"
#include <QFormLayout>
namespace banapig {
// Object forms share columns; settings-directory rows keep their own navigation layout.
class FormLayout final : public QFormLayout {
public:
    explicit FormLayout(QWidget* parent=nullptr);
    using QFormLayout::addRow;
    void addRow(const QString& label,QWidget* editor);
    void addRow(const QString& label,QLayout* editor);
    void addRow(QWidget* label,QWidget* editor);
    void addRow(QWidget* label,QLayout* editor);
    void addField(const QString& label,QWidget* editor,FieldWidth width=FieldWidth::Expanding);
};
}
