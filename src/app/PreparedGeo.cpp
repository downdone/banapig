// CONTRACT owner=app layer=app
// invariant: sequential downloads stage candidate files before real core validation; no active/default writes
// forbidden: perform file/YAML work on UI thread, log URLs, or call a dead receiver
// lifecycle: child QObject guards callbacks; worker results and cancellation are checked before every next phase
// tests: geo_dependency_tests
// spec: docs/design/banapig-ui-ux-program.md
#include "PreparedGeo.h"
#include "profile/GeoDependencies.h"
#include "common/Async.h"
#include <QObject>
#include <QPointer>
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
    bool stop() {if(cancelled_&&cancelled_()){finish(Result::fail("Geo依赖准备已取消"));return true;}return false;}
    void finish(Result result) {auto done=std::move(done_);deleteLater();if(done)done(result);}
    void next() {
        if(stop())return;if(queue_.isEmpty()){finish({});return;}
        const auto dependency=queue_.takeFirst();const QPointer<GeoWork> guard(this);
        fetch_(dependency.url,[guard,dependency](Result result,QByteArray bytes){
            if(!guard)return;if(guard->stop())return;
            if(!result.ok){result.error="Geo数据下载失败："+dependency.name+"；请检查下载路径后重试";guard->finish(result);return;}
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
