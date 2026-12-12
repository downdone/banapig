#pragma once
#include <QObject>
#include <QPointer>
#include "MainWindow.h"

namespace banapig {
// CONTRACT owner=ui layer=ui
// invariant: 同一宿主最多一个主窗口；构建重入只记录路由，销毁期间延后重开
// forbidden: 在构建或退役期间创建第二个窗口
// lifecycle: Controller 与托盘长于本宿主；dispose 撤销排队重开
// tests: ui_components
// spec: docs/design/dual-link-ui-ux-baseline.md

// Owns only a live window and a small session bookmark; Controller and tray outlive it.
class GuiHost final : public QObject {
public:
    GuiHost(AppController* controller, bool trayAvailable, QObject* parent = nullptr);
    ~GuiHost() override;
    void show(int page = -1);
    // 路由入口：设置分类与首页锚点都随 Route 一起保存/恢复。
    void show(Route route);
    void showSettingsTask(const QString& task);
    MainWindow* window() const { return window_; }
    void dispose();
    void requestExit();
private:
    AppController* controller_;
    bool trayAvailable_, retiring_ = false, reopen_ = false;
    // 之前至少显示过一次窗口（轻量模式释放后重开要提示「正在恢复界面…」）。
    bool shown_ = false;
    bool constructing_ = false;
    Route route_{0, -1, HomeAnchor::Control};
    bool routeKnown_ = false;
    int memberView_ = -1;
    QByteArray geometry_;
    QString pendingSettingsTask_;
    QJsonObject nodeBookmark_;
    WorkspaceBookmark workspaceBookmark_;
    QPointer<MainWindow> window_;
    quint64 scheduleGeneration_ = 0;
};
}
