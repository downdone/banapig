// CONTRACT owner=main
// invariant: ordinary startup never enables isolated qualification or bypasses single-instance activation
// forbidden: writing user OS state from smoke or measurement startup
// lifecycle: QApplication owns composition; exit waits for Controller cleanup
// tests: gui_smoke, protocol_tests
// spec: docs/architecture.md
#include <QCoreApplication>
#include "app/AppController.h"
#include "app/InstallerCommand.h"
#include "platform/Distribution.h"
// 构造 AppController 需要这些参数类型的完整定义（默认实参的空 unique_ptr 也要可析构）。
#include "platform/GlobalHotkeys.h"
#include "profile/SubscriptionDownloader.h"
#include "profile/WebDavClient.h"
#include "common/AtomicFile.h"
#include "common/Translation.h"
#include "ui/MainWindow.h"
#include "ui/SmokeRunner.h"
#include "ui/TrayController.h"
#include "ui/GuiHost.h"
#include "ui/WidgetStyle.h"
#include "ui/UiTheme.h"
#include "app/ProtocolInbox.h"
#include "ui/ProtocolImportQueue.h"
#include "qualification/QualificationRun.h"
#include <QApplication>
#include <QFont>
#include <QCommandLineParser>
#include <QDir>
#include <QLockFile>
#include <QMessageBox>
#include <QPointer>
#include <QSessionManager>
#include <QStandardPaths>
#include <QThreadPool>
#include <QTimer>
#include <QElapsedTimer>
#include <QJsonDocument>
#include <QJsonArray>
#include <QKeyEvent>
#include <QLineEdit>
#include <QSslSocket>
#include <QStackedWidget>
#include <functional>
#include <cstdio>
#include <string_view>

