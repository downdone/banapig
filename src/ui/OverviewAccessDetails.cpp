#include "UiText.h"
#include <QCoreApplication>
#include "OverviewAccessDetails.h"
#include "TaskFooter.h"
#include "WindowUiFactories.h"
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>
namespace banapig {
OverviewAccessDetails::OverviewAccessDetails(const AccessCheckResult& value,std::function<void()> recover,std::function<void()> retry,QWidget* parent):TaskDialog(parent){
    setObjectName("overviewAccessDetails");setAttribute(Qt::WA_DeleteOnClose);setTaskWindowKind(TaskWindowKind::Message);UiText::set(this,"windowTitle",localized("OverviewAccessDetails","%1 access check").arg(value.target.name));
    auto* body=new QVBoxLayout(this);WindowParts::dialogInsets(body);LocalizedText text,action;
    switch(value.outcome){
        case AccessCheckOutcome::Refused:text=(value.httpStatus>=500?localized("OverviewAccessDetails","%1 is temporarily unavailable"):localized("OverviewAccessDetails","%1 rejected this request")).arg(value.target.name);break;
        case AccessCheckOutcome::ProxyOff:text=localized("OverviewAccessDetails","The node can reach the site; enable the system proxy");action=localized("OverviewAccessDetails","Enable proxy");break;
        case AccessCheckOutcome::CurrentPathFailed:text=localized("OverviewAccessDetails","The node can reach the site, but the current access failed");action=localized("OverviewAccessDetails","Check proxy and rules");break;
        case AccessCheckOutcome::ProxyFailed:text=localized("OverviewAccessDetails","Direct access succeeded, but the proxy node did not respond");action=localized("OverviewAccessDetails","Change node");break;
        default:text=localized("OverviewAccessDetails","Cannot currently access %1").arg(value.target.name);action=localized("OverviewAccessDetails","Check connection");break;
    }
    auto* message=UiText::label(text);message->setObjectName("overviewAccessResult");message->setTextFormat(Qt::PlainText);message->setWordWrap(true);body->addWidget(message);
    auto* footer=new TaskFooter(QDialogButtonBox::Close,this);body->addWidget(footer);connect(footer,&QDialogButtonBox::rejected,this,&QDialog::reject);
    auto* again=WindowParts::button(localized("OverviewAccessDetails","Retry"));again->setObjectName("overviewAccessRetry");footer->addButton(again,QDialogButtonBox::ActionRole);connect(again,&QPushButton::clicked,this,[this,retry=std::move(retry)]{accept();retry();});
    if(!action.render().isEmpty()){auto* fix=WindowParts::button(action);fix->setObjectName("overviewAccessRecover");footer->addButton(fix,QDialogButtonBox::ActionRole);footer->setPrimaryAction(fix);connect(fix,&QPushButton::clicked,this,[this,recover=std::move(recover)]{accept();recover();});}
}
}
