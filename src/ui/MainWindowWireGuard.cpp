#include "FormLayout.h"
#include "UiTheme.h"
#include "TaskFooter.h"
// CONTRACT owner=ui layer=ui
// invariant: tunnel UI distinguishes configured values from observed lease and handshake state
// forbidden: logging private keys or marking saved configuration as a connected tunnel
// lifecycle: workspace context and explicit profile identity own each command entry
// tests: wireguard_ui, workspace_profiles_ui
// spec: docs/architecture.md
#include "MainWindow.h"
#include "LinkHelpers.h"
#include "domain/TunnelMetrics.h"
#include "FeedbackSync.h"
#include "TaskDialog.h"
#include "ActivityTableModel.h"
#include "DialogDraftGuard.h"
#include "ProxySwitch.h"
#include "common/TranslationScope.h"
#include "UiText.h"
#include <QCoreApplication>
#include <QScrollArea>
#include "ProxyProfilesPage.h"
#include "TunnelProfilesPage.h"
#include "ViewIds.h"
#include "WindowUiFactories.h"
#include "UiIcons.h"
#include "WidgetStyle.h"
#include "app/AppController.h"
#include <QAbstractItemView>
#include <QDateTime>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QListView>
#include <QMenu>
#include <QPlainTextEdit>
#include <QPointer>
#include <QPushButton>
#include <QResizeEvent>
#include <QScrollArea>
#include <QScrollBar>
#include <QSet>
#include <QStackedWidget>
#include <QTabBar>
#include <QTableWidget>
#include <QTabWidget>
#include <QTimer>
#include <QVBoxLayout>
#include <memory>
#include <utility>

namespace banapig {
namespace {
// Presentation-only snapshots: a language change re-renders these values and never re-reads
// the controller, restarts a comparison, rebuilds a table or moves the current selection.
struct TargetCheck {
    enum class Kind { Hint, Invalid, Covered, NotCovered };
    Kind kind=Kind::Hint;
    bool current=false;
    QString found;
};

struct VersionComparison {
    enum class Phase { Idle, Loading, FirstSave, Failed, Ready };
    Phase phase=Phase::Idle;
    QString key,failure;
    QJsonObject before,after;
    bool dnsChanged=false,keysChanged=false,endpointsChanged=false,interfaceOptionsChanged=false;
};

struct TunnelPageSnapshot {
    bool catalogEmpty=true;
    bool hasProfile=false;
    WireGuardProfile profile;
    AppState state;
    TunnelDetail detail;
};

struct WireGuardDetailSnapshot {
    bool exists=false;
    WireGuardProfile profile;
    AppState state;
    TunnelDetail observed;
    bool pendingVersion=false;
    QString baseline,comparisonKey,sampledAt;
    TargetCheck target;
    VersionComparison comparison;
};

LocalizedText tunnelFieldLabel(const char* field) {
    return QString::fromLatin1(field)==QStringLiteral("addresses")?localized("MainWindowWireGuard","Interface addresses")
                                                                :localized("MainWindowWireGuard","Split subnets");
}

QStringList rows(const QJsonObject& value,const char* field) {
    QStringList text;
    for (const auto& item:value.value(field).toArray()) text.append(item.toString());
    return text;
}

QLabel* textLabel(const QString& text = {},bool secondary = false) {
    auto* label=new QLabel(text);
    label->setTextFormat(Qt::PlainText);
    label->setWordWrap(true);
    label->setProperty("secondary",secondary);
    label->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);
    return label;
}

FormLayout* groupedFields(QVBoxLayout* parent) {
    auto* surface=WindowParts::panel();
    surface->setAttribute(Qt::WA_StyledBackground);
    auto* form=new FormLayout(surface);
    form->setContentsMargins(UiTheme::Spacing3,UiTheme::Spacing3,UiTheme::Spacing3,UiTheme::Spacing3);
    form->setVerticalSpacing(UiTheme::InlineGap2);
    form->setHorizontalSpacing(UiTheme::Spacing2);
    form->setRowWrapPolicy(QFormLayout::WrapLongRows);
    form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    surface->setProperty("engineFields",true);
    parent->addWidget(surface);
    return form;
}

class FieldValue final : public QLabel {
public:
    FieldValue() {
        setTextFormat(Qt::PlainText);
        setWordWrap(true);
        QSizePolicy policy(QSizePolicy::Ignored,QSizePolicy::Preferred);
        policy.setHeightForWidth(true);
        setSizePolicy(policy);
    }

    void setText(const QString& value) {
        if (text()==value) return;
        QLabel::setText(value);
        scheduleFit();
    }

protected:
    void showEvent(QShowEvent* event) override {
        QLabel::showEvent(event);
        scheduleFit();
    }

    void resizeEvent(QResizeEvent* event) override {
        QLabel::resizeEvent(event);
        if (event->oldSize().width()!=event->size().width()) scheduleFit();
    }

    void changeEvent(QEvent* event) override {
        QLabel::changeEvent(event);
        if (event->type()==QEvent::FontChange || event->type()==QEvent::StyleChange) scheduleFit();
    }

private:
    void scheduleFit() {
        // Wait for the viewport and style to settle before measuring wrapped text.
        QTimer::singleShot(0,this,[this] {
            if (isVisible()) setMinimumHeight(text().isEmpty()?0:heightForWidth(width()));
        });
    }
};

FieldValue* valueRow(QFormLayout* form,LocalizedText name,const QString& object = {}) {
    auto* value=new FieldValue;
    value->setObjectName(object);
    value->setTextInteractionFlags(Qt::TextSelectableByMouse|Qt::TextSelectableByKeyboard);
    // 表单标签用可重译的 QLabel 承载，避免把当前语言的渲染结果冻结在布局里。
    auto* label=new QLabel;
    UiText::set(label,"text",std::move(name));
    form->addRow(label,value);
    return value;
}

QScrollArea* tabViewport(QWidget* page) {
    auto* scroll=new QScrollArea;
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setWidgetResizable(true);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->setWidget(page);
    return scroll;
}

QString scope(const QJsonObject& summary,const char* key) {
    const auto values=rows(summary,key);
    return values.isEmpty()?QString("—"):values.join("、");
}

QString handshakeTime(const QJsonObject& peer) {
    const auto stamp=QDateTime::fromString(peer.value("last_handshake").toString(),Qt::ISODate).toLocalTime();
    return stamp.isValid()?stamp.toString("MM-dd HH:mm:ss"):localized("MainWindowWireGuard","Awaiting handshake").render();
}
QString handshakeTime(const QString& stamp) {
    const auto parsed = QDateTime::fromString(stamp, Qt::ISODate).toLocalTime();
    return parsed.isValid() ? parsed.toString(QStringLiteral("MM-dd HH:mm:ss"))
                            : localized("MainWindowWireGuard","Awaiting handshake").render();
}

QString scopeText(const QStringList& values) {
    return values.isEmpty() ? QStringLiteral("—") : values.join(QStringLiteral("、"));
}


const WireGuardProfile* tunnelProfile(const AppController& controller,const QString& id) {
    const auto& catalog=controller.wireGuardProfiles();
    const auto entry=std::find_if(catalog.cbegin(),catalog.cend(),[&](const auto& item) { return item.id==id; });
    return entry==catalog.cend()?nullptr:&*entry;
}

}

