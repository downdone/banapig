#include "TaskFooter.h"
#include "WindowUiFactories.h"
#include <QAbstractButton>
namespace banapig {
TaskFooter::TaskFooter(StandardButtons buttons,QWidget* parent):QDialogButtonBox(buttons,parent){setObjectName("taskFooter");}
void TaskFooter::setPrimaryAction(QAbstractButton* action,bool defaultAction){if(action&&!buttons().contains(action))return;primary_=action;defaultAction_=defaultAction;updateRoles();}
void TaskFooter::showEvent(QShowEvent* event){updateRoles();QDialogButtonBox::showEvent(event);}
void TaskFooter::updateRoles(){
    auto* primary=primary_.data();
    if(!primary){
        for(auto* action:buttons())if(buttonRole(action)==AcceptRole&&!action->property("danger").toBool()){
            if(primary){primary=nullptr;break;}primary=action;
        }
    }
    // Only this transaction's actions are styled; never infer across nested editors.
    for(auto* action:buttons()){
        WindowParts::applyButtonTier(action,action==primary?WindowParts::ButtonTier::Primary:WindowParts::ButtonTier::Quiet);
        if(auto* button=qobject_cast<QPushButton*>(action)){button->setAutoDefault(false);button->setDefault(action==primary&&defaultAction_);}
    }
}
}
