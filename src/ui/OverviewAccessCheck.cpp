// CONTRACT owner=ui layer=ui
// invariant: controls render only evidence for one immutable runtime context and explicit website
// forbidden: implicit checks or exposing transport diagnostics as user instructions
// lifecycle: signals refresh presentation; target buttons alone start checks
// tests: access_check_tests, appearance_tests
// spec: docs/adr/0093-overview-quick-controls.md
#include "common/TranslationScope.h"
#include <QCoreApplication>
#include "UiText.h"
#include "OverviewAccessCheck.h"
#include "app/AppController.h"
#include "app/AccessCheckBatch.h"
#include "OverviewAccessCard.h"
#include "OverviewAccessDetails.h"
#include "ProfileTaskWindow.h"
#include "TaskWorkspace.h"
#include "UiIcons.h"
#include "OverviewTargetGrid.h"
#include "design/OverviewLayout.h"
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
    auto* body=new QVBoxLayout(panel);body_=body;body->setContentsMargins(UiTheme::Spacing1,UiTheme::Spacing1,UiTheme::Spacing1,UiTheme::Spacing1);body->setSpacing(UiTheme::Spacing1);
    auto* header=new QHBoxLayout;header->setSpacing(UiTheme::Spacing3);auto* title=UiText::label(localized("OverviewAccessCheck","Access checks"));UiTheme::applyTextRole(title,UiTheme::TextRole::Section);header->addWidget(title);header->addStretch();
    pageTools_=new QWidget;auto* pages=new QHBoxLayout(pageTools_);pages->setContentsMargins(0,0,0,0);pages->setSpacing(UiTheme::Spacing1);
    auto* previous=WindowParts::quietButton(UiIcons::icon(UiIcons::Glyph::ChevronLeft),QCoreApplication::translate("OverviewAccessCheck","Previous websites"));UiText::set(previous,"accessibleName",localized("OverviewAccessCheck","Previous websites"));UiText::set(previous,"toolTip",localized("OverviewAccessCheck","Previous websites"));pages->addWidget(previous);pageCount_=new QLabel;pages->addWidget(pageCount_);auto* next=WindowParts::quietButton(UiIcons::icon(UiIcons::Glyph::ChevronRight),QCoreApplication::translate("OverviewAccessCheck","Next websites"));UiText::set(next,"accessibleName",localized("OverviewAccessCheck","Next websites"));UiText::set(next,"toolTip",localized("OverviewAccessCheck","Next websites"));pages->addWidget(next);header->addWidget(pageTools_);
    connect(previous,&QPushButton::clicked,this,[this]{if(pageIndex_>0){--pageIndex_;paginate();}});connect(next,&QPushButton::clicked,this,[this]{if((pageIndex_+1)*pageSize_<cards_.size()){++pageIndex_;paginate();}});
    all_=WindowParts::button(localized("OverviewAccessCheck","Test all"),WindowParts::ButtonTier::Secondary);all_->setObjectName("overviewAccessTestAll");header->addWidget(all_);
    auto* edit=WindowParts::button(localized("OverviewAccessCheck","Edit targets"),WindowParts::ButtonTier::Quiet);edit->setObjectName("overviewAccessEditTargets");connect(edit,&QPushButton::clicked,this,std::move(allWebsites));header->addWidget(edit);body->addLayout(header);
    auto* list=new QWidget;targets_=new OverviewTargetGrid(list);targets_->setSpacing(UiTheme::Spacing2);body->addWidget(list);
    connect(all_,&QPushButton::clicked,this,[this]{if(controller_->connectivity()->accessCheck()->running())controller_->cancelConnectivityProbe("*");else {selected_.clear();controller_->runConnectivityProbe("*");}});
    connect(controller_->connectivity(),&ConnectivityProbe::changed,this,[this]{refresh();});
    connect(controller_,&AppController::stateChanged,this,[this]{refresh();});
    connect(controller_->websiteTests(),&WebsiteTests::targetsChanged,this,[this]{rebuildTargets();refresh();});
    // Locale changes preserve card identity, pagination and ongoing checks.
    auto* language=new TranslationScope(this);language->bind(this,[this]{refresh();});
    rebuildTargets();refresh();
}
void OverviewAccessCheck::rebuildTargets(){
    cards_.clear();selected_.clear();while(auto* item=targets_->takeAt(0)){delete item->widget();delete item;}
    for(const auto& target:controller_->connectivity()->accessCheck()->targets()){
        auto* card=new OverviewAccessCard(target.id,target.name,[this,id=target.id]{
            selected_=id;const auto value=controller_->connectivity()->accessCheck()->result(id);
            if(value.phase==AccessCheckPhase::Finished&&value.outcome!=AccessCheckOutcome::Available){
                auto* host=new ProfileTaskWindow(window(),TaskWindowKind::Message);host->setObjectName("overviewAccessDetailsWindow");host->setWindowTitle(value.target.name+QCoreApplication::translate("OverviewAccessCheck"," access check"));
                host->workspace()->configure("overview-access-result",host->windowTitle(),{},[host]{host->close();});
                auto* detail=new OverviewAccessDetails(value,[this,id]{if(controller_->connectivity()->accessCheck()->result(id).phase!=AccessCheckPhase::Finished)return;if(controller_->connectivity()->accessCheck()->result(id).outcome==AccessCheckOutcome::ProxyOff)enableProxy_();else chooseNode_();},[this,id]{controller_->runConnectivityProbe(id);},host->workspace());
                connect(controller_->connectivity(),&ConnectivityProbe::changed,detail,[this,detail,id]{if(controller_->connectivity()->accessCheck()->result(id).phase==AccessCheckPhase::Idle)detail->reject();});host->workspace()->mount(detail,"overview-access-result",host->windowTitle());host->show();host->raise();host->activateWindow();
            }else controller_->runConnectivityProbe(id);
        });card->setCompact(pageSize_==12);cards_.append({target.id,card});targets_->addWidget(card);
    }
    pageIndex_=0;paginate();
}
void OverviewAccessCheck::setShortScreen(bool enabled){targets_->setSpacing(enabled?UiTheme::Spacing1:UiTheme::Spacing2);body_->setSpacing(enabled?UiTheme::Spacing1:UiTheme::Spacing3);for(auto& [id,card]:cards_)card->setCompact(enabled);const int inset=enabled?UiTheme::Spacing2:UiTheme::Spacing4;body_->setContentsMargins(inset,inset,inset,inset);const int size=enabled?12:24;if(pageSize_==size)return;pageSize_=size;pageIndex_=0;paginate();}
void OverviewAccessCheck::setLayoutDensity(const design::OverviewLayout& density){
    setShortScreen(density.compact);
    body_->setContentsMargins(density.inset,density.inset,density.inset,density.inset);
    body_->setSpacing(density.compact?UiTheme::Spacing2:UiTheme::Spacing3);
}
void OverviewAccessCheck::paginate(){
    const int pages=qMax(1,(int(cards_.size())+pageSize_-1)/pageSize_);pageIndex_=qBound(0,pageIndex_,pages-1);
    for(int i=0;i<cards_.size();++i)cards_[i].second->setVisible(i/pageSize_==pageIndex_);
    pageTools_->setVisible(pages>1);pageCount_->setText(QString::number(pageIndex_+1)+"/"+QString::number(pages));
}
void OverviewAccessCheck::refresh(){
    const auto* session=controller_->connectivity()->accessCheck();const auto value=session->result(selected_);const bool running=session->running();
    const bool enabled=!controller_->state().exiting&&!controller_->state().readOnly;
    for(const auto& [id,card]:cards_){const auto item=session->result(id);QString text="—",tone;
        if(item.phase==AccessCheckPhase::Queued)text=QCoreApplication::translate("OverviewAccessCheck","Queued");
        else if(item.phase==AccessCheckPhase::Current||item.phase==AccessCheckPhase::Direct||item.phase==AccessCheckPhase::Node)text="…";
        else if(item.phase==AccessCheckPhase::Cancelled)text=QCoreApplication::translate("OverviewAccessCheck","Cancelled");
        else if(item.outcome==AccessCheckOutcome::Available){text=QString::number(item.elapsedMs)+" ms";tone="success";}
        else if(item.phase==AccessCheckPhase::Finished){text=QCoreApplication::translate("OverviewAccessCheck","Failed");tone="error";}
        card->present(text,tone,enabled&&!running);
    }
    UiText::set(all_,"text",running?localized("OverviewAccessCheck","Cancel testing"):localized("OverviewAccessCheck","Test all"));all_->setEnabled(enabled&&!cards_.isEmpty());
}
}
