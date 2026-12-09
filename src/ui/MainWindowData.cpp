// CONTRACT owner=ui layer=ui
// invariant: detail renderers use explicit selected object and observed Controller snapshots
// forbidden: deriving readiness from an enabled switch or exposing credential-bearing data
// lifecycle: render pass is read-only and bound to current route identity
// tests: ui_components, ui_model_tests
// spec: docs/architecture.md
#include <QAbstractItemView>
#include "app/AppController.h"
#include "WindowUiFactories.h"
#include "MainWindow.h"
#include "domain/TunnelMetrics.h"
#include "ContainerBinding.h"
#include "ContainerIds.h"
#include "ViewIds.h"
#include "PrototypeUi.h"
#include "DetailsDrawer.h"
#include "MenuPushButton.h"
#include "WrapLayout.h"
#include "RuleOverlayDialog.h"
#include "ConnectionDetailsDialog.h"
#include "ProxyConnectionsPage.h"
#include "HomeMetricsView.h"
#include "ConnectionOptions.h"
#include "UiTheme.h"
#include "UiText.h"
#include "common/TranslationScope.h"
#include "WebsiteTestsPage.h"
#include "CompactComboBox.h"
#include "UiIcons.h"
#include "WidgetStyle.h"
#include "domain/RuleDraft.h"
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QMimeData>
#include <QDialog>
#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QCloseEvent>
#include <QComboBox>
#include <QDateTime>
#include <QDesktopServices>
#include <QFileDialog>
#include <QFormLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QJsonArray>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QStackedWidget>
#include <QStatusBar>
#include <QTableView>
#include <QTableWidget>
#include <QVBoxLayout>
#include <QFrame>
#include <QStyle>
#include <QShortcut>
#include <QMenu>
#include <QScrollArea>
#include <QAction>
#include <QScrollBar>
#include <QPainter>
#include <QPainterPath>
#include <QGridLayout>
#include <QTabWidget>
#include <QToolButton>
#include <QTabBar>
#include <QStyledItemDelegate>
#include <QStyleHints>
#include <QStyleOptionButton>
#include <QFocusEvent>
#include <QMouseEvent>
#include <QResizeEvent>
#include <QHelpEvent>
#include <QToolTip>
#include <QKeyEvent>
#include <functional>
#include <algorithm>

