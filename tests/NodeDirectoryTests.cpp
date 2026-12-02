#include "profile/NodeDirectoryReader.h"
#include "app/NodeDirectorySession.h"
#include "common/AtomicFile.h"
#include <QtTest>
#include <QTemporaryDir>
#include <QDir>
#include <QSemaphore>
#include <atomic>
using namespace banapig;
class NodeDirectoryTests:public QObject {
    Q_OBJECT
private slots:
    void savedNodesAndProvidersArePrivateAndIndependent() {
        QTemporaryDir temp; QVERIFY(QDir().mkpath(temp.path()+"/work/cache"));
        QVERIFY(writeAtomic(temp.path()+"/work/config.yaml",
            "proxies: [{name: Inline, type: ss, server: private.example, password: hidden-secret}]\n"
            "proxy-providers: {remote: {path: cache/nodes.yaml}}\n"
            "proxy-groups: [{name: Choice, type: select, proxies: [Inline], use: [remote]}]\n").ok);
        QVERIFY(writeAtomic(temp.path()+"/work/cache/nodes.yaml","proxies: [{name: Saved, type: vless, uuid: private-uuid}]\n").ok);
        const auto saved=readNodeDirectory(temp.path(),"profile","version");
        QVERIFY(saved.available); QVERIFY(saved.complete); QCOMPARE(saved.profileId,QString("profile"));
        QCOMPARE(saved.entries.value("Choice").members,QStringList({"Inline","Saved"}));
        QVERIFY(saved.entries.value("Choice").group); QCOMPARE(saved.entries.value("Saved").type,QString("Vless"));
        const auto presentation=saved.entries.keys().join(',')+saved.error;
        QVERIFY(!presentation.contains("private")); QVERIFY(!presentation.contains("hidden-secret"));
        QVERIFY(!saved.entries.value("GLOBAL").members.contains("GLOBAL"));
    }
    void missingAndEscapingProvidersRemainIncomplete() {
        QTemporaryDir temp; QVERIFY(QDir().mkpath(temp.path()+"/work"));
        QVERIFY(writeAtomic(temp.path()+"/secret.yaml","proxies: [{name: Outside, type: ss}]\n").ok);
        for(const auto& path:QStringList{"../secret.yaml","missing.yaml","https://private.example/secret","C:/private.yaml"}) {
            const auto config=QString("proxy-providers: {r: {path: '%1'}}\nproxy-groups: [{name: Choice, type: select, use: [r]}]\n").arg(path);
            QVERIFY(writeAtomic(temp.path()+"/work/config.yaml",config.toUtf8()).ok);
            const auto saved=readNodeDirectory(temp.path(),"profile","version");
            QVERIFY(saved.available); QVERIFY(!saved.complete); QVERIFY(!saved.entries.contains("Outside"));
            QVERIFY(!saved.error.isEmpty()); QVERIFY(!saved.error.contains(path));
        }
        QVERIFY(writeAtomic(temp.path()+"/work/config.yaml","[malformed").ok);
        const auto failed=readNodeDirectory(temp.path(),"profile","version"); QVERIFY(!failed.available); QVERIFY(failed.entries.isEmpty());
    }
    void longIdentityIsNeverTruncatedAndComplexFilterIsExplicitlyPartial() {
        QTemporaryDir temp;QVERIFY(QDir().mkpath(temp.path()+"/work"));
        const QString valid(500,'a'),invalid(520,'a');
        const auto config=QString("proxies: [{name: '%1', type: ss}, {name: '%2', type: ss}]\nproxy-groups: [{name: Filtered, type: select, include-all: true, filter: 'a.*'}]\n").arg(valid,invalid);
        QVERIFY(writeAtomic(temp.path()+"/work/config.yaml",config.toUtf8()).ok);
        const auto saved=readNodeDirectory(temp.path(),"p","v");QVERIFY(saved.available);QVERIFY(!saved.complete);
        QVERIFY(saved.entries.contains(valid));QVERIFY(!saved.entries.contains(invalid));QVERIFY(!saved.entries.contains(valid.left(256)));
        QVERIFY(saved.entries.value("Filtered").members.isEmpty());QVERIFY(saved.entries.value("GLOBAL").members.contains(valid));
    }
    void latestRequestWinsAndDestructionIsSafe() {
        std::atomic_int calls=0,active=0,maximum=0; QSemaphore release;
        const auto reader=[&](const QString&,const QString& id,const QString& version) {
            ++calls; const int concurrency=++active; maximum.store(qMax(maximum.load(),concurrency));
            if(id=="a")release.acquire();
            NodeDirectory result; result.profileId=id;result.version=version;result.available=true;result.complete=true;
            --active; return result;
        };
        auto* session=new NodeDirectorySession(reader);
        QStringList published; connect(session,&NodeDirectorySession::changed,this,[&] { if(session->snapshot().available)published.append(session->snapshot().profileId); });
        session->configure("root","a","1");QTRY_COMPARE(calls.load(),1);
        session->configure("root","b","1");session->configure("root","c","2");
        QCOMPARE(calls.load(),1); QVERIFY(!session->snapshot().available);
        release.release();QTRY_VERIFY(session->snapshot().available);QCOMPARE(session->snapshot().profileId,QString("c"));
        QCOMPARE(calls.load(),2);QCOMPARE(maximum.load(),1);QCOMPARE(published,QStringList{"c"});
        session->configure("root","a","3");QTRY_COMPARE(active.load(),1);delete session;release.release();QTRY_COMPARE(active.load(),0);
    }
};
QTEST_GUILESS_MAIN(NodeDirectoryTests)
#include "NodeDirectoryTests.moc"
