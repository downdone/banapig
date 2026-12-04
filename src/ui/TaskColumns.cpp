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
}
void TaskColumns::resizeEvent(QResizeEvent* event){
    QWidget::resizeEvent(event);
    const auto direction=width()>=design::ShadowrocketStyle::taskColumnMinWidth*2+UiTheme::Spacing3?QBoxLayout::LeftToRight:QBoxLayout::TopToBottom;
    if(columns_->direction()!=direction){columns_->setDirection(direction);emit columnsChanged();}
}
bool TaskColumns::sideBySide()const{return columns_->direction()==QBoxLayout::LeftToRight;}
}