namespace banapig {
using namespace WindowParts;
using ui::bindContainer;
namespace {
LocalizedText ruleGroupLabel(const QString& group) {
    return group=="append" ? localized("RulesPage","Append") : localized("RulesPage","Prepend");
}
// 连接详情与规则页共用同一快照句；观察时间与版本是用户/技术原文，只有外壳随语言变化。
LocalizedText rulesConnectionReferenceText(const QString& observed,const QString& version,bool current) {
    return current
        ? localized("RulesPage","Source connection snapshot · %1 · Running version %2; the core provides no unique rule ID, so the rules below are the current read-only set").arg(observed).arg(version)
        : localized("RulesPage","The running version has changed; the original connection rule cannot be located. Original version: %1").arg(version);
}
// 只按行内已缓存的稳定组别/类型重绘镜像单元格；不重读配置、不重建表格、不改选中。
void renderRuleMirrorRow(QTableWidget* list,int row) {
    if (!list || row<0 || row>=list->rowCount()) return;
    auto* group=list->item(row,0); auto* type=list->item(row,1); auto* match=list->item(row,2);
    if (!group || !type || !match) return;
    const auto code=type->data(Qt::UserRole).toString();
    group->setText(ruleGroupLabel(group->data(Qt::UserRole).toString()).render());
    type->setText(RuleDraft::label(code));
    if (code=="MATCH") match->setText(localized("RulesPage","All requests").render());
}
// P2.1：规则页只读。来源、读取时间与唯一编辑入口说明都由 Controller 快照推导，
// 不在 UI 保存第二份规则状态；写入仍然只发生在 RuleOverlayDialog（订阅卡右键）。
void refreshRulesReadOnlyCaptions(MainWindow* window, AppController* controller) {
    if (!window || !controller) return;
    const auto& state = controller->state();
    Profile running; bool hasRunning = false;
    for (const auto& profile : controller->profiles())
        if (profile.id == state.activeProfile) { running = profile; hasRunning = true; break; }
    if (auto* caption = window->findChild<QLabel*>("rulesSourceCaption")) {
        LocalizedText text = localized("RulesPage","Source: core API");
        if (hasRunning) {
            const auto version = running.active.isEmpty() ? running.candidate : running.active;
            text = localized("RulesPage","Source: core API · Running profile \"%1\"").arg(running.name);
            if (!version.isEmpty()) text = localized("RulesPage","%1 · Version %2").arg(text).arg(version.left(8));
        } else {
            text = localized("RulesPage","Source: core API · No configuration is running");
        }
        UiText::set(caption,"text",text); UiText::set(caption,"toolTip",text);
    }
    if (auto* updated = window->findChild<QLabel*>("rulesUpdatedAt")) {
        const auto readAt = updated->property("readAt").toString();
        const auto& error = controller->rulesError();
        LocalizedText text;
        if (!state.ready) text = localized("RulesPage","Read at: core is not ready");
        else if (!readAt.isEmpty()) {
            const auto failure = error.isEmpty() ? LocalizedText() : localized("RulesPage"," · Last read failed");
            text = localized("RulesPage","Read at: %1%2").arg(readAt).arg(failure);
        }
        else if (!error.isEmpty()) text = localized("RulesPage","Read at: read failed");
        else text = localized("RulesPage","Read at: not read yet");
        UiText::set(updated,"text",text);
        UiText::set(updated,"toolTip",error.isEmpty() ? text : localized("RulesPage","Read failed: %1").arg(error));
    }
}
} // namespace
QWidget* MainWindow::rulesPage() {
    auto* page = new QWidget; auto* layout = new QVBoxLayout(page); layout->setContentsMargins(0, 0, 0, 0); layout->setSpacing(UiTheme::PanelGap);
    auto* back=PrototypeUi::back(layout,"rulesBack",localized("RulesPage","Back to Profiles").render()); UiText::set(back,"text",localized("RulesPage","Back to Profiles")); connect(back,&QPushButton::clicked,this,[this] {
        // 只读页没有草稿可丢弃：返回只恢复来源配置，不再有"放弃修改"分支。
        navigate(Route{ViewIds::Profiles});
        if (route_.view==ViewIds::Profiles && profileDetailId_!=rulesSourceProfile_ && !rulesSourceProfile_.isEmpty()) showProfileDetails(rulesSourceProfile_);
    });
    auto* contentStack=new QStackedWidget; contentStack->setObjectName("rulesContentStack"); layout->addWidget(contentStack,1);
    auto* box = panel(); box->setObjectName("rulesReadOnlySurface"); auto* content = new QVBoxLayout(box); content->setContentsMargins(UiTheme::Spacing3, UiTheme::Spacing3, UiTheme::Spacing3, UiTheme::Spacing3); contentStack->addWidget(box);
    auto* noProfile=new QWidget; noProfile->setObjectName("rulesNoProfile"); auto* emptyLayout=new QVBoxLayout(noProfile); emptyLayout->addStretch(1);
    auto* emptyTitle=UiText::label(localized("RulesPage","No profiles yet")); emptyTitle->setAlignment(Qt::AlignCenter); emptyLayout->addWidget(emptyTitle);
    auto* emptyImport = WindowParts::button(localized("RulesPage","Import profile"), WindowParts::ButtonTier::Primary); emptyImport->setObjectName("rulesImportProfile"); emptyLayout->addWidget(emptyImport,0,Qt::AlignHCenter); emptyLayout->addStretch(2);
    connect(emptyImport,&QPushButton::clicked,this,[this] { navigate(Route{ViewIds::Profiles}); if (route_.view==ViewIds::Profiles) addUrl(); });
    contentStack->addWidget(noProfile);
    // 来源 + 读取时间 + 唯一编辑入口：页面只复述内核事实，不承载第二个写入口。
    auto* sourceCaption=UiText::label(localized("RulesPage","Source: core API")); sourceCaption->setObjectName("rulesSourceCaption"); sourceCaption->setProperty("secondary",true); sourceCaption->setTextFormat(Qt::PlainText); sourceCaption->setWordWrap(true); content->addWidget(sourceCaption);
    auto* updatedAt=UiText::label(localized("RulesPage","Read at: not read yet")); updatedAt->setObjectName("rulesUpdatedAt"); updatedAt->setProperty("secondary",true); updatedAt->setTextFormat(Qt::PlainText); content->addWidget(updatedAt);
    auto* headerRow=new QHBoxLayout; auto* actualProfile=new QLabel; actualProfile->setObjectName("rulesRuntimeContext"); actualProfile->setTextFormat(Qt::PlainText); actualProfile->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred); headerRow->addWidget(actualProfile,1);
    auto* ruleNext=WindowParts::button(localized("RulesPage","Go to Profiles"),WindowParts::ButtonTier::Quiet); ruleNext->setObjectName("rulesNextStep"); headerRow->addWidget(ruleNext);
    // 只做导航：编辑入口唯一（配置卡右键 → RuleOverlayDialog），本页不再打开覆盖层。
    connect(ruleNext,&QPushButton::clicked,this,[this] { if (!controller_->state().ready) navigate(Route{ViewIds::Home}); else navigate(Route{ViewIds::Profiles}); });
    auto* connectionReference = new QLabel;
    connectionReference->setObjectName("rulesConnectionReference");
    connectionReference->setTextFormat(Qt::PlainText);
    connectionReference->setWordWrap(true);
    connectionReference->setProperty("secondary",true);
    connectionReference->hide();
    content->addWidget(connectionReference);
    auto* returnToConnections=WindowParts::button(localized("RulesPage","Back to connections"),WindowParts::ButtonTier::Quiet);
    returnToConnections->setObjectName("rulesReturnToConnections");
    returnToConnections->hide();
    content->addWidget(returnToConnections,0,Qt::AlignLeft);
    connect(returnToConnections,&QPushButton::clicked,this,[this] {
        navigate(Route{ViewIds::ProxyConnections,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Proxy});
    });
    const auto updateReference=[this,connectionReference] {
        const auto profile=connectionReference->property("profile").toString();
        if (profile.isEmpty()) return;
        const auto version=connectionReference->property("version").toString();
        bool current=false;
        for (const auto& item:controller_->profiles())
            if (item.id==profile) current=item.active==version && controller_->state().activeProfile==profile;
        UiText::set(connectionReference,"text",rulesConnectionReferenceText(
            connectionReference->property("observed").toString(),version,current));
        connectionReference->show();
    };
    connect(controller_,&AppController::stateChanged,connectionReference,updateReference);
    connect(controller_,&AppController::profilesChanged,connectionReference,updateReference);
    content->addLayout(headerRow);
    auto* tabs = new QTabWidget; tabs->setObjectName("rulesTabs"); rulesTabs_ = tabs; content->addWidget(tabs, 1);
    // 页签 0：订阅来源的只读镜像；页签 1：内核实际规则（页面生命周期按 rulesTabIndex()==1 订阅刷新）。
    auto* sourcePage = new QWidget; auto* sourceLayout = new QVBoxLayout(sourcePage); sourceLayout->setContentsMargins(UiTheme::Spacing2, UiTheme::Spacing2, UiTheme::Spacing2, UiTheme::Spacing2);
    auto* sourceRow = new QHBoxLayout; auto* profileLabel=UiText::label(localized("RulesPage","Profile")); profileLabel->setObjectName("rulesProfileLabel"); sourceRow->addWidget(profileLabel);
    rulesProfiles_ = new CompactComboBox; rulesProfiles_->setObjectName("rulesProfiles"); sourceRow->addWidget(rulesProfiles_, 1);
    auto* providers = button(localized("RulesPage","Rule sources…")); providers->setObjectName("ruleProviders"); sourceRow->addWidget(providers);
    connect(providers, &QPushButton::clicked, this, [this] { showProviders(rulesProfiles_->currentData().toString(), "rule-providers"); });
    sourceLayout->addLayout(sourceRow);
    auto* mirrorSummary=new QLabel; mirrorSummary->setObjectName("rulesMirrorSummary"); mirrorSummary->setProperty("secondary",true); mirrorSummary->setTextFormat(Qt::PlainText); sourceLayout->addWidget(mirrorSummary);
    auto* mirror=WindowParts::table(0,4); mirror->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel); mirror->setObjectName("customRulesList"); UiText::set(mirror,"accessibleName",localized("RulesPage","Saved profile rules (read-only)")); mirror->setHorizontalHeaderLabels({localized("RulesPage","Order").render(),localized("RulesPage","Type").render(),localized("RulesPage","Match").render(),localized("RulesPage","Target").render()}); mirror->setSelectionBehavior(QAbstractItemView::SelectRows); mirror->setSelectionMode(QAbstractItemView::SingleSelection); mirror->setEditTriggers(QAbstractItemView::NoEditTriggers); mirror->verticalHeader()->hide(); styleTable(mirror); mirror->horizontalHeader()->setSectionResizeMode(2,QHeaderView::Stretch); mirror->setColumnWidth(0,64); mirror->setColumnWidth(1,135); mirror->setColumnWidth(3,140); auto* mirrorEmpty=emptyState(mirror,QString()); UiText::set(mirrorEmpty,"text",localized("RulesPage","This profile has no saved priority rules")); sourceLayout->addWidget(mirror,1);
    tabs->addTab(sourcePage, localized("RulesPage","Profile rules").render());
    auto* readPage = new QWidget; auto* readLayout = new QVBoxLayout(readPage); readLayout->setContentsMargins(UiTheme::Spacing2,UiTheme::Spacing2,UiTheme::Spacing2,UiTheme::Spacing2); auto* filter = new QLineEdit; filter->setObjectName("activeRulesSearch"); UiText::set(filter,"placeholderText",localized("RulesPage","Search rule type, match value or target policy")); filter->setClearButtonEnabled(true); readLayout->addWidget(filter);
    rulesFilter_.setSourceModel(&rulesModel_); rulesFilter_.setFilterKeyColumn(-1); rulesFilter_.setFilterCaseSensitivity(Qt::CaseInsensitive); connect(filter, &QLineEdit::textChanged, &rulesFilter_, &QSortFilterProxyModel::setFilterFixedString);
    auto* active = WindowParts::tableView(); active->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel); active->setObjectName("activeRulesTable"); active->setModel(&rulesFilter_); active->setEditTriggers(QAbstractItemView::NoEditTriggers); active->verticalHeader()->hide(); styleTable(active); active->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch); active->setColumnWidth(0, 130); active->setColumnWidth(2, 140); readLayout->addWidget(active); auto* emptyRuntime=emptyState(active,QString()); emptyRuntime->setObjectName("rulesRuntimeEmpty"); UiText::set(emptyRuntime,"text",localized("RulesPage","Core rules not read yet")); tabs->addTab(readPage, localized("RulesPage","Active core rules").render());
    tabs->setCurrentIndex(1);
    // 语言切换只重绘镜像表头/行、页签与配置选择器文字；不重读镜像、不 reset 模型、不触发规则请求。
    auto* language=new TranslationScope(page);
    const auto refreshChrome=[this,mirror,tabs] {
        mirror->setHorizontalHeaderLabels({localized("RulesPage","Order").render(),localized("RulesPage","Type").render(),localized("RulesPage","Match").render(),localized("RulesPage","Target").render()});
        for (int row=0;row<mirror->rowCount();++row) renderRuleMirrorRow(mirror,row);
        tabs->setTabText(0,localized("RulesPage","Profile rules").render());
        tabs->setTabText(1,localized("RulesPage","Active core rules").render());
        if (!rulesProfiles_) return;
        const QSignalBlocker block(rulesProfiles_);
        for (int index=0;index<rulesProfiles_->count();++index) {
            const auto name=rulesProfiles_->itemData(index,Qt::UserRole+1).toString();
            const bool current=rulesProfiles_->itemData(index,Qt::UserRole+2).toBool();
            rulesProfiles_->setItemText(index,current?localized("RulesPage","%1 · Current").arg(name).render():name);
        }
    };
    language->bind(page,refreshChrome);
    connect(tabs, &QTabWidget::currentChanged, this, [this](int index) { controller_->setRulesVisible(isVisible() && route_.view == ViewIds::Rules && index == 1); if (index == 1) controller_->refreshRules(); updateActions(); });
    connect(rulesProfiles_, &QComboBox::currentIndexChanged, this, [this] { refreshRuleMirror(); });
    connect(controller_,&AppController::stateChanged,page,[this,page] { refreshRulesReadOnlyCaptions(this,controller_); });
    connect(controller_,&AppController::profilesChanged,page,[this,page] { refreshRulesReadOnlyCaptions(this,controller_); });
    connect(controller_,&AppController::rulesChanged,page,[this,page] {
        if (auto* updated=page->findChild<QLabel*>("rulesUpdatedAt")) {
            const bool snapshot=controller_->rulesLoaded() || !controller_->rulesError().isEmpty() || !controller_->activeRules().isEmpty();
            if (snapshot) updated->setProperty("readAt",QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss"));
        }
        refreshRulesReadOnlyCaptions(this,controller_);
    });
    refreshRulesReadOnlyCaptions(this,controller_);
    updateRulesProfiles();
    return page;
}
void MainWindow::rebuildRuleList() {
    // 只读镜像：展示所选订阅已保存的前置/追加规则；不接收任何编辑，也不产生草稿。
    Profile profile; bool found=false;
    for (const auto& candidate:controller_->profiles()) if (candidate.id==rulesSourceProfile_) { profile=candidate; found=true; break; }
    if (auto* summary=findChild<QLabel*>("rulesMirrorSummary"))
        UiText::set(summary,"text",found ? localized("RulesPage","%1 prepend · %2 append · %3 disabled").arg(profile.customRules.size()).arg(profile.appendRules.size()).arg(profile.disabledRules.size())
                                         : localized("RulesPage","No profile rules to display"));
    auto* list=findChild<QTableWidget*>("customRulesList"); if (!list) return;
    const QSignalBlocker block(list); list->setRowCount(0);
    if (!found) return;
    const auto append=[list](const QString& group,const QString& definition) {
        const auto fields=RuleDraft::fields(definition); const auto type=fields.value(0); const int row=list->rowCount(); list->insertRow(row);
        auto* groupItem=new QTableWidgetItem(ruleGroupLabel(group).render()); groupItem->setData(Qt::UserRole,group); list->setItem(row,0,groupItem);
        auto* typeItem=new QTableWidgetItem(RuleDraft::label(type)); typeItem->setData(Qt::UserRole,type); list->setItem(row,1,typeItem);
        list->setItem(row,2,new QTableWidgetItem(type=="MATCH"?localized("RulesPage","All requests").render():fields.value(1)));
        list->setItem(row,3,new QTableWidgetItem(fields.value(type=="MATCH"?1:2)));
        for (int column=0;column<4;++column) list->item(row,column)->setToolTip(definition);
    };
    for (const auto& rule:profile.customRules) append("prepend",rule);
    for (const auto& rule:profile.appendRules) append("append",rule);
}
void MainWindow::updateRulesProfiles() {
    if (!rulesProfiles_) return;
    const auto selected = rulesProfiles_->currentData().toString();
    { const QSignalBlocker block(rulesProfiles_); rulesProfiles_->clear();
      for (const auto& p : controller_->profiles()) {
          const bool current=p.id == controller_->state().activeProfile;
          rulesProfiles_->addItem(current ? localized("RulesPage","%1 · Current").arg(p.name).render() : p.name, p.id);
          rulesProfiles_->setItemData(rulesProfiles_->count()-1,p.name,Qt::UserRole+1);
          rulesProfiles_->setItemData(rulesProfiles_->count()-1,current,Qt::UserRole+2);
      }
      auto index = rulesProfiles_->findData(selected); if (index < 0) index = rulesProfiles_->findData(controller_->state().activeProfile); rulesProfiles_->setCurrentIndex(index < 0 && rulesProfiles_->count() ? 0 : index); }
    const bool hasProfile=rulesProfiles_->count()>0;
    if (auto* stack=findChild<QStackedWidget*>("rulesContentStack")) stack->setCurrentIndex(hasProfile?0:1);
    if (auto* back=findChild<QPushButton*>("rulesBack")) back->setVisible(hasProfile);
    refreshRuleMirror();
    refreshRulesReadOnlyCaptions(this,controller_);
}
void MainWindow::refreshRuleMirror() {
    if (!rulesProfiles_) return;
    rulesSourceProfile_ = rulesProfiles_->currentData().toString();
    rebuildRuleList(); updateActions();
    refreshRulesReadOnlyCaptions(this,controller_);
}
void MainWindow::prefillConnectionRule(const QJsonObject& suggestion) {
    const auto id=suggestion.value("profile").toString(); Profile profile; bool found=false; for (const auto& item:controller_->profiles()) if (item.id==id) { profile=item; found=true; }
    const auto refuse=[this](const LocalizedText& error) { UiText::set(message_,"text",error); UiText::set(message_,"toolTip",error); };
    if ((suggestion.contains("generation")&&static_cast<quint64>(suggestion.value("generation").toInteger())!=controller_->state().generation)||!found||!controller_->state().ready||controller_->state().activeProfile!=id||profile.active!=suggestion.value("active_version").toString()||controller_->state().busy||controller_->state().exiting||controller_->state().readOnly) { refuse(localized("RulesPage","The connection source changed or is not editable; the rule draft was not modified.")); return; }
    const auto type=suggestion.value("type").toString(),payload=suggestion.value("payload").toString(),option=suggestion.value("option").toString(); auto target=suggestion.value("target").toString();
    if (!QStringList{"DOMAIN","IP-CIDR","IP-CIDR6","PROCESS-NAME"}.contains(type)||!RuleDraft::check({RuleDraft::compose({type,payload,"DIRECT",option})},{},{},false).ok) { refuse(localized("RulesPage","This connection field cannot safely prefill a rule. Open the overlay from the profile card context menu and edit it manually.")); return; }
    if (target=="GLOBAL"||target.contains(',')||(!QStringList{"DIRECT","REJECT"}.contains(target)&&!controller_->proxies().contains(target))) target.clear();
    const auto expected=RuleDraft::snapshot(profile); QStringList prepend=profile.customRules;
    const auto candidate=RuleDraft::compose({type,payload,target,option}); const bool exists=prepend.contains(candidate);
    if (!exists&&prepend.size()+profile.appendRules.size()>=256) { refuse(localized("RulesPage","Prepend and append rules already total 256; remove some in the overlay first.")); return; } if (!exists) prepend.prepend(candidate);
    // %2 是嵌套的 LocalizedText：外层与内层都保留源，不在拼句时把内层渲染成字符串。
    const auto observedValue=suggestion.value("observed_at");
    const LocalizedText observed=observedValue.isString()?LocalizedText::literal(observedValue.toString()):localized("RulesPage","unknown");
    const LocalizedText placement=exists?localized("RulesPage","An identical entry is already present; "):localized("RulesPage","The new entry is placed first in the prepend list; ");
    const LocalizedText originNote=localized("RulesPage","From the connection observation snapshot · sampled %1. %2Review the match scope and target; nothing changes on the network until you save.").arg(observed).arg(placement);
    // contextNote 的 QString 入参是既有窗口协议；留空后把同一 LocalizedText 绑定到来源标签，语言切换连同内层一起重绘。
    auto* dialog=new RuleOverlayDialog(controller_,id,this,{{"prepend",QJsonArray::fromStringList(prepend)},{"expected",expected},{"contextNote",QString()}});
    if (auto* origin=dialog->findChild<QLabel*>("ruleDraftOrigin")) UiText::set(origin,"text",originNote);
    if (auto* table=dialog->findChild<QTableWidget*>("prependRulesTable")) table->setCurrentCell(prepend.indexOf(candidate),2);
    connect(dialog,&QDialog::accepted,this,[this,id] { if (rulesSourceProfile_!=id) return; refreshRuleMirror(); if (route_.view==ViewIds::Rules) controller_->refreshRules(); });
    navigate(Route{ViewIds::Profiles});
    if (route_.view != ViewIds::Profiles) { dialog->deleteLater(); return; }
    auto* workspace=taskWorkspace();
    if (!workspace->configure("profile:"+id,profile.name,{},[this] { returnFromWorkspace(); })) { dialog->deleteLater(); return; }
    profileDetailId_=id; presentTask(dialog,"rules",localized("RulesPage","Rules").render());
}
QString MainWindow::activeProfileName() const {
    const auto id = controller_->state().activeProfile;
    if (id.isEmpty()) return {};
    for (const auto& profile : controller_->profiles()) if (profile.id == id) return profile.name;
    return {};
}

