#include "GuiHost.h"
#include "ViewIds.h"
#include "UiIcons.h"
#include "app/AppController.h"
#include <QTimer>
#include <QScopedValueRollback>
#include <QPixmapCache>
#include <QElapsedTimer>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <utility>

namespace banapig {
GuiHost::GuiHost(AppController* controller, bool trayAvailable, QObject* parent) : QObject(parent), controller_(controller), trayAvailable_(trayAvailable) {}
GuiHost::~GuiHost() { dispose(); }
void GuiHost::requestExit() { if (!window_ || window_->confirmDiscardEdits()) controller_->requestExit(); }
void GuiHost::show(int page) {
    if (page<0) {
        if (window_&&!retiring_) {
            // I9：托盘「显示主窗口」是纯 show：不改路由、不重置 contentStack，
            // 打开中的设置/配置任务保持原样。
            route_=window_->currentRoute();
            window_->show(); window_->raise(); window_->activateWindow();
            return;
        }
        if (!routeKnown_) {
            // 新写入用路由键；旧配置没有这个键时，按 startup_page 的历史语义回退。
            const auto& settings=controller_->settings();
            bool restored=false;
            if (!settings.startupRoute.isEmpty())
                if (const auto parsed=routeFromKey(settings.startupRoute))
                    if (isRoutableView(*parsed)) { route_=parsed->view==ViewIds::Overview?workspaceRoute(WorkspaceArea::Proxy,WorkspacePage::Run):*parsed; restored=true; }
            if (!restored) {
                const int startup=settings.startupPage;
                if (startup==0) route_=workspaceRoute(WorkspaceArea::Proxy,WorkspacePage::Run);
                else if (startup==2) route_=workspaceRoute(WorkspaceArea::Proxy,WorkspacePage::Members);
                else route_=fromLegacyPage(startup);
            }
        }
    }
    else route_ = fromLegacyPage(page);
    routeKnown_ = true;
    show(route_);
}
void GuiHost::showSettingsTask(const QString& task) {
    // A tray command can arrive while a lightweight window is retiring.
    if (window_&&!retiring_) {
        window_->openSettingsTask(task);
        return;
    }
    pendingSettingsTask_=task.isEmpty()?QStringLiteral("settings"):task;
    if (route_.view==ViewIds::Settings) route_=workspaceRoute(WorkspaceArea::Proxy,WorkspacePage::Run);
    show(route_);
}
void GuiHost::show(Route route) {
    if (route.view==ViewIds::Settings) {
        const QStringList legacyTasks{"startup","network","engine"};
        showSettingsTask(legacyTasks.value(route.category));
        return;
    }
    if (isRoutableView(route)) route_ = route;
    routeKnown_ = true;
    if (retiring_) { reopen_ = true; return; }
    if (constructing_) return;
    if (!window_) {
        QScopedValueRollback<bool> building(constructing_, true);
        // 计时钩子：量化"窗口构建"的真实成本（默认关闭，仅 BANAPIG_WINDOW_TIMING 指定文件时记录）。
        QElapsedTimer windowTimer;
        windowTimer.start();
        window_ = new MainWindow(controller_);
        const qint64 windowBuildMs = windowTimer.elapsed();
        const auto timingPath = QString::fromLocal8Bit(qgetenv("BANAPIG_WINDOW_TIMING"));
        if (!timingPath.isEmpty()) {
            QFile timing(timingPath);
            if (timing.open(QIODevice::WriteOnly | QIODevice::Append)) {
                timing.write(QJsonDocument(QJsonObject{{"event", "window_build"}, {"ms", double(windowBuildMs)}})
                                 .toJson(QJsonDocument::Compact) + '\n');
            }
        } window_->setAttribute(Qt::WA_DeleteOnClose); window_->setTrayAvailable(trayAvailable_);
        if (!geometry_.isEmpty()) window_->restoreGeometry(geometry_);
        if (memberView_>=0) window_->setMemberView(memberView_);
        window_->restoreNodeBookmark(nodeBookmark_);
        window_->restoreWorkspaceBookmark(workspaceBookmark_);
        window_->navigate(route_);
        connect(window_, &MainWindow::guiReleaseRequested, this, [this] {
            geometry_=window_->saveGeometry(); route_=window_->currentRoute(); memberView_=window_->memberView();
            nodeBookmark_=window_->nodeBookmark(); workspaceBookmark_=window_->workspaceBookmark(); retiring_=true;
        });
        connect(window_, &QObject::destroyed, this, [this] {
            retiring_ = false; UiIcons::invalidate(); QPixmapCache::clear();
            if (reopen_) { reopen_ = false; const auto token = scheduleGeneration_; QTimer::singleShot(0, this, [this, token] { if (token == scheduleGeneration_) show(route_); }); }
        });
    } else window_->navigate(route_);
    window_->show(); window_->raise(); window_->activateWindow();
    shown_ = true;
    if (!pendingSettingsTask_.isEmpty()) {
        const auto task=std::exchange(pendingSettingsTask_,QString{});
        window_->openSettingsTask(task=="settings"?QString():task);
    }
}
void GuiHost::dispose() {
    reopen_ = false;
    pendingSettingsTask_.clear();
    ++scheduleGeneration_;
    if (window_) { disconnect(window_, nullptr, this, nullptr); delete window_; }
    retiring_ = false; UiIcons::invalidate(); QPixmapCache::clear();
}
}