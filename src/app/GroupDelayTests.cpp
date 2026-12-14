// CONTRACT owner=app layer=app
// invariant: group results belong to the explicit tested group and generation
// forbidden: late group measurements overwriting a newer selection
// lifecycle: bounded request set is cancelled when its owning run ends
// tests: home_probe_tests, engine
// spec: docs/architecture.md
#include "GroupDelayTests.h"
#include "diagnostics/Diagnostics.h"
#include <QCoreApplication>
#include <QNetworkReply>
#include <QTimer>

namespace banapig {
void GroupDelayTests::start(QString group,QStringList members,QString url) {
    cancel();
    members.removeAll(QString()); members.removeDuplicates();
    // Empty group denotes the full runtime catalog. Concurrency still stays bounded in dispatch().
    queue_=group.isEmpty()?std::move(members):members.mid(0,500); total_=queue_.size(); completed_=0;
    group_=std::move(group); url_=std::move(url); cancelled_=false;
    emit changed(); dispatch();
}
void GroupDelayTests::cancel() {
    const bool wasRunning=running();
    ++generation_; queue_.clear(); const auto requests=requests_; requests_.clear();
    if (wasRunning) cancelled_=true;
    for (const auto& reply:requests) if (reply) reply->abort();
    if (wasRunning) emit changed();
}
void GroupDelayTests::dispatch() {
    const auto token=generation_;
    while (requests_.size()<12 && !queue_.isEmpty()) {
        const auto member=queue_.takeFirst(); requests_.insert(member,{});
        auto* reply=api_->delay(member,[this,member,token,guard=QPointer<GroupDelayTests>(this)](Result response) {
            if (!guard || token!=generation_) return;
            requests_.remove(member); ++completed_;
            const auto value=response.data.value("delay");
            const int delay=response.ok && value.isDouble() && value.toInt(-1)>0 ? value.toInt() : -1;
            QString error;
            if (delay<=0) {
                const auto source=response.data.value("timeout_source").toString();
                if (source=="target") error=QCoreApplication::translate("GroupDelayTests","Test target timed out. Try another node or test URL.");
                else if (source=="local_api") error=QCoreApplication::translate("GroupDelayTests","Core API did not respond in time. Wait and retry.");
                else error=Diagnostics::redact(response.error.isEmpty()?QString("Latency test failed"):response.error).left(512);
            }
            emit result(member,delay,error,url_); emit changed();
            QTimer::singleShot(0,this,[this,token] { if (token==generation_) dispatch(); });
        },5000,url_);
        if (token==generation_ && requests_.contains(member)) requests_[member]=reply;
        if (token!=generation_) return;
    }
    emit changed();
}
}
