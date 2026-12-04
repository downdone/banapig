// CONTRACT owner=app layer=app
// invariant: explicit queue has at most 24 targets and three active sessions
// forbidden: implicit checks, result reuse across context identities, or late completion after cancellation
// lifecycle: owned sessions retire on target replacement; cancellation keeps completed evidence
// tests: access_check_tests
// spec: docs/adr/0093-overview-quick-controls.md
#include "AccessCheckBatch.h"
#include <algorithm>
namespace banapig {
AccessCheckBatch::AccessCheckBatch(SessionFactory factory,QObject* parent):QObject(parent),factory_(std::move(factory)){}
void AccessCheckBatch::configure(const QList<WebsiteTarget>& targets){
    if(targets_==targets||!factory_)return;
    QJsonArray definitions;for(const auto& target:targets)definitions.append(target.toJson());
    if(!validateWebsiteTargets(definitions).ok)return;
    cancel();stopping_=true;sessions_.clear();targets_=targets;cancelled_.clear();
    for(const auto& target:targets_){
        auto session=factory_();if(!session)continue;session->setContext(context_);
        connect(session.get(),&AccessCheckSession::changed,this,[this,id=target.id]{
            if(stopping_)return;
            const auto phase=sessions_.at(id)->result().phase;
            if(phase==AccessCheckPhase::Finished||phase==AccessCheckPhase::Cancelled){active_.remove(id);dispatch();}
            emit changed();
        });sessions_.emplace(target.id,std::move(session));
    }
    stopping_=false;emit changed();
}
void AccessCheckBatch::setContext(AccessCheckContext context){
    if(context_==context)return;cancel();stopping_=true;context_=std::move(context);cancelled_.clear();
    for(auto& [id,session]:sessions_)session->setContext(context_);
    stopping_=false;emit changed();
}
void AccessCheckBatch::start(const QString& id){
    if(running()||!sessions_.contains(id))return;cancelled_.remove(id);queue_.append(id);dispatch();
}
void AccessCheckBatch::startAll(){
    if(running())return;cancelled_.clear();for(const auto& target:targets_)if(sessions_.contains(target.id))queue_.append(target.id);dispatch();
}
void AccessCheckBatch::cancel(){
    stopping_=true;for(const auto& id:queue_)cancelled_.insert(id);queue_.clear();
    const auto active=active_;active_.clear();for(const auto& id:active)sessions_.at(id)->cancel(true);
    stopping_=false;emit changed();
}
const AccessCheckSession* AccessCheckBatch::session(const QString& id)const{const auto found=sessions_.find(id);return found==sessions_.end()?nullptr:found->second.get();}
AccessCheckResult AccessCheckBatch::result(const QString& id)const{
    const auto found=sessions_.find(id);if(found==sessions_.end())return {};
    auto value=found->second->result();
    for(const auto& target:targets_)if(target.id==id){value.target=target;break;}
    if(queue_.contains(id)){value.phase=AccessCheckPhase::Queued;value.outcome=AccessCheckOutcome::None;}
    else if(cancelled_.contains(id)){value.phase=AccessCheckPhase::Cancelled;value.outcome=AccessCheckOutcome::None;}
    return value;
}
void AccessCheckBatch::dispatch(){
    if(stopping_||dispatching_)return;dispatching_=true;
    // start()本身会发Idle与Current；只有终态释放槽位，避免同步信号突破并发上限。
    while(active_.size()<3&&!queue_.isEmpty()){
        const auto id=queue_.takeFirst();active_.insert(id);cancelled_.remove(id);
        const auto target=std::find_if(targets_.cbegin(),targets_.cend(),[&](const auto& item){return item.id==id;});
        sessions_.at(id)->start(*target);
        if(!sessions_.at(id)->running())active_.remove(id);
    }
    dispatching_=false;emit changed();
}
}
