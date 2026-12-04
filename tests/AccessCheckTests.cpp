#include "app/AccessCheckSession.h"
#include "profile/SubscriptionDownloader.h"
#include <QtTest>
#include <QTimer>
using namespace banapig;
namespace {
struct Transport {QList<Result> results;QStringList routes;QList<std::function<void()>> late;bool manual=false;};
class Download final:public SubscriptionDownloader {
public:
    explicit Download(std::shared_ptr<Transport> transport):transport_(std::move(transport)){}
    void download(const QUrl&,std::function<void(Result,QByteArray)> done,const DownloadPolicy& policy,int,qint64 maximum,bool inspect)override{
        QCOMPARE(maximum,qint64(2*1024*1024));QVERIFY(inspect);QCOMPARE(policy.timeoutSeconds,5);
        transport_->routes.append(policy.route);const auto result=transport_->results.isEmpty()?Result::fail("injected missing response"):transport_->results.takeFirst();
        auto complete=[done=std::move(done),result]{done(result,{});};
        if(transport_->manual)transport_->late.append(std::move(complete));else QTimer::singleShot(0,this,std::move(complete));
    }
    void cancel()override{}
private:std::shared_ptr<Transport> transport_;
};
Result response(int status){return {true,{},{{"http_status",status}}};}
WebsiteTarget target(){return {"google","Google","https://www.google.com/","G"};}
}
class AccessCheckTests final:public QObject {
    Q_OBJECT
private slots:
    void evidenceMatrixAndNoImplicitRequests(){
        struct Case {Result current,direct;bool node,enabled;AccessCheckOutcome expected;};
        const auto failed=Result::fail("injected transport failure");
        for(const auto& sample:QList<Case>{{response(200),failed,false,false,AccessCheckOutcome::Available},
            {response(403),failed,true,true,AccessCheckOutcome::Refused},
            {failed,failed,true,false,AccessCheckOutcome::ProxyOff},
            {failed,failed,true,true,AccessCheckOutcome::CurrentPathFailed},
            {failed,response(204),false,true,AccessCheckOutcome::ProxyFailed},
            {failed,failed,false,true,AccessCheckOutcome::Unavailable}}){
            auto transport=std::make_shared<Transport>();transport->results={sample.current,sample.direct};int probes=0;
            AccessCheckSession session([&](auto,auto,Completion done){++probes;QTimer::singleShot(0,[done=std::move(done),sample]{done(sample.node?Result{true,{},{{"delay",12}}}:Result::fail("node failed"));});return []{};},nullptr,
                [transport]{return std::make_unique<Download>(transport);});
            session.setContext({"profile","node",1,sample.enabled});QTest::qWait(5);QVERIFY(transport->routes.isEmpty());QCOMPARE(probes,0);
            session.start(target());QTRY_VERIFY(!session.running());QCOMPARE(session.result().outcome,sample.expected);
            const bool shortCircuit=sample.expected==AccessCheckOutcome::Available||sample.expected==AccessCheckOutcome::Refused;
            QCOMPARE(transport->routes,shortCircuit?QStringList{"auto"}:QStringList({"auto","direct"}));QCOMPARE(probes,shortCircuit?0:1);
        }
    }
    void unknownProxyDoesNotRecommendBlindEnable(){
        auto transport=std::make_shared<Transport>();transport->results={Result::fail("offline"),Result::fail("offline")};
        AccessCheckSession session([](auto,auto,Completion done){QTimer::singleShot(0,[done=std::move(done)]{done({true,{},{{"delay",0}}});});return []{};},nullptr,[transport]{return std::make_unique<Download>(transport);});
        session.setContext({"p","n",1,false,false});session.start(target());QTRY_VERIFY(!session.running());
        QCOMPARE(session.result().outcome,AccessCheckOutcome::CurrentPathFailed);
    }
    void cancellationAndIdentityChangesDiscardLateResults(){
        auto transport=std::make_shared<Transport>();transport->manual=true;transport->results={response(200),response(200)};
        AccessCheckSession session({},nullptr,[transport]{return std::make_unique<Download>(transport);});
        session.setContext({"p","n",1,false});session.start(target());QVERIFY(session.running());session.cancel();
        transport->late.takeFirst()();QCOMPARE(session.result().phase,AccessCheckPhase::Idle);
        session.start(target());session.setContext({"p","other",1,false});transport->late.takeFirst()();QCOMPARE(session.result().outcome,AccessCheckOutcome::None);
        auto* abandoned=new AccessCheckSession({},nullptr,[transport]{return std::make_unique<Download>(transport);});
        abandoned->start(target());delete abandoned;transport->late.takeFirst()();
    }
    void invalidTargetAndAbsentNodeDoNotInventEvidence(){
        auto transport=std::make_shared<Transport>();transport->results={Result::fail("offline"),Result::fail("offline")};
        AccessCheckSession session({},nullptr,[transport]{return std::make_unique<Download>(transport);});
        auto invalid=target();invalid.url="file:///secret";session.start(invalid);QVERIFY(!session.running());QVERIFY(transport->routes.isEmpty());
        session.start(target());QTRY_VERIFY(!session.running());QCOMPARE(session.result().outcome,AccessCheckOutcome::Unavailable);QVERIFY(!session.result().nodeAvailable);
    }
    void lateNodeAndDirectCallbacksCannotCompleteNewContext(){
        auto transport=std::make_shared<Transport>();transport->manual=true;transport->results={Result::fail("offline"),Result::fail("offline")};Completion pending;int cancellations=0;
        AccessCheckSession session([&](auto,auto,Completion done){pending=std::move(done);return [&]{++cancellations;};},nullptr,[transport]{return std::make_unique<Download>(transport);});
        session.setContext({"p","n",1,true});session.start(target());transport->late.takeFirst()();QCOMPARE(session.result().phase,AccessCheckPhase::Direct);
        transport->late.takeFirst()();QCOMPARE(session.result().phase,AccessCheckPhase::Node);session.setContext({"p","n",2,true});QCOMPARE(cancellations,1);
        pending({true,{},{{"delay",10}}});QCOMPARE(session.result().phase,AccessCheckPhase::Idle);
    }
};
QTEST_GUILESS_MAIN(AccessCheckTests)
#include "AccessCheckTests.moc"
