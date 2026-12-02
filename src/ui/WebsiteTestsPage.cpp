// CONTRACT owner=ui layer=ui
// invariant: target results belong to the selected node and current explicit batch
// forbidden: continuing invisible sampling or calling HTTP response service unlock
// lifecycle: visibility cancels owned display sampling; Controller owns requests
// tests: website_tests, ui_components
// spec: docs/architecture.md
#include "app/AppController.h"
#include "design/ShadowrocketStyle.h"
#include "TaskWorkspace.h"
#include "TaskDialog.h"
#include "WebsiteTestsPage.h"
#include "NodePresentation.h"
#include "WidgetStyle.h"
#include "UiTheme.h"
#include "WrapLayout.h"
#include "CompactComboBox.h"
#include "UiIcons.h"
#include "WebsiteTargetsDialog.h"
#include "ElidedLabel.h"
#include <QComboBox>
#include <QAbstractItemView>
#include <QApplication>
#include <QClipboard>
#include <QDialog>
#include <QDialogButtonBox>
#include <QPlainTextEdit>
#include <QTextOption>
#include <QToolButton>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QResizeEvent>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QTimer>
#include <QPainter>
#include <QVBoxLayout>
#include <QMessageBox>
#include <QScrollBar>
#include <QStyle>
#include "WindowUiFactories.h"

