#include "SettingsGroup.h"
#include "TaskSection.h"
#include "UiTheme.h"
#include <QLabel>
#include <QVBoxLayout>
namespace banapig {
SettingsGroup::SettingsGroup(const QString& title,QWidget* parent):QWidget(parent){
    setSizePolicy(QSizePolicy::Preferred,QSizePolicy::Maximum);
    setAccessibleName(title);setProperty("settingSection",title);
    auto* layout=new QVBoxLayout(this);layout->setContentsMargins(0,0,0,0);layout->setSpacing(UiTheme::Spacing2);
    header_=new QHBoxLayout;header_->setContentsMargins(UiTheme::Spacing4,0,UiTheme::Spacing4,0);header_->setSpacing(UiTheme::Spacing2);
    if(!title.isEmpty()){
        heading_=new QLabel(title,this);heading_->setObjectName("settingsGroupTitle");heading_->setTextFormat(Qt::PlainText);
        heading_->setProperty("secondary",true);heading_->setProperty("settingsGroupHeading",true);
        // Caption size with emphasis is a group role; a Caption binding would reset its weight on polish.
        auto font=UiTheme::textFont(UiTheme::TextRole::Caption);font.setWeight(UiTheme::EmphasisWeight);heading_->setFont(font);
        header_->addWidget(heading_,1);layout->addLayout(header_);
    }else{delete header_;header_=nullptr;}
    card_=new TaskSection(QString(),this);card_->setObjectName("settingsGroupCard");
    layout->addWidget(card_);
    const auto refresh=[this,layout] {
        const auto density=UiTheme::densitySpacing();
        const int inset=density.sections+UiTheme::Spacing1;
        layout->setSpacing(density.sections);
        card_->body()->setContentsMargins(inset,density.cardPadding,inset,density.cardPadding);
        if (heading_) {
            header_->setContentsMargins(inset,0,inset,0);
            auto font=UiTheme::textFont(UiTheme::TextRole::Caption);
            font.setWeight(UiTheme::EmphasisWeight);
            heading_->setFont(font);
        }
    };
    refresh();
    connect(UiTheme::notifier(),&UiTheme::AppearanceNotifier::changed,this,refresh);
}
QVBoxLayout* SettingsGroup::body()const{return card_->body();}
void SettingsGroup::setTitle(const QString& title){if(heading_)heading_->setText(title);setAccessibleName(title);setProperty("settingSection",title);}
void SettingsGroup::addHeaderAction(QWidget* action){if(header_)header_->addWidget(action);else card_->addHeaderAction(action);}
SettingsGroup* SettingsGroup::owner(QWidget* entry){
    for(auto* node=entry;node;node=node->parentWidget())if(auto* group=dynamic_cast<SettingsGroup*>(node))return group;
    return nullptr;
}
}
