#include "app/ListenerObservation.h"
#include <QtTest>
#include <QSemaphore>

using namespace banapig;
class ListenerObservationTests : public QObject {
    Q_OBJECT
private slots:
    void ownedReleasedAndUnknown() {
        bool owned = true;
        bool fail = false;
        ListenerObservation observer([&](qint64 pid, int port) {
            if (pid != 42 || port != 7890) return Result::fail("wrong owner");
            return fail ? Result::fail("unreadable") : Result{true, {}, {{"owned", owned}}};
        });
        observer.follow(42, 7890);
        QTRY_COMPARE(observer.state(), ListenerState::Owned);
        QCOMPARE(observer.port(),7890);
        owned = false; // original process no longer owns it, including external reuse
        observer.refresh();
        QTRY_COMPARE(observer.state(), ListenerState::Released);
        fail = true;
        QSignalSpy changed(&observer, &ListenerObservation::changed);
        observer.refresh();
        QTRY_VERIFY(changed.size() >= 2);
        QCOMPARE(observer.state(), ListenerState::Unknown);
    }
    void exitObservationRejectsLatePortOwnership() {
        auto gate=std::make_shared<QSemaphore>();
        ListenerObservation observer([gate](qint64,int) {
            gate->acquire();
            return Result{true,{},{{"owned",true}}};
        });
        observer.follow(42,7890);
        observer.ownerExited();
        QCOMPARE(observer.state(),ListenerState::Released);
        gate->release();
        QTest::qWait(100);
        QCOMPARE(observer.state(),ListenerState::Released);
    }
    void lateResultCannotRevivePreviousSession() {
        auto gate = std::make_shared<QSemaphore>();
        ListenerObservation observer([gate](qint64 pid, int) {
            if (pid == 1) gate->acquire();
            return Result{true, {}, {{"owned", pid == 1}}};
        });
        observer.follow(1, 7890);
        observer.follow(2, 7890);
        QTRY_COMPARE(observer.state(), ListenerState::Released);
        gate->release();
        QTest::qWait(100);
        QCOMPARE(observer.state(), ListenerState::Released);
    }
};
QTEST_GUILESS_MAIN(ListenerObservationTests)
#include "ListenerObservationTests.moc"
