#include "UiText.h"
#include "common/TranslationScope.h"
#include "TaskFooter.h"
// CONTRACT owner=ui layer=ui
// invariant: target results belong to the selected node and current explicit batch
// forbidden: continuing invisible sampling or calling HTTP response service unlock
// lifecycle: visibility cancels owned display sampling; Controller owns requests
// tests: website_tests, ui_components
// spec: docs/architecture.md
#include "app/AppController.h"
#include "NodeDirectoryView.h"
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
    auto* row=new QHBoxLayout; row->setSpacing(8); row->addWidget(UiText::label(localized("WebsiteTests","Test node"))); nodes_=new CompactComboBox; nodes_->setPlaceholderText(QCoreApplication::translate("WebsiteTests","Select a node")); nodes_->setObjectName("websiteNode"); nodes_->setAccessibleName(QCoreApplication::translate("WebsiteTests","Website test node")); nodes_->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Fixed); row->addWidget(nodes_,1);
    start_ = WindowParts::button(QString(), WindowParts::ButtonTier::Primary); start_->setObjectName("startWebsiteTests"); row->addWidget(start_);
    clear_ = WindowParts::button(localized("WebsiteTests","Clear results"),WindowParts::ButtonTier::Quiet); clear_->setObjectName("clearWebsiteTests"); controlLayout->addLayout(row);
    layout->addWidget(controls);
    auto* scroll=new QScrollArea; scroll->setObjectName("websiteScroll"); scroll->setWidgetResizable(true); scroll->setFrameShape(QFrame::NoFrame); scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    cards_=new QWidget; cards_->setObjectName("websiteSurface"); cards_->setAttribute(Qt::WA_StyledBackground); grid_=new QGridLayout(cards_); grid_->setContentsMargins(0,0,0,0); grid_->setSpacing(design::ShadowrocketStyle::summaryCard.gridGap); scroll->setWidget(cards_);
    auto* summaryHost=new QWidget; summaryHost->setObjectName("websiteResultToolbar"); auto* summary=new WrapLayout(summaryHost); progress_=new ElidedLabel; progress_->setObjectName("websiteProgress"); progress_->setAccessibleName(QCoreApplication::translate("WebsiteTests","Test progress or the reason tests cannot start")); progress_->setProperty("secondary",true); progress_->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Preferred); summary->addWidget(progress_); auto* sampled=new QWidget; auto* sampledLine=new QHBoxLayout(sampled); sampledLine->setContentsMargins(0,0,0,0); sampledLine->setSpacing(UiTheme::Spacing1); lastTestIcon_=new QLabel; lastTestIcon_->setFixedSize(design::ShadowrocketStyle::icons.nav,design::ShadowrocketStyle::icons.nav); sampledLine->addWidget(lastTestIcon_); lastTest_=new QLabel; lastTest_->setObjectName("lastWebsiteTest"); lastTest_->setProperty("secondary",true); sampledLine->addWidget(lastTest_); summary->addWidget(sampled);
    summary->addWidget(clear_);
    auto* access=WindowParts::button(localized("OverviewAccessCheck","Access checks"),WindowParts::ButtonTier::Quiet);
    access->setObjectName("websiteAccessChecks");
    summary->addWidget(access);
    connect(access,&QPushButton::clicked,this,&WebsiteTestsPage::accessChecksRequested);
    auto* edit = WindowParts::button(localized("WebsiteTests","Test targets"), WindowParts::ButtonTier::Quiet); edit->setObjectName("editWebsiteTargets"); summary->addWidget(edit); connect(edit,&QPushButton::clicked,this,[this] { presentTaskDialog(new WebsiteTargetsDialog(controller_,this)); });
    layout->addWidget(summaryHost);
    auto* setup=new QWidget; setup->setObjectName("websiteSetup");
    auto* setupLayout=new QVBoxLayout(setup);
    setupLayout->setContentsMargins(UiTheme::Spacing3,UiTheme::Spacing3,UiTheme::Spacing3,UiTheme::Spacing3);
    auto* setupReason=new QLabel;
    setupReason->setObjectName("websiteSetupReason");
    setupReason->setAlignment(Qt::AlignLeft|Qt::AlignVCenter); setupReason->setWordWrap(true);
    setupLayout->addWidget(setupReason);
    auto* next = WindowParts::button(QString(), WindowParts::ButtonTier::Primary); next->setAccessibleName(QCoreApplication::translate("WebsiteTests","Next step"));
    next->setObjectName("websiteNextStep");
    setupLayout->addWidget(next,0,Qt::AlignLeft);
    connect(next,&QPushButton::clicked,this,[this] {
        const auto& state=controller_->state();
        if (state.activeProfile.isEmpty()) emit pageRequested(1);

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
    const QString method=QCoreApplication::translate("WebsiteTests","Measure HTTP response time through the selected node; a response does not confirm sign-in, playback or regional access.");
    nodes_->setToolTip(method);nodes_->setAccessibleDescription(method);
    start_->setAccessibleDescription(method);
    connect(start_,&QPushButton::clicked,this,[this] { if (controller_->websiteTests()->running() || controller_->websiteTestPreparing()) controller_->cancelWebsiteTests(); else controller_->startWebsiteTests(nodes_->currentData().toString()); });
    connect(clear_,&QPushButton::clicked,controller_,&AppController::clearWebsiteTests);
    connect(nodes_,&QComboBox::activated,this,[this] { userPicked_=true; controller_->selectWebsiteTestNode(nodes_->currentData().toString()); updateResults(); });
    connect(controller_,&AppController::stateChanged,this,&WebsiteTestsPage::updateNodes); connect(controller_,&AppController::proxiesChanged,this,&WebsiteTestsPage::updateNodes);
    connect(controller_,&AppController::profilesChanged,this,&WebsiteTestsPage::updateResults);
    connect(controller_->websiteTests(),&WebsiteTests::changed,this,&WebsiteTestsPage::updateResults);
    connect(UiTheme::notifier(),&UiTheme::AppearanceNotifier::changed,this,[this] { clear_->setIcon(UiIcons::icon(UiIcons::Glyph::Clear)); updateResults(); reflow(); });
    auto* language=new TranslationScope(this);language->bind(this,[this,next] {
        nodes_->setPlaceholderText(QCoreApplication::translate("WebsiteTests","Select a node"));
        nodes_->setAccessibleName(QCoreApplication::translate("WebsiteTests","Website test node"));
        const auto method=QCoreApplication::translate("WebsiteTests","Measure HTTP response time through the selected node; a response does not confirm sign-in, playback or regional access.");
        nodes_->setAccessibleDescription(method);start_->setAccessibleDescription(method);
        next->setAccessibleName(QCoreApplication::translate("WebsiteTests","Next step"));
        progress_->setAccessibleName(QCoreApplication::translate("WebsiteTests","Test progress or the reason tests cannot start"));
        {const QSignalBlocker block(nodes_);const int direct=nodes_->findData("DIRECT");if(direct>=0)nodes_->setItemText(direct,QCoreApplication::translate("WebsiteTests","Direct · DIRECT"));}
        for(const auto& card:cardWidgets_) {
            const auto name=card.box->property("targetName").toString();
            card.box->findChild<QLabel*>("websiteMark")->setAccessibleName(QCoreApplication::translate("WebsiteTests","%1 icon").arg(name));
            card.details->setAccessibleName(QCoreApplication::translate("WebsiteTests","View %1 test details").arg(name));
            card.details->setToolTip(QCoreApplication::translate("WebsiteTests","View test details"));
            card.test->setAccessibleName(QCoreApplication::translate("WebsiteTests","Test %1").arg(name));
        }
        updateResults();columns_=0;reflow();
    });
    start_->setIcon(UiIcons::icon(UiIcons::Glyph::Play,UiTheme::OnPrimary)); clear_->setIcon(UiIcons::icon(UiIcons::Glyph::Clear)); updateNodes(); reflow();
}
void WebsiteTestsPage::rebuildCards() {
    if (resultDetails_) resultDetails_->close();
    for (const auto& card : cardWidgets_) { grid_->removeWidget(card.box); delete card.box; } cardWidgets_.clear(); columns_=0;
    for (const auto& target:controller_->websiteTests()->targets()) {
        auto* box=new QFrame(cards_); box->setObjectName("websiteCard"); UiTheme::applySurface(box,UiTheme::SurfaceRole::Card); box->setProperty("summaryCard",true); box->setProperty("targetId",target.id); box->setProperty("targetName",target.name); box->setMinimumHeight(design::ShadowrocketStyle::summaryCard.minimumHeight); box->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);
        auto* content=new QVBoxLayout(box); content->setContentsMargins(design::ShadowrocketStyle::summaryCard.inset,design::ShadowrocketStyle::summaryCard.topInset,design::ShadowrocketStyle::summaryCard.inset,design::ShadowrocketStyle::summaryCard.topInset); content->setSpacing(design::ShadowrocketStyle::summaryCard.rowGap); auto* top=new QHBoxLayout; top->setSpacing(design::ShadowrocketStyle::summaryCard.markGap);
        auto* mark=new QLabel; mark->setObjectName("websiteMark"); mark->setProperty("summaryMark",true); mark->setFixedSize(design::ShadowrocketStyle::summaryCard.markSize,design::ShadowrocketStyle::summaryCard.markSize); mark->setAlignment(Qt::AlignCenter); mark->setPixmap(UiIcons::service(target.id).pixmap(24,24)); mark->setAccessibleName(QCoreApplication::translate("WebsiteTests","%1 icon").arg(target.name)); top->addWidget(mark);
        connect(UiTheme::notifier(),&UiTheme::AppearanceNotifier::changed,mark,[mark,id=target.id] { mark->setPixmap(UiIcons::service(id).pixmap(24,24)); });
        auto* names=new QVBoxLayout; names->setSpacing(design::ShadowrocketStyle::summaryCard.identityGap); auto* name=new ElidedLabel(target.name); name->setObjectName("websiteName"); name->setProperty("summaryTitle",true);UiTheme::applyTextRole(name,UiTheme::TextRole::Section); name->setTextFormat(Qt::PlainText); name->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred); auto* host=new ElidedLabel(QUrl(target.url).host()); host->setObjectName("secondaryText");UiTheme::applyTextRole(host,UiTheme::TextRole::Caption); host->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred); host->setToolTip(target.url); names->addWidget(name); names->addWidget(host); name->setToolTip(target.name+"\n"+target.url); top->addLayout(names,1);
        auto* details=new QToolButton; details->setObjectName("websiteResultDetails"); details->setProperty("quiet",true); details->setProperty("targetId",target.id); details->setFixedSize(UiTheme::MinimumTarget,UiTheme::MinimumTarget); details->setIcon(UiIcons::icon(UiIcons::Glyph::Info)); details->setAccessibleName(QCoreApplication::translate("WebsiteTests","View %1 test details").arg(target.name)); details->setToolTip(QCoreApplication::translate("WebsiteTests","View test details")); top->addWidget(details,0,Qt::AlignTop); content->addLayout(top); connect(details,&QToolButton::clicked,this,[this,id=target.id] { showResult(id); });
        auto* status=new QHBoxLayout; auto* value=new QLabel("—"); value->setObjectName("websiteDelay");UiTheme::applyTextRole(value,UiTheme::TextRole::Metric); auto* state=new QLabel; state->setObjectName("secondaryText");UiTheme::applyTextRole(state,UiTheme::TextRole::Caption); status->setSpacing(UiTheme::InlineGap1); status->addWidget(value); auto* dot=new QLabel; dot->setObjectName("websiteStatusDot"); dot->setFixedSize(design::ShadowrocketStyle::statusMark.dot,design::ShadowrocketStyle::statusMark.dot); status->addWidget(dot); status->addWidget(state,1);
        auto* test = WindowParts::button(QString(), WindowParts::ButtonTier::Quiet); test->setObjectName("testWebsite"); test->setProperty("targetId",target.id); test->setAccessibleName(QCoreApplication::translate("WebsiteTests","Test %1").arg(target.name)); status->addWidget(test); content->addLayout(status);
        cardWidgets_.append({target.id,box,value,state,dot,test,details});
        connect(test,&QPushButton::clicked,this,[this,id=target.id] { controller_->startWebsiteTests(nodes_->currentData().toString(),id); });
    }
    reflow(); updateResults();
}
void WebsiteTestsPage::showResult(const QString& id) {
    if (!active_||!isVisible()) return;
    WebsiteTarget target; bool found=false; for (const auto& item:controller_->websiteTests()->targets()) if (item.id==id) { target=item; found=true; } if (!found) return;
    if (resultDetails_) resultDetails_->close(); const auto result=controller_->websiteTests()->result(id); const auto node=controller_->websiteTests()->node();
    const auto renderSnapshot=[target,result,node] {
        QString state; switch (result.status) { case WebsiteResult::Queued: state=QCoreApplication::translate("WebsiteTests","Queued"); break; case WebsiteResult::Testing: state=QCoreApplication::translate("WebsiteTests","Testing"); break; case WebsiteResult::Responded: state=QCoreApplication::translate("WebsiteTests","Responded"); break; case WebsiteResult::Failed: state=QCoreApplication::translate("WebsiteTests","No response"); break; case WebsiteResult::Cancelled: state=QCoreApplication::translate("WebsiteTests","Cancelled"); break; default: state=QCoreApplication::translate("WebsiteTests","Not tested"); }
        return QStringList{QCoreApplication::translate("WebsiteTests","Target name: ")+target.name,QCoreApplication::translate("WebsiteTests","Target URL: ")+target.url,QCoreApplication::translate("WebsiteTests","Selected node: ")+(node.isEmpty()?QString(QCoreApplication::translate("WebsiteTests","Unknown · No test started")):node),QCoreApplication::translate("WebsiteTests","Result: ")+state,QCoreApplication::translate("WebsiteTests","Response time: ")+(result.delay>=0?QString::number(result.delay)+" ms":QString(QCoreApplication::translate("WebsiteTests","Unknown"))),QCoreApplication::translate("WebsiteTests","Test time: ")+(result.measured.isValid()?result.measured.toLocalTime().toString("yyyy-MM-dd HH:mm:ss t"):QString(QCoreApplication::translate("WebsiteTests","Unknown"))),QCoreApplication::translate("WebsiteTests","HTTP status: Unknown (not provided by the core delay API)"),QCoreApplication::translate("WebsiteTests","Error: ")+(result.error.isEmpty()?QString(QCoreApplication::translate("WebsiteTests","No reported error")):result.error),"", QCoreApplication::translate("WebsiteTests","Method: request this target through the selected node in the managed core; leave group selections unchanged."), QCoreApplication::translate("WebsiteTests","A response measures this HTTP request only; it does not confirm regional access, account availability or bandwidth.")}.join('\n');
    };
    const auto text=renderSnapshot();
    auto* dialog=new TaskDialog(this); resultDetails_=dialog; dialog->setAttribute(Qt::WA_DeleteOnClose); dialog->setObjectName("websiteResultSnapshot");dialog->setTaskWindowKind(TaskWindowKind::TextEditor); dialog->setProperty("evidenceNode",node); dialog->setWindowTitle(QCoreApplication::translate("WebsiteTests","Test details · Snapshot")); auto* layout=new QVBoxLayout(dialog); WindowParts::dialogInsets(layout);  auto* note=new QLabel(QCoreApplication::translate("WebsiteTests","Results captured when opened; later tests do not change this snapshot.")); note->setWordWrap(true); layout->addWidget(note); auto* details=new QPlainTextEdit(text); details->setObjectName("websiteResultEvidence"); details->setReadOnly(true); details->setWordWrapMode(QTextOption::WrapAnywhere); details->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff); layout->addWidget(details,1); auto* actions=new TaskFooter(QDialogButtonBox::Close); actions->setActionText(QDialogButtonBox::Close,localized("WebsiteTests","Done")); auto* copy=actions->addButton(QCoreApplication::translate("WebsiteTests","Copy details"),QDialogButtonBox::ActionRole); copy->setObjectName("copyWebsiteResult"); layout->addWidget(actions); connect(actions,&QDialogButtonBox::rejected,dialog,&QDialog::reject); connect(copy,&QPushButton::clicked,dialog,[details] { QApplication::clipboard()->setText(details->toPlainText()); }); // Read-only evidence stays with its card; opening it must not deactivate tests.
    auto* language=new TranslationScope(dialog);language->bind(dialog,[dialog,details,note,copy,renderSnapshot] {
        dialog->setWindowTitle(QCoreApplication::translate("WebsiteTests","Test details · Snapshot"));
        note->setText(QCoreApplication::translate("WebsiteTests","Results captured when opened; later tests do not change this snapshot."));
        copy->setText(QCoreApplication::translate("WebsiteTests","Copy details"));
        const auto cursor=details->textCursor();const int position=cursor.position(),anchor=cursor.anchor();
        details->setPlainText(renderSnapshot());auto restored=details->textCursor();const int end=details->document()->characterCount()-1;
        restored.setPosition(qMin(anchor,end));restored.setPosition(qMin(position,end),QTextCursor::KeepAnchor);details->setTextCursor(restored);
    });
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
    if (node.isEmpty() || controller_->websiteTests()->running()) return;
    suggestedNode_ = node;
    userPicked_ = false;
    updateNodes();
    controller_->selectWebsiteTestNode(node);
}
void WebsiteTestsPage::focusTarget(const QString& id) {
    for (const auto& card:cardWidgets_) {
        if (card.id!=id || !card.box->isVisible()) continue;
        // Preserve the chosen website through navigation without triggering its test.
        auto* scroll=findChild<QScrollArea*>("websiteScroll");
        scroll->ensureWidgetVisible(card.box);
        (card.test->isEnabled()?static_cast<QWidget*>(card.test):nodes_)->setFocus(Qt::OtherFocusReason);
        return;
    }
}
void WebsiteTestsPage::suggestGroup(const QString& group) { suggestedGroup_=group; if (active_) updateNodes(); }
void WebsiteTestsPage::updateNodes() {
    const auto previous=nodes_->currentData().toString(); const QSignalBlocker block(nodes_);
    QStringList identities;
    const auto snapshot=nodeDisplaySnapshot(*controller_);
    for (auto it=snapshot.begin();it!=snapshot.end();++it) {
        const auto item=it.value().toObject();
        if (!item.value("all").isArray() && !QStringList{"Reject","RejectDrop","Pass"}.contains(item.value("type").toString())) identities.append(it.key());
    }
    const bool changed=nodes_->property("nodeIdentities").toStringList()!=identities;
    if (changed) {
        nodes_->setProperty("nodeIdentities",identities); nodes_->clear();
        for (const auto& name:identities) nodes_->addItem(NodePresentation::icon(name),name=="DIRECT"?QCoreApplication::translate("WebsiteTests","Direct · DIRECT"):name,name);
    }
    const auto suggested=controller_->websiteNode(suggestedGroup_);
    QString preferred = previous;
    if (!userPicked_) {
        preferred = controller_->websiteTests()->node();
        if (preferred.isEmpty()) preferred = suggested.isEmpty() ? previous : suggested;
    }
    if (!suggestedNode_.isEmpty()) preferred = suggestedNode_;
    const int index=nodes_->findData(preferred)>=0?nodes_->findData(preferred):(nodes_->count()?0:-1);
    if (nodes_->currentIndex()!=index && (changed||!nodes_->view()->isVisible())) nodes_->setCurrentIndex(index);
    if (!suggestedNode_.isEmpty() && index >= 0) {
        suggestedNode_.clear();
        userPicked_ = true;
    }
    updateResults();
}
void WebsiteTestsPage::updateResults() {
    const auto* tests=controller_->websiteTests(); const auto& state=controller_->state(); const bool preparing=controller_->websiteTestPreparing(); const bool running=tests->running() || preparing;
    const bool allowed=active_ && isVisible() && !state.activeProfile.isEmpty() && !state.busy && !state.exiting && !state.readOnly && !nodes_->currentData().toString().isEmpty();
    nodes_->setEnabled(!state.busy && !running && !state.exiting && !state.activeProfile.isEmpty()); nodes_->setToolTip(nodes_->currentText()+"\n"+nodes_->accessibleDescription()); start_->setEnabled(running||allowed); clear_->setEnabled(!running && !tests->node().isEmpty());
    start_->setText(preparing?QCoreApplication::translate("WebsiteTests","Cancel preparation"):running?QCoreApplication::translate("WebsiteTests","Stop tests"):QCoreApplication::translate("WebsiteTests","Start tests")); start_->setIcon(UiIcons::icon(running?UiIcons::Glyph::Close:UiIcons::Glyph::Play,running?UiTheme::Secondary:UiTheme::OnPrimary));
    if (start_->property("primary").toBool()==running) { start_->setProperty("primary",!running); start_->style()->unpolish(start_); start_->style()->polish(start_); }
    auto actionFont=start_->font();int labelWidth=0;
    for(const auto weight:{QFont::Normal,UiTheme::EmphasisWeight}) { actionFont.setWeight(weight);const QFontMetrics metrics(actionFont);labelWidth=qMax(labelWidth,qMax(metrics.horizontalAdvance(QCoreApplication::translate("WebsiteTests","Start tests")),metrics.horizontalAdvance(QCoreApplication::translate("WebsiteTests","Stop tests")))); }
    start_->setFixedWidth(labelWidth+UiTheme::Spacing6+UiTheme::Spacing4);
    const auto copy=WindowParts::profileSetupCopy(!controller_->profiles().isEmpty());
    const bool setupVisible=state.activeProfile.isEmpty();
    findChild<QWidget*>("websiteSetup")->setVisible(setupVisible);
    auto* setupReason=findChild<QLabel*>("websiteSetupReason");
    UiText::set(setupReason,"text",setupVisible?copy.title:LocalizedText::literal(QCoreApplication::translate("WebsiteTests","Preparing tests")));
    auto* next=findChild<QPushButton*>("websiteNextStep");
    UiText::set(next,"text",copy.action);
    next->setEnabled(!state.busy&&!state.exiting&&!state.readOnly);
    const QString reason=setupVisible?QString():preparing?QCoreApplication::translate("WebsiteTests","Preparing tests…"):nodes_->currentIndex()<0?QCoreApplication::translate("WebsiteTests","Select a node"):state.readOnly?QCoreApplication::translate("WebsiteTests","Read-only mode"):state.busy?QCoreApplication::translate("WebsiteTests","Wait for the current operation"):QString();
    if (resultDetails_&&!resultDetails_->property("evidenceNode").toString().isEmpty()&&resultDetails_->property("evidenceNode").toString()!=tests->node()) resultDetails_->close();
    int completed=0,responded=0,cancelled=0; QDateTime last;
    for (const auto& card:cardWidgets_) {
        card.details->setIcon(UiIcons::icon(UiIcons::Glyph::Info));
        const auto result=tests->result(card.id); QString label=QCoreApplication::translate("WebsiteTests","Not tested"),color=UiTheme::Secondary;
        switch(result.status) {
        case WebsiteResult::Queued: label=QCoreApplication::translate("WebsiteTests","Queued"); color=UiTheme::Brand; break;
        case WebsiteResult::Testing: label=QCoreApplication::translate("WebsiteTests","Testing…"); color=UiTheme::Brand; break;
        case WebsiteResult::Responded: label=QCoreApplication::translate("WebsiteTests","Responded"); color=UiTheme::Success; ++completed; ++responded; break;
        case WebsiteResult::Failed: label=result.timedOut?QCoreApplication::translate("WebsiteTests","Timed out"):QCoreApplication::translate("WebsiteTests","No response"); color=UiTheme::Error; ++completed; break;
        case WebsiteResult::Cancelled: label=QCoreApplication::translate("WebsiteTests","Cancelled"); ++cancelled; break;
        default: break;
        }
        // 状态点按控件实际 DPR 生成：逻辑尺寸仍是 statusMark.dot（不随缩放变化）。
        const qreal dotDpr=devicePixelRatioF();
        const int dotSize=design::ShadowrocketStyle::statusMark.dot;
        QPixmap dotImage(qRound(dotSize*dotDpr),qRound(dotSize*dotDpr)); dotImage.setDevicePixelRatio(dotDpr); dotImage.fill(Qt::transparent); { QPainter painter(&dotImage); painter.setRenderHint(QPainter::Antialiasing); painter.setPen(Qt::NoPen); painter.setBrush(QColor(color)); painter.drawEllipse(QRectF(0,0,dotSize,dotSize)); } card.dot->setPixmap(dotImage);
        if (result.measured>last) last=result.measured;
        card.box->setAccessibleName(card.box->property("targetName").toString()+" · "+label+(result.delay>=0?QString(QCoreApplication::translate("WebsiteTests"," · %1 ms")).arg(result.delay):QString()));
        card.value->setText(result.delay>=0?QString::number(result.delay)+" ms":"—"); // 延迟文字的颜色是状态，用属性 + QSS 选择器表达，不在每次刷新时覆盖样式。
        card.value->setProperty("state", result.status==WebsiteResult::Responded?QString("ok"):result.status==WebsiteResult::Failed?QString("failed"):result.status==WebsiteResult::Cancelled?QString("cancelled"):result.status==WebsiteResult::Untested?QString("untested"):QString("pending"));
        card.value->style()->unpolish(card.value); card.value->style()->polish(card.value); card.state->setText(label);
        card.box->setToolTip((result.error.isEmpty()?QString(QCoreApplication::translate("WebsiteTests","Test HTTP response through the selected node; account and regional restrictions are not checked")):result.error)+(result.measured.isValid()?QCoreApplication::translate("WebsiteTests","\nTest time: ")+result.measured.toString("HH:mm:ss"):QString())); card.test->setText(result.status==WebsiteResult::Untested?QCoreApplication::translate("WebsiteTests","Test"):QCoreApplication::translate("WebsiteTests","Retest")); card.test->setEnabled(allowed && !running);
    }
    lastTestIcon_->setPixmap(UiIcons::icon(UiIcons::Glyph::Clock).pixmap(14,14));
    lastTest_->setText(last.isValid()?QCoreApplication::translate("WebsiteTests","Last tested ")+last.toString("MM-dd HH:mm:ss"):QString());
    lastTest_->setVisible(last.isValid()); lastTestIcon_->setVisible(last.isValid());
    const auto summary=tests->node().isEmpty()?QString(QCoreApplication::translate("WebsiteTests","Targets: %1")).arg(cardWidgets_.size()):QString(QCoreApplication::translate("WebsiteTests","%2 / %1 completed · %3 responded")).arg(cardWidgets_.size()).arg(completed).arg(responded)+(cancelled?QString(QCoreApplication::translate("WebsiteTests"," · %1 cancelled")).arg(cancelled):QString());
    progress_->setText(reason.isEmpty()?summary:reason);
}
void WebsiteTestsPage::resizeEvent(QResizeEvent* event) { QWidget::resizeEvent(event); reflow(); }
bool WebsiteTestsPage::eventFilter(QObject* watched,QEvent* event) {
    if (event->type()==QEvent::Resize) reflow();
    return QWidget::eventFilter(watched,event);
}
void WebsiteTestsPage::reflow() {
    auto* scroll=findChild<QScrollArea*>("websiteScroll"); const int available=scroll?scroll->viewport()->width():width();
    const int cardWidth=qMax(design::ShadowrocketStyle::summaryCard.minimumWidth,fontMetrics().horizontalAdvance(QCoreApplication::translate("WebsiteTests","9999 ms Responded Retest"))+80);
    const int columns=qBound(1,(available+design::ShadowrocketStyle::summaryCard.gridGap)/(cardWidth+design::ShadowrocketStyle::summaryCard.gridGap),3); if (columns==columns_) return; columns_=columns;
    cards_->setProperty("columns",columns); grid_->setSpacing(design::ShadowrocketStyle::summaryCard.gridGap);
    for (const auto& card:cardWidgets_) grid_->removeWidget(card.box);
    for (int c=0;c<4;++c) grid_->setColumnStretch(c,c<columns?1:0);
    for (int i=0;i<cardWidgets_.size();++i) grid_->addWidget(cardWidgets_[i].box,i/columns,i%columns,Qt::AlignTop);
    grid_->setAlignment(Qt::AlignTop);
}
}
