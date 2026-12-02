#include "app/AppController.h"
#include "domain/Validation.h"
#include "profile/SubscriptionDownloader.h"
#include "profile/WebDavClient.h"
#include "platform/GlobalHotkeys.h"
#include "platform/windows/WindowFrameTestSupport.h"
#include "ui/MainWindow.h"
#include <QtTest>
using namespace banapig;
class WindowResizeTests final:public QObject {
    Q_OBJECT
private slots:
    void nativeFrameKeepsEightResizeRegionsAcrossRestore() {
        QTemporaryDir dir; AppController controller(dir.path(),true);
        MainWindow window(&controller);window.resize(1040,720);window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        QVERIFY(window.property("nativeResizeReady").toBool());
        const auto original=window.geometry();
        const auto normal=test::probeWindowFrame(window.winId());
        QVERIFY(normal.resizable);QVERIFY(!normal.nativeCaption);
        QCOMPARE(normal.hits,QVector<int>({10,11,12,15,13,14,16,17,1}));
        QCOMPARE(window.geometry(),original);
        window.showMaximized();QTRY_VERIFY(window.isMaximized());
        for(const auto hit:test::probeWindowFrame(window.winId()).hits)QVERIFY(hit<10||hit>17);
        window.showNormal();QTRY_VERIFY(!window.isMaximized());
        QCOMPARE(test::probeWindowFrame(window.winId()).hits,normal.hits);
        QCOMPARE(window.geometry(),original);
        window.showFullScreen();QTRY_VERIFY(window.isFullScreen());
        for(const auto hit:test::probeWindowFrame(window.winId()).hits)QVERIFY(hit<10||hit>17);
        window.showNormal();QTRY_VERIFY(!window.isFullScreen());
        QCOMPARE(test::probeWindowFrame(window.winId()).hits,normal.hits);
        window.hide();window.show();QVERIFY(QTest::qWaitForWindowExposed(&window));
        QCOMPARE(test::probeWindowFrame(window.winId()).hits,normal.hits);
    }
};
int runWindowResizeTests(int argc,char** argv) {WindowResizeTests test;QTEST_SET_MAIN_SOURCE_PATH return QTest::qExec(&test,argc,argv);}
#include "WindowResizeTests.moc"
