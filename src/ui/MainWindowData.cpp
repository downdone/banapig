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
#include <QDialogButtonBox>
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

namespace mlash {
using namespace WindowParts;
using ui::bindContainer;
void MainWindow::copyDiagnosticsSummary() {
    // 只拼可公开的事实：计数、速率、状态词。订阅、令牌与原始 YAML 都不进入这里。
    const auto& state = controller_->state();
    const auto& totals = controller_->homeMetrics()->snapshot();
    const auto amount = [](const QJsonValue& value) { return value.isDouble() ? ActivityTableModel::formatBytes(value.toDouble()) : QString("—"); };
    const auto text = QString("Mlash %1 · %2\n内核：%3 · 系统代理：%4 · TUN：%5\n上传 %6 · 下载 %7 · 活动连接 %8\n最近日志 %9 行")
        .arg(QString(MLASH_VERSION), QDateTime::currentDateTime().toString(Qt::ISODate), state.ready ? QString("运行中") : QString("未就绪"),
             proxyStateText(state.proxy), state.tunObserved ? QString("已接管") : QString("未接管"),
             amount(totals.value("uploadTotal")), amount(totals.value("downloadTotal")),
             QString::number(controller_->connections().size()), QString::number(controller_->diagnostics()->lines().size()));
    QApplication::clipboard()->setText(text);
    message_->setText("诊断摘要已复制到剪贴板"); message_->setToolTip(text);
}
QWidget* MainWindow::rulesPage() {
    auto* page = new QWidget; auto* layout = new QVBoxLayout(page); layout->setContentsMargins(0, 0, 0, 0); layout->setSpacing(UiTheme::PanelGap);
    auto* back=PrototypeUi::back(layout,"rulesBack","返回订阅"); connect(back,&QPushButton::clicked,this,[this] {
        if (rulesSaving_) return;
        if (rulesDirty_) { if (QMessageBox::question(this,"未保存的规则","放弃当前规则修改并返回？",QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes) return; rulesDirty_=false; loadRuleDraft(); }
        navigate(Route{ViewIds::Profiles});
        if (route_.view==ViewIds::Profiles && profileDetailId_!=rulesDraftProfile_ && !rulesDraftProfile_.isEmpty()) showProfileDetails(rulesDraftProfile_);
    });
    auto* contentStack=new QStackedWidget; contentStack->setObjectName("rulesContentStack"); layout->addWidget(contentStack,1);
    auto* box = panel(); box->setObjectName("rulesEditorSurface"); auto* content = new QVBoxLayout(box); content->setContentsMargins(UiTheme::Spacing3, UiTheme::Spacing3, UiTheme::Spacing3, UiTheme::Spacing3); contentStack->addWidget(box);
    auto* noProfile=new QWidget; noProfile->setObjectName("rulesNoProfile"); auto* emptyLayout=new QVBoxLayout(noProfile); emptyLayout->addStretch(1);
    auto* emptyTitle=new QLabel("还没有配置"); emptyTitle->setAlignment(Qt::AlignCenter); emptyLayout->addWidget(emptyTitle);
    auto* emptyCaption=new QLabel("导入配置后可编辑优先规则并查看内核实际规则。"); emptyCaption->setProperty("secondary",true); emptyCaption->setAlignment(Qt::AlignCenter); emptyLayout->addWidget(emptyCaption);
    auto* emptyImport = WindowParts::button("导入配置", WindowParts::ButtonTier::Primary); emptyImport->setObjectName("rulesImportProfile"); emptyLayout->addWidget(emptyImport,0,Qt::AlignHCenter); emptyLayout->addStretch(2);
    connect(emptyImport,&QPushButton::clicked,this,[this] { navigate(Route{ViewIds::Profiles}); if (route_.view==ViewIds::Profiles) addUrl(); });
    contentStack->addWidget(noProfile);
    auto* row = new QHBoxLayout; auto* profileLabel=new QLabel("订阅"); profileLabel->setObjectName("rulesProfileLabel"); row->addWidget(profileLabel); auto* actualProfile=new QLabel; actualProfile->setObjectName("rulesRuntimeContext"); actualProfile->setTextFormat(Qt::PlainText); actualProfile->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred); row->addWidget(actualProfile,1); actualProfile->hide(); auto* ruleNext = WindowParts::button("查看配置规则"); ruleNext->setObjectName("rulesNextStep"); row->addWidget(ruleNext); connect(ruleNext,&QPushButton::clicked,this,[this] { const auto id=rulesProfiles_->currentData().toString(); navigate(Route{ViewIds::Profiles}); if (route_.view==ViewIds::Profiles && !id.isEmpty()) openProfileTask(id,"rules"); }); rulesProfiles_ = new CompactComboBox; rulesProfiles_->setObjectName("rulesProfiles"); row->addWidget(rulesProfiles_, 1); content->addLayout(row);
    auto* providers = button("规则源…", row); providers->setObjectName("ruleProviders"); connect(providers, &QPushButton::clicked, this, [this] { showProviders(rulesProfiles_->currentData().toString(), "rule-providers"); });
    auto* tabs = new QTabWidget; tabs->setObjectName("rulesTabs"); rulesTabs_ = tabs; content->addWidget(tabs, 1);
    auto* editPage = new QWidget; auto* edits = new QVBoxLayout(editPage); edits->setContentsMargins(UiTheme::Spacing2, UiTheme::Spacing2, UiTheme::Spacing2, UiTheme::Spacing2);
    auto* entrySurface=new QWidget; entrySurface->setObjectName("ruleBuilder"); auto* entry = new WrapLayout(entrySurface); auto* type = new CompactComboBox; type->setObjectName("ruleType"); type->setProperty("shortLabel",true); type->setMaximumWidth(150);
    for (const auto& code:RuleDraft::types()) type->addItem(RuleDraft::label(code),code);
    entry->addWidget(type);
    auto* match = new QLineEdit; match->setObjectName("ruleMatch"); match->setPlaceholderText("域名，如 example.com"); entry->addWidget(match); ruleTarget_ = new CompactComboBox; ruleTarget_->setObjectName("ruleTarget"); ruleTarget_->setEditable(true); ruleTarget_->setMaximumWidth(160); ruleTarget_->addItem("直连 · DIRECT", "DIRECT"); ruleTarget_->addItem("阻断 · REJECT", "REJECT"); ruleTarget_->setToolTip("选择直连、阻断或策略组；也可输入该订阅的真实策略组名称"); auto* target = ruleTarget_; entry->addWidget(target); auto* add = WindowParts::button("添加"); entry->addWidget(add); add->setObjectName("addCustomRule"); edits->addWidget(entrySurface);
    rulesEditor_ = new QPlainTextEdit; rulesEditor_->setObjectName("customRulesEditor"); rulesEditor_->setPlaceholderText("每行一条规则"); rulesEditor_->setToolTip("例如：DOMAIN-SUFFIX,example.com,DIRECT\n最多 256 条；按从上到下的顺序优先匹配。留空沿用订阅。"); edits->addWidget(rulesEditor_, 1); rulesEditor_->hide();
    auto* list=new QTableWidget(0,4); list->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel); list->setObjectName("customRulesList"); list->setHorizontalHeaderLabels({"类型","匹配内容","目标","选项"}); list->setSelectionBehavior(QAbstractItemView::SelectRows); list->setSelectionMode(QAbstractItemView::SingleSelection); list->setEditTriggers(QAbstractItemView::NoEditTriggers); list->setToolTip("双击规则打开完整编辑；删除和排序在保存后生效。"); connect(list,&QTableWidget::itemDoubleClicked,this,[this](QTableWidgetItem* item) { const int row=item->row(); findChild<QPushButton*>("advancedRules")->click(); if (auto* dialog=findChild<RuleOverlayDialog*>()) if (auto* table=dialog->findChild<QTableWidget*>("prependRulesTable")) table->selectRow(row); }); list->verticalHeader()->hide(); styleTable(list); list->horizontalHeader()->setSectionResizeMode(1,QHeaderView::Stretch); list->setColumnWidth(0,135); list->setColumnWidth(2,140); list->setColumnWidth(3,90); list->setColumnHidden(3,true); edits->insertWidget(1,list,1);
    auto* noRules=emptyState(list,"还没有优先规则\n在上方添加，或打开完整规则编辑");
    auto* listActions=new QHBoxLayout; auto* removeRule=button("删除选中",listActions); removeRule->setObjectName("removeQuickRule"); auto* moveUp=button("上移",listActions); moveUp->setObjectName("moveQuickRuleUp"); auto* moveDown=button("下移",listActions); moveDown->setObjectName("moveQuickRuleDown"); listActions->addStretch(); auto* textMode=new QToolButton; textMode->setObjectName("ruleTextMode"); textMode->setText("高级文本"); textMode->setCheckable(true); listActions->addWidget(textMode); edits->addLayout(listActions);
    connect(rulesEditor_,&QPlainTextEdit::textChanged,this,&MainWindow::rebuildRuleList); rebuildRuleList();
    connect(list,&QTableWidget::itemSelectionChanged,this,&MainWindow::updateActions);
    for (auto* control:{removeRule,moveUp,moveDown}) connect(control,&QPushButton::clicked,this,[this,list,control,removeRule,moveUp] { const int row=list->currentRow(); if (rulesEditor_->isReadOnly()||row<0||!control->isEnabled()) return; auto lines=rulesEditor_->toPlainText().split('\n'); const int line=list->item(row,0)->data(Qt::UserRole).toInt(); int wanted=row; if (control==removeRule) lines.removeAt(line); else { wanted=row+(control==moveUp?-1:1); const int other=list->item(wanted,0)->data(Qt::UserRole).toInt(); lines.swapItemsAt(line,other); } rulesEditor_->setPlainText(lines.join('\n')); if (list->rowCount()) list->selectRow(qBound(0,wanted,list->rowCount()-1)); });
    connect(textMode,&QToolButton::toggled,this,[list,this,removeRule,moveUp,moveDown](bool text) { list->setVisible(!text); rulesEditor_->setVisible(text); for (auto* control:{removeRule,moveUp,moveDown}) control->setVisible(!text); });
    connect(type, &QComboBox::currentIndexChanged, match, [type, match](int) { const auto value = type->currentData().toString(); match->setEnabled(value != "MATCH"); match->setPlaceholderText(value == "MATCH" ? "无需匹配内容" : value.contains("CIDR") ? "IP 段，如 192.0.2.0/24" : value.contains("PORT") ? "端口，如 443" : value.contains("PROCESS") ? "进程名称或完整路径" : value == "GEOIP" ? "地区代码，如 CN" : value == "GEOSITE" ? "域名分类，如 google" : "域名或关键词，如 example.com"); });
    connect(add, &QPushButton::clicked, this, [this, type, match, target] { const auto code = type->currentData().toString(), destination = ruleTargetValue(target); if (destination.isEmpty() || (code != "MATCH" && match->text().trimmed().isEmpty())) { rulesHint_->setText("请填写匹配内容和目标策略"); return; } rulesEditor_->appendPlainText(code + "," + (code == "MATCH" ? QString() : match->text().trimmed() + ",") + destination); match->clear(); match->setFocus(); });
    tabs->addTab(editPage, "优先规则");
    auto* readPage = new QWidget; auto* readLayout = new QVBoxLayout(readPage); auto* filter = new QLineEdit; filter->setObjectName("activeRulesSearch"); filter->setPlaceholderText("检索规则类型 / 匹配内容 / 目标策略"); filter->setClearButtonEnabled(true); readLayout->addWidget(filter);
    rulesFilter_.setSourceModel(&rulesModel_); rulesFilter_.setFilterKeyColumn(-1); rulesFilter_.setFilterCaseSensitivity(Qt::CaseInsensitive); connect(filter, &QLineEdit::textChanged, &rulesFilter_, &QSortFilterProxyModel::setFilterFixedString);
    auto* active = new QTableView; active->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel); active->setObjectName("activeRulesTable"); active->setModel(&rulesFilter_); active->setEditTriggers(QAbstractItemView::NoEditTriggers); active->verticalHeader()->hide(); styleTable(active); active->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch); active->setColumnWidth(0, 130); active->setColumnWidth(2, 140); readLayout->addWidget(active); auto* emptyRuntime=emptyState(active,"暂未读取到内核规则"); emptyRuntime->setObjectName("rulesRuntimeEmpty"); tabs->addTab(readPage, "内核实际规则");
    connect(tabs, &QTabWidget::currentChanged, this, [this](int index) { controller_->setRulesVisible(isVisible() && route_.view == ViewIds::Rules && index == 1); if (index == 1) controller_->refreshRules(); updateActions(); });
    rulesHint_ = new ElidedLabel; rulesHint_->setObjectName("secondaryText"); rulesHint_->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);
    auto* advanced = WindowParts::button("完整规则编辑…"); advanced->setToolTip("推荐：按类型、匹配条件和目标分列编辑；也可查看订阅来源规则。下方文本保留高级编辑能力。"); advanced->setObjectName("advancedRules"); row->insertWidget(row->indexOf(providers),advanced);
    // 视觉顺序是"完整规则编辑"在左、"规则源"在右，Tab 顺序必须一致（M3）。
    QWidget::setTabOrder(advanced,providers); connect(advanced,&QPushButton::clicked,this,[this] { if (controller_->state().busy || rulesDraftProfile_.isEmpty()) return; QStringList draft; for (const auto& raw:rulesEditor_->toPlainText().split('\n')) { const auto line=raw.trimmed(); if (line.isEmpty()||line.startsWith('#')) continue; if (line.size()>1024||line.split(',').size()>(line.section(',',0,0)=="MATCH"?3:4)||draft.size()>=256) { rulesHint_->setText("请先修正超长、额外字段或超过256条的文本，原草稿保留"); return; } draft.append(line); } auto* dialog=new RuleOverlayDialog(controller_,rulesDraftProfile_,this,{{"prepend",QJsonArray::fromStringList(draft)},{"expected",rulesExpected_}}); connect(dialog,&QDialog::accepted,this,[this] { rulesDirty_=false; loadRuleDraft(); }); presentTask(dialog); }); connect(tabs,&QTabWidget::currentChanged,advanced,[advanced](int index) { advanced->setVisible(index==0); });
    auto* bottom = new QHBoxLayout; auto* reset = button("放弃修改", bottom); reset->setObjectName("resetCustomRules"); bottom->addWidget(rulesHint_,1); saveRules_ = button("保存规则", bottom, ButtonTier::Primary); saveRules_->setObjectName("saveCustomRules"); content->addLayout(bottom); mutations_ += {saveRules_, reset, add, type, match, target};
    connect(tabs, &QTabWidget::currentChanged, this, [this, reset](int index) { reset->setVisible(index == 0); saveRules_->setVisible(index == 0); rulesHint_->setText(index==0&&rulesDirty_?"有未保存修改":QString()); });
    connect(reset, &QPushButton::clicked, this, [this] { rulesDirty_ = false; loadRuleDraft(); });
    connect(rulesEditor_, &QPlainTextEdit::textChanged, this, [this] { QString saved; for (const auto& p:controller_->profiles()) if (p.id==rulesDraftProfile_) saved=p.customRules.join('\n'); rulesDirty_=rulesEditor_->toPlainText()!=saved; rulesHint_->setText(!rulesDirty_?QString():ruleDraftError().isEmpty()?"有未保存修改":ruleDraftError()); rulesHint_->setToolTip("最多 256 条；自定义规则优先于原规则，运行中订阅保存会安全重载"); updateActions(); });
    connect(rulesProfiles_, &QComboBox::currentIndexChanged, this, [this] { if (rulesDirty_) { const QSignalBlocker block(rulesProfiles_); rulesProfiles_->setCurrentIndex(rulesProfiles_->findData(rulesDraftProfile_)); rulesHint_->setText("尚有未保存修改，请保存或还原后再切换订阅"); return; } loadRuleDraft(); });
    connect(saveRules_, &QPushButton::clicked, this, [this] { QStringList rules; for (const auto& line : rulesEditor_->toPlainText().split('\n')) { const auto value = line.trimmed(); if (!value.isEmpty() && !value.startsWith('#')) rules.append(value); } rulesSaving_ = true; rulesHint_->setText("正在校验并保存…"); controller_->updateCustomRules(rulesProfiles_->currentData().toString(), rules,rulesExpected_); });
    return page;
}
void MainWindow::rebuildRuleList() {
    auto* list=findChild<QTableWidget*>("customRulesList"); if (!list) return;
    const int selected=list->currentRow(); const QSignalBlocker block(list); list->setRowCount(0);
    const auto lines=rulesEditor_->toPlainText().split('\n'); bool hasOptions=false;
    for (int line=0;line<lines.size()&&list->rowCount()<256;++line) {
        const auto raw=lines[line].trimmed(); if (raw.isEmpty()||raw.startsWith('#')) continue;
        const auto fields=raw.split(','); const int row=list->rowCount(); list->insertRow(row);
        auto* type=new QTableWidgetItem(RuleDraft::label(fields.value(0))); type->setData(Qt::UserRole,line); list->setItem(row,0,type);
        list->setItem(row,1,new QTableWidgetItem(fields.value(0)=="MATCH"?QString("全部请求"):fields.value(1)));
        list->setItem(row,2,new QTableWidgetItem(fields.value(fields.value(0)=="MATCH"?1:2)));
        const auto options=fields.mid(fields.value(0)=="MATCH"?2:3).join(','); hasOptions|=!options.isEmpty(); list->setItem(row,3,new QTableWidgetItem(options));
        for (int col=0;col<4;++col) list->item(row,col)->setToolTip(raw);
    }
    list->setColumnHidden(3,!hasOptions); if (list->rowCount()) list->selectRow(qBound(0,selected,list->rowCount()-1));
    list->findChild<QLabel*>("emptyState")->setVisible(list->rowCount()==0);
    setEmptyStateAction(list, list->rowCount()==0 && !rulesDraftProfile_.isEmpty() ? QString("打开完整规则编辑…") : QString(), [this] { if (auto* advanced = findChild<QPushButton*>("advancedRules")) advanced->click(); });
}
void MainWindow::updateRulesProfiles() {
    const auto selected = rulesProfiles_->currentData().toString(); const QSignalBlocker block(rulesProfiles_); rulesProfiles_->clear();
    for (const auto& p : controller_->profiles()) rulesProfiles_->addItem(p.name + (p.id == controller_->state().activeProfile ? " · 当前" : ""), p.id);
    auto index = rulesProfiles_->findData(selected); if (index < 0) index = rulesProfiles_->findData(controller_->state().activeProfile); rulesProfiles_->setCurrentIndex(index < 0 && rulesProfiles_->count() ? 0 : index);
    if (rulesDirty_ && rulesProfiles_->findData(rulesDraftProfile_) >= 0) rulesProfiles_->setCurrentIndex(rulesProfiles_->findData(rulesDraftProfile_)); else { rulesDirty_ = false; loadRuleDraft(); }
    const bool hasProfile=rulesProfiles_->count()>0;
    if (auto* stack=findChild<QStackedWidget*>("rulesContentStack")) stack->setCurrentIndex(hasProfile?0:1);
    if (auto* back=findChild<QPushButton*>("rulesBack")) back->setVisible(hasProfile);
}
void MainWindow::loadRuleDraft() {
    const QSignalBlocker block(rulesEditor_); rulesDraftProfile_ = rulesProfiles_->currentData().toString(); QStringList rules;
    for (const auto& p : controller_->profiles()) if (p.id == rulesDraftProfile_) { rules=p.customRules; rulesExpected_=RuleDraft::snapshot(p); }
    ruleReferencesKnown_=false; ruleTargets_.clear(); ruleProviders_.clear(); const auto reference=++rulesReferenceGeneration_;
    rulesEditor_->setPlainText(rules.join('\n')); rebuildRuleList(); rulesDirty_ = false; rulesHint_->clear();
    const auto target = ruleTargetValue(ruleTarget_); ruleTarget_->clear(); ruleTarget_->addItem("直连 · DIRECT", "DIRECT"); ruleTarget_->addItem("阻断 · REJECT", "REJECT");
    if (rulesDraftProfile_ == controller_->state().activeProfile) for (auto it = controller_->proxies().begin(); it != controller_->proxies().end(); ++it) if (it.value().toObject().value("all").isArray()) ruleTarget_->addItem(it.key(), it.key());
    const auto index = ruleTarget_->findData(target); if (index >= 0) ruleTarget_->setCurrentIndex(index); else if (!target.isEmpty()) ruleTarget_->setEditText(target); updateActions();
    if (isVisible() && route_.view == ViewIds::Rules && !rulesDraftProfile_.isEmpty()) controller_->inspectRuleSource(rulesDraftProfile_,[guard=QPointer<MainWindow>(this),id=rulesDraftProfile_,reference](Result result) { if (!guard||guard->rulesDraftProfile_!=id||guard->rulesReferenceGeneration_!=reference||!result.ok) return; guard->ruleTargets_.clear(); guard->ruleProviders_.clear(); const auto current=ruleTargetValue(guard->ruleTarget_); const QSignalBlocker block(guard->ruleTarget_); guard->ruleTarget_->clear(); for (const auto& value:result.data.value("targets").toArray()) { const auto code=value.toString(); guard->ruleTargets_.insert(code); guard->ruleTarget_->addItem(code=="DIRECT"?QString("直连 · DIRECT"):code=="REJECT"?QString("阻断 · REJECT"):code,code); } for (const auto& value:result.data.value("rule_providers").toArray()) guard->ruleProviders_.insert(value.toString()); const auto index=guard->ruleTarget_->findData(current); if (index>=0) guard->ruleTarget_->setCurrentIndex(index); else guard->ruleTarget_->setEditText(current); guard->ruleReferencesKnown_=true; if (guard->rulesDirty_) guard->rulesHint_->setText(guard->ruleDraftError().isEmpty()?QString("有未保存修改"):guard->ruleDraftError()); guard->updateActions(); });
}
void MainWindow::prefillConnectionRule(const QJsonObject& suggestion) {
    const auto id=suggestion.value("profile").toString(); Profile profile; bool found=false; for (const auto& item:controller_->profiles()) if (item.id==id) { profile=item; found=true; }
    const auto refuse=[this](const QString& error) { message_->setText(error); message_->setToolTip(error); };
    if ((suggestion.contains("generation")&&static_cast<quint64>(suggestion.value("generation").toInteger())!=controller_->state().generation)||!found||!controller_->state().ready||controller_->state().activeProfile!=id||profile.active!=suggestion.value("active_version").toString()||controller_->state().busy||controller_->state().exiting||controller_->state().readOnly) { refuse("连接来源已变化或当前不可编辑；没有修改规则草稿。"); return; }
    const auto type=suggestion.value("type").toString(),payload=suggestion.value("payload").toString(),option=suggestion.value("option").toString(); auto target=suggestion.value("target").toString();
    if (!QStringList{"DOMAIN","IP-CIDR","IP-CIDR6","PROCESS-NAME"}.contains(type)||!RuleDraft::check({RuleDraft::compose({type,payload,"DIRECT",option})},{},{},false).ok) { refuse("该连接字段无法安全预填规则，请在规则页手动编辑。"); return; }
    if (target=="GLOBAL"||target.contains(',')||(!QStringList{"DIRECT","REJECT"}.contains(target)&&!controller_->proxies().contains(target))) target.clear();
    const auto text=rulesEditor_->toPlainText(); const auto expectedMain=rulesExpected_; auto expected=RuleDraft::snapshot(profile); QStringList prepend=profile.customRules; const bool shared=rulesDraftProfile_==id&&rulesDirty_;
    if (shared) { prepend.clear(); for (const auto& line:text.split('\n')) { const auto value=line.trimmed(); if (!value.isEmpty()&&!value.startsWith('#')) prepend.append(value); } if (!RuleDraft::check(prepend,{},{},false).ok) { refuse("当前规则草稿存在错误，已保留；请先修正后再带入连接规则。"); return; } expected=rulesExpected_; }
    const auto candidate=RuleDraft::compose({type,payload,target,option}); const bool exists=prepend.contains(candidate);
    if (!exists&&prepend.size()+profile.appendRules.size()>=256) { refuse("前置和追加已达256条，当前草稿保留；请先减少条目。"); return; } if (!exists) prepend.prepend(candidate);
    auto* dialog=new RuleOverlayDialog(controller_,id,this,{{"prepend",QJsonArray::fromStringList(prepend)},{"expected",expected},{"contextNote",QString("来自连接观察快照 · 采样 %1。%2请核对匹配范围和目标，点击保存前不会改变网络。").arg(suggestion.value("observed_at").toString("未知"),exists?QString("已定位已有同样条目；"):QString("新条目置于前置首行；"))}});
    if (auto* table=dialog->findChild<QTableWidget*>("prependRulesTable")) table->setCurrentCell(prepend.indexOf(candidate),2);
    connect(dialog,&QDialog::accepted,this,[this,id,text,expectedMain] { if (rulesDraftProfile_!=id) return; if (rulesEditor_->toPlainText()==text&&rulesExpected_==expectedMain) { rulesDirty_=false; loadRuleDraft(); } else if (rulesDirty_) rulesHint_->setText("规则列表已保存，当前窗口另有草稿，已保留；请核对后重新载入。"); });
    navigate(Route{ViewIds::Profiles});
    if (route_.view != ViewIds::Profiles) { dialog->deleteLater(); return; }
    auto* workspace=taskWorkspace();
    if (!workspace->configure("profile:"+id,profile.name,{},[this] { returnFromWorkspace(); })) { dialog->deleteLater(); return; }
    profileDetailId_=id; presentTask(dialog,"rules","规则");
}

