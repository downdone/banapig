// CONTRACT owner=ui layer=ui
// invariant: an offline choice is intent only, scoped to the active profile version
// forbidden: changing the observed selection or writing to the core directly
// lifecycle: consume once after readiness or discard on directory replacement
// tests: navigation_contract_tests, workspace_pages_ui
// spec: docs/design/banapig-task-navigation.md
#include "NodeSelectionHint.h"
#include "app/AppController.h"
#include "UiText.h"
#include <QJsonArray>

namespace banapig {
NodeSelectionHint::NodeSelectionHint(AppController* controller):controller_(controller) {
    const auto check=[this]{ reconcile(); };
    connect(controller,&AppController::stateChanged,this,check,Qt::QueuedConnection);
    connect(controller,&AppController::proxiesChanged,this,check,Qt::QueuedConnection);
}
void NodeSelectionHint::choose(const QString& group,const QString& member) {
    const auto& catalog=controller_->nodeDirectory();
    const auto item=catalog.entries.value(group);
    if (!catalog.available||catalog.profileId!=controller_->state().activeProfile||
        catalog.version.isEmpty()||item.type!="Selector"||!item.members.contains(member)) return;
    pending_={catalog.profileId,catalog.version,group,member};
    setProperty("blocked",false);
    UiText::set(this,"text",localized("ProxyNodes","Use %1 on startup").arg(member));
    show();
}
void NodeSelectionHint::reconcile() {
    if (pending_.member.isEmpty()) return;
    const auto& state=controller_->state();
    const auto& catalog=controller_->nodeDirectory();
    const auto choice=pending_;
    if (!state.exiting&&!state.readOnly&&state.activeProfile==choice.profile&&
        catalog.available&&catalog.profileId==choice.profile&&catalog.version==choice.version) {
        if (!state.ready||state.busy||controller_->proxies().isEmpty()) return;
        const auto group=controller_->proxies().value(choice.group).toObject();
        if (group.value("type")=="Selector"&&group.value("all").toArray().contains(choice.member)) {
            pending_={};
            hide();
            if (group.value("now").toString()!=choice.member)
                controller_->selectMember(choice.group,choice.member);
            return;
        }
    }
    pending_={};
    hide();
}
}
