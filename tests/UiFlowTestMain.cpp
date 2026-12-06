#include <QtTest>
#include <QApplication>
#include "common/Translation.h"
int runFlatWorkspaceTests(int argc,char** argv);
int runSettingsDnsTests(int argc,char** argv);
#ifdef Q_OS_WIN
int runWindowResizeTests(int argc,char** argv);
#endif
int main(int argc,char** argv) {
    const auto suite=qgetenv("BANAPIG_UI_SUITE");
    QTEST_MAIN_SETUP()
    // This suite asserts Chinese UI text independently of the host language.
    if(!banapig::Translation::instance().setLanguage("zh_CN"))return 3;
    if(suite.isEmpty()||suite=="flat")return runFlatWorkspaceTests(argc,argv);
    if(suite=="dns")return runSettingsDnsTests(argc,argv);
#ifdef Q_OS_WIN
    if(suite=="resize")return runWindowResizeTests(argc,argv);
#endif
    qWarning("Unknown UI flow test suite");return 2;
}
