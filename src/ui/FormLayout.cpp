#include "FormLayout.h"
#include <QLabel>
namespace banapig {
namespace {
QWidget* formLabel(const QString& text) {
    auto* label=new QLabel(text);label->setTextFormat(Qt::PlainText);
    UiTheme::applyTextRole(label,UiTheme::TextRole::Body);
    return label;
}
void prepareLabel(QWidget* label) {
    UiTheme::applyTextRole(label,UiTheme::TextRole::Body);
    const auto size=[label]{label->setMinimumWidth(qMax(UiTheme::DrawerLabelMinWidth,QFontMetrics(UiTheme::bodyFont()).horizontalAdvance(QString(design::ShadowrocketStyle::formLabelEmCount,QChar(0x3000)))));};
    size();QObject::connect(UiTheme::notifier(),&UiTheme::AppearanceNotifier::changed,label,size);
    label->setSizePolicy(QSizePolicy::Preferred,QSizePolicy::Fixed);
}
}
FormLayout::FormLayout(QWidget* parent):QFormLayout(parent) {
    setContentsMargins(0,0,0,0);setVerticalSpacing(UiTheme::Spacing2);setHorizontalSpacing(UiTheme::Spacing2);
    setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    setRowWrapPolicy(QFormLayout::WrapLongRows);setLabelAlignment(Qt::AlignLeft|Qt::AlignVCenter);
    setFormAlignment(Qt::AlignLeft|Qt::AlignTop);
}
void FormLayout::addRow(const QString& label,QWidget* editor){addRow(formLabel(label),editor);}
void FormLayout::addRow(const QString& label,QLayout* editor){addRow(formLabel(label),editor);}
void FormLayout::addRow(QWidget* label,QWidget* editor){prepareLabel(label);if(auto* text=qobject_cast<QLabel*>(label)){text->setBuddy(editor);if(editor->accessibleName().isEmpty())editor->setAccessibleName(text->text());}QFormLayout::addRow(label,editor);}
void FormLayout::addRow(QWidget* label,QLayout* editor){prepareLabel(label);QFormLayout::addRow(label,editor);}
void FormLayout::addField(const QString& label,QWidget* editor,FieldWidth width){
    applyFieldWidth(editor,width);editor->setAccessibleName(label);addRow(label,editor);
}
}
