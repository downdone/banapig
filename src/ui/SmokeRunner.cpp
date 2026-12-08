#include "SmokeRunner.h"
#include "TrayController.h"
#include <QImage>
#include "GuiHost.h"
#include "MainWindow.h"
#include "Route.h"
#include "ViewIds.h"
#include "ContainerBinding.h"
#include <QApplication>
#include <QScrollArea>
#include <QCryptographicHash>
#include <QBuffer>
#include <QDir>
#include <QJsonDocument>
#include <QKeyEvent>
#include <QLineEdit>
#include <QStackedWidget>
#include <QSslSocket>
#include <QTimer>

namespace banapig {
namespace {
constexpr int kPageSettleMs = 80;
constexpr int kPageGapMs = 100;
constexpr int kFirstPageDelayMs = 250;
} // namespace

SmokeRunner::SmokeRunner(GuiHost* gui, Options options, QObject* parent)
    : QObject(parent), gui_(gui), options_(std::move(options)) {}

const QVector<SmokeRunner::Unit>& SmokeRunner::units() {
    // 目的地与历史入口均登记；smoke-units.json 单独验证实际 view/area，避免别名重复掩盖遗漏。
    static const QVector<Unit> list{
        {Route{ViewIds::Home}, "view:home"},
        {Route{ViewIds::Profiles}, "view:profiles"},
        {Route{ViewIds::Home, kNoCategory, HomeAnchor::Nodes}, "view:home@nodes"},
        {Route{ViewIds::Rules}, "view:rules"},
        {Route{ViewIds::ProxyConnections, kNoCategory, HomeAnchor::Control, -1, WorkspaceArea::Proxy}, "view:proxyconnections"},
        {Route{ViewIds::ProxyLogs, kNoCategory, HomeAnchor::Control, -1, WorkspaceArea::Proxy}, "view:proxylogs"},
        {Route{ViewIds::Settings}, "view:settings"},
        {Route{ViewIds::ProxyTests, kNoCategory, HomeAnchor::Control, -1, WorkspaceArea::Proxy}, "view:proxytests"},
        {Route{ViewIds::Overview}, "view:overview"},
        {Route{ViewIds::TunnelLogs, kNoCategory, HomeAnchor::Control, -1, WorkspaceArea::Tunnel}, "view:tunnellogs"},
        {Route{ViewIds::Tunnel, kNoCategory, HomeAnchor::Control, -1, WorkspaceArea::Tunnel}, "view:tunnel"},
        // 工作区页：Run/Members 是同一视图的锚点，但它们是用户可到达的独立屏幕。
        {workspaceRoute(WorkspaceArea::Proxy, WorkspacePage::Run), "proxy:run"},
        {workspaceRoute(WorkspaceArea::Proxy, WorkspacePage::Members), "proxy:members"},
        {workspaceRoute(WorkspaceArea::Tunnel, WorkspacePage::Run), "tunnel:run"},
        {workspaceRoute(WorkspaceArea::Tunnel, WorkspacePage::Members), "tunnel:members"},
        {Route{ViewIds::TunnelProfiles, kNoCategory, HomeAnchor::Control, -1, WorkspaceArea::Tunnel}, "view:tunnelprofiles"},
        {routeFromKey(QStringLiteral("view:proxynodes")).value(), "legacy:proxynodes"},
        {routeFromKey(QStringLiteral("view:profiles@tunnel")).value(), "legacy:tunnelprofiles"},
        {fromLegacyPage(2), "legacy:two"},
    };
    return list;
}

int SmokeRunner::expectedUnitCount() { return units().size(); }

void SmokeRunner::start() {
    if (!options_.runtimeReportPath.isEmpty() && options_.write) {
        const auto trayBase=TrayController::icon().pixmap(16,16).toImage();
        int pixels=0;for(int y=0;y<trayBase.height();++y)for(int x=0;x<trayBase.width();++x)if(trayBase.pixelColor(x,y).alpha()>0)++pixels;
        QJsonObject report{{"tray_icon_ready",!trayBase.isNull()&&pixels>=64},{"tray_icon_pixels",pixels},{"qt_version", QT_VERSION_STR},
                           {"ready_ms", static_cast<double>(options_.readyMs)},
                           {"tls_available", QSslSocket::supportsSsl()},
                           {"tls_backend", QSslSocket::activeBackend()},
                           {"plugin_paths", QJsonArray::fromStringList(QCoreApplication::libraryPaths())}};
        options_.write(options_.runtimeReportPath, QJsonDocument(report).toJson());
    }
    QTimer::singleShot(kFirstPageDelayMs, this, [this] { capturePage(0); });
}

void SmokeRunner::capturePage(int page) {
    if (page >= expectedUnitCount()) {
        // 条数断言：少跑一页是这套编排最危险的失败模式，不能只看"整体正常"。
        if (pages_.size() != expectedUnitCount()) {
            qWarning("Smoke captured %d units, expected %d", int(pages_.size()), expectedUnitCount());
            finish(false);
            return;
        }
        if (options_.outputDir.isEmpty()) {
            finish(ok_);
            return;
        }
        const auto bytes = QJsonDocument(pages_).toJson();
        const auto written = options_.write ? options_.write(options_.outputDir + "/page-routes.json", bytes)
                                            : Result::fail("No file writer callback was provided");
        finish(ok_ && written.ok);
        return;
    }
    auto* window = gui_ ? gui_->window() : nullptr;
    if (!window) {
        finish(false);
        return;
    }
    const auto& unit = units().at(page);
    window->navigate(unit.route);
    // 切页、确认路由、截图必须串行；独立定时器会在慢布局时把下一页误存成上一页。
    QTimer::singleShot(kPageSettleMs, this, [this, page, unit] {
        if (!verifyRoute(page)) {
            finish(false);
            return;
        }
        QByteArray screenshotHash;
        if (!captureScreenshot(QString("/page-%1.png").arg(page), &screenshotHash)) {
            finish(false);
            return;
        }
        const auto route = gui_->window()->currentRoute();
        QJsonObject record{{"page", page}, {"unit", QString::fromLatin1(unit.key)}, {"view", route.view}, {"tab", route.tab},
                           {"category", route.category}, {"anchor", int(route.anchor)},
                           {"area", int(route.area)}};
        if (!screenshotHash.isEmpty())
            record.insert("screenshot_sha256", QString::fromLatin1(screenshotHash.toHex()));
        pages_.append(record);
        if (unit.route.view == ViewIds::Settings && !checkSettingsSearch()) {
            finish(false);
            return;
        }
        QTimer::singleShot(kPageGapMs, this, [this, page] { capturePage(page + 1); });
    });
}

bool SmokeRunner::verifyRoute(int page) {
    auto* window = gui_->window();
    const auto expected = units().at(page).route;
    // 比较可持久化路由键：Home/Tunnel 的区域是隐含的，避免归一化导致结构体比较误报。
    if (!window || routeKey(window->currentRoute()) != routeKey(expected)) {
        if (window) {
            const auto actual = window->currentRoute();
            qWarning("Smoke route mismatch for unit %d: expected %d/%d/%d/%d, actual %d/%d/%d/%d",
                     page, expected.view, expected.category, int(expected.anchor), expected.tab,
                     actual.view, actual.category, int(actual.anchor), actual.tab);
        }
        return false;
    }
    const auto key = routeKey(window->currentRoute());
    auto* container = qobject_cast<QWidget*>(ui::containerWidget(window, key.toUtf8().constData()));
    if (!container || !container->isVisible()) {
        qWarning("Smoke visible container missing: %s", qPrintable(key));
        return false;
    }
    return true;
}

bool SmokeRunner::captureScreenshot(const QString& name, QByteArray* hashOut) {
    if (options_.outputDir.isEmpty()) return true;
    auto* window = gui_ ? gui_->window() : nullptr;
    if (!window || !options_.write) return false;
    const auto pixmap = window->grab();
    QByteArray bytes;
    QBuffer buffer(&bytes);
    if (!buffer.open(QIODevice::WriteOnly) || !pixmap.save(&buffer, "PNG")) return false;
    buffer.close();
    if (!options_.write(options_.outputDir + name, bytes).ok) return false;
    if (hashOut) *hashOut = QCryptographicHash::hash(bytes, QCryptographicHash::Sha256);
    return true;
}

bool SmokeRunner::checkSettingsSearch() {
    if (options_.outputDir.isEmpty()) return true;
    auto* window = gui_->window();
    if (!window) return false;
    auto* search = window->findChild<QLineEdit*>("settingsSearch");
    auto* scroll = window->findChild<QScrollArea*>("settingsDirectoryScroll");
    auto* directory = window->findChild<QWidget*>("settingsDirectory");
    auto* appearance = window->findChild<QWidget*>("settingsAppearanceRow");
    if (!search || !scroll || !directory || !appearance || !search->isVisible() ||
        window->findChild<QScrollArea*>("settingsDirectoryScroll") != scroll || !directory->isVisible())
        return false;
    search->setText(appearance->property("settingSearchName").toString());
    auto* results = window->findChild<QWidget*>("settingsInlineResults");
    if (!results || !results->isVisible() || directory->isVisible()) return false;
    if (!captureScreenshot("/settings-search.png")) return false;
    QKeyEvent enter(QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier);
    QApplication::sendEvent(search, &enter);
    if (window->findChild<QScrollArea*>("settingsDirectoryScroll") != scroll || !directory->isVisible() || !appearance->isVisible() ||
        !appearance->property("located").toBool())
        return false;
    const auto expected = fromLegacyPage(6);
    window->setPage(0);
    window->setPage(6);
    if (window->currentRoute() != expected || window->findChild<QScrollArea*>("settingsDirectoryScroll") != scroll || !directory->isVisible() ||
        !search->isVisible())
        return false;
    return captureScreenshot("/settings-return.png");
}

void SmokeRunner::finish(bool ok) {
    ok_ = ok;
    emit finished(ok_);
}

} // namespace banapig