// CONTRACT owner=ui layer=ui
// invariant: parent height budgets and label/field geometry agree at both form widths
// forbidden: reserving only widget bounds while wrapped text or adjacent fields overlap
// lifecycle: GUI-thread measurement precedes arrangement; appearance changes invalidate both
// tests: appearance_tests, appearance_prefs_tests, ui_components
// spec: docs/design/ui-component-specification.md
#include "FormLayout.h"
#include "UiText.h"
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
int pairedHeight(const QFormLayout& form,int width){
    const auto margins=form.contentsMargins();const int fields=qMax(1,width-margins.left()-margins.right()-labelAxisWidth()-form.horizontalSpacing());
    const auto height=[](QLayoutItem* item,int available){
        if(!item||item->isEmpty())return 0;
        return qMax(item->minimumSize().height(),item->hasHeightForWidth()?item->heightForWidth(available):item->sizeHint().height());
    };
    int total=0,rows=0;
    for(int row=0;row<form.rowCount();++row){
        const int measured=form.itemAt(row,QFormLayout::SpanningRole)?height(form.itemAt(row,QFormLayout::SpanningRole),width):
            qMax(height(form.itemAt(row,QFormLayout::LabelRole),labelAxisWidth()),height(form.itemAt(row,QFormLayout::FieldRole),fields));
        if(measured){total+=measured;++rows;}
    }
    return total+qMax(0,rows-1)*form.verticalSpacing()+margins.top()+margins.bottom();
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
void FormLayout::addRow(LocalizedText label,QWidget* editor){
    auto* caption=formLabel(label.render());UiText::set(caption,"text",label);
    if(editor->accessibleName().isEmpty())UiText::set(editor,"accessibleName",label);
    addRow(caption,editor);
}
void FormLayout::addRow(LocalizedText label,QLayout* editor){
    auto* caption=formLabel(label.render());UiText::set(caption,"text",std::move(label));addRow(caption,editor);
}
void FormLayout::addField(LocalizedText label,QWidget* editor,FieldWidth width){
    applyFieldWidth(editor,width);UiText::set(editor,"accessibleName",label);addRow(std::move(label),editor);
}
QSize FormLayout::minimumSize() const {
    auto size=QFormLayout::minimumSize();int width=0;
    // A narrow host must be allowed to reach the stacked layout before Qt applies its window minimum.
    for(int i=0;i<count();++i)width=qMax(width,itemAt(i)->minimumSize().width());
    const auto margins=contentsMargins();size.setWidth(width+margins.left()+margins.right());
    if(arrangedWidth_>0)size.setHeight(heightForWidth(arrangedWidth_));
    return size;
}
QSize FormLayout::sizeHint() const {
    auto size=QFormLayout::sizeHint();
    // Top-aligned parent boxes cap their work area at sizeHint, even when heightForWidth is larger.
    if(arrangedWidth_>0)size.setHeight(heightForWidth(arrangedWidth_));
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
    return stackedAtWidth(width)?stackedHeight(*this,width):pairedHeight(*this,width);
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
        if(auto* text=qobject_cast<QLabel*>(label)){
            const int height=qMax(text->fontMetrics().height(),text->heightForWidth(qMax(1,labelWidth)));
            if(text->minimumHeight()!=height){text->setMinimumHeight(height);changed=true;}
        }
    }
    // Width changes invalidate QLabel's measurement after QFormLayout may have cached its row sizes.
    if(changed){
        invalidate();
        // Wrapping changes the parent's cached natural size during arrangement; settle it next turn.
        QTimer::singleShot(0,this,[this]{
            for(auto* object=parent();object;object=object->parent())if(auto* outer=qobject_cast<QLayout*>(object))outer->invalidate();
            for(auto* host=parentWidget();host;host=host->parentWidget()){
                if(host->layout())host->layout()->invalidate();host->updateGeometry();
            }
        });
    }
    // QFormLayout caches row heights independently of QLabel's changed wrapping budget.
    // Use the same measured rows for arrangement so a locale change cannot overlap labels.
    QLayout::setGeometry(rect);
    const int available=qMax(0,rect.width()-margins.left()-margins.right());
    const int left=rect.left()+margins.left();int top=rect.top()+margins.top();
    const auto measure=[](QLayoutItem* item,int width){
        if(!item||item->isEmpty())return 0;
        return qMax(item->minimumSize().height(),item->hasHeightForWidth()?item->heightForWidth(width):item->sizeHint().height());
    };
    const auto place=[&](QLayoutItem* item,int x,int y,int width,int height){
        if(!item||item->isEmpty())return;
        const auto maximum=item->maximumSize();
        const int itemHeight=qMin(height,maximum.height());
        item->setGeometry(QRect(x,y+(height-itemHeight)/2,qMin(width,maximum.width()),itemHeight));
    };
    bool occupied=false;
    for(int row=0;row<rowCount();++row){
        auto* label=itemAt(row,LabelRole);auto* field=itemAt(row,FieldRole);auto* span=itemAt(row,SpanningRole);
        if(span){const int height=measure(span,available);if(!height)continue;if(occupied)top+=verticalSpacing();place(span,left,top,available,height);top+=height;occupied=true;continue;}
        if(policy==WrapAllRows){
            for(auto* item:{label,field}){const int height=measure(item,available);if(!height)continue;if(occupied)top+=verticalSpacing();place(item,left,top,available,height);top+=height;occupied=true;}
        }else{
            const int fieldWidth=qMax(0,available-labelAxisWidth()-horizontalSpacing());
            const int height=qMax(measure(label,labelAxisWidth()),measure(field,fieldWidth));if(!height)continue;
            if(occupied)top+=verticalSpacing();place(label,left,top,labelAxisWidth(),height);
            place(field,left+labelAxisWidth()+horizontalSpacing(),top,fieldWidth,height);top+=height;occupied=true;
        }
    }
}
}
