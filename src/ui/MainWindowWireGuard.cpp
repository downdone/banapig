// CONTRACT owner=ui layer=ui
// invariant: tunnel UI distinguishes configured values from observed lease and handshake state
// forbidden: logging private keys or marking saved configuration as a connected tunnel
// lifecycle: workspace context and explicit profile identity own each command entry
// tests: wireguard_ui, workspace_profiles_ui
// spec: docs/architecture.md
#include "MainWindow.h"
#include "domain/TunnelMetrics.h"
#include "FeedbackSync.h"
#include "TaskDialog.h"
#include "ActivityTableModel.h"
#include "DialogDraftGuard.h"
#include "ProxySwitch.h"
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

namespace banapig {
namespace {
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

QFormLayout* groupedFields(QVBoxLayout* parent) {
    auto* surface=WindowParts::panel();
    surface->setAttribute(Qt::WA_StyledBackground);
    auto* form=new QFormLayout(surface);
    form->setContentsMargins(UiTheme::Spacing3,UiTheme::Spacing3,UiTheme::Spacing3,UiTheme::Spacing3);
    form->setVerticalSpacing(UiTheme::InlineGap2);
    form->setHorizontalSpacing(16);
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

FieldValue* valueRow(QFormLayout* form,const QString& name,const QString& object = {}) {
    auto* value=new FieldValue;
    value->setObjectName(object);
    value->setTextInteractionFlags(Qt::TextSelectableByMouse|Qt::TextSelectableByKeyboard);
    form->addRow(name,value);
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
    return stamp.isValid()?stamp.toString("MM-dd HH:mm:ss"):QString("等待握手");
}
QString handshakeTime(const QString& stamp) {
    const auto parsed = QDateTime::fromString(stamp, Qt::ISODate).toLocalTime();
    return parsed.isValid() ? parsed.toString(QStringLiteral("MM-dd HH:mm:ss")) : QStringLiteral("等待握手");
}

QString scopeText(const QStringList& values) {
    return values.isEmpty() ? QStringLiteral("—") : values.join(QStringLiteral("、"));
}


const WireGuardProfile* tunnelProfile(const AppController& controller,const QString& id) {
    const auto& catalog=controller.wireGuardProfiles();
    const auto entry=std::find_if(catalog.cbegin(),catalog.cend(),[&](const auto& item) { return item.id==id; });
    return entry==catalog.cend()?nullptr:&*entry;
}

bool requiresTunnelReview(const WireGuardProfile& profile) {
    return profile.summary.value("full_v4").toBool() || profile.summary.value("full_v6").toBool()
        || (!profile.active.isEmpty()&&profile.candidate!=profile.active);
}
}

void MainWindow::invokeTunnelAction(QWidget* anchor) {
    auto link=controller_->tunnelLink();
    if (link && (link->session==LinkSession::Running||link->session==LinkSession::CleanupPending)) {
        controller_->disconnectWireGuard();
        return;
    }
    if (link && link->lastError.contains("服务")) {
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
        if (requiresTunnelReview(*profile)) {
            showWireGuardProfile(id,!profile->active.isEmpty()&&profile->candidate!=profile->active?2:0);
        } else controller_->connectWireGuard(id,profile->candidate);
    };
    if (catalog.size()==1) {
        activate(catalog.first().id);
        return;
    }
    auto* menu=new QMenu(anchor);
    menu->setObjectName("wireGuardHomeChoices");
    for (const auto& profile:catalog) {
        const auto label=requiresTunnelReview(profile)?profile.name+" · 查看配置":profile.name;
        connect(menu->addAction(label),&QAction::triggered,this,[activate,id=profile.id] { activate(id); });
    }
    connect(menu,&QMenu::aboutToHide,menu,&QObject::deleteLater);
    WidgetStyle::popupMenu(menu,anchor->mapToGlobal(QPoint(0,anchor->height())));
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
    auto* title=new QLabel("分流隧道");
    title->setObjectName("homeControlTitle");
    identity->addWidget(title);
    auto* status=new FieldValue;
    status->setProperty("secondary",true);
    status->setObjectName("workspaceTunnelStatus");
    status->setAlignment(Qt::AlignRight|Qt::AlignVCenter);
    identity->addWidget(status,1);
    headerLine->addLayout(identity,1);
    auto* toggle=new WindowParts::ProxySwitch("");
    toggle->setObjectName("tunnelWorkspaceToggle");
    toggle->setAccessibleName("隧道连接");
    headerLine->addWidget(toggle);
    auto* action = WindowParts::button(QString()); action->setAccessibleName(QStringLiteral("隧道空态操作"));
    action->setObjectName("tunnelWorkspaceAction");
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
    const auto addField=[fields](const QString& name,UiIcons::Glyph glyph,const char* key) {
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
        auto* label=new QLabel(name);
        label->setObjectName("homeControlTitle");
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

    auto* routes=addField("分流网段",UiIcons::Glyph::Route,"workspaceTunnelPrefixes");


    controls->addWidget(tunnelControl_);
    layout->addWidget(panel);
    auto* notice=textLabel();
    notice->setObjectName("workspaceTunnelNotice");
    notice->setProperty("cardState",true);
    notice->hide();
    layout->addWidget(notice);

    auto* heading=new QHBoxLayout;
    auto* peersTitle=new QLabel("Peer");
    peersTitle->setObjectName("sectionTitle");
    heading->addWidget(peersTitle);
    auto* peerSummary=textLabel({},true);
    peerSummary->setObjectName("workspaceTunnelPeerSummary");
    heading->addWidget(peerSummary,1);
    auto* inspectPeers=WindowParts::button("查看 Peer ›",WindowParts::ButtonTier::Quiet);
    inspectPeers->setObjectName("workspaceTunnelInspectPeers");
    heading->addWidget(inspectPeers);
    connect(inspectPeers,&QPushButton::clicked,this,[this] {
        navigate(Route{ViewIds::TunnelPeers,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Tunnel});
    });
    auto* detail = WindowParts::button("配置详情 ›", WindowParts::ButtonTier::Quiet);
    detail->setObjectName("workspaceTunnelProfileDetails");
    heading->addWidget(detail);
    connect(detail,&QPushButton::clicked,this,[this,detail] {
        const auto id=detail->property("profileId").toString();
        if (!id.isEmpty()) showWireGuardProfile(id,route_.anchor==HomeAnchor::Nodes?1:0);
    });
    layout->addLayout(heading);
    auto* list=new QTableWidget(0,4,body); list->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    list->setObjectName("workspaceTunnelPeers");
    list->setHorizontalHeaderLabels({"Peer","最近握手","接收","发送"});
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
            peerDetails->setText(QString("%1 · 本次接收 %2 · 发送 %3").arg(peer->text(),list->item(row,2)->text(),list->item(row,3)->text()));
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
    auto* empty=textLabel("导入隧道配置后即可查看 Peer。",true);
    empty->setParent(body);
    empty->setObjectName("workspaceTunnelEmpty");
    empty->hide();
    layout->addStretch(1);
    tunnelScroll_=tabViewport(body);
    tunnelScroll_->setObjectName("workspaceTunnelPage");

    const auto refresh=[this,status,toggle,action,detail,routes,list,empty,displayPeer,peerSummary,inspectPeers,peersTitle,notice] {
        const auto tunnelDetail=controller_->tunnelDetail();
        const auto& catalog=controller_->wireGuardProfiles();
        const auto id=tunnelDetail.profileId;
        const auto* profile=!id.isEmpty()?tunnelProfile(*controller_,id):catalog.size()==1?&catalog.first():nullptr;
        const auto summary=profile?profile->summary:QJsonObject{};
        const auto& state=controller_->state();
        const bool active=tunnelDetail.active;
        const bool cleanup=tunnelDetail.cleanupPending;
        const auto phase=tunnelDetail.phase;
        const auto error=tunnelDetail.error;
        const auto blocked=tunnelDetail.blockedReason;
        const bool serviceIssue=error.contains("服务");
        const bool review=profile&&requiresTunnelReview(*profile);
        const bool transitional=!phase.isEmpty();
        const bool canUse=!state.busy&&!state.exiting&&!transitional;
        const bool canStart=canUse&&!state.readOnly&&blocked.isEmpty();
        const QString message=phase=="connecting"?"正在连接":phase=="disconnecting"?"正在清理":cleanup?"待清理":
            active?"分流已启用":!error.isEmpty()?error:!blocked.isEmpty()?blocked:catalog.isEmpty()?"还没有隧道配置":"未连接";
        status->setText(profile?profile->name:QString());
        status->setToolTip(message);
        const bool needsAttention=transitional||cleanup||!error.isEmpty()||!blocked.isEmpty();
        notice->setText(transitional?(phase=="connecting"?QString("正在连接"):QString("正在清理")):
            cleanup?QString("待清理"):!error.isEmpty()?error:blocked);
        const auto tone=transitional?QString("warning"):QString("error");
        if (notice->property("tone").toString()!=tone) {
            notice->setProperty("tone",tone); notice->style()->unpolish(notice); notice->style()->polish(notice);
        }
        notice->setVisible(needsAttention);

        toggle->setChecked(active);
        const bool standard=!cleanup&&!serviceIssue&&(active||(profile&&!review&&blocked.isEmpty()));
        toggle->setVisible(standard);
        toggle->setEnabled(active?canUse:canStart);
        toggle->setAccessibleDescription(message);
        action->setVisible(!standard);
        action->setText(cleanup?"重试清理":serviceIssue?"权限服务…":catalog.isEmpty()?"导入配置":review?"查看配置":"选择配置");
        action->setEnabled(canUse&&(cleanup||serviceIssue||canStart||review||!catalog.isEmpty()));
        detail->setProperty("profileId",profile?profile->id:QString{});
        detail->setVisible(profile);

        const bool candidate=profile&&!profile->active.isEmpty()&&profile->candidate!=profile->active;
        routes->setText(active?scopeText(tunnelDetail.routes):profile?scope(summary,"routes")+" · 配置值":"—");
        const auto observedCount=tunnelDetail.routes.size();
        const auto& peers=tunnelDetail.peers;
        const int count=active?int(peers.size()):summary.value("peer_count").toInt();
        QDateTime latest;
        if (active) for (const auto& peer:peers) {
            const auto stamp=QDateTime::fromString(peer.lastHandshake,Qt::ISODate);
            if (stamp.isValid()&&(!latest.isValid()||stamp>latest)) latest=stamp;
        }
        peerSummary->setText(QString("%1 个").arg(count)+(active
            ?latest.isValid()?" · 最近握手 "+latest.toLocalTime().toString("MM-dd HH:mm:ss"):QString(" · 等待握手")
            :QString(" · 未连接")));
        peerSummary->setVisible(profile||active);
        peersTitle->setVisible(profile||active);
        inspectPeers->setVisible(profile||active);
        inspectPeers->setEnabled(count>0||active);
        list->setRowCount(count);
        list->setVisible(count>0);
        list->setFixedHeight((list->horizontalHeader()->isHidden()?0:list->horizontalHeader()->sizeHint().height())+
            qMin(count,7)*list->verticalHeader()->defaultSectionSize()+2);
        for (int index=0;index<count;++index) {
            const auto& peer=active?peers.at(index):TunnelPeerMetrics{};
            const QStringList cells{QStringLiteral("Peer %1").arg(peer.peerId>0?peer.peerId:index+1),
                active?handshakeTime(peer.lastHandshake):QStringLiteral("隧道未连接"),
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
        empty->setText(catalog.isEmpty()?"导入隧道配置后即可查看 Peer。":
            profile?"暂无 Peer 数据。":"连接隧道或打开对应配置查看 Peer。");
        empty->hide();
        displayPeer();
    };
    connect(controller_,&AppController::wireGuardChanged,body,refresh);
    connect(controller_,&AppController::profilesChanged,body,refresh);
    connect(controller_,&AppController::stateChanged,body,refresh);
    connect(UiTheme::notifier(),&UiTheme::AppearanceNotifier::changed,body,refresh);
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
    editor->setWindowTitle("粘贴 WireGuard 配置");
    auto* layout=new QVBoxLayout(editor);
    layout->addWidget(textLabel("粘贴 [Interface] 与 [Peer] 配置。保存前可先查看地址和分流范围。",true));
    auto* text=new QPlainTextEdit(editor);
    text->setPlaceholderText("[Interface]\n…");
    layout->addWidget(text);
    auto* buttons=new QDialogButtonBox(QDialogButtonBox::Ok|QDialogButtonBox::Cancel,editor);
    buttons->button(QDialogButtonBox::Ok)->setText("预览");
    layout->addWidget(buttons);
    connect(buttons,&QDialogButtonBox::rejected,editor,&QDialog::reject);
    connect(buttons,&QDialogButtonBox::accepted,editor,[this,editor,text,id,expected] {
        auto pasted=text->toPlainText().toUtf8();
        if (pasted.isEmpty()) return;
        reviewWireGuardImport({},std::move(pasted),editor,id,expected);
    });
    editor->resize(480,280);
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
    dialog->setWindowTitle("WireGuard 导入预览");
    if (sourceEditor) connect(sourceEditor,&QDialog::rejected,dialog,[dialog] { dialog->reject(); });
    auto* layout=new QVBoxLayout(dialog); WindowParts::dialogInsets(layout);
    auto* identity=groupedFields(layout);
    const auto* target=tunnelProfile(*controller_,id);
    if (!id.isEmpty()&&!target) { dialog->deleteLater(); pasted.fill('\0'); return; }
    auto* name=new QLineEdit(target?target->name:path.isEmpty()?QString("WireGuard 隧道"):QFileInfo(path).completeBaseName(),dialog);
    name->setAccessibleName("配置名称");
    name->setMaxLength(120);
    name->setReadOnly(target!=nullptr);
    identity->addRow("配置名称",name);
    auto* preview=textLabel("正在识别配置…",true);
    preview->setObjectName("wireGuardImportStatus");
    layout->addWidget(preview);
    auto* fields=groupedFields(layout);
    auto* addresses=valueRow(fields,"接口地址");
    auto* routes=valueRow(fields,"分流网段");
    auto* peers=valueRow(fields,"Peer 与 DNS");
    fields->parentWidget()->hide();
    auto* buttons=new QDialogButtonBox(QDialogButtonBox::Save|QDialogButtonBox::Cancel,dialog);
    auto* save=buttons->button(QDialogButtonBox::Save);
    save->setText(id.isEmpty()?"保存配置":"保存候选");
    save->setProperty("primary",true);
    save->setEnabled(false);
    layout->addWidget(buttons);
    connect(buttons,&QDialogButtonBox::rejected,dialog,&QDialog::reject);
    connect(dialog,&QDialog::rejected,controller_,&AppController::cancelWireGuardPreview);
    DialogDraftGuard::protect(dialog,[] { return false; },[dialog] { return dialog->property("saving").toBool(); });
    dialog->resize(500,315);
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
                preview->setText("该文件是代理配置。请选择 WireGuard CONF。");
                return;
            }
            guard->accept();
            navigate(Route{ViewIds::ProxyProfiles,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Proxy});
            if (proxyProfilesPage_) proxyProfilesPage_->importFile(path);
            return;
        }
        presentTask(guard);
        if (!result.ok) { preview->setText(result.error); return; }
        preview->setText(result.data.value("full_v4").toBool()||result.data.value("full_v6").toBool()
            ? "已识别 WireGuard · 包含默认路由，可保存供查看。" : "已识别 WireGuard · 保存后可单独连接");
        const auto connectionWarning=result.data.value("connection_warning").toString();
        if(!connectionWarning.isEmpty())preview->setText(connectionWarning);
        addresses->setText(scope(result.data,"addresses"));
        routes->setText(scope(result.data,"routes"));
        peers->setText(QString("%1 个 Peer · %2 个 DNS").arg(result.data.value("peer_count").toInt()).arg(result.data.value("dns_count").toInt()));
        fields->parentWidget()->show();
        const auto token=result.data.value("preview_token").toString();
        save->setEnabled(!token.isEmpty());
        connect(controller_,&AppController::operationFinished,guard,[this,guard,source,preview,known,id,importArea,receipt](bool ok,const QString& message,OperationId operation) {
            if (!guard||operation!=OperationId::ProfileImport||!guard->property("saving").toBool()) return;
            guard->setProperty("saving",false);
            if (!ok) { preview->setText(message+"。请返回并重新预览。"); receipt(importArea,message,QStringLiteral("error")); return; }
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
            preview->setText("正在保存…");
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
    auto* status=textLabel("未连接");
    status->setObjectName("wireGuardProfileStatus");
    auto* toggle = WindowParts::button("连接隧道", WindowParts::ButtonTier::Primary);
    toggle->setObjectName("wireGuardProfileConnect");
    auto* stateRow=new QHBoxLayout;
    stateRow->addWidget(status,1);
    auto* service = WindowParts::button("权限服务…", WindowParts::ButtonTier::Quiet);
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
    auto* addresses=valueRow(networkForm,"接口地址","wireGuardAddresses");
    auto* routes=valueRow(networkForm,"分流网段","wireGuardRoutes");
    auto* dns=valueRow(networkForm,"接口 DNS","wireGuardDns");
    auto* observedRoutes=valueRow(networkForm,"系统路由回读","wireGuardObservedRoutes");
    auto* targetForm=groupedFields(networkLayout);
    auto* target=new QLineEdit;
    target->setObjectName("wireGuardTarget");
    target->setAccessibleName("目标 IP");
    target->setPlaceholderText("IPv4 或 IPv6 地址");
    target->setMaxLength(64);
    targetForm->addRow("检查网段归属",target);
    auto* targetResult=textLabel("输入目标 IP，检查它是否落在分流网段内。",true);
    targetResult->setObjectName("wireGuardTargetResult");
    targetForm->addRow(targetResult);
    networkLayout->addStretch();
    tabs->addTab(tabViewport(network),"网络");

    auto* peersPage=new QWidget;
    auto* peerLayout=new QVBoxLayout(peersPage);
    peerLayout->setContentsMargins(0,8,0,0);
    auto* peerNote=textLabel({},true);
    peerNote->setObjectName("wireGuardPeerNote");
    peerLayout->addWidget(peerNote);
    auto* peerTable=new QTableWidget(0,4); peerTable->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    peerTable->setObjectName("wireGuardPeerTable");
    peerTable->setHorizontalHeaderLabels({"Peer","最近握手","接收","发送"});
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
    tabs->addTab(peersPage,"Peer");

    auto* versions=new QWidget;
    auto* versionsLayout=new QVBoxLayout(versions);
    versionsLayout->setContentsMargins(0,8,0,0);
    auto* versionForm=groupedFields(versionsLayout);
    auto* versionStatus=valueRow(versionForm,"版本状态","wireGuardVersionStatus");
    auto* differences=valueRow(versionForm,"变化","wireGuardDifferences");
    auto* versionConnect = WindowParts::button("应用候选并连接", WindowParts::ButtonTier::Primary);
    versionConnect->setObjectName("wireGuardConnectCandidate");
    auto* candidateActions=new QHBoxLayout;
    candidateActions->addWidget(versionConnect);
    candidateActions->addStretch();
    versionForm->addRow(candidateActions);
    auto* previousForm=groupedFields(versionsLayout);
    auto* previous = WindowParts::button("连接此版本");
    previous->setObjectName("wireGuardPreviousVersion");
    auto* previousActions=new QHBoxLayout;
    previousActions->addStretch();
    previousActions->addWidget(previous);
    previousForm->addRow("上次生效版本",previousActions);
    auto* file = WindowParts::button("选择 CONF…");
    file->setObjectName("wireGuardReplaceFile");
    auto* paste = WindowParts::button("粘贴配置…");
    paste->setObjectName("wireGuardReplacePaste");
    auto* versionActions=new QHBoxLayout;
    versionActions->addWidget(file);
    versionActions->addWidget(paste);
    versionActions->addStretch();
    versionsLayout->addLayout(versionActions);
    versionsLayout->addStretch();
    tabs->addTab(tabViewport(versions),"版本");

    const auto checkTarget=[this,id,target,targetResult] {
        const auto* entry=tunnelProfile(*controller_,id);
        if (!entry || target->text().trimmed().isEmpty()) {
            targetResult->setText("输入目标 IP，检查它是否落在分流网段内。");
            return;
        }
        const QHostAddress ip(target->text().trimmed());
        if (ip.isNull()||!ip.scopeId().isEmpty()) { targetResult->setText("请输入有效的 IPv4 或 IPv6 地址。"); return; }
    auto link=controller_->tunnelLink();
    const bool current=link && link->profileId==id && link->session==LinkSession::Running;
    const auto list=current?controller_->tunnelMetrics().routes:rows(entry->summary,"routes");
        const auto found=std::find_if(list.cbegin(),list.cend(),[&](const auto& prefix) {
            const auto subnet=QHostAddress::parseSubnet(prefix);
            return !subnet.first.isNull()&&ip.isInSubnet(subnet);
        });
        const QString source=current?"当前回读网段":"配置网段";
        targetResult->setText(found==list.cend()?source+"未覆盖此地址":source+"包含 "+*found);
    };
    connect(target,&QLineEdit::textChanged,dialog,checkTarget);
    const auto redraw=[this,id,dialog,status,notice,tabs,toggle,versionConnect,previous,previousForm,file,paste,
                       addresses,routes,dns,observedRoutes,peerNote,peerTable,peerAlignment,versionStatus,differences,checkTarget] {
        const auto* current=tunnelProfile(*controller_,id);
        if (!current) { dialog->close(); return; }
    const auto observed=controller_->tunnelDetail();
    const bool own=observed.active&&observed.profileId==id;
    const bool pending=observed.cleanupPending;
    const auto phase=observed.phase;
        const bool pendingVersion=!current->active.isEmpty()&&current->candidate!=current->active;
        const bool full=current->summary.value("full_v4").toBool()||current->summary.value("full_v6").toBool();
    const bool elsewhere=observed.active&&!own;
    const auto block=observed.blockedReason;
    const auto& peers=observed.peers;
        const bool handshaken=std::any_of(peers.begin(),peers.end(),[](const auto& peer) {
        return !peer.lastHandshake.isEmpty();
        });
        const auto& state=controller_->state();
        const QString connection=phase=="connecting"?"正在连接隧道…":phase=="disconnecting"?"正在清理路由…":
            own?(handshaken?"路由已生效 · Peer 已握手":"路由已生效 · 等待握手"):pending?"隧道待清理":"未连接";
        status->setText(pendingVersion&&phase.isEmpty()?connection+" · 候选待启用":connection);
        const auto error=observed.error;
        const QString reason=!error.isEmpty()?error:elsewhere?"请先断开正在使用的 WireGuard 配置":
            !own&&!block.isEmpty()?block:full?"此候选包含默认路由。当前仅支持 WireGuard 分流。":
            own&&pendingVersion?"当前运行旧版本，接口地址与分流网段显示候选值。":QString();
        notice->setText(reason);
        notice->setVisible(!reason.isEmpty());
        toggle->setText(own?"断开隧道":pending?"重试清理":pendingVersion?"应用候选并连接":"连接隧道");
        const bool writable=!state.busy&&!state.exiting&&!state.readOnly;
        const bool canConnect=writable&&!elsewhere&&block.isEmpty()&&phase.isEmpty();
        toggle->setEnabled(!state.busy&&!state.exiting&&phase.isEmpty()&&(own||pending||(canConnect&&!full)));
        const bool candidateOnPage=tabs->currentIndex()==2&&pendingVersion&&!own&&!pending;
        toggle->setVisible(!candidateOnPage);
        versionConnect->setVisible(candidateOnPage);
        versionConnect->setEnabled(canConnect&&!full);
        file->setEnabled(writable);
        paste->setEnabled(writable);
        toggle->setProperty("version",current->candidate);
        versionConnect->setProperty("version",current->candidate);
        const auto baseline=pendingVersion?current->active:current->lastGood;
        previous->setProperty("version",baseline);
        previousForm->parentWidget()->setVisible(!baseline.isEmpty());
        previous->setEnabled(canConnect&&!own&&!pending);

        addresses->setText(scope(current->summary,"addresses"));
        routes->setText(scope(current->summary,"routes"));
        const int dnsCount=current->summary.value("dns_count").toInt();
        dns->setText(dnsCount?QString("配置了 %1 个 DNS%2").arg(dnsCount).arg(
        own&&observed.dnsConfigured?QStringLiteral(" · 接口已回读"):QString()):QStringLiteral("未配置"));
    observedRoutes->setText(own?scopeText(observed.routes)+QString(" · MTU %1").arg(observed.mtu):QStringLiteral("未观察到活动路由"));
        checkTarget();

    const auto sample=QDateTime::fromString(controller_->tunnelMetrics().sampledAt,Qt::ISODate).toLocalTime();
        peerNote->setText(own&&sample.isValid()?QString("最近采样 %1 · 会话累计量").arg(sample.toString("HH:mm:ss")):
            QString("连接后显示握手时间和会话累计量"));
        const int count=own?int(peers.size()):current->summary.value("peer_count").toInt();
        peerTable->setRowCount(count);
        peerTable->setVisible(count>0);
        peerTable->setMaximumHeight(peerTable->horizontalHeader()->sizeHint().height()+
            qMin(count,6)*peerTable->verticalHeader()->defaultSectionSize()+2);
        for (int index=0;index<count;++index) {
        const auto& peer=own?peers.at(index):TunnelPeerMetrics{};
        const QStringList cells{QStringLiteral("Peer %1").arg(peer.peerId>0?peer.peerId:index+1),
            own?handshakeTime(peer.lastHandshake):QStringLiteral("未连接"),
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
        versionStatus->setText(pendingVersion?"候选待启用":current->active.isEmpty()?"已保存 · 从未连接":"当前为上次生效版本");
        if (tabs->currentIndex()!=2) return;
        const QString comparisonKey=current->candidate+":"+baseline;
        if (differences->property("comparison").toString()==comparisonKey) return;
        differences->setProperty("comparison",comparisonKey);
        differences->setText(baseline.isEmpty()?"首次保存暂无对照版本":"正在读取版本…");
        if (baseline.isEmpty()) return;
        controller_->compareWireGuardVersions(id,[guard=QPointer<FieldValue>(differences),comparisonKey](Result result) {
            if (!guard||guard->property("comparison").toString()!=comparisonKey) return;
            if (!result.ok) { guard->setText(result.error); return; }
            QStringList changes;
            const auto before=result.data.value("before").toObject(),after=result.data.value("after").toObject();
            for (const auto& field:QList<QPair<const char*,QString>>{{"addresses","接口地址"},{"routes","分流网段"}}) {
                if (before.value(field.first)!=after.value(field.first))
                    changes<<QString("%1：%2 → %3").arg(field.second,scope(before,field.first),scope(after,field.first));
            }
            if (result.data.value("dns_changed").toBool()) changes<<"接口 DNS 已变更";
            if (result.data.value("keys_changed").toBool()) changes<<"密钥已变更";
            if (result.data.value("endpoints_changed").toBool()) changes<<"Peer 或 Endpoint 已变更";
            if (result.data.value("interface_options_changed").toBool()) changes<<"MTU 或监听端口已变更";
            guard->setText(changes.isEmpty()?"脱敏字段无变化":changes.join('\n'));
        });
    };
    connect(controller_,&AppController::wireGuardChanged,dialog,redraw);
    connect(controller_,&AppController::profilesChanged,dialog,redraw);
    connect(controller_,&AppController::stateChanged,dialog,redraw);
    connect(tabs,&QTabWidget::currentChanged,dialog,redraw);
    connect(file,&QPushButton::clicked,dialog,[this,id] {
        const auto* current=tunnelProfile(*controller_,id);
        if (!current) return;
        const auto expected=current->candidate;
        const auto path=QFileDialog::getOpenFileName(this,"替换 WireGuard 配置",{},"配置文件 (*.conf *.yaml *.yml);;所有文件 (*)");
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
    redraw();
    workspace->mount(dialog);
}

void MainWindow::openWireGuardService() {
    navigate(Route{ViewIds::Settings});
    if(route_.view!=ViewIds::Settings)return;
    auto* section=findChild<QWidget*>("settingsNetworkServiceSection");
    if(auto* scroll=findChild<QScrollArea*>("settingsDirectoryScroll");scroll&&section)scroll->ensureWidgetVisible(section);
}
}