namespace banapig {
WebsiteTestsPage::WebsiteTestsPage(AppController* controller,QWidget* parent):QWidget(parent),controller_(controller) {
    auto* layout=new QVBoxLayout(this); layout->setContentsMargins(0,0,0,0); layout->setSpacing(UiTheme::InlineGap1);
    auto* controls=new QFrame; controls->setObjectName("panel"); auto* controlLayout=new QVBoxLayout(controls); controlLayout->setContentsMargins(UiTheme::Spacing3,UiTheme::Spacing3,UiTheme::Spacing3,UiTheme::Spacing3); controlLayout->setSpacing(UiTheme::InlineGap1);
    auto* row=new QHBoxLayout; row->setSpacing(8); row->addWidget(new QLabel("测试节点")); nodes_=new CompactComboBox; nodes_->setPlaceholderText("选择节点"); nodes_->setObjectName("websiteNode"); nodes_->setAccessibleName("网站测试节点"); nodes_->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Fixed); row->addWidget(nodes_,1);
    start_ = WindowParts::button("开始测试", WindowParts::ButtonTier::Primary); start_->setObjectName("startWebsiteTests"); row->addWidget(start_);
    clear_ = WindowParts::button("清空结果",WindowParts::ButtonTier::Quiet); clear_->setObjectName("clearWebsiteTests"); controlLayout->addLayout(row);
    layout->addWidget(controls);
    auto* scroll=new QScrollArea; scroll->setObjectName("websiteScroll"); scroll->setWidgetResizable(true); scroll->setFrameShape(QFrame::NoFrame); scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    cards_=new QWidget; cards_->setObjectName("websiteSurface"); cards_->setAttribute(Qt::WA_StyledBackground); grid_=new QGridLayout(cards_); grid_->setContentsMargins(0,0,0,0); grid_->setSpacing(design::ShadowrocketStyle::summaryCard.gridGap); scroll->setWidget(cards_);
    auto* summaryHost=new QWidget; summaryHost->setObjectName("websiteResultToolbar"); auto* summary=new WrapLayout(summaryHost); progress_=new ElidedLabel; progress_->setObjectName("websiteProgress"); progress_->setAccessibleName("测试进度或未能开始的原因"); progress_->setProperty("secondary",true); progress_->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Preferred); summary->addWidget(progress_); auto* sampled=new QWidget; auto* sampledLine=new QHBoxLayout(sampled); sampledLine->setContentsMargins(0,0,0,0); sampledLine->setSpacing(UiTheme::Spacing1); lastTestIcon_=new QLabel; lastTestIcon_->setFixedSize(design::ShadowrocketStyle::icons.nav,design::ShadowrocketStyle::icons.nav); sampledLine->addWidget(lastTestIcon_); lastTest_=new QLabel; lastTest_->setObjectName("lastWebsiteTest"); lastTest_->setProperty("secondary",true); sampledLine->addWidget(lastTest_); summary->addWidget(sampled);
    summary->addWidget(clear_);
    auto* diagnostic = WindowParts::button("出口诊断…", WindowParts::ButtonTier::Quiet); diagnostic->setObjectName("websiteDiagnostics"); summary->addWidget(diagnostic); connect(diagnostic,&QPushButton::clicked,this,&WebsiteTestsPage::diagnosticsRequested);
    auto* edit = WindowParts::button("编辑目标", WindowParts::ButtonTier::Quiet); edit->setObjectName("editWebsiteTargets"); summary->addWidget(edit); connect(edit,&QPushButton::clicked,this,[this] { presentTaskDialog(new WebsiteTargetsDialog(controller_,this)); });
    layout->addWidget(summaryHost);
    auto* setup=new QWidget; setup->setObjectName("websiteSetup");
    auto* setupLayout=new QVBoxLayout(setup);
    setupLayout->setContentsMargins(UiTheme::Spacing3,UiTheme::Spacing3,UiTheme::Spacing3,UiTheme::Spacing3);
    auto* setupReason=new QLabel;
    setupReason->setObjectName("websiteSetupReason");
    setupReason->setAlignment(Qt::AlignLeft|Qt::AlignVCenter); setupReason->setWordWrap(true);
    setupLayout->addWidget(setupReason);
    auto* next = WindowParts::button(QString(), WindowParts::ButtonTier::Primary); next->setAccessibleName(QStringLiteral("下一步"));
    next->setObjectName("websiteNextStep");
    setupLayout->addWidget(next,0,Qt::AlignLeft);
    connect(next,&QPushButton::clicked,this,[this] {
        const auto& state=controller_->state();
        if (state.activeProfile.isEmpty()) emit pageRequested(1);
        else if (state.core==CoreState::Stopped || state.core==CoreState::Failed) controller_->startCore();
    });
    layout->addWidget(setup); layout->addWidget(scroll,1);
    auto* emptySpace=new QWidget;
    layout->addWidget(emptySpace,1);
    const auto updateSurface=[this,controls,scroll,emptySpace] {
        const bool hasProfile=!controller_->state().activeProfile.isEmpty();
        controls->setVisible(hasProfile);
        scroll->setVisible(hasProfile);
        emptySpace->setVisible(!hasProfile);
    };
    connect(controller_,&AppController::stateChanged,this,updateSurface);
    updateSurface();
    scroll->viewport()->installEventFilter(this); rebuildCards();
    connect(controller_->websiteTests(),&WebsiteTests::targetsChanged,this,&WebsiteTestsPage::rebuildCards);
    auto* method=new QToolButton; method->setObjectName("websiteMethod"); method->setProperty("quiet",true); method->setToolButtonStyle(Qt::ToolButtonIconOnly); method->setAutoRaise(true); method->setIconSize(QSize(design::ShadowrocketStyle::icons.body,design::ShadowrocketStyle::icons.body)); method->setIcon(UiIcons::icon(UiIcons::Glyph::Info)); method->setFixedSize(UiTheme::MinimumTarget,UiTheme::MinimumTarget); method->setToolTip("测试说明"); method->setAccessibleName("查看测试说明"); summary->addWidget(method);
    connect(UiTheme::notifier(),&UiTheme::AppearanceNotifier::changed,method,[method]{method->setIcon(UiIcons::icon(UiIcons::Glyph::Info));});
    auto* explanation=new QLabel("通过受控内核的指定节点测试 HTTP 响应。已响应不代表解锁、登录可用或带宽；离页停止采样，已发请求可能持续至超时。"); explanation->setObjectName("websiteExplanation"); explanation->setWordWrap(true); explanation->setProperty("secondary",true); explanation->hide(); layout->insertWidget(qMin(2,layout->count()),explanation);
    method->setCheckable(true); connect(method,&QToolButton::toggled,explanation,&QWidget::setVisible);
    connect(start_,&QPushButton::clicked,this,[this] { if (controller_->websiteTests()->running()) controller_->cancelWebsiteTests(); else controller_->startWebsiteTests(nodes_->currentData().toString()); });
    connect(clear_,&QPushButton::clicked,controller_,&AppController::clearWebsiteTests);
    connect(nodes_,&QComboBox::activated,this,[this] { userPicked_=true; controller_->selectWebsiteTestNode(nodes_->currentData().toString()); updateResults(); });
    connect(controller_,&AppController::stateChanged,this,&WebsiteTestsPage::updateNodes); connect(controller_,&AppController::proxiesChanged,this,&WebsiteTestsPage::updateNodes);
    connect(controller_,&AppController::profilesChanged,this,&WebsiteTestsPage::updateResults);
    connect(controller_->websiteTests(),&WebsiteTests::changed,this,&WebsiteTestsPage::updateResults);
    connect(UiTheme::notifier(),&UiTheme::AppearanceNotifier::changed,this,[this] { clear_->setIcon(UiIcons::icon(UiIcons::Glyph::Clear)); updateResults(); reflow(); });
    start_->setIcon(UiIcons::icon(UiIcons::Glyph::Play,UiTheme::OnPrimary)); clear_->setIcon(UiIcons::icon(UiIcons::Glyph::Clear)); updateNodes(); reflow();
}
void WebsiteTestsPage::rebuildCards() {
    if (resultDetails_) resultDetails_->close();
    for (const auto& card : cardWidgets_) { grid_->removeWidget(card.box); delete card.box; } cardWidgets_.clear(); columns_=0;
    for (const auto& target:controller_->websiteTests()->targets()) {
        auto* box=new QFrame(cards_); box->setObjectName("websiteCard"); UiTheme::applySurface(box,UiTheme::SurfaceRole::Card); box->setProperty("summaryCard",true); box->setProperty("targetId",target.id); box->setMinimumHeight(design::ShadowrocketStyle::summaryCard.minimumHeight); box->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);
        auto* content=new QVBoxLayout(box); content->setContentsMargins(design::ShadowrocketStyle::summaryCard.inset,design::ShadowrocketStyle::summaryCard.topInset,design::ShadowrocketStyle::summaryCard.inset,design::ShadowrocketStyle::summaryCard.topInset); content->setSpacing(design::ShadowrocketStyle::summaryCard.rowGap); auto* top=new QHBoxLayout; top->setSpacing(design::ShadowrocketStyle::summaryCard.markGap);
        auto* mark=new QLabel; mark->setObjectName("websiteMark"); mark->setProperty("summaryMark",true); mark->setFixedSize(design::ShadowrocketStyle::summaryCard.markSize,design::ShadowrocketStyle::summaryCard.markSize); mark->setAlignment(Qt::AlignCenter); mark->setPixmap(UiIcons::service(target.id).pixmap(24,24)); mark->setAccessibleName(target.name+" 图标"); top->addWidget(mark);
        connect(UiTheme::notifier(),&UiTheme::AppearanceNotifier::changed,mark,[mark,id=target.id] { mark->setPixmap(UiIcons::service(id).pixmap(24,24)); });
        auto* names=new QVBoxLayout; names->setSpacing(design::ShadowrocketStyle::summaryCard.identityGap); auto* name=new ElidedLabel(target.name); name->setObjectName("websiteName"); name->setProperty("summaryTitle",true); name->setTextFormat(Qt::PlainText); name->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred); auto* host=new ElidedLabel(QUrl(target.url).host()); host->setObjectName("secondaryText"); host->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred); host->setToolTip(target.url); names->addWidget(name); names->addWidget(host); name->setToolTip(target.name+"\n"+target.url); top->addLayout(names,1);
        auto* details=new QToolButton; details->setObjectName("websiteResultDetails"); details->setProperty("quiet",true); details->setProperty("targetId",target.id); details->setFixedSize(UiTheme::MinimumTarget,UiTheme::MinimumTarget); details->setIcon(UiIcons::icon(UiIcons::Glyph::Info)); details->setAccessibleName("查看 "+target.name+" 测试详情"); details->setToolTip("查看测试详情"); top->addWidget(details,0,Qt::AlignTop); content->addLayout(top); connect(details,&QToolButton::clicked,this,[this,id=target.id] { showResult(id); });
        auto* status=new QHBoxLayout; auto* value=new QLabel("—"); value->setObjectName("websiteDelay"); auto* state=new QLabel("未测试"); state->setObjectName("secondaryText"); status->setSpacing(UiTheme::InlineGap1); status->addWidget(value); auto* dot=new QLabel; dot->setObjectName("websiteStatusDot"); dot->setFixedSize(design::ShadowrocketStyle::statusMark.dot,design::ShadowrocketStyle::statusMark.dot); status->addWidget(dot); status->addWidget(state,1);
        auto* test = WindowParts::button("测试", WindowParts::ButtonTier::Quiet); test->setObjectName("testWebsite"); test->setProperty("targetId",target.id); test->setAccessibleName("测试 "+target.name); status->addWidget(test); content->addLayout(status);
        cardWidgets_.append({target.id,box,value,state,dot,test,details});
        connect(test,&QPushButton::clicked,this,[this,id=target.id] { controller_->startWebsiteTests(nodes_->currentData().toString(),id); });
    }
    reflow(); updateResults();
}
void WebsiteTestsPage::showResult(const QString& id) {
    if (!active_||!isVisible()) return;
    WebsiteTarget target; bool found=false; for (const auto& item:controller_->websiteTests()->targets()) if (item.id==id) { target=item; found=true; } if (!found) return;
    if (resultDetails_) resultDetails_->close(); const auto result=controller_->websiteTests()->result(id); const auto node=controller_->websiteTests()->node();
    QString state; switch (result.status) { case WebsiteResult::Queued: state="等待中"; break; case WebsiteResult::Testing: state="测试中"; break; case WebsiteResult::Responded: state="已响应"; break; case WebsiteResult::Failed: state="未响应"; break; case WebsiteResult::Cancelled: state="已取消"; break; default: state="未测试"; }
    const QString text=QStringList{"目标名称："+target.name,"目标地址："+target.url,"指定节点："+(node.isEmpty()?QString("未知 · 尚未开始测试"):node),"结果："+state,"响应延迟："+(result.delay>=0?QString::number(result.delay)+" ms":QString("未知")),"测试时间："+(result.measured.isValid()?result.measured.toLocalTime().toString("yyyy-MM-dd HH:mm:ss t"):QString("未知")),"HTTP 状态：未知（核心 delay 接口未提供）","错误："+(result.error.isEmpty()?QString("无已报告错误"):result.error),"", "方法：经受控内核的指定节点请求以上目标；不主动修改策略组。", "已响应只表示本次 HTTP 响应延迟，不证明解锁、账号可用或带宽。"}.join('\n');
    auto* dialog=new TaskDialog(this); resultDetails_=dialog; dialog->setAttribute(Qt::WA_DeleteOnClose); dialog->setObjectName("websiteResultSnapshot"); dialog->setProperty("evidenceNode",node); dialog->setWindowTitle("测试详情 · 打开时快照"); dialog->resize(540,370); auto* layout=new QVBoxLayout(dialog); WindowParts::dialogInsets(layout);  auto* note=new QLabel("打开时的结果快照；后续重测不会改变此处内容。"); note->setWordWrap(true); layout->addWidget(note); auto* details=new QPlainTextEdit(text); details->setObjectName("websiteResultEvidence"); details->setReadOnly(true); details->setWordWrapMode(QTextOption::WrapAnywhere); details->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff); layout->addWidget(details,1); auto* actions=new QDialogButtonBox(QDialogButtonBox::Close); actions->button(QDialogButtonBox::Close)->setText("完成"); auto* copy=actions->addButton("复制详情",QDialogButtonBox::ActionRole); copy->setObjectName("copyWebsiteResult"); layout->addWidget(actions); connect(actions,&QDialogButtonBox::rejected,dialog,&QDialog::reject); connect(copy,&QPushButton::clicked,dialog,[text] { QApplication::clipboard()->setText(text); }); // Read-only evidence stays with its card; opening it must not deactivate tests.
    for (const auto& card:cardWidgets_) if (card.id==id) {
        dialog->setParent(card.box,Qt::Widget); dialog->setMinimumSize(0,0);
        details->setFixedHeight(UiTheme::linesHeight(details->font(),8));
            connect(UiTheme::notifier(),&UiTheme::AppearanceNotifier::changed,details,[details] { details->setFixedHeight(UiTheme::linesHeight(details->font(),8)); }); card.box->layout()->addWidget(dialog); dialog->show(); break;
    }
}
void WebsiteTestsPage::setActive(bool active,const QString& suggestedGroup) {
    if (active && !active_) userPicked_=false;
    if (!suggestedGroup.isEmpty()) suggestedGroup_=suggestedGroup;
    if (!active&&resultDetails_) resultDetails_->close();
    active_=active; controller_->setWebsiteTestsVisible(active); updateNodes();
    updateResults();
}
void WebsiteTestsPage::suggestNode(const QString& node) {
    if (controller_->websiteTests()->running()) return;
    suggestedNode_ = node;
    userPicked_ = false;
    updateNodes();
    controller_->selectWebsiteTestNode(node);
}
void WebsiteTestsPage::suggestGroup(const QString& group) { suggestedGroup_=group; if (active_) updateNodes(); }
void WebsiteTestsPage::updateNodes() {
    const auto previous=nodes_->currentData().toString(); const QSignalBlocker block(nodes_);
    const auto& state=controller_->state();
    QStringList identities;
    if (state.ready) for (auto it=controller_->proxies().begin();it!=controller_->proxies().end();++it) if (controller_->websiteNode(it.key())==it.key()) identities.append(it.key());
    const bool changed=nodes_->property("nodeIdentities").toStringList()!=identities;
    if (changed) {
        nodes_->setProperty("nodeIdentities",identities); nodes_->clear();
        for (const auto& name:identities) nodes_->addItem(NodePresentation::icon(name),name=="DIRECT"?"直连 · DIRECT":name,name);
    }
    const auto suggested=controller_->websiteNode(suggestedGroup_);
    QString preferred = previous;
    if (!userPicked_) {
        preferred = controller_->websiteTests()->node();
        if (preferred.isEmpty()) preferred = suggested.isEmpty() ? previous : suggested;
    }
    if (!suggestedNode_.isEmpty()) preferred = suggestedNode_;
    const auto index=nodes_->findData(preferred);
    if (nodes_->currentIndex()!=index && (changed||!nodes_->view()->isVisible())) nodes_->setCurrentIndex(index);
    if (!suggestedNode_.isEmpty() && index >= 0) {
        suggestedNode_.clear();
        userPicked_ = true;
    }
    updateResults();
}
void WebsiteTestsPage::updateResults() {
    const auto* tests=controller_->websiteTests(); const auto& state=controller_->state(); const bool running=tests->running();
    const bool allowed=active_ && isVisible() && state.ready && !state.busy && !state.exiting && !state.readOnly && !nodes_->currentData().toString().isEmpty();
    nodes_->setEnabled(state.ready && !state.busy && !running && !state.exiting); nodes_->setToolTip(nodes_->currentText()); start_->setEnabled(running||allowed); clear_->setEnabled(!running && !tests->node().isEmpty());
    start_->setText(running?"停止测试":"开始测试"); start_->setIcon(UiIcons::icon(running?UiIcons::Glyph::Close:UiIcons::Glyph::Play,running?UiTheme::Secondary:UiTheme::OnPrimary));
    if (start_->property("primary").toBool()==running) { start_->setProperty("primary",!running); start_->style()->unpolish(start_); start_->style()->polish(start_); }
    auto actionFont=start_->font();int labelWidth=0;
    for(const auto weight:{QFont::Normal,QFont::DemiBold}) { actionFont.setWeight(weight);const QFontMetrics metrics(actionFont);labelWidth=qMax(labelWidth,qMax(metrics.horizontalAdvance("开始测试"),metrics.horizontalAdvance("停止测试"))); }
    start_->setFixedWidth(labelWidth+UiTheme::Spacing6+UiTheme::Spacing4);
    const bool canStartCore=state.core==CoreState::Stopped || state.core==CoreState::Failed;
    const auto copy=WindowParts::profileSetupCopy(!controller_->profiles().isEmpty());
    const bool setupVisible=!state.ready && (state.activeProfile.isEmpty() || canStartCore);
    findChild<QWidget*>("websiteSetup")->setVisible(setupVisible);
    findChild<QLabel*>("websiteSetupReason")->setText(state.activeProfile.isEmpty()?copy.title:QString("请先启动内核"));
    auto* next=findChild<QPushButton*>("websiteNextStep");
    next->setText(state.activeProfile.isEmpty()?copy.action:QString("启动内核"));
    next->setEnabled(!state.busy&&!state.exiting&&!state.readOnly);
    const QString reason=setupVisible?QString():!state.ready?(state.core==CoreState::Starting?"正在启动内核…":state.core==CoreState::Running?"正在确认内核…":state.core==CoreState::Stopping?"正在停止内核…":"请先启动内核"):nodes_->currentIndex()<0?"请选择节点":state.readOnly?"只读模式":state.busy?"等待当前操作完成":QString();
    if (resultDetails_&&!resultDetails_->property("evidenceNode").toString().isEmpty()&&resultDetails_->property("evidenceNode").toString()!=tests->node()) resultDetails_->close();
    int completed=0,responded=0,cancelled=0; QDateTime last;
    for (const auto& card:cardWidgets_) {
        card.details->setIcon(UiIcons::icon(UiIcons::Glyph::Info));
        const auto result=tests->result(card.id); QString label="未测试",color=UiTheme::Secondary;
        switch(result.status) {
        case WebsiteResult::Queued: label="等待中"; color=UiTheme::Brand; break;
        case WebsiteResult::Testing: label="测试中…"; color=UiTheme::Brand; break;
        case WebsiteResult::Responded: label="已响应"; color=UiTheme::Success; ++completed; ++responded; break;
        case WebsiteResult::Failed: label=result.error.contains("超时") || result.error.contains("504") || result.error.contains("timeout",Qt::CaseInsensitive) || result.error.contains("deadline exceeded",Qt::CaseInsensitive)?"超时":"未响应"; color=UiTheme::Error; ++completed; break;
        case WebsiteResult::Cancelled: label="已取消"; ++cancelled; break;
        default: break;
        }
        // 状态点按控件实际 DPR 生成：逻辑尺寸仍是 statusMark.dot（不随缩放变化）。
        const qreal dotDpr=devicePixelRatioF();
        const int dotSize=design::ShadowrocketStyle::statusMark.dot;
        QPixmap dotImage(qRound(dotSize*dotDpr),qRound(dotSize*dotDpr)); dotImage.setDevicePixelRatio(dotDpr); dotImage.fill(Qt::transparent); { QPainter painter(&dotImage); painter.setRenderHint(QPainter::Antialiasing); painter.setPen(Qt::NoPen); painter.setBrush(QColor(color)); painter.drawEllipse(QRectF(0,0,dotSize,dotSize)); } card.dot->setPixmap(dotImage);
        if (result.measured>last) last=result.measured;
        card.box->setAccessibleName(card.test->accessibleName().mid(3)+" · "+label+(result.delay>=0?QString(" · %1 毫秒").arg(result.delay):QString()));
        card.value->setText(result.delay>=0?QString::number(result.delay)+" ms":"—"); // 延迟文字的颜色是状态，用属性 + QSS 选择器表达，不在每次刷新时覆盖样式。
        card.value->setProperty("state", result.status==WebsiteResult::Responded?QString("ok"):result.status==WebsiteResult::Failed?QString("failed"):result.status==WebsiteResult::Cancelled?QString("cancelled"):result.status==WebsiteResult::Untested?QString("untested"):QString("pending"));
        card.value->style()->unpolish(card.value); card.value->style()->polish(card.value); card.state->setText(label);
        card.box->setToolTip((result.error.isEmpty()?QString("通过指定节点测试 HTTP 响应，不判断服务账号或地区限制"):result.error)+(result.measured.isValid()?"\n测试时间："+result.measured.toString("HH:mm:ss"):QString())); card.test->setText(result.status==WebsiteResult::Untested?"测试":"重测"); card.test->setEnabled(allowed && !running);
    }
    lastTestIcon_->setPixmap(UiIcons::icon(UiIcons::Glyph::Clock).pixmap(14,14));
    lastTest_->setText(last.isValid()?"上次测试 "+last.toString("MM-dd HH:mm:ss"):QString());
    lastTest_->setVisible(last.isValid()); lastTestIcon_->setVisible(last.isValid());
    const auto summary=tests->node().isEmpty()?QString("%1 个目标").arg(cardWidgets_.size()):QString("%2 / %1 完成 · %3 已响应").arg(cardWidgets_.size()).arg(completed).arg(responded)+(cancelled?QString(" · %1 项取消").arg(cancelled):QString());
    progress_->setText(reason.isEmpty()?summary:reason);
}
void WebsiteTestsPage::resizeEvent(QResizeEvent* event) { QWidget::resizeEvent(event); reflow(); }
bool WebsiteTestsPage::eventFilter(QObject* watched,QEvent* event) {
    if (event->type()==QEvent::Resize) reflow();
    return QWidget::eventFilter(watched,event);
}
void WebsiteTestsPage::reflow() {
    auto* scroll=findChild<QScrollArea*>("websiteScroll"); const int available=scroll?scroll->viewport()->width():width();
    const int cardWidth=qMax(design::ShadowrocketStyle::summaryCard.minimumWidth,fontMetrics().horizontalAdvance("9999 ms 已响应 重测")+80);
    const int columns=qBound(1,(available+design::ShadowrocketStyle::summaryCard.gridGap)/(cardWidth+design::ShadowrocketStyle::summaryCard.gridGap),3); if (columns==columns_) return; columns_=columns;
    cards_->setProperty("columns",columns); grid_->setSpacing(design::ShadowrocketStyle::summaryCard.gridGap);
    for (const auto& card:cardWidgets_) grid_->removeWidget(card.box);
    for (int c=0;c<4;++c) grid_->setColumnStretch(c,c<columns?1:0);
    for (int i=0;i<cardWidgets_.size();++i) grid_->addWidget(cardWidgets_[i].box,i/columns,i%columns);
    grid_->setRowStretch(12,1);
}
}
