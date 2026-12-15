// CONTRACT owner=ui layer=ui
// invariant: explicit action captions survive Qt standard-button language resets
// forbidden: deriving action roles from translated captions or overwriting unsaved editor data
// lifecycle: parent-owned buttons; custom sources render after Qt handles LanguageChange
// tests: ui_components, status_bar_tests
// spec: docs/adr/0095-qt-internationalization.md
#include "TaskFooter.h"
#include <utility>
#include "WindowUiFactories.h"
#include <QAbstractButton>
#include <QEvent>
namespace banapig {
TaskFooter::TaskFooter(StandardButtons buttons,QWidget* parent):QDialogButtonBox(buttons,parent){setObjectName("taskFooter");}
void TaskFooter::setActionText(StandardButton kind,const QString& text){setActionText(kind,LocalizedText::literal(text));}
void TaskFooter::setActionText(StandardButton kind,LocalizedText text){actionText_[kind]=std::move(text);if(auto* action=button(kind))action->setText(actionText_.value(kind).render());}
void TaskFooter::changeEvent(QEvent* event){
    QDialogButtonBox::changeEvent(event);
    // Qt resets standard labels after the parent retranslation; preserve explicit action names.
    if(event->type()==QEvent::LanguageChange)for(auto it=actionText_.cbegin();it!=actionText_.cend();++it)if(auto* action=button(it.key()))action->setText(it.value().render());
}
void TaskFooter::setPrimaryAction(QAbstractButton* action,bool defaultAction){if(action&&!buttons().contains(action))return;primary_=action;defaultAction_=defaultAction;updateRoles();}
void TaskFooter::showEvent(QShowEvent* event){updateRoles();QDialogButtonBox::showEvent(event);}
void TaskFooter::updateRoles(){
    auto* primary=primary_.data();
    if(!primary){
        for(auto* action:buttons())if(buttonRole(action)==AcceptRole&&!action->property("danger").toBool()){
            if(primary){primary=nullptr;break;}primary=action;
        }
    }
    if(primary && primary->property("danger").toBool()) primary=nullptr;
    // Only this transaction's actions are styled; never infer across nested editors.
    for(auto* action:buttons()){
        WindowParts::applyButtonTier(action,action==primary?WindowParts::ButtonTier::Primary:WindowParts::ButtonTier::Quiet);
        if(auto* button=qobject_cast<QPushButton*>(action)){button->setAutoDefault(false);button->setDefault(action==primary&&defaultAction_);}
    }
}
}
