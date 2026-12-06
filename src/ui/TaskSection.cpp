#include "TaskSection.h"
#include "UiText.h"
#include "UiTheme.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
namespace banapig {
TaskSection::TaskSection(const QString& title,QWidget* parent):QFrame(parent) {
    setObjectName("taskSection");UiTheme::applySurface(this,UiTheme::SurfaceRole::Card);
    setSizePolicy(QSizePolicy::Preferred,QSizePolicy::Maximum);
    body_=new QVBoxLayout(this);body_->setContentsMargins(UiTheme::Spacing4,UiTheme::Spacing4,UiTheme::Spacing4,UiTheme::Spacing4);body_->setSpacing(UiTheme::Spacing3);body_->setAlignment(Qt::AlignTop);
    if(!title.isEmpty()) {auto* label=new QLabel(title);heading_=label;label->setObjectName("sectionTitle");UiTheme::applyTextRole(label,UiTheme::TextRole::Section);label->setTextFormat(Qt::PlainText);body_->addWidget(label);}
}
TaskSection::TaskSection(LocalizedText title,QWidget* parent):TaskSection(title.render(),parent) {
    if(heading_)UiText::set(heading_,"text",std::move(title));
}
void TaskSection::addHeaderAction(QWidget* action) {
    if(!header_) {
        // 仅明确选择头行动作的容器提升布局；其它消费者的正文结构保持原样。
        header_=new QHBoxLayout;header_->setSpacing(UiTheme::Spacing2);header_->setProperty("taskHeaderActions",true);
        if(heading_){body_->removeWidget(heading_);heading_->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);header_->addWidget(heading_,1);}
        else header_->addStretch(1);
        body_->insertLayout(0,header_);
    }
    header_->addWidget(action);
}

}
