// CONTRACT owner=app layer=app
// invariant: sequential downloads stage candidate files before real core validation; no active/default writes
// forbidden: perform file/YAML work on UI thread, log URLs, or call a dead receiver
// lifecycle: child QObject guards callbacks; worker results and cancellation are checked before every next phase
// tests: geo_dependency_tests
// spec: docs/design/banapig-ui-ux-program.md
#include "PreparedGeo.h"
#include "domain/LocalizedText.h"
#include "profile/GeoDependencies.h"
#include "common/Async.h"
#include <QObject>
#include <QPointer>
#include <QNetworkReply>
#include <QHash>
namespace banapig {
namespace {
class GeoWork final : public QObject {
public:
    GeoWork(QObject* owner,QString config,QString work,GeoFetch fetch,std::function<bool()> cancelled,Completion done)
        :QObject(owner),config_(std::move(config)),work_(std::move(work)),fetch_(std::move(fetch)),cancelled_(std::move(cancelled)),done_(std::move(done)){}
    void start() {
        if(stop())return;
        runTask(this,[config=config_,work=work_]{return planGeoDependencies(config,work);},[this](GeoDependencyPlan plan){
            if(stop())return;if(!plan.result.ok){finish(plan.result);return;}queue_=std::move(plan.missing);next();
        });
    }
private:
    bool stop() {if(cancelled_&&cancelled_()){auto failure=Result::fail(localized("PreparedGeo","Geo dependency preparation cancelled"));failure.data.insert("cancelled",true);finish(failure);return true;}return false;}
    void finish(Result result) {auto done=std::move(done_);deleteLater();if(done)done(result);}
    void next() {
        if(stop())return;if(queue_.isEmpty()){finish({});return;}
        const auto dependency=queue_.takeFirst();const QPointer<GeoWork> guard(this);
        fetch_(dependency.url,[guard,dependency](Result result,QByteArray bytes){
            if(!guard)return;if(guard->stop())return;
            if(!result.ok){static const QHash<int,QString> causes{{QNetworkReply::TimeoutError,"Request timed out"},{QNetworkReply::HostNotFoundError,"DNS resolution failed"},{QNetworkReply::ConnectionRefusedError,"Destination connection refused"},{QNetworkReply::RemoteHostClosedError,"The peer closed the connection"},{QNetworkReply::SslHandshakeFailedError,"TLS or certificate validation failed"},{QNetworkReply::ProxyConnectionRefusedError,"Proxy connection refused"},{QNetworkReply::ProxyTimeoutError,"Proxy connection timed out"}};
                const auto route=result.data.value("download_route").toString();
                const auto label=route=="direct"?QString("Direct"):route=="system"?QString("System proxy"):route=="custom"?QString("Custom proxy"):route=="core"?QString("Application core"):QString("Selected path");
                const int status=result.data.value("http_status").toInt();
                const auto cause=status>=400&&status<=599?QString("HTTP %1").arg(status):causes.value(result.data.value("transport_error").toInt(-1),"Network request failed");
                // 组合串以英文技术原文为参数保存源与事实，切语言后可整条重绘，无需为 label/cause 另建翻译键。
                auto failure=Result::fail(localized("PreparedGeo","Geo download failed: %1 · %2 · %3; change the download path and retry").arg(dependency.name).arg(label).arg(cause));
                failure.data=result.data;guard->finish(failure);return;}
            runTask(guard.data(),[work=guard->work_,name=dependency.name,bytes=std::move(bytes)]{return writeGeoDependency(work,name,bytes);},[guard](Result written){
                if(!guard||guard->stop())return;if(!written.ok){guard->finish(written);return;}guard->next();
            });
        });
    }
    QString config_,work_;GeoFetch fetch_;std::function<bool()> cancelled_;Completion done_;QVector<GeoDependency> queue_;
};
}
void prepareGeo(QObject* owner,const QString& config,const QString& work,GeoFetch fetch,std::function<bool()> cancelled,Completion done) {
    (new GeoWork(owner,config,work,std::move(fetch),std::move(cancelled),std::move(done)))->start();
}
}
