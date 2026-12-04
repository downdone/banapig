// CONTRACT owner=app layer=app
// invariant: each result proves only its target and explicit current/direct/node path
// forbidden: guessing a global network failure or performing configuration writes
// lifecycle: one serial bounded request; generation and QPointer guard all callbacks
// tests: access_check_tests
// spec: docs/adr/0093-overview-quick-controls.md
#include "AccessCheckSession.h"
#include "profile/SubscriptionDownloader.h"
#include "domain/Validation.h"
#include <QPointer>
#include <QUrl>

namespace banapig {
AccessCheckSession::AccessCheckSession(NodeProbe probe,QObject* parent,DownloadFactory factory):QObject(parent),
    nodeProbe_(std::move(probe)),factory_(factory?std::move(factory):[]{return std::make_unique<SubscriptionDownloader>();}){}
AccessCheckSession::~AccessCheckSession(){++generation_;if(cancelNode_)cancelNode_();if(downloader_)downloader_->cancel();}
bool AccessCheckSession::running()const{return result_.phase==AccessCheckPhase::Current||result_.phase==AccessCheckPhase::Direct||result_.phase==AccessCheckPhase::Node;}
void AccessCheckSession::cancel(bool preserveResult){
    const bool wasRunning=running();
    ++generation_;const auto cancel=std::move(cancelNode_);if(cancel)cancel();
    // DNS也可能在取消后迟到；换新下载器，避免新检查被旧downloading标志阻塞。
    if(auto* old=downloader_.release()){old->cancel();old->deleteLater();}
    if(!preserveResult)result_={};else if(wasRunning){result_.phase=AccessCheckPhase::Cancelled;result_.outcome=AccessCheckOutcome::None;}
    emit changed();
}
void AccessCheckSession::setContext(AccessCheckContext context){if(context_==context)return;cancel();context_=std::move(context);}
void AccessCheckSession::start(const WebsiteTarget& target){
    if(running()||target.id.isEmpty()||target.id.size()>64||target.name.size()>128||!validTestUrl(target.url))return;
    cancel();result_.target=target;result_.phase=AccessCheckPhase::Current;clock_.start();const auto token=generation_;
    emit changed();if(token==generation_)download(false,token);
}
void AccessCheckSession::download(bool direct,quint64 token){
    if(token!=generation_)return;
    if(!downloader_)downloader_=factory_();
    if(!downloader_){finish(AccessCheckOutcome::Unavailable);return;}
    DownloadPolicy policy;policy.route=direct?"direct":"auto";policy.timeoutSeconds=5;
    QPointer<AccessCheckSession> guard(this);
    downloader_->download(QUrl(result_.target.url),[guard,token,direct](Result observed,QByteArray){
        if(!guard||token!=guard->generation_)return;
        const int status=observed.data.value("http_status").toInt();const bool available=observed.ok&&status>=200&&status<400;
        if(!direct){
            guard->result_.httpStatus=status;guard->result_.elapsedMs=int(guard->clock_.elapsed());
            if(available){guard->finish(AccessCheckOutcome::Available);return;}
            if(observed.ok&&status>=400&&status<=599){guard->finish(AccessCheckOutcome::Refused);return;}
            guard->result_.technical=observed.error.left(512);guard->result_.phase=AccessCheckPhase::Direct;
            emit guard->changed();if(guard&&token==guard->generation_)guard->download(true,token);
        }else{
            guard->result_.directAvailable=available;guard->probeNode(token);
        }
    },policy,0,2*1024*1024,true);
}
void AccessCheckSession::probeNode(quint64 token){
    if(token!=generation_)return;
    if(context_.node.isEmpty()||!nodeProbe_){finish(result_.directAvailable?AccessCheckOutcome::ProxyFailed:AccessCheckOutcome::Unavailable);return;}
    result_.phase=AccessCheckPhase::Node;emit changed();if(token!=generation_)return;
    const auto complete=[guard=QPointer<AccessCheckSession>(this),token](Result observed){
        if(!guard||token!=guard->generation_)return;
        guard->cancelNode_={};guard->result_.nodeAvailable=observed.ok&&observed.data.value("delay").toInt(-1)>=0;
        const auto outcome=guard->result_.nodeAvailable?
            ((guard->context_.proxyEnabled||!guard->context_.proxyKnown)?AccessCheckOutcome::CurrentPathFailed:AccessCheckOutcome::ProxyOff):
            guard->result_.directAvailable?AccessCheckOutcome::ProxyFailed:AccessCheckOutcome::Unavailable;
        guard->finish(outcome);
    };
    auto cancel=nodeProbe_(context_.node,result_.target.url,complete);
    // 同步替身可能已完成；不能给完成或新代次会话留下旧取消句柄。
    if(token==generation_&&result_.phase==AccessCheckPhase::Node)cancelNode_=std::move(cancel);
}
void AccessCheckSession::finish(AccessCheckOutcome outcome){
    // 批量仅保留小结果，不为每个已完成网站长期保留TLS连接池。
    if(auto* retired=downloader_.release())retired->deleteLater();
    result_.phase=AccessCheckPhase::Finished;result_.outcome=outcome;emit changed();
}
}
