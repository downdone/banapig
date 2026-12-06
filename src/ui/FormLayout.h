#pragma once
#include "FormField.h"
#include "domain/LocalizedText.h"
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
    void addRow(LocalizedText label,QWidget* editor);
    void addRow(LocalizedText label,QLayout* editor);
    void addField(LocalizedText label,QWidget* editor,FieldWidth width=FieldWidth::Expanding);
    QSize minimumSize() const override;
    QSize sizeHint() const override;
    bool hasHeightForWidth() const override { return true; }
    int heightForWidth(int width) const override;
    Qt::Orientations expandingDirections() const override;
    void setGeometry(const QRect& rect) override;
private:
    bool stackedAtWidth(int width) const;
    int arrangedWidth_=0;
};
}
