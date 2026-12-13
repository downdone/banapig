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
#include "UiText.h"
#include "ViewIds.h"
#include "WindowUiFactories.h"
#include "common/TranslationScope.h"
#include "domain/LocalizedText.h"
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
#include <QScrollArea>
#include <QStackedWidget>
#include <QToolButton>
#include <QVBoxLayout>
#include <QTimer>
#include <algorithm>

namespace banapig {
using namespace WindowParts;

QMenu* MainWindow::createProfileImportMenu(QWidget* parent,bool quickProxy) {
    auto* imports=new QMenu(parent);
    auto* proxy=UiText::action(imports,localized("Navigation","Proxy"));
    connect(proxy,&QAction::triggered,this,[this,quickProxy] {
        if (quickProxy) addUrl();
        else openAdvancedImport();
    });
    auto* tunnelFile=UiText::action(imports,localized("TunnelProfilesPage","Choose WireGuard CONF file"));
    connect(tunnelFile,&QAction::triggered,this,[this] {
        if (tunnelProfilesPage_) tunnelProfilesPage_->findChild<QToolButton*>("tunnelProfileBrowse")->click();
    });
    auto* tunnelPaste=UiText::action(imports,localized("TunnelProfilesPage","Paste WireGuard configuration"));
    connect(tunnelPaste,&QAction::triggered,this,[this] { pasteWireGuard(); });
    return imports;
}

void MainWindow::composeProfilesPage() {
    auto* directory=new QWidget(pages_);
    directory->setObjectName("combinedProfilesPage");
    auto* layout=new QVBoxLayout(directory);
    layout->setContentsMargins(0,0,0,0);
    layout->setSpacing(UiTheme::Spacing2);
    auto* toolbar=new QHBoxLayout;
    toolbar->addStretch();
    auto* add=button(localized("Navigation","Import profile"),ButtonTier::Primary);
    add->setObjectName("combinedProfileImport");
    add->setMenu(createProfileImportMenu(add));
    toolbar->addWidget(add);
    layout->addLayout(toolbar);
    const auto updateImport=[this,add]{
        const auto& state=controller_->state();
        add->setEnabled(!state.busy&&!state.readOnly&&!state.exiting);
    };
    connect(controller_,&AppController::stateChanged,add,updateImport);
    updateImport();
    proxyProfilesPage_->findChild<QWidget*>("proxyProfileQuickImport")->hide();
    tunnelProfilesPage_->findChild<QWidget*>("tunnelProfileImportRow")->hide();
    auto* scroll=new QScrollArea(directory);
    scroll->setObjectName("combinedProfilesScroll");
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setWidgetResizable(true);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto* sections=new QWidget;
    auto* groups=new QVBoxLayout(sections);
    groups->setContentsMargins(0,0,0,0);
    const auto setSpacing=[layout,groups] {
        const auto density=UiTheme::densitySpacing();
        layout->setSpacing(density.rowGap);
        groups->setSpacing(density.sections);
    };
    connect(UiTheme::notifier(),&UiTheme::AppearanceNotifier::changed,directory,setSpacing);
    setSpacing();
    // Keep the original list instances and bindings intact for old route keys and pending edits.
    pages_->removeWidget(tunnelProfilesPage_);
    pages_->insertWidget(ViewIds::TunnelProfiles,new QWidget);
    pages_->removeWidget(proxyProfilesPage_);
    pages_->insertWidget(ViewIds::ProxyProfiles,directory);
    groups->addWidget(proxyProfilesPage_);
    groups->addWidget(tunnelProfilesPage_);
    groups->addStretch(1);
    scroll->setWidget(sections);
    proxyProfilesPage_->cards()->fitToPage(scroll);
    tunnelProfilesPage_->cards()->fitToPage(scroll);
    proxyProfilesPage_->show();
    tunnelProfilesPage_->show();
    layout->addWidget(scroll,1);
}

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
    connect(page,&ProxyProfilesPage::feedbackRequested,this,[this](const Result& receipt) {routeOperationFeedback(receipt,OperationId::ProfileImport);});
    connect(page,&ProxyProfilesPage::openRequested,this,[this](const QString& id) { openProfileTask(id,"nodes"); });
    connect(page,&ProxyProfilesPage::reviewUpdateRequested,this,[this](const QString& id) { openProfileTask(id,"candidate"); });
    connect(page,&ProxyProfilesPage::menuRequested,this,[this](const QString& id,const QPoint& point) {
        showProfileMenu(id,point,true);
    });
    connect(page,&ProxyProfilesPage::refreshRequested,this,[this](const QString& id) {
        const auto& state=controller_->state();
        if (!state.busy&&!state.readOnly&&!state.exiting) controller_->updateProfile(id);
    });
    connect(page,&ProxyProfilesPage::commonOptionsRequested,this,[this] {openSettingsTask("network");});
    connect(page,&ProxyProfilesPage::advancedImportRequested,this,&MainWindow::openAdvancedImport);
    connect(page,&ProxyProfilesPage::batchRequested,this,&MainWindow::showProfileBatch);
    return page;
}

// 隧道配置页只装配 WireGuard 数据集；详情/菜单条目交给既有 WireGuard 流程。
QWidget* MainWindow::tunnelProfilesPage() {
    auto* page=new TunnelProfilesPage(controller_);
    tunnelProfilesPage_=page;
    connect(page,&TunnelProfilesPage::feedbackRequested,this,[this](const Result& receipt) {routeOperationFeedback(receipt,OperationId::ProfileImport);});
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
    const auto toggle = [](QCheckBox* box,bool actual) { box->setChecked(actual); };
    toggle(autoStart_,s.autoStart); toggle(silentStart_,s.silentStart); toggle(startCore_,s.startCore); toggle(restoreProxy_,s.restoreProxy); toggle(lightweight_,s.lightweight);
    if (!testUrl_->isModified()) testUrl_->setText(s.testUrl);
    startupPage_->setCurrentIndex(startupPage_->findData(s.startupPage));
    trayClick_->setCurrentIndex(trayClick_->findData(s.trayClick));
    appearance_->setCurrentIndex(appearance_->findData(s.appearance));
    textScale_->setCurrentIndex(textScale_->findData(s.textScale));
    density_->setCurrentIndex(density_->findData(s.uiDensity));
    settingsSyncing_ = false;
    // 配置名是用户数据；只有「当前」后缀走源，语言切换只重绘既有条目，不重排或改选中。
    const auto comboLabel=[](const auto& profile,const QString& activeId) {
        return profile.id==activeId?localized("Profiles","%1 · Current").arg(profile.name).render():profile.name;
    };
    const QSignalBlocker comboBlock(profilesCombo_);
    profilesCombo_->clear();
    for (const auto& p : controller_->profiles())
        profilesCombo_->addItem(comboLabel(p,controller_->state().activeProfile), p.id);
    if (!profilesCombo_->property("profilesComboLanguage").toBool()) {
        profilesCombo_->setProperty("profilesComboLanguage",true);
        auto* language=new TranslationScope(profilesCombo_);
        language->bind(profilesCombo_,[this,comboLabel] {
            const QSignalBlocker blocker(profilesCombo_);
            const auto& activeId=controller_->state().activeProfile;
            for (int item=0;item<profilesCombo_->count();++item) {
                const auto id=profilesCombo_->itemData(item).toString();
                const auto profile=std::find_if(controller_->profiles().cbegin(),controller_->profiles().cend(),[&](const auto& candidate) {return candidate.id==id;});
                if (profile!=controller_->profiles().cend()) profilesCombo_->setItemText(item,comboLabel(*profile,activeId));
            }
        });
    }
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
