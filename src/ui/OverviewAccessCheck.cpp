// CONTRACT owner=ui layer=ui
// invariant: controls render only evidence for one immutable runtime context and explicit website
// forbidden: implicit checks or exposing transport diagnostics as user instructions
// lifecycle: signals refresh presentation; target buttons alone start checks
// tests: access_check_tests, appearance_tests
// spec: docs/adr/0093-overview-quick-controls.md
#include "OverviewAccessCheck.h"
#include "app/AppController.h"
#include "app/AccessCheckSession.h"
#include "UiTheme.h"
#include "WindowUiFactories.h"
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <algorithm>
namespace banapig {
OverviewAccessCheck::OverviewAccessCheck(AppController* controller,std::function<void()> enableProxy,std::function<void()> chooseNode,std::function<void()> allWebsites,QWidget* parent):QWidget(parent),controller_(controller),enableProxy_(std::move(enableProxy)),chooseNode_(std::move(chooseNode)){
    setObjectName("overviewAccessCheck");
    auto* outer=new QVBoxLayout(this);outer->setContentsMargins(0,0,0,0);
    auto* panel=WindowParts::panel();outer->addWidget(panel);
    auto* body=new QVBoxLayout(panel);body->setContentsMargins(UiTheme::Spacing4,UiTheme::Spacing4,UiTheme::Spacing4,UiTheme::Spacing4);body->setSpacing(UiTheme::Spacing3);
    auto* header=new QHBoxLayout;auto* title=new QLabel("访问检查");UiTheme::applyTextRole(title,UiTheme::TextRole::Section);header->addWidget(title);header->addStretch();
    auto* all=WindowParts::button("全部网站",WindowParts::ButtonTier::Quiet);connect(all,&QPushButton::clicked,this,std::move(allWebsites));header->addWidget(all);body->addLayout(header);
    targets_=new QHBoxLayout;targets_->setSpacing(UiTheme::Spacing3);body->addLayout(targets_);
    result_=new QLabel;result_->setTextFormat(Qt::PlainText);result_->setObjectName("overviewAccessResult");result_->setWordWrap(true);body->addWidget(result_);
    auto* actions=new QHBoxLayout;actions->setSpacing(UiTheme::Spacing3);
    recover_=WindowParts::button("",WindowParts::ButtonTier::Quiet);retry_=WindowParts::button("重试",WindowParts::ButtonTier::Quiet);cancel_=WindowParts::button("取消检查",WindowParts::ButtonTier::Quiet);
    actions->addWidget(recover_);actions->addWidget(retry_);actions->addWidget(cancel_);actions->addStretch();body->addLayout(actions);
    connect(cancel_,&QPushButton::clicked,this,[this]{controller_->cancelConnectivityProbe();});
    connect(retry_,&QPushButton::clicked,this,[this]{controller_->runConnectivityProbe(controller_->connectivity()->accessCheck()->result().target.id);});
    connect(recover_,&QPushButton::clicked,this,[this]{if(controller_->connectivity()->accessCheck()->result().outcome==AccessCheckOutcome::ProxyOff)enableProxy_();else chooseNode_();});
    connect(controller_->connectivity(),&ConnectivityProbe::changed,this,[this]{refresh();});
    connect(controller_,&AppController::stateChanged,this,[this]{refresh();});
    connect(controller_->websiteTests(),&WebsiteTests::targetsChanged,this,[this]{rebuildTargets();refresh();});
    rebuildTargets();refresh();
}
void OverviewAccessCheck::rebuildTargets(){
    while(auto* item=targets_->takeAt(0)){delete item->widget();delete item;}
    auto catalog=controller_->websiteTests()->targets();
    const QStringList preferred{"google","github","youtube"};
    std::stable_sort(catalog.begin(),catalog.end(),[&](const auto& a,const auto& b){const auto rank=[&](const QString& id){const int at=preferred.indexOf(id);return at<0?preferred.size():at;};return rank(a.id)<rank(b.id);});
    int count=0;
    for(const auto& target:catalog){if(count++==3)break;auto* button=WindowParts::button(target.name,WindowParts::ButtonTier::Secondary);button->setObjectName("overviewAccessTarget_"+target.id);
        connect(button,&QPushButton::clicked,this,[this,id=target.id]{controller_->runConnectivityProbe(id);});button->setToolTip("检查 "+target.name+" 的当前访问");button->setText(button->fontMetrics().elidedText(target.name,Qt::ElideRight,UiTheme::SettingFieldWidth));targets_->addWidget(button);}
    targets_->addStretch();
}
void OverviewAccessCheck::refresh(){
    const auto* session=controller_->connectivity()->accessCheck();const auto& value=session->result();const bool running=session->running();
    for(int i=0;i<targets_->count();++i)if(auto* widget=targets_->itemAt(i)->widget())widget->setEnabled(!running&&!controller_->state().exiting&&!controller_->state().readOnly);
    QString text;QString action;
    if(running)text="正在检查 "+value.target.name+"…";
    else switch(value.outcome){
        case AccessCheckOutcome::Available:text=value.target.name+" 可以访问 · "+QString::number(value.elapsedMs)+" ms";break;
        case AccessCheckOutcome::Refused:text=value.target.name+(value.httpStatus>=500?" 暂时不可用":" 拒绝了本次访问");break;
        case AccessCheckOutcome::ProxyOff:text="节点可以访问，请开启系统代理";action="开启代理";break;
        case AccessCheckOutcome::CurrentPathFailed:text="节点可以访问，当前访问未成功";action="检查代理与规则";break;
        case AccessCheckOutcome::ProxyFailed:text="直接访问成功，代理节点未响应";action="更换节点";break;
        case AccessCheckOutcome::Unavailable:text="暂时无法访问 "+value.target.name;action="检查连接";break;
        default:break;
    }
    result_->setText(text);result_->setVisible(!text.isEmpty());
    WindowParts::applyButtonTier(recover_,value.outcome==AccessCheckOutcome::ProxyOff?WindowParts::ButtonTier::Primary:WindowParts::ButtonTier::Secondary);
    recover_->setText(action);recover_->setVisible(!running&&!action.isEmpty());
    retry_->setVisible(!running&&value.outcome!=AccessCheckOutcome::None&&value.outcome!=AccessCheckOutcome::Available);
    cancel_->setVisible(running);
}
}