void MainWindow::invokeTunnelAction(QWidget* anchor) {
    auto link=controller_->tunnelLink();
    if (link && (link->session==LinkSession::Running||link->session==LinkSession::CleanupPending)) {
        controller_->disconnectWireGuard();
        return;
    }
    if (link && link->serviceIssue) {
        openWireGuardService();
        return;
    }
    const auto& catalog=controller_->wireGuardProfiles();
    if (catalog.isEmpty()) {
        // 隧道上下文没有配置：落到隧道配置页的导入入口，而不是代理配置页。
        navigate(Route{ViewIds::TunnelProfiles,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Tunnel});
        if (tunnelProfilesPage_) tunnelProfilesPage_->focusImport();
        return;
    }
    const auto activate=[this](const QString& id) {
        const auto* profile=tunnelProfile(*controller_,id);
        if (!profile) return;
        if (tunnelNeedsReview(*profile)) {
            showWireGuardProfile(id,!profile->active.isEmpty()&&profile->candidate!=profile->active?2:0);
        } else controller_->connectWireGuard(id,profile->candidate);
    };
    activate(controller_->selectedWireGuardProfile());
}

QWidget* MainWindow::tunnelPage() {
    auto* body=new QWidget;
    auto* layout=new QVBoxLayout(body);
    layout->setContentsMargins(0,0,0,0);
    layout->setSpacing(UiTheme::PanelGap);
    auto* panel=WindowParts::panel();
    auto* controls=new QVBoxLayout(panel);
    controls->setContentsMargins(12,0,12,0);
    controls->setSpacing(0);
    auto* header=new QWidget;
    auto* headerLine=new QHBoxLayout(header);
    // 光学补偿：面板内标题行上下各 7px，与 22px 图标列一起把行高对齐到控件行；
    // 7 不在 4 网格，改成 8 会撑高首个表单行，因此作为已改为具名 token（见 UiTheme::OpticalRow）。
    headerLine->setContentsMargins(0,UiTheme::OpticalRow,0,UiTheme::OpticalRow);
    auto* icon=new QLabel;
    icon->setFixedSize(design::ShadowrocketStyle::icons.large,design::ShadowrocketStyle::icons.large);
    const auto redraw=[icon] { icon->setPixmap(UiIcons::icon(UiIcons::Glyph::Link,UiTheme::Brand).pixmap(design::ShadowrocketStyle::icons.large,design::ShadowrocketStyle::icons.large)); };
    redraw();
    connect(UiTheme::notifier(),&UiTheme::AppearanceNotifier::changed,icon,redraw);
    headerLine->addWidget(icon);
    auto* identity=new QHBoxLayout;
    identity->setSpacing(UiTheme::SpacingHairline);
    auto* title=new QLabel;
    title->setObjectName("homeControlTitle");
    UiText::set(title,"text",localized("MainWindowWireGuard","Split tunnel"));
    identity->addWidget(title);
    auto* status=new FieldValue;
    status->setProperty("secondary",true);
    status->setObjectName("workspaceTunnelStatus");
    status->setAlignment(Qt::AlignRight|Qt::AlignVCenter);
    identity->addWidget(status,1);
    headerLine->addLayout(identity,1);
    auto* toggle=new WindowParts::ProxySwitch("");
    toggle->setObjectName("tunnelWorkspaceToggle");
    UiText::set(toggle,"accessibleName",localized("MainWindowWireGuard","Tunnel connection"));
    headerLine->addWidget(toggle);
    auto* action = WindowParts::button(QString()); action->setObjectName("tunnelWorkspaceAction");
    UiText::set(action,"accessibleName",localized("MainWindowWireGuard","Tunnel empty-state action"));
    action->setProperty("engineAction",true);
    headerLine->addWidget(action);
    controls->addWidget(header);
    connect(toggle,&QCheckBox::clicked,this,[this,toggle] {
        toggle->setChecked(controller_->tunnelLink() && controller_->tunnelLink()->session==LinkSession::Running);
        invokeTunnelAction(toggle);
    });
    connect(action,&QPushButton::clicked,this,[this,action] { invokeTunnelAction(action); });
    tunnelControl_=new QWidget;
    auto* fields=new QVBoxLayout(tunnelControl_);
    fields->setContentsMargins(0,0,0,0);
    fields->setSpacing(0);
    const auto addField=[fields](LocalizedText name,UiIcons::Glyph glyph,const char* key) {
        auto* separator=new QFrame;
        separator->setObjectName("homeControlSeparator");
        separator->setFixedHeight(UiTheme::SpacingLineTight);
        fields->addWidget(separator);
        auto* row=new QWidget;
        row->setMinimumHeight(UiTheme::RowHeight);
        auto* line=new QHBoxLayout(row);
        line->setContentsMargins(0,4,0,4);
        auto* icon=new QLabel;
        icon->setFixedSize(design::ShadowrocketStyle::icons.large,design::ShadowrocketStyle::icons.large);
        const auto redraw=[icon,glyph] { icon->setPixmap(UiIcons::icon(glyph,UiTheme::Brand).pixmap(design::ShadowrocketStyle::icons.large,design::ShadowrocketStyle::icons.large)); };
        redraw();
        QObject::connect(UiTheme::notifier(),&UiTheme::AppearanceNotifier::changed,icon,redraw);
        line->addWidget(icon);
        auto* label=new QLabel;
        label->setObjectName("homeControlTitle");
        UiText::set(label,"text",std::move(name));
        line->addWidget(label);
        auto* value=new FieldValue;
        value->setObjectName(key);
        value->setProperty("secondary",true);
        value->setAlignment(Qt::AlignRight|Qt::AlignVCenter);
        value->setTextInteractionFlags(Qt::TextSelectableByMouse);
        line->addWidget(value,1);
        fields->addWidget(row);
        return value;
    };

    auto* routes=addField(localized("MainWindowWireGuard","Split subnets"),UiIcons::Glyph::Route,"workspaceTunnelPrefixes");


    controls->addWidget(tunnelControl_);
    layout->addWidget(panel);
    auto* notice=textLabel();
    notice->setObjectName("workspaceTunnelNotice");
    notice->setProperty("cardState",true);
    notice->hide();
    layout->addWidget(notice);

    auto* heading=new QHBoxLayout;
    auto* peersTitle=new QLabel;
    peersTitle->setObjectName("sectionTitle");UiText::set(peersTitle,"text",localized("MainWindowWireGuard","Peer"));UiTheme::applyTextRole(peersTitle,UiTheme::TextRole::Section);
    heading->addWidget(peersTitle);
    auto* peerSummary=textLabel({},true);
    peerSummary->setObjectName("workspaceTunnelPeerSummary");
    heading->addWidget(peerSummary,1);
    auto* inspectPeers=WindowParts::button(localized("MainWindowWireGuard","View peers ›"),WindowParts::ButtonTier::Quiet);
    inspectPeers->setObjectName("workspaceTunnelInspectPeers");
    heading->addWidget(inspectPeers);
    connect(inspectPeers,&QPushButton::clicked,this,[this] {
        navigate(Route{ViewIds::TunnelPeers,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Tunnel});
    });
    auto* detail = WindowParts::button(localized("MainWindowWireGuard","Profile details ›"), WindowParts::ButtonTier::Quiet);
    detail->setObjectName("workspaceTunnelProfileDetails");
    heading->addWidget(detail);
    connect(detail,&QPushButton::clicked,this,[this,detail] {
        const auto id=detail->property("profileId").toString();
        if (!id.isEmpty()) showWireGuardProfile(id,route_.anchor==HomeAnchor::Nodes?1:0);
    });
    layout->addLayout(heading);
    auto* list=WindowParts::table(0,4,body); list->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    list->setObjectName("workspaceTunnelPeers");
    const QVector<LocalizedText> peerColumns{localized("MainWindowWireGuard","Peer"),
        localized("MainWindowWireGuard","Latest handshake"),localized("MainWindowWireGuard","Received"),
        localized("MainWindowWireGuard","Sent")};
    QStringList peerHeaders;
    for (const auto& column:peerColumns) peerHeaders<<column.render();
    list->setHorizontalHeaderLabels(peerHeaders);
    list->setEditTriggers(QAbstractItemView::NoEditTriggers);
    list->setSelectionBehavior(QAbstractItemView::SelectRows);
    list->setShowGrid(false);
    list->setFrameShape(QFrame::NoFrame);
    list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    list->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    list->verticalHeader()->hide();
    for (int column=0;column<list->columnCount();++column)
        list->horizontalHeaderItem(column)->setTextAlignment(column<2?Qt::AlignLeft:Qt::AlignRight);
    list->hide();
    auto* peerDetails=textLabel({},true);
    peerDetails->setParent(body);
    peerDetails->setObjectName("workspaceTunnelPeerDetails");
    peerDetails->hide();

    const auto displayPeer=[this,list,peerDetails] {
        const int row=peerDetails->property("peerRow").isValid()?peerDetails->property("peerRow").toInt():-1;
        const auto* peer=row>=0?list->item(row,0):nullptr;
        const bool visible=route_.view==ViewIds::TunnelPeers&&peer;
        if (visible) {
            peerDetails->setText(localized("MainWindowWireGuard","%1 · received %2 · sent %3")
                .arg(peer->text()).arg(list->item(row,2)->text()).arg(list->item(row,3)->text()).render());
        }
        peerDetails->setVisible(visible);
    };
    connect(list,&QTableWidget::cellClicked,body,[peerDetails,displayPeer](int row,int) {
        peerDetails->setProperty("peerRow",peerDetails->isVisible()&&peerDetails->property("peerRow").toInt()==row?-1:row);
        displayPeer();
    });
    connect(list,&QTableWidget::cellActivated,body,[peerDetails,displayPeer](int row,int) {
        peerDetails->setProperty("peerRow",row);
        displayPeer();
    });
    connect(this,&MainWindow::displayRouteChanged,body,displayPeer);
    auto* empty=textLabel({},true);
    empty->setParent(body);
    empty->setObjectName("workspaceTunnelEmpty");
    empty->hide();
    layout->addStretch(1);
    tunnelScroll_=tabViewport(body);
    tunnelScroll_->setObjectName("workspaceTunnelPage");

    auto snapshot=std::make_shared<TunnelPageSnapshot>();

    const auto project=[status,toggle,action,detail,routes,list,empty,displayPeer,peerSummary,inspectPeers,peersTitle,notice,snapshot,peerColumns] {
        const auto& s=*snapshot;
        const auto& profile=s.profile;
        const auto& tunnelDetail=s.detail;
        const auto& state=s.state;
        const bool active=tunnelDetail.active;
        const bool cleanup=tunnelDetail.cleanupPending;
        const auto phase=tunnelDetail.phase;
        const auto error=tunnelDetail.error;
        const auto blocked=tunnelDetail.blockedReason;
        const bool serviceIssue=tunnelDetail.serviceIssue;
        const bool review=s.hasProfile&&tunnelNeedsReview(profile);
        const bool transitional=!phase.isEmpty();
        const bool canUse=!state.busy&&!state.exiting&&!transitional;
        const bool canStart=canUse&&!state.readOnly&&blocked.isEmpty();
        LocalizedText message;
        if (phase=="connecting") message=localized("MainWindowWireGuard","Connecting");
        else if (phase=="disconnecting") message=localized("MainWindowWireGuard","Cleaning up");
        else if (cleanup) message=localized("MainWindowWireGuard","Cleanup pending");
        else if (active) message=localized("MainWindowWireGuard","Split tunnel active");
        else if (!error.isEmpty()) message=LocalizedText::literal(error);
        else if (!blocked.isEmpty()) message=LocalizedText::literal(blocked);
        else if (s.catalogEmpty) message=localized("MainWindowWireGuard","No tunnel profiles yet");
        else message=localized("MainWindowWireGuard","Not connected");
        const auto messageText=message.render();
        status->setText(s.hasProfile?profile.name:QString());
        status->setToolTip(messageText);
        const bool needsAttention=transitional||cleanup||!error.isEmpty()||!blocked.isEmpty();
        LocalizedText noticeText;
        if (transitional) noticeText=phase=="connecting"?localized("MainWindowWireGuard","Connecting")
                                                        :localized("MainWindowWireGuard","Cleaning up");
        else if (cleanup) noticeText=localized("MainWindowWireGuard","Cleanup pending");
        else if (!error.isEmpty()) noticeText=LocalizedText::literal(error);
        else noticeText=LocalizedText::literal(blocked);
        notice->setText(noticeText.render());
        const auto tone=transitional?QString("warning"):QString("error");
        if (notice->property("tone").toString()!=tone) {
            notice->setProperty("tone",tone); notice->style()->unpolish(notice); notice->style()->polish(notice);
        }
        notice->setVisible(needsAttention);

        const auto quick=tunnelControlView(state,tunnelDetail,s.hasProfile,review);
        toggle->setChecked(quick.checked);
        const bool standard=quick.visible;
        toggle->setVisible(standard);
        toggle->setEnabled(quick.enabled);
        toggle->setAccessibleDescription(messageText);
        action->setVisible(!standard);
        const LocalizedText actionText=cleanup?localized("MainWindowWireGuard","Retry cleanup")
            :serviceIssue?localized("MainWindowWireGuard","Permission service…")
            :s.catalogEmpty?localized("MainWindowWireGuard","Import configuration")
            :review?localized("MainWindowWireGuard","Review configuration")
            :localized("MainWindowWireGuard","Connect");
        action->setText(actionText.render());
        action->setEnabled(canUse&&(cleanup||serviceIssue||canStart||review||!s.catalogEmpty));
        detail->setProperty("profileId",s.hasProfile?profile.id:QString{});
        detail->setVisible(s.hasProfile);

        if (active) routes->setText(scopeText(tunnelDetail.routes));
        else if (s.hasProfile) routes->setText(localized("MainWindowWireGuard","%1 · configured value").arg(scope(profile.summary,"routes")).render());
        else routes->setText(QStringLiteral("—"));
        const auto& peers=tunnelDetail.peers;
        const int count=active?int(peers.size()):profile.summary.value("peer_count").toInt();
        QDateTime latest;
        if (active) for (const auto& peer:peers) {
            const auto stamp=QDateTime::fromString(peer.lastHandshake,Qt::ISODate);
            if (stamp.isValid()&&(!latest.isValid()||stamp>latest)) latest=stamp;
        }
        const LocalizedText summaryText=!active?localized("MainWindowWireGuard","Peers: %1 · not connected").arg(count)
            :latest.isValid()?localized("MainWindowWireGuard","Peers: %1 · latest handshake %2").arg(count).arg(latest.toLocalTime().toString("MM-dd HH:mm:ss"))
            :localized("MainWindowWireGuard","Peers: %1 · awaiting handshake").arg(count);
        peerSummary->setText(summaryText.render());
        peerSummary->setVisible(s.hasProfile||active);
        peersTitle->setVisible(s.hasProfile||active);
        inspectPeers->setVisible(s.hasProfile||active);
        inspectPeers->setEnabled(count>0||active);
        if (list->rowCount()!=count) list->setRowCount(count);
        list->setVisible(count>0);
        for (int column=0;column<peerColumns.size();++column)
            if (auto* item=list->horizontalHeaderItem(column)) item->setText(peerColumns.at(column).render());
        list->setFixedHeight((list->horizontalHeader()->isHidden()?0:list->horizontalHeader()->sizeHint().height())+
            qMin(count,7)*list->verticalHeader()->defaultSectionSize()+2);
        for (int index=0;index<count;++index) {
            const auto& peer=active?peers.at(index):TunnelPeerMetrics{};
            const QStringList cells{localized("MainWindowWireGuard","Peer %1").arg(peer.peerId>0?peer.peerId:index+1).render(),
                active?handshakeTime(peer.lastHandshake):localized("MainWindowWireGuard","Tunnel not connected").render(),
                active?ActivityTableModel::formatBytes(peer.rxBytes.toDouble()):QStringLiteral("—"),
                active?ActivityTableModel::formatBytes(peer.txBytes.toDouble()):QStringLiteral("—")};
            for (int column=0;column<cells.size();++column) {
                auto* item=list->item(index,column);
                if (!item) {
                    item=new QTableWidgetItem;
                    list->setItem(index,column,item);
                }
                const bool left=column==0 || (column==1&&!list->horizontalHeader()->isHidden());
                item->setTextAlignment((left?Qt::AlignLeft:Qt::AlignRight)|Qt::AlignVCenter);
                if (item->text()!=cells[column]) { item->setText(cells[column]); item->setToolTip(cells[column]); }
            }
        }
        empty->setText(s.catalogEmpty?localized("MainWindowWireGuard","Import a tunnel profile to view peers.").render():
            s.hasProfile?localized("MainWindowWireGuard","No peer data yet.").render():
            localized("MainWindowWireGuard","Connect the tunnel or open its profile to view peers.").render());
        empty->hide();
        displayPeer();
    };
    const auto refresh=[this,snapshot,project] {
        auto detailValue=controller_->tunnelDetail();
        const auto& catalog=controller_->wireGuardProfiles();
        const auto id=detailValue.profileId;
        const auto* profile=!id.isEmpty()?tunnelProfile(*controller_,id):tunnelProfile(*controller_,controller_->selectedWireGuardProfile());
        snapshot->catalogEmpty=catalog.isEmpty();
        snapshot->hasProfile=profile!=nullptr;
        snapshot->profile=profile?*profile:WireGuardProfile{};
        snapshot->state=controller_->state();
        snapshot->detail=std::move(detailValue);
        project();
    };
    connect(controller_,&AppController::wireGuardChanged,body,refresh);
    connect(controller_,&AppController::profilesChanged,body,refresh);
    connect(controller_,&AppController::stateChanged,body,refresh);
    connect(UiTheme::notifier(),&UiTheme::AppearanceNotifier::changed,body,refresh);
    auto* language=new TranslationScope(body);
    language->bind(body,project);
    refresh();
    return tunnelScroll_;
}

