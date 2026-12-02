#include <QAbstractItemView>
#include "app/AppController.h"
#include "TaskDialog.h"
#include "TaskWorkspace.h"
#include "MainWindow.h"
#include "ProfileCardWidget.h"
#include "ProfileCardList.h"
#include "ProfileRowModel.h"
#include "ProxyProfilesPage.h"
#include "TunnelProfilesPage.h"
#include "UiTheme.h"
#include "ViewIds.h"
#include "WindowUiFactories.h"
#include <QCheckBox>
#include <QComboBox>
#include <QDir>
#include <QFileInfo>
#include <QLabel>
#include <QLineEdit>
#include <QListView>
#include <QMenu>
#include <QScrollBar>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QTimer>
#include <algorithm>

namespace banapig {
using namespace WindowParts;

// 代理配置页：唯一装配 mihomo 配置的页面；能力（导入/排序/批量更新/高级新增）都由页面自己持有，
// 宿主只接线「打开对象任务」「菜单」「刷新」与落点。
QWidget* MainWindow::proxyProfilesPage() {
    auto* page=new ProxyProfilesPage(controller_);
    proxyProfilesPage_=page;
    // 窗口级键盘焦点与尺寸事件沿用既有入口：视图指针指向代理配置页的卡片列表。
    profiles_=page->cards()->view();
    profiles_->installEventFilter(this);
    profiles_->viewport()->installEventFilter(this);
    profileContextMenu_=new QMenu(this);
    profileContextMenu_->setObjectName("profileContextMenu");
    connect(page,&ProxyProfilesPage::currentRequested,controller_,&AppController::selectProfile);
    connect(page,&ProxyProfilesPage::feedbackRequested,this,[this](const QString& text,const QString& tone) {
        routeOperationFeedback(tone!="error",text,OperationId::ProfileImport);
    });
    connect(page,&ProxyProfilesPage::openRequested,this,[this](const QString& id) { openProfileTask(id,"nodes"); });
    connect(page,&ProxyProfilesPage::reviewUpdateRequested,this,[this](const QString& id) { openProfileTask(id,"candidate"); });
    connect(page,&ProxyProfilesPage::menuRequested,this,[this](const QString& id,const QPoint& point) {
        showProfileMenu(id,point,true);
    });
    connect(page,&ProxyProfilesPage::refreshRequested,this,[this](const QString& id) {
        const auto& state=controller_->state();
        if (!state.busy&&!state.readOnly&&!state.exiting) controller_->updateProfile(id);
    });
    connect(page,&ProxyProfilesPage::commonOptionsRequested,this,[this] {navigate(Route{ViewIds::Settings,1});});
    connect(page,&ProxyProfilesPage::advancedImportRequested,this,&MainWindow::openAdvancedImport);
    connect(page,&ProxyProfilesPage::batchRequested,this,&MainWindow::showProfileBatch);
    return page;
}

// 隧道配置页只装配 WireGuard 数据集；详情/菜单条目交给既有 WireGuard 流程。
QWidget* MainWindow::tunnelProfilesPage() {
    auto* page=new TunnelProfilesPage(controller_);
    tunnelProfilesPage_=page;
    connect(page,&TunnelProfilesPage::feedbackRequested,this,[this](const QString& text,const QString& tone) {routeOperationFeedback(tone!="error",text,OperationId::ProfileImport);});
    connect(page,&TunnelProfilesPage::openRequested,this,[this](const QString& id) { showWireGuardProfile(id); });
    connect(page,&TunnelProfilesPage::reviewUpdateRequested,this,[this](const QString& id) { showWireGuardProfile(id,2); });
    connect(page,&TunnelProfilesPage::menuRequested,this,[this](const QString& id,const QPoint& point) {
        showTunnelProfileMenu(id,point);
    });
    connect(page,&TunnelProfilesPage::importFileRequested,this,[this](const QString& path) {
        reviewWireGuardImport(path);
    });
    connect(page,&TunnelProfilesPage::pasteRequested,this,[this] { pasteWireGuard(); });
    return page;
}

void MainWindow::updateProfileGrid() {
    // 卡片网格的列宽/行高只在 ProfileCardList 里算一次；这里只是窗口尺寸事件的转发点。
    if (proxyProfilesPage_) proxyProfilesPage_->cards()->refreshLayout();
}

QStringList MainWindow::selectedProfileIds() const {
    return proxyProfilesPage_ ? proxyProfilesPage_->selectedIds() : QStringList();
}

void MainWindow::selectProfile(const QString& id) {
    if (id.isEmpty()) return;
    if (proxyProfilesPage_) proxyProfilesPage_->select(id);
    if (tunnelProfilesPage_) tunnelProfilesPage_->select(id);
}

void MainWindow::openProfileSetup() {
    // 没有任何配置：直接落到代理配置页的导入框；否则把焦点送到当前页的首张卡片动作。
    if (controller_->profiles().isEmpty() && controller_->wireGuardProfiles().isEmpty()) { addUrl(); return; }
    const bool proxy=!controller_->profiles().isEmpty();
    const Route target=proxy
        ? Route{ViewIds::ProxyProfiles,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Proxy}
        : Route{ViewIds::TunnelProfiles,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Tunnel};
    if (route_!=target) navigate(target);
    auto* list=proxy?profiles_:nullptr;
    if (!proxy && tunnelProfilesPage_) list=tunnelProfilesPage_->cards()->view();
    if (!list || !list->isVisible() || list->model()->rowCount()==0) {
        if (proxy) addUrl();
        return;
    }
    auto index=list->currentIndex();
    if (!index.isValid()) index=list->model()->index(0,0);
    list->setCurrentIndex(index);
    list->scrollTo(index,QAbstractItemView::EnsureVisible);
    if (auto* card=qobject_cast<ProfileCardWidget*>(list->indexWidget(index))) {
        const auto action=index.data(ProfileRowModel::HasCandidate).toBool()
            ? ProfileCardWidget::Action::ReviewUpdate : ProfileCardWidget::Action::Menu;
        auto* button=card->button(action);
        if (button&&button->isVisible()&&button->isEnabled()) {
            button->setFocus(Qt::ShortcutFocusReason);
            return;
        }
    }
    list->setFocus(Qt::ShortcutFocusReason);
}

void MainWindow::updateProfiles() {
    const auto& s = controller_->settings();
    // Programmatic sync must not look like a user edit and resubmit settings.
    settingsSyncing_ = true;
    const auto toggle = [this](QCheckBox* box, bool before, bool actual) { if (!hasDisplayedSettings_ || box->isChecked() == before) box->setChecked(actual); };
    toggle(autoStart_,displayedSettings_.autoStart,s.autoStart); toggle(silentStart_,displayedSettings_.silentStart,s.silentStart); toggle(startCore_,displayedSettings_.startCore,s.startCore); toggle(restoreProxy_,displayedSettings_.restoreProxy,s.restoreProxy); toggle(lightweight_,displayedSettings_.lightweight,s.lightweight);
    if (!hasDisplayedSettings_ || mixedPort_->value() == displayedSettings_.mixedPort) mixedPort_->setValue(s.mixedPort);
    if (!hasDisplayedSettings_ || logLevel_->currentData().toString() == displayedSettings_.logLevel) logLevel_->setCurrentIndex(logLevel_->findData(s.logLevel));
    if (!hasDisplayedSettings_ || corePath_->text() == displayedSettings_.corePath) corePath_->setText(s.corePath);
    if (!hasDisplayedSettings_ || testUrl_->text() == displayedSettings_.testUrl) testUrl_->setText(s.testUrl);
    if (!hasDisplayedSettings_ || startupPage_->currentData().toInt()==displayedSettings_.startupPage) startupPage_->setCurrentIndex(startupPage_->findData(s.startupPage));
    for (const auto& tuple:QList<QPair<QComboBox*,QPair<QString,QString>>>{{trayClick_,{displayedSettings_.trayClick,s.trayClick}},{ipv6Mode_,{displayedSettings_.ipv6Mode,s.ipv6Mode}},{unifiedDelayMode_,{displayedSettings_.unifiedDelayMode,s.unifiedDelayMode}}}) if (!hasDisplayedSettings_ || tuple.first->currentData().toString()==tuple.second.first) tuple.first->setCurrentIndex(tuple.first->findData(tuple.second.second));
    if (!hasDisplayedSettings_||appearance_->currentData().toString()==displayedSettings_.appearance) appearance_->setCurrentIndex(appearance_->findData(s.appearance));
    if (!hasDisplayedSettings_||textScale_->currentData().toInt()==displayedSettings_.textScale) textScale_->setCurrentIndex(textScale_->findData(s.textScale));
    settingsSyncing_ = false;
    displayedSettings_ = s; hasDisplayedSettings_ = true;
    const QSignalBlocker comboBlock(profilesCombo_);
    profilesCombo_->clear();
    for (const auto& p : controller_->profiles())
        profilesCombo_->addItem(p.name + (p.id == controller_->state().activeProfile ? " · 当前" : ""), p.id);
    const int restore = profilesCombo_->findData(controller_->state().activeProfile);
    profilesCombo_->setCurrentIndex(restore >= 0 ? restore : (profilesCombo_->count() ? 0 : -1));
    updateProfileBatchAction();
    if (!profileDetailId_.isEmpty()) {
        const auto matches=[this](const auto& profile) { return profile.id==profileDetailId_; };
        const auto& mihomo=controller_->profiles();
        const auto& wireGuard=controller_->wireGuardProfiles();
        const bool found=std::any_of(mihomo.cbegin(),mihomo.cend(),matches)||std::any_of(wireGuard.cbegin(),wireGuard.cend(),matches);
        if (!found) { profileDetailId_.clear(); returnFromWorkspace(); }
    }
    // 行内「当前值」（V3）：只更新已有 settingValue 的行；控件本身就显示值的行不建这个标签。
    {
        const QList<QPair<QString, QString>> values{
            {"内核更新", controller_->state().core==CoreState::Running&&!controller_->state().coreVersion.isEmpty()?controller_->state().coreVersion:QString("未运行")},
        };
        for (auto* row : findChildren<QWidget*>("settingRow")) {
            const auto name = row->property("settingSearchName").toString();
            for (const auto& pair : values) {
                if (pair.first != name) continue;
                if (auto* current = row->findChild<QLabel*>("settingValue")) {
                    if (current->text() != pair.second) { current->setText(pair.second); current->setToolTip(pair.second); }
                }
            }
        }
    }
    updateProxies();
}

QString MainWindow::selectedProfile() const {
    if (contentStack_ && contentStack_->currentIndex() > 0 && !profileDetailId_.isEmpty())
        return profileDetailId_;
    if (proxyProfilesPage_ && !proxyProfilesPage_->currentId().isEmpty()) return proxyProfilesPage_->currentId();
    if (tunnelProfilesPage_) return tunnelProfilesPage_->currentId();
    return {};
}

} // namespace banapig