int main(int argc, char** argv) {
    if(argc>1&&(std::string_view(argv[1])=="--installer-options"||std::string_view(argv[1])=="--installer-clear-data"))
        return banapig::runInstallerCommand(argc,argv);
    // Version probes must not initialize a GUI or show Qt's no-console message box.
    if(argc==2&&(std::string_view(argv[1])=="--version"||std::string_view(argv[1])=="-v")) {
        std::fputs("Banapig " BANAPIG_VERSION "\n",stdout);return 0;
    }
    QElapsedTimer startup; startup.start();
#ifdef Q_OS_WIN
    // Choose Qt's gray-scale FreeType rasterizer before QPA initializes. Explicit
    // platform choices (including offscreen tests) retain their precedence.
    if (!qEnvironmentVariableIsSet("QT_QPA_PLATFORM"))
        qputenv("QT_QPA_PLATFORM", "windows:fontengine=freetype");
#endif
    QApplication app(argc, argv);
    if(!banapig::Translation::instance().setLanguage("system"))return 7;
    banapig::WidgetStyle::install();
    app.setApplicationName("Banapig"); app.setOrganizationName("Banapig"); app.setApplicationVersion(BANAPIG_VERSION); app.setQuitOnLastWindowClosed(false);
    app.setWindowIcon(banapig::TrayController::icon());
    QCommandLineParser parser; parser.setApplicationDescription(QCoreApplication::translate("main","Banapig — proxy and tunnel in one place")); parser.addHelpOption(); parser.addVersionOption();
    parser.addOption({"silent", "Start in the tray when a profile is available"});
    parser.addOption({"import-url","Review a banapig:// subscription link without downloading until confirmed","link"});
    parser.addOption({"data-dir", "Explicit isolated data directory", "path"});
    parser.addOption({"smoke-test", "UI smoke test with no automatic core/proxy/autostart changes"});
    parser.addOption({"screenshots-dir", "Write smoke-test page screenshots", "path"});
    parser.addOption({"runtime-report", "Write smoke-test runtime readiness and TLS report", "path"});
    parser.addOption({"qualification-seconds", "Isolated qualification run (1..604800 seconds), blocks OS writes", "seconds"});
    parser.addOption({"qualification-report", "Atomic numeric qualification JSON report", "path"});
    parser.addOption({"qualification-gui", "Retain GUI during qualification instead of lightweight tray idle"}); parser.process(app);
    const bool smoke = parser.isSet("smoke-test");
    const auto importLink=parser.value("import-url"); if (parser.isSet("import-url")&&(!banapig::parseProtocolLink(importLink).ok||app.arguments().size()!=3||app.arguments()[1]!="--import-url")) { QMessageBox::warning(nullptr,"Banapig",QCoreApplication::translate("main","Invalid import link; link activation cannot include other command-line options")); return 4; }
    const bool qualification = parser.isSet("qualification-seconds"); bool validSeconds=false; const int seconds=parser.value("qualification-seconds").toInt(&validSeconds);
    const auto root = QDir::cleanPath(parser.isSet("data-dir") ? QFileInfo(parser.value("data-dir")).absoluteFilePath() : QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + "/Banapig");
    const auto installation=banapig::distribution::managedRoot(std::filesystem::path(QCoreApplication::applicationFilePath().toStdWString()));
    if(!installation.empty()&&(QFileInfo::exists(QString::fromStdWString((installation/L"config/data-removal.dat").wstring()))||QFileInfo::exists(QString::fromStdWString((installation/L"config/data-removal.json").wstring())))) {
        QMessageBox::warning(nullptr,QCoreApplication::translate("main","Data cleanup is incomplete"),QCoreApplication::translate("main","Run the uninstaller again to finish cleanup before installing or starting the application"));return 4;
    }
    if (qualification && (smoke || !parser.isSet("data-dir") || !parser.isSet("qualification-report") || !validSeconds || seconds<1 || seconds>604800 ||
        QFileInfo::exists(parser.value("qualification-report")) || QFileInfo::exists(parser.value("qualification-report")+".samples.jsonl") ||
        !QDir(root).entryList(QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden).isEmpty())) return 4;
    if (!QDir().mkpath(root)) { QMessageBox::critical(nullptr, "Banapig", QCoreApplication::translate("main","Could not create the data directory")); return 2; }
    QLockFile lock(root + "/instance.lock"); lock.setStaleLockTime(0);
    if (!lock.tryLock(0)) { if (!importLink.isEmpty()) { int forwarded=3; banapig::ProtocolInbox::forward(&app,root,importLink,[&](banapig::Result result) { forwarded=result.ok?0:3; if (!result.ok) QMessageBox::warning(nullptr,"Banapig",result.error); app.quit(); }); app.exec(); return forwarded; } if (!smoke && !qualification) { int forwarded=3; banapig::ProtocolInbox::forwardActivation(&app,root,[&](banapig::Result r) { forwarded=r.ok?0:3; app.quit(); }); app.exec(); return forwarded; } return 3; }
    banapig::ProtocolInbox protocolInbox; if (!smoke&&!qualification) { const auto inbox=protocolInbox.listen(root); if (!inbox.ok) { QMessageBox::warning(nullptr,"Banapig",inbox.error); return 3; } }
    QThreadPool::globalInstance()->setMaxThreadCount(2);
    banapig::AppController controller(root, smoke, nullptr, qualification ? banapig::createMeasurementPlatform() : nullptr);
    if (!importLink.isEmpty()) controller.suppressAutomaticStartup();
    QObject::connect(&controller,&banapig::AppController::stateChanged,&app,[&controller] { banapig::Translation::instance().setLanguage(controller.settings().language);banapig::UiTheme::setPreferences(controller.settings().appearance,controller.settings().textScale,controller.settings().uiDensity); });
    banapig::TrayController tray(&controller);
    banapig::GuiHost gui(&controller, !smoke && tray.available());
    QObject::connect(&protocolInbox,&banapig::ProtocolInbox::activated,&gui,[&gui] { gui.show(); });
    banapig::ProtocolImportQueue imports(&controller,&gui); QObject::connect(&protocolInbox,&banapig::ProtocolInbox::received,&imports,[&imports](const QString& link) { const auto accepted=imports.enqueue(link); if (!accepted.ok) QMessageBox::warning(nullptr,"Banapig",accepted.error); }); if (!importLink.isEmpty()) imports.enqueue(importLink);
    std::unique_ptr<banapig::QualificationRun> measurement;
    bool smokeUiOk = true;
    QJsonArray smokePages;
    auto showWindow = [&] { gui.show(); };
    QObject::connect(&tray, &banapig::TrayController::showWindow, &app, showWindow);
    QObject::connect(&tray, &banapig::TrayController::showPage, &app, [&](int page) { gui.show(page); });
    QObject::connect(&tray, &banapig::TrayController::showRoute, &app, [&](banapig::Route route) { gui.show(route); });
    QObject::connect(&tray, &banapig::TrayController::showSettingsTask, &gui, &banapig::GuiHost::showSettingsTask);
    QObject::connect(&tray, &banapig::TrayController::exitRequested, &app, [&] { gui.requestExit(); });
    QObject::connect(&controller,&banapig::AppController::openPageRequested,&app,[&](int page) { gui.show(page); });
    QObject::connect(&controller, &banapig::AppController::exitReady, &app, &QApplication::quit);
    QObject::connect(&app, &QGuiApplication::commitDataRequest, &controller, [&controller](QSessionManager&) { controller.requestExit(); });
    QObject::connect(&controller, &banapig::AppController::initialized, &app, [&] {
        if (qualification) { measurement=std::make_unique<banapig::QualificationRun>(&controller,&gui,&tray,parser.value("qualification-report"),seconds,parser.isSet("qualification-gui")); measurement->start(startup.elapsed()); return; }
        if (smoke || !tray.available() || controller.profiles().isEmpty() || controller.settings().activeProfile.isEmpty() || !controller.state().lastError.isEmpty() ||
            !(parser.isSet("silent") || controller.settings().silentStart)) {
            if (smoke) gui.show(controller.settings().startupPage);
            else gui.show();
        }
        if (smoke) {
            const auto output = parser.value("screenshots-dir"); if (!output.isEmpty()) QDir().mkpath(output);
            // 切页、校验、截图、写清单由 SmokeRunner 串行完成；写文件由这里注入，界面层不依赖存储层。
            auto* runner = new banapig::SmokeRunner(&gui, {output, parser.value("runtime-report"),
                static_cast<quint64>(startup.elapsed()),
                [&controller](const QString& path, const QByteArray& bytes) { return banapig::writeAtomic(path, bytes); }}, &app);
            QObject::connect(runner, &banapig::SmokeRunner::finished, &app, [&](bool ok) { smokeUiOk = ok; controller.requestExit(); });
            QTimer::singleShot(250,&app,[runner] { runner->start(); });
        }
    });
    controller.initialize(!smoke && !qualification); const int result = app.exec();
    gui.dispose();
    QThreadPool::globalInstance()->waitForDone();
    if (smoke && !smokeUiOk) return 6;
    return qualification && (!measurement || !measurement->succeeded()) ? 5 : result;
}
