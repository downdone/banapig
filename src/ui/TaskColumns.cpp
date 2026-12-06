// CONTRACT owner=ui layer=ui
// invariant: measurement and arrangement use one responsive breakpoint and natural vertical region heights
// forbidden: spreading spare stacked height between regions or changing editor instances on resize
// lifecycle: parent-owned regions; width changes update geometry only
// tests: backup_tests, core_update_tests, appearance_tests
// spec: docs/design/ui-component-specification.md
#include "TaskColumns.h"
#include "UiTheme.h"
#include <QBoxLayout>
#include <QResizeEvent>
namespace banapig {
TaskColumns::TaskColumns(QWidget* first,QWidget* second,QWidget* parent):QWidget(parent){
    // Start from the wide composition: a transient stacked hint must not inflate the host window.
    setObjectName("taskColumns");columns_=new QBoxLayout(QBoxLayout::LeftToRight,this);
    columns_->setContentsMargins(0,0,0,0);columns_->setSpacing(UiTheme::Spacing3);
    columns_->setAlignment(Qt::AlignTop);
    columns_->addWidget(first,1,Qt::AlignTop);columns_->addWidget(second,1,Qt::AlignTop);
    auto policy=sizePolicy();policy.setHeightForWidth(true);setSizePolicy(policy);
}
int TaskColumns::heightForWidth(int width)const {
    const bool horizontal=width>=design::ShadowrocketStyle::taskColumnMinWidth*2+UiTheme::Spacing3;
    int count=0;for(int i=0;i<columns_->count();++i)if(!columns_->itemAt(i)->isEmpty())++count;
    const int gap=qMax(0,count-1)*columns_->spacing();
    const int itemWidth=horizontal&&count? qMax(0,(width-gap)/count):width;
    int height=0;
    for(int i=0;i<columns_->count();++i){
        auto* item=columns_->itemAt(i);if(item->isEmpty())continue;
        const int measured=item->hasHeightForWidth()?item->heightForWidth(itemWidth):item->sizeHint().height();
        height=horizontal?qMax(height,measured):height+measured;
    }
    return height+(horizontal?0:gap);
}
QSize TaskColumns::sizeHint()const{
    auto result=QWidget::sizeHint();if(width()>0)result.setHeight(heightForWidth(width()));return result;
}
QSize TaskColumns::minimumSizeHint()const{
    auto result=QWidget::minimumSizeHint();if(width()>0)result.setHeight(heightForWidth(width()));return result;
}
void TaskColumns::resizeEvent(QResizeEvent* event){
    QWidget::resizeEvent(event);
    const auto direction=width()>=design::ShadowrocketStyle::taskColumnMinWidth*2+UiTheme::Spacing3?QBoxLayout::LeftToRight:QBoxLayout::TopToBottom;
    if(columns_->direction()!=direction){
        columns_->setDirection(direction);
        // In a vertical composition surplus height belongs below the regions, not between them.
        for(int i=0;i<columns_->count();++i)columns_->setStretch(i,direction==QBoxLayout::LeftToRight?1:0);
        updateGeometry();emit columnsChanged();
    }
}
bool TaskColumns::sideBySide()const{return columns_->direction()==QBoxLayout::LeftToRight;}
}