void MainWindow::pasteWireGuard(const QString& id) {
    const auto* profile=tunnelProfile(*controller_,id);
    if (!id.isEmpty()&&!profile) return;
    const auto expected=profile?profile->candidate:QString{};
    auto* editor=new TaskDialog(this);
    editor->setAttribute(Qt::WA_DeleteOnClose);
    editor->setObjectName("wireGuardPaste");
    UiText::set(editor,"windowTitle",localized("MainWindowWireGuard","Paste WireGuard configuration"));editor->setTaskWindowKind(TaskWindowKind::TextEditor);
    auto* layout=new QVBoxLayout(editor);
    auto* hint=textLabel({},true);
    UiText::set(hint,"text",localized("MainWindowWireGuard","Paste [Interface] and [Peer] configuration. Review addresses and split subnets before saving."));
    layout->addWidget(hint);
    auto* text=new QPlainTextEdit(editor);
    text->setPlaceholderText("[Interface]\n…");
    layout->addWidget(text);
    auto* buttons=new TaskFooter(QDialogButtonBox::Ok|QDialogButtonBox::Cancel,editor);
    buttons->setActionText(QDialogButtonBox::Ok,localized("MainWindowWireGuard","Preview"));
    layout->addWidget(buttons);
    connect(buttons,&QDialogButtonBox::rejected,editor,&QDialog::reject);
    connect(buttons,&QDialogButtonBox::accepted,editor,[this,editor,text,id,expected] {
        auto pasted=text->toPlainText().toUtf8();
        if (pasted.isEmpty()) return;
        reviewWireGuardImport({},std::move(pasted),editor,id,expected);
    });
    presentTask(editor);
}

