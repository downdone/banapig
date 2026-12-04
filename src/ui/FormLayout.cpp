// CONTRACT owner=ui layer=ui
// invariant: parent height budgets and label/field geometry agree at both form widths
// forbidden: reserving only widget bounds while wrapped text or adjacent fields overlap
// lifecycle: GUI-thread measurement precedes arrangement; appearance changes invalidate both
// tests: appearance_tests, appearance_prefs_tests, ui_components
// spec: docs/design/ui-component-specification.md
#include "FormLayout.h"
#include <QLabel>
#include <QTimer>
namespace banapig {
namespace {
int labelAxisWidth(){return qMax(UiTheme::DrawerLabelMinWidth,QFontMetrics(UiTheme::bodyFont()).horizontalAdvance(QString(design::ShadowrocketStyle::formLabelEmCount,QChar(0x3000))));}
int stackedHeight(const QFormLayout& form,int width){
    const auto margins=form.contentsMargins();const int available=qMax(0,width-margins.left()-margins.right());int height=0,items=0;
    const auto add=[&](QLayoutItem* item){if(!item||item->isEmpty())return;const auto minimum=item->minimumSize();height+=item->hasHeightForWidth()?qMax(minimum.height(),item->heightForWidth(available)):qMax(minimum.height(),item->sizeHint().height());++items;};
    for(int row=0;row<form.rowCount();++row){if(auto* spanning=form.itemAt(row,QFormLayout::SpanningRole))add(spanning);else{add(form.itemAt(row,QFormLayout::LabelRole));add(form.itemAt(row,QFormLayout::FieldRole));}}
    return height+qMax(0,items-1)*form.verticalSpacing()+margins.top()+margins.bottom();
}
QWidget* formLabel(const QString& text) {
    auto* label=new QLabel(text);label->setTextFormat(Qt::PlainText);
    UiTheme::applyTextRole(label,UiTheme::TextRole::Body);
    return label;
}
void prepareLabel(QWidget* label) {
    UiTheme::applyTextRole(label,UiTheme::TextRole::Body);
    if(auto* text=qobject_cast<QLabel*>(label))text->setWordWrap(true);
    // A bounded shared label axis prevents long prose from becoming the form's minimum width.
    const auto size=[label]{label->setFixedWidth(labelAxisWidth());};
    size();QObject::connect(UiTheme::notifier(),&UiTheme::AppearanceNotifier::changed,label,size);
    auto policy=QSizePolicy(QSizePolicy::Fixed,QSizePolicy::Preferred);
    policy.setHeightForWidth(qobject_cast<QLabel*>(label)!=nullptr);label->setSizePolicy(policy);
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
QSize FormLayout::minimumSize() const {
    auto size=QFormLayout::minimumSize();int width=0;
    // A narrow host must be allowed to reach the stacked layout before Qt applies its window minimum.
    for(int i=0;i<count();++i)width=qMax(width,itemAt(i)->minimumSize().width());
    const auto margins=contentsMargins();size.setWidth(width+margins.left()+margins.right());
    if(arrangedWidth_>0&&stackedAtWidth(arrangedWidth_))size.setHeight(stackedHeight(*this,arrangedWidth_));
    return size;
}
QSize FormLayout::sizeHint() const {
    auto size=QFormLayout::sizeHint();
    // Top-aligned parent boxes cap their work area at sizeHint, even when heightForWidth is larger.
    if(arrangedWidth_>0&&stackedAtWidth(arrangedWidth_))size.setHeight(stackedHeight(*this,arrangedWidth_));
    return size;
}
bool FormLayout::stackedAtWidth(int width) const {
    int labels=0,fields=0;
    for(int row=0;row<rowCount();++row){
        if(itemAt(row,LabelRole))labels=labelAxisWidth();
        // Natural field width is the readability budget; the Qt minimum may fit only one glyph.
        if(auto* item=itemAt(row,FieldRole))fields=qMax(fields,qMax(item->minimumSize().width(),qMin(item->sizeHint().width(),item->maximumSize().width())));
    }
    const auto margins=contentsMargins();
    return width-margins.left()-margins.right()<labels+fields+horizontalSpacing();
}
int FormLayout::heightForWidth(int width) const {
    // The parent must reserve stacked rows before setGeometry changes the Qt wrapping policy.
    return stackedAtWidth(width)?stackedHeight(*this,width):QFormLayout::heightForWidth(width);
}
Qt::Orientations FormLayout::expandingDirections() const {
    // A parent may offer spare vertical space; the form keeps its rows top-aligned itself.
    return QFormLayout::expandingDirections()|Qt::Vertical;
}
void FormLayout::setGeometry(const QRect& rect) {
    // QLayout::invalidate clears geometry(); the last arranged width must survive parent remeasurement.
    arrangedWidth_=rect.width();
    const auto margins=contentsMargins();const auto policy=stackedAtWidth(rect.width())?WrapAllRows:DontWrapRows;
    if(rowWrapPolicy()!=policy)setRowWrapPolicy(policy);
    // Qt measures stacked labels at full row width; their actual width must match that budget.
    const auto labelWidth=policy==WrapAllRows?rect.width()-margins.left()-margins.right():labelAxisWidth();
    bool changed=false;
    for(int row=0;row<rowCount();++row)if(auto* item=itemAt(row,LabelRole))if(auto* label=item->widget()){
        if(label->width()!=labelWidth){label->setFixedWidth(qMax(0,labelWidth));changed=true;}
    }
    // Width changes invalidate QLabel's measurement after QFormLayout may have cached its row sizes.
    if(changed){
        invalidate();
        // Wrapping changes the parent's cached natural size during arrangement; settle it next turn.
        QTimer::singleShot(0,this,[this]{if(auto* outer=qobject_cast<QLayout*>(parent()))outer->invalidate();if(auto* host=parentWidget()){host->updateGeometry();if(host->layout())host->layout()->activate();}});
    }
    QFormLayout::setGeometry(rect);
}
}
