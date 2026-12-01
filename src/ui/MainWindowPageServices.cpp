#include "MainWindow.h"
#include "ViewIds.h"
#include "app/AppController.h"
#include <QStackedWidget>

#include "LogPanel.h"
#include "ProxyConnectionsPage.h"
#include "ProxyLogsPage.h"
#include "TunnelLogsPage.h"
#include <QDialog>
#include "WebsiteTestsPage.h"

namespace banapig {

// PageServices：页面对象能做的宿主副作用，全部转发到既有实现，不含判断。
bool MainWindow::hostVisible() const { return isVisible(); }

void MainWindow::setHomeVisible(bool visible) { controller_->setHomeVisible(visible); }
void MainWindow::setRulesVisible(bool visible) { controller_->setRulesVisible(visible); }

void MainWindow::refreshCore() { controller_->refresh(); }
void MainWindow::refreshRules() { controller_->refreshRules(); }

void MainWindow::startHomeTimer(int intervalMs) { refreshTimer_.start(intervalMs); }
void MainWindow::stopHomeTimer() { refreshTimer_.stop(); }

bool MainWindow::rulesDraftDirty() const { return rulesDirty_; }
int MainWindow::rulesTabIndex() const { return rulesTabs_ ? rulesTabs_->currentIndex() : -1; }

QString MainWindow::selectedGroup() const { return selectedGroup_; }

// W3：连接页进入即打开采样，离开即停采样并清空快照（setConnectionsVisible 本身是破坏性的，
// 所以绝不"先 false 再 true"，这条顺序由 PageRouter 的离开→进入保证）。
void MainWindow::connectionsPageEntered() {
    controller_->setConnectionsVisible(hostVisible());
    if (proxyConnectionsPage_) proxyConnectionsPage_->refresh();
}
void MainWindow::connectionsPageLeft() {
    if (proxyConnectionsPage_) proxyConnectionsPage_->rememberBookmark();
    controller_->setConnectionsVisible(false);
}

// 网站测试页：进入才允许启动，离开即取消（setActive(false) 会关闭结果快照并取消运行中的测试）。
void MainWindow::testsPageEntered(const QString& group) {
    if (websitePage_) websitePage_->setActive(hostVisible(), group);
}
void MainWindow::testsPageLeft() {
    if (websitePage_) websitePage_->setActive(false);
}

// 日志页：进入按区域选择来源与级别并开流，离开停流（已显示的行保留在本页视图里）。
void MainWindow::logsPageEntered(WorkspaceArea area) {
    if (auto* panel = logPanelFor(area)) panel->setActive(hostVisible());
}
void MainWindow::logsPageLeft(WorkspaceArea area) {
    if (auto* panel = logPanelFor(area)) panel->setActive(false);
}

LogPanel* MainWindow::logPanelFor(WorkspaceArea area) const {
    if (area == WorkspaceArea::Tunnel) return tunnelLogsPage_ ? tunnelLogsPage_->panel() : nullptr;
    return proxyLogsPage_ ? proxyLogsPage_->panel() : nullptr;
}

bool MainWindow::onLogsPage(WorkspaceArea area) const {
    return area == WorkspaceArea::Tunnel ? route_.view == ViewIds::TunnelLogs : route_.view == ViewIds::ProxyLogs;
}

} // namespace banapig