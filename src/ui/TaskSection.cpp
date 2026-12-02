#include "TaskSection.h"
#include "UiTheme.h"
#include <QVBoxLayout>
#include <QLabel>
namespace banapig {
TaskSection::TaskSection(const QString& title,QWidget* parent):QFrame(parent) {
    setObjectName("taskSection");UiTheme::applySurface(this,UiTheme::SurfaceRole::Card);
    setSizePolicy(QSizePolicy::Preferred,QSizePolicy::Maximum);
    body_=new QVBoxLayout(this);body_->setContentsMargins(UiTheme::Spacing4,UiTheme::Spacing4,UiTheme::Spacing4,UiTheme::Spacing4);body_->setSpacing(UiTheme::Spacing3);body_->setAlignment(Qt::AlignTop);
    if(!title.isEmpty()) {auto* label=new QLabel(title);label->setObjectName("sectionTitle");label->setTextFormat(Qt::PlainText);UiTheme::applyTextRole(label,UiTheme::TextRole::Section);body_->addWidget(label);}
}
}
