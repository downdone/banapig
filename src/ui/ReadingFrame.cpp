#include "ReadingFrame.h"
#include <QVBoxLayout>
namespace banapig {
ReadingFrame::ReadingFrame(QWidget* content,int maximumWidth,QWidget* parent):QWidget(parent),content_(content),maximumWidth_(maximumWidth){
    auto* box=new QVBoxLayout(this);box->setContentsMargins(0,0,0,0);box->setSizeConstraint(QLayout::SetNoConstraint);
    content_->setMaximumWidth(maximumWidth_);box->addWidget(content_,1,Qt::AlignHCenter);
}
// The current child width is not a minimum window width; resizing must remain reversible.
QSize ReadingFrame::minimumSizeHint()const{auto size=QWidget::minimumSizeHint();size.setWidth(0);return size;}
void ReadingFrame::setFillAvailableWidth(bool enabled){
    fillAvailableWidth_=enabled;
    content_->setMinimumWidth(enabled?0:qMin(width(),maximumWidth_));
    content_->setMaximumWidth(enabled?QWIDGETSIZE_MAX:maximumWidth_);
    layout()->setAlignment(content_,enabled?Qt::Alignment{}:Qt::AlignHCenter);
}
void ReadingFrame::resizeEvent(QResizeEvent* event){
    QWidget::resizeEvent(event);
    if(fillAvailableWidth_)return;
    const int target=qMin(width(),maximumWidth_);
    if(content_->minimumWidth()!=target)content_->setMinimumWidth(target);
}
}
