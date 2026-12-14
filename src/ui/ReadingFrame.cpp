#include "ReadingFrame.h"
namespace banapig {
ReadingFrame::ReadingFrame(QWidget* content,int maximumWidth,QWidget* parent):QWidget(parent),content_(content),maximumWidth_(maximumWidth){
    content_->setParent(this);
    layoutContent();
}
QSize ReadingFrame::minimumSizeHint()const{return {0,content_->minimumSizeHint().height()};}
void ReadingFrame::setReadingWidth(int maximumWidth){
    maximumWidth_=maximumWidth;
    layoutContent();
}
void ReadingFrame::resizeEvent(QResizeEvent* event){
    QWidget::resizeEvent(event);
    layoutContent();
}
void ReadingFrame::layoutContent(){
    // A section change must fit the current frame immediately, before any queued layout pass.
    const int target=qMin(width(),maximumWidth_);
    content_->setGeometry((width()-target)/2,0,target,height());
}
}
