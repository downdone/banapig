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
#include "WebsiteTestsPage.h"
#include "CompactComboBox.h"
#include "UiIcons.h"
#include "WidgetStyle.h"
#include "profile/RuleDraft.h"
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
void MainWindow::copyDiagnosticsSummary() {
    // 只拼可公开的事实：计数、速率、状态词。订阅、令牌与原始 YAML 都不进入这里。
    const auto& state = controller_->state();
    const auto& totals = controller_->homeMetrics()->snapshot();
    const auto amount = [](const QJsonValue& value) { return value.isDouble() ? ActivityTableModel::formatBytes(value.toDouble()) : QString("—"); };
    const auto text = QString("Banapig %1 · %2\n内核：%3 · 系统代理：%4 · TUN：%5\n上传 %6 · 下载 %7 · 活动连接 %8\n最近日志 %9 行")
        .arg(QString(BANAPIG_VERSION), QDateTime::currentDateTime().toString(Qt::ISODate), state.ready ? QString("运行中") : QString("未就绪"),
             proxyStateText(state.proxy), state.tunObserved ? QString("已接管") : QString("未接管"),
             amount(totals.value("uploadTotal")), amount(totals.value("downloadTotal")),
             QString::number(controller_->connections().size()), QString::number(controller_->diagnostics()->lines().size()));
    QApplication::clipboard()->setText(text);
    message_->setText("诊断摘要已复制到剪贴板"); message_->setToolTip(text);
}
namespace {
// P2.1：规则页只读。来源、读取时间与唯一编辑入口说明都由 Controller 快照推导，
// 不在 UI 保存第二份规则状态；写入仍然只发生在 RuleOverlayDialog（订阅卡右键）。
void refreshRulesReadOnlyCaptions(MainWindow* window, AppController* controller) {
    if (!window || !controller) return;
    const auto& state = controller->state();
    Profile running; bool hasRunning = false;
    for (const auto& profile : controller->profiles())
        if (profile.id == state.activeProfile) { running = profile; hasRunning = true; break; }
    if (auto* caption = window->findChild<QLabel*>("rulesSourceCaption")) {
        QString text = QStringLiteral("来源：内核 API");
        if (hasRunning) {
            const auto version = running.active.isEmpty() ? running.candidate : running.active;
            text += QStringLiteral(" · 当前运行配置「%1」").arg(running.name);
            if (!version.isEmpty()) text += QStringLiteral(" · 版本 %1").arg(version.left(8));
        } else {
            text += QStringLiteral(" · 当前没有正在运行的配置");
        }
        caption->setText(text); caption->setToolTip(text);
    }
    if (auto* updated = window->findChild<QLabel*>("rulesUpdatedAt")) {
        const auto readAt = updated->property("readAt").toString();
        const auto& error = controller->rulesError();
        QString text;
        if (!state.ready) text = QStringLiteral("读取时间：内核未就绪");
        else if (!readAt.isEmpty()) text = QStringLiteral("读取时间：") + readAt + (error.isEmpty() ? QString() : QStringLiteral(" · 最近一次读取失败"));
        else if (!error.isEmpty()) text = QStringLiteral("读取时间：读取失败");
        else text = QStringLiteral("读取时间：尚未读取");
        updated->setText(text);
        updated->setToolTip(error.isEmpty() ? text : QStringLiteral("读取失败：") + error);
    }
}
} // namespace
QWidget* MainWindow::rulesPage() {
    auto* page = new QWidget; auto* layout = new QVBoxLayout(page); layout->setContentsMargins(0, 0, 0, 0); layout->setSpacing(UiTheme::PanelGap);
    auto* back=PrototypeUi::back(layout,"rulesBack","返回配置"); connect(back,&QPushButton::clicked,this,[this] {
        if (rulesSaving_) return;
        // 只读页没有草稿可丢弃：返回只恢复来源配置，不再有"放弃修改"分支。
        navigate(Route{ViewIds::Profiles});
        if (route_.view==ViewIds::Profiles && profileDetailId_!=rulesDraftProfile_ && !rulesDraftProfile_.isEmpty()) showProfileDetails(rulesDraftProfile_);
    });
    auto* contentStack=new QStackedWidget; contentStack->setObjectName("rulesContentStack"); layout->addWidget(contentStack,1);
    auto* box = panel(); box->setObjectName("rulesReadOnlySurface"); auto* content = new QVBoxLayout(box); content->setContentsMargins(UiTheme::Spacing3, UiTheme::Spacing3, UiTheme::Spacing3, UiTheme::Spacing3); contentStack->addWidget(box);
    auto* noProfile=new QWidget; noProfile->setObjectName("rulesNoProfile"); auto* emptyLayout=new QVBoxLayout(noProfile); emptyLayout->addStretch(1);
    auto* emptyTitle=new QLabel("还没有配置"); emptyTitle->setAlignment(Qt::AlignCenter); emptyLayout->addWidget(emptyTitle);
    auto* emptyCaption=new QLabel("导入配置后可查看内核实际规则。编辑请从配置卡右键「编辑分流规则…」。"); emptyCaption->setProperty("secondary",true); emptyCaption->setAlignment(Qt::AlignCenter); emptyCaption->setWordWrap(true); emptyCaption->hide(); emptyLayout->addWidget(emptyCaption);
    auto* emptyImport = WindowParts::button("导入配置", WindowParts::ButtonTier::Primary); emptyImport->setObjectName("rulesImportProfile"); emptyLayout->addWidget(emptyImport,0,Qt::AlignHCenter); emptyLayout->addStretch(2);
    connect(emptyImport,&QPushButton::clicked,this,[this] { navigate(Route{ViewIds::Profiles}); if (route_.view==ViewIds::Profiles) addUrl(); });
    contentStack->addWidget(noProfile);
    // 来源 + 读取时间 + 唯一编辑入口：页面只复述内核事实，不承载第二个写入口。
    auto* sourceCaption=new QLabel("来源：内核 API"); sourceCaption->setObjectName("rulesSourceCaption"); sourceCaption->setProperty("secondary",true); sourceCaption->setTextFormat(Qt::PlainText); sourceCaption->setWordWrap(true); content->addWidget(sourceCaption);
    auto* updatedAt=new QLabel("读取时间：尚未读取"); updatedAt->setObjectName("rulesUpdatedAt"); updatedAt->setProperty("secondary",true); updatedAt->setTextFormat(Qt::PlainText); content->addWidget(updatedAt);
    auto* editHint=new QLabel("编辑请从配置卡右键「编辑分流规则…」。本页只读，没有保存按钮。"); editHint->setObjectName("rulesEditHint"); editHint->setWordWrap(true); editHint->hide(); content->addWidget(editHint);
    auto* headerRow=new QHBoxLayout; auto* actualProfile=new QLabel; actualProfile->setObjectName("rulesRuntimeContext"); actualProfile->setTextFormat(Qt::PlainText); actualProfile->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred); headerRow->addWidget(actualProfile,1);
    auto* ruleNext=WindowParts::button("前往配置",WindowParts::ButtonTier::Quiet); ruleNext->setObjectName("rulesNextStep"); headerRow->addWidget(ruleNext);
    // 只做导航：编辑入口唯一（配置卡右键 → RuleOverlayDialog），本页不再打开覆盖层。
    connect(ruleNext,&QPushButton::clicked,this,[this] { if (!controller_->state().ready) navigate(Route{ViewIds::Home}); else navigate(Route{ViewIds::Profiles}); });
    auto* connectionReference = new QLabel;
    connectionReference->setObjectName("rulesConnectionReference");
    connectionReference->setTextFormat(Qt::PlainText);
    connectionReference->setWordWrap(true);
    connectionReference->setProperty("secondary",true);
    connectionReference->hide();
    content->addWidget(connectionReference);
    auto* returnToConnections=WindowParts::button("返回连接列表",WindowParts::ButtonTier::Quiet);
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
        connectionReference->setText(current
            ? QString("来源连接快照 · %1 · 运行版本 %2；核心未提供唯一规则 ID，以下只读当前规则集合").arg(connectionReference->property("observed").toString(),version)
            : QString("运行版本已变化，无法定位原连接规则；原版本 %1").arg(version));
        connectionReference->show();
    };
    connect(controller_,&AppController::stateChanged,connectionReference,updateReference);
    connect(controller_,&AppController::profilesChanged,connectionReference,updateReference);
    content->addLayout(headerRow);
    auto* tabs = new QTabWidget; tabs->setObjectName("rulesTabs"); rulesTabs_ = tabs; content->addWidget(tabs, 1);
    // 页签 0：订阅来源的只读镜像；页签 1：内核实际规则（页面生命周期按 rulesTabIndex()==1 订阅刷新）。
    auto* sourcePage = new QWidget; auto* sourceLayout = new QVBoxLayout(sourcePage); sourceLayout->setContentsMargins(UiTheme::Spacing2, UiTheme::Spacing2, UiTheme::Spacing2, UiTheme::Spacing2);
    auto* sourceRow = new QHBoxLayout; auto* profileLabel=new QLabel("配置"); profileLabel->setObjectName("rulesProfileLabel"); sourceRow->addWidget(profileLabel);
    rulesProfiles_ = new CompactComboBox; rulesProfiles_->setObjectName("rulesProfiles"); sourceRow->addWidget(rulesProfiles_, 1);
    auto* providers = button("规则源…"); providers->setObjectName("ruleProviders"); sourceRow->addWidget(providers);
    connect(providers, &QPushButton::clicked, this, [this] { showProviders(rulesProfiles_->currentData().toString(), "rule-providers"); });
    sourceLayout->addLayout(sourceRow);
    auto* mirrorSummary=new QLabel; mirrorSummary->setObjectName("rulesMirrorSummary"); mirrorSummary->setProperty("secondary",true); mirrorSummary->setTextFormat(Qt::PlainText); sourceLayout->addWidget(mirrorSummary);
    auto* mirror=new QTableWidget(0,4); mirror->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel); mirror->setObjectName("customRulesList"); mirror->setAccessibleName("已保存配置规则（只读）"); mirror->setHorizontalHeaderLabels({"顺序","类型","匹配内容","目标"}); mirror->setSelectionBehavior(QAbstractItemView::SelectRows); mirror->setSelectionMode(QAbstractItemView::SingleSelection); mirror->setEditTriggers(QAbstractItemView::NoEditTriggers); mirror->verticalHeader()->hide(); styleTable(mirror); mirror->horizontalHeader()->setSectionResizeMode(2,QHeaderView::Stretch); mirror->setColumnWidth(0,64); mirror->setColumnWidth(1,135); mirror->setColumnWidth(3,140); emptyState(mirror,"该配置没有保存的优先规则"); sourceLayout->addWidget(mirror,1);
    tabs->addTab(sourcePage, "配置规则");
    auto* readPage = new QWidget; auto* readLayout = new QVBoxLayout(readPage); readLayout->setContentsMargins(UiTheme::Spacing2,UiTheme::Spacing2,UiTheme::Spacing2,UiTheme::Spacing2); auto* filter = new QLineEdit; filter->setObjectName("activeRulesSearch"); filter->setPlaceholderText("检索规则类型 / 匹配内容 / 目标策略"); filter->setClearButtonEnabled(true); readLayout->addWidget(filter);
    rulesFilter_.setSourceModel(&rulesModel_); rulesFilter_.setFilterKeyColumn(-1); rulesFilter_.setFilterCaseSensitivity(Qt::CaseInsensitive); connect(filter, &QLineEdit::textChanged, &rulesFilter_, &QSortFilterProxyModel::setFilterFixedString);
    auto* active = new QTableView; active->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel); active->setObjectName("activeRulesTable"); active->setModel(&rulesFilter_); active->setEditTriggers(QAbstractItemView::NoEditTriggers); active->verticalHeader()->hide(); styleTable(active); active->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch); active->setColumnWidth(0, 130); active->setColumnWidth(2, 140); readLayout->addWidget(active); auto* emptyRuntime=emptyState(active,"暂未读取到内核规则"); emptyRuntime->setObjectName("rulesRuntimeEmpty"); tabs->addTab(readPage, "内核实际规则");
    tabs->setCurrentIndex(1);
    connect(tabs, &QTabWidget::currentChanged, this, [this](int index) { controller_->setRulesVisible(isVisible() && route_.view == ViewIds::Rules && index == 1); if (index == 1) controller_->refreshRules(); updateActions(); });
    connect(rulesProfiles_, &QComboBox::currentIndexChanged, this, [this] { loadRuleDraft(); });
    // 兼容外壳：MainWindowState.cpp / MainWindowFeedback.cpp（本切片无写权限）仍按成员名启停
    // 旧编辑控件；把它们放进隐藏容器，只保留指针可达，页面上不存在第二个写入口。
    // 后续批次应把这两个文件中的旧规则草稿分支删掉并移除这些占位。
    auto* legacy=new QWidget(page); legacy->setObjectName("rulesLegacyHandles"); legacy->setVisible(false);
    rulesEditor_ = new QPlainTextEdit(legacy); rulesEditor_->setObjectName("customRulesEditor"); rulesEditor_->setReadOnly(true); rulesEditor_->setVisible(false);
    ruleTarget_ = new CompactComboBox(legacy); ruleTarget_->setObjectName("ruleTarget"); ruleTarget_->addItem("直连 · DIRECT","DIRECT"); ruleTarget_->addItem("阻断 · REJECT","REJECT"); ruleTarget_->setVisible(false);
    saveRules_ = WindowParts::button("保存规则"); saveRules_->setParent(legacy); saveRules_->setObjectName("saveCustomRules"); saveRules_->setVisible(false);
    auto* statusRow=new QHBoxLayout; rulesHint_ = new ElidedLabel; rulesHint_->setObjectName("secondaryText"); rulesHint_->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred); rulesHint_->setText("只读视图"); statusRow->addWidget(rulesHint_,1); content->addLayout(statusRow);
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
    for (const auto& candidate:controller_->profiles()) if (candidate.id==rulesDraftProfile_) { profile=candidate; found=true; break; }
    if (auto* summary=findChild<QLabel*>("rulesMirrorSummary"))
        summary->setText(found ? QString("前置 %1 条 · 追加 %2 条 · 屏蔽 %3 条").arg(profile.customRules.size()).arg(profile.appendRules.size()).arg(profile.disabledRules.size())
                               : QString("没有可显示的配置规则"));
    auto* list=findChild<QTableWidget*>("customRulesList"); if (!list) return;
    const QSignalBlocker block(list); list->setRowCount(0);
    if (!found) return;
    const auto append=[list](const QString& group,const QString& definition) {
        const auto fields=RuleDraft::fields(definition); const int row=list->rowCount(); list->insertRow(row);
        list->setItem(row,0,new QTableWidgetItem(group));
        list->setItem(row,1,new QTableWidgetItem(RuleDraft::label(fields.value(0))));
        list->setItem(row,2,new QTableWidgetItem(fields.value(0)=="MATCH"?QString("全部请求"):fields.value(1)));
        list->setItem(row,3,new QTableWidgetItem(fields.value(fields.value(0)=="MATCH"?1:2)));
        for (int column=0;column<4;++column) list->item(row,column)->setToolTip(definition);
    };
    for (const auto& rule:profile.customRules) append("前置",rule);
    for (const auto& rule:profile.appendRules) append("追加",rule);
}
void MainWindow::updateRulesProfiles() {
    if (!rulesProfiles_) return;
    const auto selected = rulesProfiles_->currentData().toString();
    { const QSignalBlocker block(rulesProfiles_); rulesProfiles_->clear();
      for (const auto& p : controller_->profiles()) rulesProfiles_->addItem(p.name + (p.id == controller_->state().activeProfile ? " · 当前" : ""), p.id);
      auto index = rulesProfiles_->findData(selected); if (index < 0) index = rulesProfiles_->findData(controller_->state().activeProfile); rulesProfiles_->setCurrentIndex(index < 0 && rulesProfiles_->count() ? 0 : index); }
    const bool hasProfile=rulesProfiles_->count()>0;
    if (auto* stack=findChild<QStackedWidget*>("rulesContentStack")) stack->setCurrentIndex(hasProfile?0:1);
    if (auto* back=findChild<QPushButton*>("rulesBack")) back->setVisible(hasProfile);
    loadRuleDraft();
    refreshRulesReadOnlyCaptions(this,controller_);
}
void MainWindow::loadRuleDraft() {
    // 名字保留以兼容 PageServices 契约，但只读页没有草稿：这里只同步来源对象与只读镜像。
    rulesDirty_ = false; rulesSaving_ = false;
    if (!rulesProfiles_) return;
    rulesDraftProfile_ = rulesProfiles_->currentData().toString();
    Profile profile; bool found=false;
    for (const auto& candidate:controller_->profiles()) if (candidate.id==rulesDraftProfile_) { profile=candidate; found=true; break; }
    rulesExpected_ = found ? RuleDraft::snapshot(profile) : QJsonObject{};
    if (rulesEditor_) { const QSignalBlocker block(rulesEditor_); rulesEditor_->setPlainText(profile.customRules.join('\n')); rulesEditor_->setReadOnly(true); }
    ruleTargets_.clear(); ruleProviders_.clear(); ruleReferencesKnown_=false;
    rebuildRuleList(); updateActions();
    refreshRulesReadOnlyCaptions(this,controller_);
}
void MainWindow::prefillConnectionRule(const QJsonObject& suggestion) {
    const auto id=suggestion.value("profile").toString(); Profile profile; bool found=false; for (const auto& item:controller_->profiles()) if (item.id==id) { profile=item; found=true; }
    const auto refuse=[this](const QString& error) { message_->setText(error); message_->setToolTip(error); };
    if ((suggestion.contains("generation")&&static_cast<quint64>(suggestion.value("generation").toInteger())!=controller_->state().generation)||!found||!controller_->state().ready||controller_->state().activeProfile!=id||profile.active!=suggestion.value("active_version").toString()||controller_->state().busy||controller_->state().exiting||controller_->state().readOnly) { refuse("连接来源已变化或当前不可编辑；没有修改规则草稿。"); return; }
    const auto type=suggestion.value("type").toString(),payload=suggestion.value("payload").toString(),option=suggestion.value("option").toString(); auto target=suggestion.value("target").toString();
    if (!QStringList{"DOMAIN","IP-CIDR","IP-CIDR6","PROCESS-NAME"}.contains(type)||!RuleDraft::check({RuleDraft::compose({type,payload,"DIRECT",option})},{},{},false).ok) { refuse("该连接字段无法安全预填规则，请在配置卡右键打开覆盖层后手动编辑。"); return; }
    if (target=="GLOBAL"||target.contains(',')||(!QStringList{"DIRECT","REJECT"}.contains(target)&&!controller_->proxies().contains(target))) target.clear();
    const auto expected=RuleDraft::snapshot(profile); QStringList prepend=profile.customRules;
    const auto candidate=RuleDraft::compose({type,payload,target,option}); const bool exists=prepend.contains(candidate);
    if (!exists&&prepend.size()+profile.appendRules.size()>=256) { refuse("前置和追加已达256条；请先在覆盖层里减少条目。"); return; } if (!exists) prepend.prepend(candidate);
    auto* dialog=new RuleOverlayDialog(controller_,id,this,{{"prepend",QJsonArray::fromStringList(prepend)},{"expected",expected},{"contextNote",QString("来自连接观察快照 · 采样 %1。%2请核对匹配范围和目标，点击保存前不会改变网络。").arg(suggestion.value("observed_at").toString("未知"),exists?QString("已定位已有同样条目；"):QString("新条目置于前置首行；"))}});
    if (auto* table=dialog->findChild<QTableWidget*>("prependRulesTable")) table->setCurrentCell(prepend.indexOf(candidate),2);
    connect(dialog,&QDialog::accepted,this,[this,id] { if (rulesDraftProfile_!=id) return; loadRuleDraft(); if (route_.view==ViewIds::Rules) controller_->refreshRules(); });
    navigate(Route{ViewIds::Profiles});
    if (route_.view != ViewIds::Profiles) { dialog->deleteLater(); return; }
    auto* workspace=taskWorkspace();
    if (!workspace->configure("profile:"+id,profile.name,{},[this] { returnFromWorkspace(); })) { dialog->deleteLater(); return; }
    profileDetailId_=id; presentTask(dialog,"rules","规则");
}
QString MainWindow::ruleDraftError() const {
    // 只读页没有草稿，也没有页内提交；校验错误只在 RuleOverlayDialog 内出现。
    return {};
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
    drawer->setHeader("连接详情", "打开时的观察快照");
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
            reference->setText(QString("来源连接快照 · %1 · 运行版本 %2；核心未提供唯一规则 ID，以下只读当前规则集合").arg(row.value("_observed_at").toString(),version));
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