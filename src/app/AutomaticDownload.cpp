// CONTRACT owner=app layer=app
// invariant: automatic routing is sequential and only transport failures permit another route
// forbidden: OS proxy writes, guessed ports, retries of TLS/auth/content/policy failures or dead receivers
// lifecycle: parent-owned bounded three-attempt operation; cancellation remains terminal
// tests: engine
// spec: docs/design/banapig-ui-ux-program.md
#include "AutomaticDownload.h"
#include <QObject>
#include <QPointer>
namespace banapig {
namespace {
class DownloadWork final:public QObject {
public:
    DownloadWork(QObject* owner,DownloadPolicy policy,bool coreReady,DownloadAttempt attempt,std::function<void(Result,QByteArray)> done)
        :QObject(owner),policy_(std::move(policy)),attempt_(std::move(attempt)),done_(std::move(done)) {
        if(coreReady) {routes_.append("core");} routes_.append("auto");routes_.append("direct");
    }
    void next() {
        ++attempts_;auto policy=policy_;policy.route=routes_.takeFirst();const QPointer<DownloadWork> guard(this);
        attempt_(policy,[guard,route=policy.route](Result result,QByteArray bytes){
            if(!guard)return;
            const auto code=result.data.value("code").toString();
            const bool retry=code=="DOWNLOAD_FAILED"||result.data.value("route_unavailable").toBool();
            if(!result.ok&&retry&&!guard->retried_&&result.data.value("received_bytes").toDouble()>0&&guard->attempts_<3) {guard->retried_=true;guard->routes_.prepend(route);guard->next();return;}
            if(!result.ok&&retry&&guard->attempts_<3&&!guard->routes_.isEmpty()&&result.data.value("download_route").toString()!="direct") {guard->next();return;}
            auto done=std::move(guard->done_);guard->deleteLater();if(done)done(result,std::move(bytes));
        });
    }
private:
    int attempts_=0;bool retried_=false;DownloadPolicy policy_;QStringList routes_;DownloadAttempt attempt_;std::function<void(Result,QByteArray)> done_;
};
}
void automaticDownload(QObject* owner,const DownloadPolicy& requested,bool coreReady,DownloadAttempt attempt,std::function<void(Result,QByteArray)> done) {
    (new DownloadWork(owner,requested,coreReady,std::move(attempt),std::move(done)))->next();
}
}
