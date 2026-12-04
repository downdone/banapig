#pragma once
// CONTRACT owner=app layer=app
// invariant: access evidence belongs to one explicit target and immutable runtime context
// forbidden: OS writes, implicit checks, or inferring all-browser reachability
// lifecycle: serial bounded checks; cancellation and context changes invalidate late callbacks
// tests: access_check_tests
// spec: docs/adr/0093-overview-quick-controls.md
#include "domain/WebsiteTargets.h"
#include "domain/Completion.h"
#include <QObject>
#include <QElapsedTimer>
#include <functional>
#include <memory>

namespace banapig {
class SubscriptionDownloader;
struct AccessCheckContext {
    QString profile,node;quint64 generation=0;bool proxyEnabled=false,proxyKnown=true;
    bool operator==(const AccessCheckContext&)const=default;
};
enum class AccessCheckPhase {Idle,Queued,Current,Direct,Node,Finished,Cancelled};
enum class AccessCheckOutcome {None,Available,Refused,ProxyOff,CurrentPathFailed,ProxyFailed,Unavailable};
struct AccessCheckResult {
    WebsiteTarget target;AccessCheckPhase phase=AccessCheckPhase::Idle;
    AccessCheckOutcome outcome=AccessCheckOutcome::None;
    bool directAvailable=false,nodeAvailable=false;int httpStatus=0,elapsedMs=-1;
    QString technical;
};
class AccessCheckSession final:public QObject {
    Q_OBJECT
public:
    using DownloadFactory=std::function<std::unique_ptr<SubscriptionDownloader>()>;
    using NodeProbe=std::function<std::function<void()>(const QString&,const QString&,Completion)>;
    AccessCheckSession(NodeProbe probe,QObject* parent=nullptr,DownloadFactory factory={});
    ~AccessCheckSession()override;
    void setContext(AccessCheckContext context);
    void start(const WebsiteTarget& target);
    void cancel(bool preserveResult=false);
    bool running()const;
    const AccessCheckResult& result()const{return result_;}
signals:
    void changed();
private:
    void download(bool direct,quint64 token);
    void probeNode(quint64 token);
    void finish(AccessCheckOutcome outcome);
    NodeProbe nodeProbe_;DownloadFactory factory_;AccessCheckContext context_;
    AccessCheckResult result_;std::unique_ptr<SubscriptionDownloader> downloader_;
    std::function<void()> cancelNode_;QElapsedTimer clock_;quint64 generation_=0;
};
}