QString MainWindow::ruleDraftError() const {
    QStringList rules; QList<int> lines; int row=0; for (const auto& raw:rulesEditor_->toPlainText().split('\n')) { ++row; const auto value=raw.trimmed(); if (value.isEmpty()||value.startsWith('#')) continue; rules.append(value); lines.append(row); }
    if (rules.size()+rulesExpected_.value("append").toArray().size()>256) return "前置和追加规则合计最多256条";
    const auto result=RuleDraft::check(rules,ruleTargets_,ruleProviders_,ruleReferencesKnown_); if (result.ok) return {}; return QString("第 %1 行：%2。%3").arg(lines.value(result.data.value("row").toInt()-1,result.data.value("row").toInt())).arg(result.data.value("reason").toString(),result.data.value("suggestion").toString());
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
    // 连接页拥有表格与选择；详情证据抽屉与规则预填仍属于宿主（跨页动作）。
    if (!proxyConnectionsPage_) return;
    const auto id = proxyConnectionsPage_->selectedId();
    if (id.isEmpty()) return;
    if (copy) {
        const auto text = proxyConnectionsPage_->selectedEvidence();
        if (!text.isEmpty()) QApplication::clipboard()->setText(text);
        return;
    }
    if (connectionDetail_) connectionDetail_->close();
    const auto row = proxyConnectionsPage_->selectedRow();
    const auto profile = controller_->state().activeProfile;
    QString version;
    for (const auto& item : controller_->profiles()) if (item.id == profile) version = item.active;
    auto* dialog = new ConnectionDetailsDialog(controller_, row, profile, version, this);
    connectionDetail_ = dialog;
    connect(dialog, &ConnectionDetailsDialog::browseGroup, this, [this, profile, version](const QString& group) {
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
    connect(dialog, &ConnectionDetailsDialog::createRule, this, &MainWindow::prefillConnectionRule);
    auto* drawer = qobject_cast<DetailsDrawer*>(detailsDrawer_.data());
    if (!drawer) { drawer = new DetailsDrawer(findChild<QWidget*>("contentSurface")); detailsDrawer_ = drawer; }
    drawer->clearContent();
    drawer->setHeader("连接详情", "打开时的观察快照");
    dialog->setParent(drawer, Qt::Widget);
    dialog->setMinimumWidth(0);
    dialog->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    for (auto* box : dialog->findChildren<QDialogButtonBox*>()) box->setOrientation(Qt::Vertical);
    connect(dialog, &QDialog::finished, drawer, [drawer] { drawer->closeDrawer(); });
    drawer->addWidget(dialog);
    dialog->show();
    drawer->open();
}
}