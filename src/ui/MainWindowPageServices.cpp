#include "MainWindow.h"
#include "app/AppController.h"
#include <QSignalBlocker>
#include <QStackedWidget>
#include <QTabBar>

#include "WebsiteTestsPage.h"

namespace mlash {

// PageServices：页面对象能做的宿主副作用，全部转发到既有实现，不含判断。
bool MainWindow::hostVisible() const { return isVisible(); }

void MainWindow::setHomeVisible(bool visible) { controller_->setHomeVisible(visible); }
void MainWindow::setRulesVisible(bool visible) { controller_->setRulesVisible(visible); }
void MainWindow::setConnectionsVisible(bool visible) { controller_->setConnectionsVisible(visible); }
void MainWindow::setDiagnosticsVisible(bool visible) { controller_->setDiagnosticsVisible(visible); }

void MainWindow::setWebsiteTestsActive(bool active, const QString& group) {
    if (websitePage_) websitePage_->setActive(active, group);
}

void MainWindow::refreshCore() { controller_->refresh(); }
void MainWindow::refreshRules() { controller_->refreshRules(); }

void MainWindow::startHomeTimer(int intervalMs) { refreshTimer_.start(intervalMs); }
void MainWindow::stopHomeTimer() { refreshTimer_.stop(); }

bool MainWindow::rulesDraftDirty() const { return rulesDirty_; }
int MainWindow::rulesTabIndex() const { return rulesTabs_ ? rulesTabs_->currentIndex() : -1; }

int MainWindow::dataTabIndex() const { return currentDataTab(); }

void MainWindow::showDataTab(int tab) {
    if (!dataTabs_ || !dataPanels_ || tab < 0 || tab >= dataTabs_->count()) return;
    dataPanels_->setCurrentIndex(tab);
    if (dataTabs_->currentIndex() != tab) {
        const QSignalBlocker block(dataTabs_);
        dataTabs_->setCurrentIndex(tab);
    }
}

void MainWindow::updateDataPanels() { updateDataPanelVisibility(); }
QString MainWindow::selectedGroup() const { return selectedGroup_; }

} // namespace mlash