// W3：连接页的刷新由页面自己做；宿主只把 controller 的快照变化转给当前页面。
void MainWindow::updateConnections() {
    if (proxyConnectionsPage_) proxyConnectionsPage_->refresh();
}
void MainWindow::connectionDetails(bool copy) {
    // 连接页拥有表格与选择；详情内容由抽屉承载（P2.6），规则预填仍属于宿主（跨页动作）。
    if (!proxyConnectionsPage_) return;
    const auto id = proxyConnectionsPage_->selectedId();
    if (id.isEmpty()) return;
    if (copy) {
        const auto text = proxyConnectionsPage_->selectedEvidence();
        if (!text.isEmpty()) QApplication::clipboard()->setText(text);
        return;
    }
    const auto row = proxyConnectionsPage_->selectedRow();
    const auto profile = controller_->state().activeProfile;
    QString version;
    for (const auto& item : controller_->profiles()) if (item.id == profile) version = item.active;
    auto* drawer = qobject_cast<DetailsDrawer*>(detailsDrawer_.data());
    if (!drawer) {
        drawer = new DetailsDrawer(findChild<QWidget*>("contentSurface"));
        detailsDrawer_ = drawer;
    }
    // 抽屉是所有详情共用的外壳：QWidget::close() 隐藏它，同时触发 closed() 释放快照内容。
    // MainWindowNavigation 的离开页面/退出路径仍按 QWidget 关闭详情，不需要第二套开关。
    connectionDetail_ = drawer;
    if (!connectionDetailsCloseConnected_) {
        connectionDetailsCloseConnected_ = true;
        connect(drawer, &DetailsDrawer::closed, this, [this] { connectionDetail_ = nullptr; });
    }
    drawer->clearContent();
    drawer->setHeader(localized("ConnectionDetails","Connection details"), localized("ConnectionDetails","Observation snapshot captured when opened"));
    auto* inspector = new ConnectionDetailsInspector(controller_, drawer, row, profile, version, drawer);
    connect(inspector, &ConnectionDetailsInspector::browseGroup, this, [this, profile, version](const QString& group) {
        bool current = false;
        for (const auto& item : controller_->profiles()) if (item.id == profile) current = item.active == version;
        if (!current || controller_->state().activeProfile != profile) return;
        const auto index = profilesCombo_->findData(profile);
        if (index < 0) return;
        const auto destination = workspaceRoute(WorkspaceArea::Proxy, WorkspacePage::Members);
        navigate(destination);
        if (route_ != destination) return;
        profilesCombo_->setCurrentIndex(index);
        selectGroup(group);
    });
    connect(inspector, &ConnectionDetailsInspector::browseRules, this, [this,drawer,profile,version,row] {
        drawer->close();
        navigate(Route{ViewIds::Rules});
        if (auto* reference=findChild<QLabel*>("rulesConnectionReference")) {
            reference->setProperty("profile",profile);
            reference->setProperty("version",version);
            reference->setProperty("observed",row.value("_observed_at").toString());
            UiText::set(reference,"text",rulesConnectionReferenceText(row.value("_observed_at").toString(),version,true));
            reference->show();
            if (auto* back=findChild<QPushButton*>("rulesReturnToConnections")) back->show();
        }
    });
    connect(inspector, &ConnectionDetailsInspector::createRule, this, &MainWindow::prefillConnectionRule);
    // 关闭后焦点必须回到来源行/表格：右键菜单、Enter、双击与程序化 action 的当前
    // 焦点各不相同（菜单/搜索框），显式指定连接表作为归还目标。
    drawer->open(proxyConnectionsPage_->table());
}
}