void MainWindow::reviewWireGuardImport(const QString& path,QByteArray pasted,QDialog* sourceEditor,
                                       const QString& id,const QString& expected) {
    if (auto* existing=findChild<QDialog*>("wireGuardImportPreview")) {
        if (existing->property("embeddedTask").toBool()) presentTask(existing);
        pasted.fill('\0');
        return;
    }
    // 保存成功后要定位「新」配置：预览打开时先记下已有 id，保存回执里按差集找。
    QSet<QString> known;
    for (const auto& profile:controller_->wireGuardProfiles()) known.insert(profile.id);
    // 回执归属（P2 复核②）：WireGuard 导入的对象是隧道配置，回执归隧道配置页；无论从代理
    // 配置页「高级」还是隧道入口发起，都不能再把结果写到代理页的导入提示里。
    const auto importArea=WorkspaceArea::Tunnel;
    const auto receipt=[this](WorkspaceArea area,const QString& text,const QString& tone) {
        if (area==WorkspaceArea::Tunnel) { if (tunnelProfilesPage_) tunnelProfilesPage_->setFeedback(text,tone); }
        else if (proxyProfilesPage_) proxyProfilesPage_->setFeedback(text,tone);
    };
    auto* dialog=new TaskDialog(this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setObjectName("wireGuardImportPreview");
    UiText::set(dialog,"windowTitle",localized("MainWindowWireGuard","WireGuard import preview"));
    if (sourceEditor) connect(sourceEditor,&QDialog::rejected,dialog,[dialog] { dialog->reject(); });
    auto* layout=new QVBoxLayout(dialog); WindowParts::dialogInsets(layout);
    auto* identity=groupedFields(layout);
    const auto* target=tunnelProfile(*controller_,id);
    if (!id.isEmpty()&&!target) { dialog->deleteLater(); pasted.fill('\0'); return; }
    // 默认名是创建时写入的用户数据：按当前语言生成一次，既有配置不随语言切换回译。
    auto* name=new QLineEdit(target?target->name:path.isEmpty()?QCoreApplication::translate("TunnelProfiles","WireGuard tunnel"):QFileInfo(path).completeBaseName(),dialog);
    UiText::set(name,"accessibleName",localized("MainWindowWireGuard","Profile name"));
    name->setMaxLength(120);
    name->setReadOnly(target!=nullptr);
    identity->addRow(localized("MainWindowWireGuard","Profile name"),name);
    auto* preview=textLabel({},true);
    preview->setObjectName("wireGuardImportStatus");
    UiText::set(preview,"text",localized("MainWindowWireGuard","Recognizing configuration…"));
    layout->addWidget(preview);
    auto* fields=groupedFields(layout);
    auto* addresses=valueRow(fields,localized("MainWindowWireGuard","Interface addresses"));
    auto* routes=valueRow(fields,localized("MainWindowWireGuard","Split subnets"));
    auto* peers=valueRow(fields,localized("MainWindowWireGuard","Peers and DNS"));
    fields->parentWidget()->hide();
    auto* buttons=new TaskFooter(QDialogButtonBox::Save|QDialogButtonBox::Cancel,dialog);
    auto* save=buttons->button(QDialogButtonBox::Save);
    buttons->setActionText(QDialogButtonBox::Save,id.isEmpty()?localized("MainWindowWireGuard","Save profile")
                                                             :localized("MainWindowWireGuard","Save candidate"));
    save->setProperty("primary",true);
    save->setEnabled(false);
    layout->addWidget(buttons);
    connect(buttons,&QDialogButtonBox::rejected,dialog,&QDialog::reject);
    connect(dialog,&QDialog::rejected,controller_,&AppController::cancelWireGuardPreview);
    DialogDraftGuard::protect(dialog,[] { return false; },[dialog] { return dialog->property("saving").toBool(); });
    auto resultHandler=[this,path,id,expected,known,importArea,receipt,guard=QPointer<QDialog>(dialog),source=QPointer<QDialog>(sourceEditor),
        name,preview,save,fields,addresses,routes,peers](Result result) {
        if (!guard) return;
        if (id.isEmpty()&&result.data.value("file_read_failed").toBool()) {
            // 读取失败属于发起导入的配置页的回执：按 area 回到对应配置页，而不是固定代理页。
            const auto target=feedbackTarget(OperationId::ProfileImport,importArea);
            navigate(Route{target.page,kNoCategory,HomeAnchor::Control,-1,importArea});
            receipt(importArea,result.error,QStringLiteral("error"));
            guard->accept();
            return;
        }
        if (result.ok && result.data.value("kind")=="mihomo") {
            if (!id.isEmpty()) {
                presentTask(guard);
                UiText::set(preview,"text",localized("MainWindowWireGuard","This file is a proxy configuration. Choose a WireGuard CONF."));
                return;
            }
            guard->accept();
            navigate(Route{ViewIds::ProxyProfiles,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Proxy});
            if (proxyProfilesPage_) proxyProfilesPage_->importFile(path);
            return;
        }
        presentTask(guard);
        if (!result.ok) { UiText::set(preview,"text",LocalizedText::literal(result.error)); return; }
        UiText::set(preview,"text",result.data.value("full_v4").toBool()||result.data.value("full_v6").toBool()
            ?localized("MainWindowWireGuard","Recognized WireGuard · contains a default route; save it to review.")
            :localized("MainWindowWireGuard","Recognized WireGuard · save it, then connect separately"));
        const auto connectionWarning=result.data.value("connection_warning").toString();
        if(!connectionWarning.isEmpty())UiText::set(preview,"text",LocalizedText::literal(connectionWarning));
        addresses->setText(scope(result.data,"addresses"));
        routes->setText(scope(result.data,"routes"));
        UiText::set(peers,"text",localized("MainWindowWireGuard","Peers: %1 · DNS: %2")
            .arg(result.data.value("peer_count").toInt()).arg(result.data.value("dns_count").toInt()));
        fields->parentWidget()->show();
        const auto token=result.data.value("preview_token").toString();
        save->setEnabled(!token.isEmpty());
        connect(controller_,&AppController::operationFinished,guard,[this,guard,source,preview,known,id,importArea,receipt](bool ok,const QString& message,OperationId operation) {
            if (!guard||operation!=OperationId::ProfileImport||!guard->property("saving").toBool()) return;
            guard->setProperty("saving",false);
            if (!ok) { UiText::set(preview,"text",localized("MainWindowWireGuard","%1. Return and preview again.").arg(message)); receipt(importArea,message,QStringLiteral("error")); return; }
            guard->accept();
            if (source) source->accept();
            if (!id.isEmpty()) return;
            // P2 复核①：新 WireGuard 配置的落点固定是隧道配置页。代理配置页「高级」新增与
            // 隧道上下文导入共用这条回执，保存成功后统一导航并选中新配置，不再停在代理页。
            const Route target{ViewIds::TunnelProfiles,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Tunnel};
            const bool insideTask=contentStack_&&contentStack_->currentIndex()!=0;
            if (route_!=target||insideTask) navigate(target);
            receipt(WorkspaceArea::Tunnel,message,QStringLiteral("success"));
            if (!tunnelProfilesPage_) return;
            for (const auto& profile:controller_->wireGuardProfiles())
                if (!known.contains(profile.id)) { tunnelProfilesPage_->select(profile.id); break; }
        });
        connect(save,&QPushButton::clicked,guard,[this,guard,name,preview,save,token,id,expected] {
            if (!guard || controller_->state().busy || name->text().trimmed().isEmpty()) return;
            guard->setProperty("saving",true);
            UiText::set(preview,"text",localized("MainWindowWireGuard","Saving…"));
            save->setEnabled(false);
            controller_->saveWireGuardPreview(name->text(),token,id,expected);
        });
    };
    if (path.isEmpty()) controller_->previewWireGuardText(pasted,std::move(resultHandler));
    else controller_->previewWireGuardFile(path,std::move(resultHandler));
    pasted.fill('\0');
}

void MainWindow::showWireGuardProfile(const QString& id,int tab) {
    const auto* profile=tunnelProfile(*controller_,id);
    if (!profile) return;
    const auto name=profile->name;
    const auto origin=route_;
    // WireGuard 详情属于隧道上下文：宿主页固定为隧道配置页，返回时恢复到打开前的路由。
    if (route_.view!=ViewIds::TunnelProfiles)
        navigate(Route{ViewIds::TunnelProfiles,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Tunnel});
    if (route_.view!=ViewIds::TunnelProfiles) return;
    const bool returningToList=contentStack_->currentIndex()==0;
    auto* workspace=taskWorkspaceFor("wireguard");
    if (!workspace->configure("profile:"+id+":wireguard",name,{},[this,origin] {
        returnFromWorkspace();
        if (origin.view!=ViewIds::TunnelProfiles) navigate(origin);
    })) return;
    if (returningToList && tunnelProfilesPage_) profileListReturnScroll_=tunnelProfilesPage_->scrollPosition();
    profileDetailId_=id;
    selectProfile(id);
    if (auto* existing=workspace->editor("wireGuardProfileDetail")) {
        if (auto* tabs=existing->findChild<QTabWidget*>("wireGuardDetailTabs")) tabs->setCurrentIndex(tab);
        workspace->select("wireGuardProfileDetail");
        return;
    }
    auto* dialog=new TaskDialog(this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setObjectName("wireGuardProfileDetail");
    dialog->setProperty("profileId",id);
    dialog->setProperty("editorOwnsScrolling",true);
    dialog->setWindowTitle(name);
    auto* layout=new QVBoxLayout(dialog);
    WindowParts::dialogInsets(layout);
    layout->setSpacing(UiTheme::InlineGap2);
    auto* header=WindowParts::panel();
    auto* headerLayout=new QVBoxLayout(header);
    headerLayout->setContentsMargins(UiTheme::Spacing3,UiTheme::Spacing3,UiTheme::Spacing3,UiTheme::Spacing3);
    headerLayout->setSpacing(8);
    layout->addWidget(header);
    auto* status=textLabel();
    status->setObjectName("wireGuardProfileStatus");
    auto* toggle = WindowParts::button(QString(), WindowParts::ButtonTier::Primary);
    toggle->setObjectName("wireGuardProfileConnect");
    auto* stateRow=new QHBoxLayout;
    stateRow->addWidget(status,1);
    auto* service = WindowParts::button(localized("MainWindowWireGuard","Permission service…"), WindowParts::ButtonTier::Quiet);
    service->setObjectName("wireGuardOpenService");
    connect(service,&QPushButton::clicked,this,&MainWindow::openWireGuardService);
    stateRow->addWidget(service);
    stateRow->addWidget(toggle);
    headerLayout->addLayout(stateRow);
    auto* notice=textLabel({},true);
    notice->setObjectName("wireGuardNotice");
    headerLayout->addWidget(notice);
    auto* tabs=new QTabWidget(dialog);
    tabs->setObjectName("wireGuardDetailTabs");
    tabs->setDocumentMode(true);
    tabs->tabBar()->setDrawBase(false);
    tabs->tabBar()->setExpanding(false);
    tabs->tabBar()->setProperty("engineTabs",true);
    layout->addWidget(tabs,1);

    auto* network=new QWidget;
    auto* networkLayout=new QVBoxLayout(network);
    networkLayout->setContentsMargins(0,8,0,0);
    auto* networkForm=groupedFields(networkLayout);
    auto* addresses=valueRow(networkForm,localized("MainWindowWireGuard","Interface addresses"),"wireGuardAddresses");
    auto* routes=valueRow(networkForm,localized("MainWindowWireGuard","Split subnets"),"wireGuardRoutes");
    auto* dns=valueRow(networkForm,localized("MainWindowWireGuard","Interface DNS"),"wireGuardDns");
    auto* observedRoutes=valueRow(networkForm,localized("MainWindowWireGuard","Observed system routes"),"wireGuardObservedRoutes");
    auto* targetForm=groupedFields(networkLayout);
    auto* target=new QLineEdit;
    target->setObjectName("wireGuardTarget");
    UiText::set(target,"accessibleName",localized("MainWindowWireGuard","Target IP"));
    UiText::set(target,"placeholderText",localized("MainWindowWireGuard","IPv4 or IPv6 address"));
    target->setMaxLength(64);
    targetForm->addRow(localized("MainWindowWireGuard","Check subnet membership"),target);
    auto* targetResult=textLabel(localized("MainWindowWireGuard","Enter a target IP to check whether it falls inside the split subnets.").render(),true);
    targetResult->setObjectName("wireGuardTargetResult");
    targetForm->addRow(targetResult);
    networkLayout->addStretch();
    tabs->addTab(tabViewport(network),localized("MainWindowWireGuard","Network").render());

    auto* peersPage=new QWidget;
    auto* peerLayout=new QVBoxLayout(peersPage);
    peerLayout->setContentsMargins(0,8,0,0);
    auto* peerNote=textLabel({},true);
    peerNote->setObjectName("wireGuardPeerNote");
    peerLayout->addWidget(peerNote);
    auto* peerTable=WindowParts::table(0,4); peerTable->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    peerTable->setObjectName("wireGuardPeerTable");
    const QVector<LocalizedText> peerColumns{localized("MainWindowWireGuard","Peer"),
        localized("MainWindowWireGuard","Latest handshake"),localized("MainWindowWireGuard","Received"),
        localized("MainWindowWireGuard","Sent")};
    QStringList peerHeaders;
    for (const auto& column:peerColumns) peerHeaders<<column.render();
    peerTable->setHorizontalHeaderLabels(peerHeaders);
    const auto peerAlignment=[](int column) { return Qt::AlignVCenter|(column<2?Qt::AlignLeft:Qt::AlignRight); };
    for (int col=0;col<peerTable->columnCount();++col) peerTable->horizontalHeaderItem(col)->setTextAlignment(peerAlignment(col));
    peerTable->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    peerTable->verticalHeader()->hide();
    peerTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    peerTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    peerTable->setShowGrid(false);
    peerTable->setFrameShape(QFrame::NoFrame);
    peerTable->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    peerLayout->addWidget(peerTable);
    peerLayout->addStretch();
    tabs->addTab(peersPage,localized("MainWindowWireGuard","Peer").render());

    auto* versions=new QWidget;
    auto* versionsLayout=new QVBoxLayout(versions);
    versionsLayout->setContentsMargins(0,8,0,0);
    auto* versionForm=groupedFields(versionsLayout);
    auto* versionStatus=valueRow(versionForm,localized("MainWindowWireGuard","Version status"),"wireGuardVersionStatus");
    auto* differences=valueRow(versionForm,localized("MainWindowWireGuard","Changes"),"wireGuardDifferences");
    auto* versionConnect = WindowParts::button(localized("MainWindowWireGuard","Apply candidate and connect"), WindowParts::ButtonTier::Primary);
    versionConnect->setObjectName("wireGuardConnectCandidate");
    auto* candidateActions=new QHBoxLayout;
    candidateActions->addWidget(versionConnect);
    candidateActions->addStretch();
    versionForm->addRow(candidateActions);
    auto* previousForm=groupedFields(versionsLayout);
    auto* previous = WindowParts::button(localized("MainWindowWireGuard","Connect this version"));
    previous->setObjectName("wireGuardPreviousVersion");
    auto* previousActions=new QHBoxLayout;
    previousActions->addStretch();
    previousActions->addWidget(previous);
    previousForm->addRow(localized("MainWindowWireGuard","Last applied version"),previousActions);
    auto* file = WindowParts::button(localized("MainWindowWireGuard","Choose CONF…"));
    file->setObjectName("wireGuardReplaceFile");
    auto* paste = WindowParts::button(localized("MainWindowWireGuard","Paste configuration…"));
    paste->setObjectName("wireGuardReplacePaste");
    auto* versionActions=new QHBoxLayout;
    versionActions->addWidget(file);
    versionActions->addWidget(paste);
    versionActions->addStretch();
    versionsLayout->addLayout(versionActions);
    versionsLayout->addStretch();
    tabs->addTab(tabViewport(versions),localized("MainWindowWireGuard","Version").render());

    auto snapshot=std::make_shared<WireGuardDetailSnapshot>();

    const auto renderTarget=[targetResult,snapshot] {
        const auto& check=snapshot->target;
        if (check.kind==TargetCheck::Kind::Hint) {
            targetResult->setText(localized("MainWindowWireGuard","Enter a target IP to check whether it falls inside the split subnets.").render());
            return;
        }
        if (check.kind==TargetCheck::Kind::Invalid) {
            targetResult->setText(localized("MainWindowWireGuard","Enter a valid IPv4 or IPv6 address.").render());
            return;
        }
        const LocalizedText source=check.current?localized("MainWindowWireGuard","Current observed subnets")
                                                :localized("MainWindowWireGuard","Configured subnets");
        targetResult->setText(check.kind==TargetCheck::Kind::Covered
            ?localized("MainWindowWireGuard","%1 includes %2").arg(source).arg(check.found).render()
            :localized("MainWindowWireGuard","%1 does not cover this address").arg(source).render());
    };
    const auto readTarget=[this,id,target,snapshot] {
        const auto* entry=tunnelProfile(*controller_,id);
        if (!entry || target->text().trimmed().isEmpty()) {
            snapshot->target=TargetCheck{};
            return;
        }
        const QHostAddress ip(target->text().trimmed());
        if (ip.isNull()||!ip.scopeId().isEmpty()) {
            snapshot->target=TargetCheck{};
            snapshot->target.kind=TargetCheck::Kind::Invalid;
            return;
        }
        auto link=controller_->tunnelLink();
        const bool current=link && link->profileId==id && link->session==LinkSession::Running;
        const auto list=current?controller_->tunnelMetrics().routes:rows(entry->summary,"routes");
        const auto found=std::find_if(list.cbegin(),list.cend(),[&](const auto& prefix) {
            const auto subnet=QHostAddress::parseSubnet(prefix);
            return !subnet.first.isNull()&&ip.isInSubnet(subnet);
        });
        snapshot->target=TargetCheck{};
        snapshot->target.kind=found==list.cend()?TargetCheck::Kind::NotCovered:TargetCheck::Kind::Covered;
        snapshot->target.current=current;
        if (found!=list.cend()) snapshot->target.found=*found;
    };
    const auto renderComparison=[differences,snapshot] {
        const auto& c=snapshot->comparison;
        switch (c.phase) {
        case VersionComparison::Phase::Idle: differences->setText(QString()); return;
        case VersionComparison::Phase::FirstSave:
            differences->setText(localized("MainWindowWireGuard","First save has no comparison version").render()); return;
        case VersionComparison::Phase::Loading:
            differences->setText(localized("MainWindowWireGuard","Reading versions…").render()); return;
        case VersionComparison::Phase::Failed: differences->setText(c.failure); return;
        case VersionComparison::Phase::Ready: break;
        }
        QStringList changes;
        const char* fields[]={"addresses","routes"};
        for (const auto* field:fields) {
            if (c.before.value(field)!=c.after.value(field))
                changes<<localized("MainWindowWireGuard","%1: %2 → %3").arg(tunnelFieldLabel(field))
                    .arg(scope(c.before,field)).arg(scope(c.after,field)).render();
        }
        if (c.dnsChanged) changes<<localized("MainWindowWireGuard","Interface DNS changed").render();
        if (c.keysChanged) changes<<localized("MainWindowWireGuard","Keys changed").render();
        if (c.endpointsChanged) changes<<localized("MainWindowWireGuard","Peers or endpoints changed").render();
        if (c.interfaceOptionsChanged) changes<<localized("MainWindowWireGuard","MTU or listen port changed").render();
        differences->setText(changes.isEmpty()?localized("MainWindowWireGuard","No changes in redacted fields").render()
                                              :changes.join('\n'));
    };
    const auto project=[id,status,notice,tabs,toggle,versionConnect,previous,previousForm,file,paste,
                        addresses,routes,dns,observedRoutes,peerNote,peerTable,peerAlignment,versionStatus,differences,
                        renderTarget,renderComparison,snapshot,peerColumns] {
        const auto& s=*snapshot;
        if (!s.exists) return;
        tabs->setTabText(0,localized("MainWindowWireGuard","Network").render());
        tabs->setTabText(1,localized("MainWindowWireGuard","Peer").render());
        tabs->setTabText(2,localized("MainWindowWireGuard","Version").render());
        const auto& current=s.profile;
        const auto& observed=s.observed;
        const bool own=observed.active&&observed.profileId==id;
        const bool pending=observed.cleanupPending;
        const auto phase=observed.phase;
        const bool pendingVersion=s.pendingVersion;
        const bool full=current.summary.value("full_v4").toBool()||current.summary.value("full_v6").toBool();
        const bool elsewhere=observed.active&&!own;
        const auto block=observed.blockedReason;
        const auto& peers=observed.peers;
        const bool handshaken=std::any_of(peers.begin(),peers.end(),[](const auto& peer) {
            return !peer.lastHandshake.isEmpty();
        });
        const auto& state=s.state;
        LocalizedText connection;
        if (phase=="connecting") connection=localized("MainWindowWireGuard","Connecting tunnel…");
        else if (phase=="disconnecting") connection=localized("MainWindowWireGuard","Cleaning up routes…");
        else if (own) connection=handshaken?localized("MainWindowWireGuard","Routes active · peer handshake confirmed")
                                           :localized("MainWindowWireGuard","Routes active · awaiting handshake");
        else if (pending) connection=localized("MainWindowWireGuard","Tunnel cleanup pending");
        else connection=localized("MainWindowWireGuard","Not connected");
        status->setText(pendingVersion&&phase.isEmpty()
            ?localized("MainWindowWireGuard","%1 · candidate pending activation").arg(connection).render()
            :connection.render());
        const auto error=observed.error;
        LocalizedText reason;
        if (!error.isEmpty()) reason=LocalizedText::literal(error);
        else if (elsewhere) reason=localized("MainWindowWireGuard","Disconnect the WireGuard profile in use first");
        else if (!own&&!block.isEmpty()) reason=LocalizedText::literal(block);
        else if (full) reason=localized("MainWindowWireGuard","This candidate contains a default route. Only split-tunnel WireGuard is supported.");
        else if (own&&pendingVersion) reason=localized("MainWindowWireGuard","The running version is old; addresses and split subnets show candidate values.");
        const auto reasonText=reason.render();
        notice->setText(reasonText);
        notice->setVisible(!reasonText.isEmpty());
        const LocalizedText toggleText=own?localized("MainWindowWireGuard","Disconnect tunnel")
            :pending?localized("MainWindowWireGuard","Retry cleanup")
            :pendingVersion?localized("MainWindowWireGuard","Apply candidate and connect")
            :localized("MainWindowWireGuard","Connect tunnel");
        toggle->setText(toggleText.render());
        const bool writable=!state.busy&&!state.exiting&&!state.readOnly;
        const bool canConnect=writable&&!elsewhere&&block.isEmpty()&&phase.isEmpty();
        toggle->setEnabled(!state.busy&&!state.exiting&&phase.isEmpty()&&(own||pending||(canConnect&&!full)));
        const bool candidateOnPage=tabs->currentIndex()==2&&pendingVersion&&!own&&!pending;
        toggle->setVisible(!candidateOnPage);
        versionConnect->setVisible(candidateOnPage);
        versionConnect->setEnabled(canConnect&&!full);
        file->setEnabled(writable);
        paste->setEnabled(writable);
        toggle->setProperty("version",current.candidate);
        versionConnect->setProperty("version",current.candidate);
        const auto baseline=pendingVersion?current.active:current.lastGood;
        previous->setProperty("version",baseline);
        previousForm->parentWidget()->setVisible(!baseline.isEmpty());
        previous->setEnabled(canConnect&&!own&&!pending);

        addresses->setText(scope(current.summary,"addresses"));
        routes->setText(scope(current.summary,"routes"));
        const int dnsCount=current.summary.value("dns_count").toInt();
        if (!dnsCount) dns->setText(localized("MainWindowWireGuard","Not configured").render());
        else if (own&&observed.dnsConfigured)
            dns->setText(localized("MainWindowWireGuard","DNS servers: %1 · interface confirmed").arg(dnsCount).render());
        else dns->setText(localized("MainWindowWireGuard","DNS servers: %1").arg(dnsCount).render());
        observedRoutes->setText(own
            ?localized("MainWindowWireGuard","%1 · MTU %2").arg(scopeText(observed.routes)).arg(observed.mtu).render()
            :localized("MainWindowWireGuard","No active routes observed").render());
        renderTarget();

        const auto sample=QDateTime::fromString(s.sampledAt,Qt::ISODate).toLocalTime();
        peerNote->setText(own&&sample.isValid()
            ?localized("MainWindowWireGuard","Latest sample %1 · session totals").arg(sample.toString("HH:mm:ss")).render()
            :localized("MainWindowWireGuard","Handshake times and session totals appear after connecting").render());
        const int count=own?int(peers.size()):current.summary.value("peer_count").toInt();
        if (peerTable->rowCount()!=count) peerTable->setRowCount(count);
        peerTable->setVisible(count>0);
        for (int column=0;column<peerColumns.size();++column)
            if (auto* item=peerTable->horizontalHeaderItem(column)) item->setText(peerColumns.at(column).render());
        peerTable->setMaximumHeight(peerTable->horizontalHeader()->sizeHint().height()+
            qMin(count,6)*peerTable->verticalHeader()->defaultSectionSize()+2);
        for (int index=0;index<count;++index) {
            const auto& peer=own?peers.at(index):TunnelPeerMetrics{};
            const QStringList cells{localized("MainWindowWireGuard","Peer %1").arg(peer.peerId>0?peer.peerId:index+1).render(),
                own?handshakeTime(peer.lastHandshake):localized("MainWindowWireGuard","Not connected").render(),
                own?ActivityTableModel::formatBytes(peer.rxBytes.toDouble()):QStringLiteral("—"),
                own?ActivityTableModel::formatBytes(peer.txBytes.toDouble()):QStringLiteral("—")};
            for (int col=0;col<cells.size();++col) {
                auto* cell=peerTable->item(index,col);
                if (!cell) {
                    cell=new QTableWidgetItem;
                    cell->setTextAlignment(peerAlignment(col));
                    peerTable->setItem(index,col,cell);
                }
                if (cell->text()!=cells[col]) { cell->setText(cells[col]); cell->setToolTip(cells[col]); }
            }
        }
        if (pendingVersion) versionStatus->setText(localized("MainWindowWireGuard","Candidate pending activation").render());
        else if (current.active.isEmpty()) versionStatus->setText(localized("MainWindowWireGuard","Saved · never connected").render());
        else versionStatus->setText(localized("MainWindowWireGuard","Current is the last applied version").render());
        if (differences->property("comparison").toString()==s.comparisonKey) renderComparison();
        else differences->setText(QString());
    };
    const auto maybeCompare=[this,id,tabs,differences,snapshot,renderComparison] {
        auto& s=*snapshot;
        if (!s.exists||s.comparisonKey.isEmpty()||tabs->currentIndex()!=2) return;
        if (s.comparison.key==s.comparisonKey) return;
        s.comparison=VersionComparison{};
        s.comparison.key=s.comparisonKey;
        differences->setProperty("comparison",s.comparisonKey);
        if (s.baseline.isEmpty()) {
            s.comparison.phase=VersionComparison::Phase::FirstSave;
            renderComparison();
            return;
        }
        s.comparison.phase=VersionComparison::Phase::Loading;
        renderComparison();
        const auto comparisonKey=s.comparisonKey;
        controller_->compareWireGuardVersions(id,[guard=QPointer<FieldValue>(differences),snapshot,comparisonKey,renderComparison](Result result) {
            if (!guard||guard->property("comparison").toString()!=comparisonKey) return;
            auto& c=snapshot->comparison;
            if (c.key!=comparisonKey||c.phase!=VersionComparison::Phase::Loading) return;
            if (!result.ok) {
                c.phase=VersionComparison::Phase::Failed;
                c.failure=result.error;
            } else {
                c.phase=VersionComparison::Phase::Ready;
                c.before=result.data.value("before").toObject();
                c.after=result.data.value("after").toObject();
                c.dnsChanged=result.data.value("dns_changed").toBool();
                c.keysChanged=result.data.value("keys_changed").toBool();
                c.endpointsChanged=result.data.value("endpoints_changed").toBool();
                c.interfaceOptionsChanged=result.data.value("interface_options_changed").toBool();
            }
            renderComparison();
        });
    };
    const auto refresh=[this,id,snapshot,dialog,readTarget,project,maybeCompare] {
        const auto* current=tunnelProfile(*controller_,id);
        snapshot->exists=current!=nullptr;
        if (current) snapshot->profile=*current;
        snapshot->state=controller_->state();
        snapshot->observed=controller_->tunnelDetail();
        snapshot->sampledAt=controller_->tunnelMetrics().sampledAt;
        snapshot->pendingVersion=current&&!current->active.isEmpty()&&current->candidate!=current->active;
        snapshot->baseline=current?(snapshot->pendingVersion?current->active:current->lastGood):QString();
        snapshot->comparisonKey=current?current->candidate+":"+snapshot->baseline:QString();
        if (!snapshot->exists) { dialog->close(); return; }
        readTarget();
        project();
        maybeCompare();
    };
    connect(target,&QLineEdit::textChanged,dialog,[readTarget,renderTarget] { readTarget(); renderTarget(); });
    connect(controller_,&AppController::wireGuardChanged,dialog,refresh);
    connect(controller_,&AppController::profilesChanged,dialog,refresh);
    connect(controller_,&AppController::stateChanged,dialog,refresh);
    connect(tabs,&QTabWidget::currentChanged,dialog,refresh);
    connect(file,&QPushButton::clicked,dialog,[this,id] {
        const auto* current=tunnelProfile(*controller_,id);
        if (!current) return;
        const auto expected=current->candidate;
        const auto title=localized("MainWindowWireGuard","Replace WireGuard configuration").render();
        const auto filter=localized("MainWindowWireGuard","Configuration files (*.conf *.yaml *.yml);;All files (*)").render();
        const auto path=QFileDialog::getOpenFileName(this,title,{},filter);
        if (!path.isEmpty()) reviewWireGuardImport(path,{},nullptr,id,expected);
    });
    connect(paste,&QPushButton::clicked,dialog,[this,id] { pasteWireGuard(id); });
    connect(toggle,&QPushButton::clicked,dialog,[this,id,toggle] {
        if (controller_->runningWireGuardProfile()==id || (controller_->tunnelLink() && controller_->tunnelLink()->session==LinkSession::CleanupPending))
            controller_->disconnectWireGuard();
        else controller_->connectWireGuard(id,toggle->property("version").toString());
    });
    connect(previous,&QPushButton::clicked,dialog,[this,id,previous] {
        controller_->connectWireGuard(id,previous->property("version").toString());
    });
    connect(versionConnect,&QPushButton::clicked,dialog,[this,id,versionConnect] {
        controller_->connectWireGuard(id,versionConnect->property("version").toString());
    });
    tabs->setCurrentIndex(tab);
    auto* language=new TranslationScope(dialog);
    language->bind(dialog,project);
    refresh();
    workspace->mount(dialog);
}

void MainWindow::openWireGuardService() {
    navigate(Route{ViewIds::Settings});
    if(route_.view!=ViewIds::Settings)return;
    auto* section=findChild<QWidget*>("settingsNetworkServiceSection");
    if(auto* scroll=findChild<QScrollArea*>("settingsDirectoryScroll");scroll&&section)scroll->ensureWidgetVisible(section);
}
}

