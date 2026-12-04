#include "OverviewAccessDetails.h"
#include "TaskFooter.h"
#include "WindowUiFactories.h"
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>
namespace banapig {
OverviewAccessDetails::OverviewAccessDetails(const AccessCheckResult& value,std::function<void()> recover,std::function<void()> retry,QWidget* parent):TaskDialog(parent){
    setObjectName("overviewAccessDetails");setAttribute(Qt::WA_DeleteOnClose);setTaskWindowKind(TaskWindowKind::Message);setWindowTitle(value.target.name+" 访问检查");
    auto* body=new QVBoxLayout(this);WindowParts::dialogInsets(body);QString text,action;
    switch(value.outcome){
        case AccessCheckOutcome::Refused:text=value.target.name+(value.httpStatus>=500?" 暂时不可用":" 拒绝了本次访问");break;
        case AccessCheckOutcome::ProxyOff:text="节点可以访问，请开启系统代理";action="开启代理";break;
        case AccessCheckOutcome::CurrentPathFailed:text="节点可以访问，当前访问未成功";action="检查代理与规则";break;
        case AccessCheckOutcome::ProxyFailed:text="直接访问成功，代理节点未响应";action="更换节点";break;
        default:text="暂时无法访问 "+value.target.name;action="检查连接";break;
    }
    auto* message=new QLabel(text);message->setObjectName("overviewAccessResult");message->setTextFormat(Qt::PlainText);message->setWordWrap(true);body->addWidget(message);
    auto* footer=new TaskFooter(QDialogButtonBox::Close,this);body->addWidget(footer);connect(footer,&QDialogButtonBox::rejected,this,&QDialog::reject);
    auto* again=WindowParts::button("重试");again->setObjectName("overviewAccessRetry");footer->addButton(again,QDialogButtonBox::ActionRole);connect(again,&QPushButton::clicked,this,[this,retry=std::move(retry)]{accept();retry();});
    if(!action.isEmpty()){auto* fix=WindowParts::button(action);fix->setObjectName("overviewAccessRecover");footer->addButton(fix,QDialogButtonBox::ActionRole);footer->setPrimaryAction(fix);connect(fix,&QPushButton::clicked,this,[this,recover=std::move(recover)]{accept();recover();});}
}
}
