#include "MainWindow.h"
#include "domain/TunnelMetrics.h"
#include "ElidedLabel.h"
#include "ImportDialog.h"
#include "OverviewProjection.h"
#include "OverviewTrafficPanel.h"
#include "StatusShape.h"
#include "ViewIds.h"
#include "WindowUiFactories.h"
#include "UiIcons.h"
#include "UiTheme.h"
#include "app/AppController.h"
#include <QDateTime>
#include <QEvent>
#include <QBoxLayout>
#include <QFrame>
#include <QGridLayout>
#include <QHeaderView>
#include <QJsonArray>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QPainter>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QTableWidget>
#include <QToolButton>
#include <QVariantAnimation>
#include <QVBoxLayout>
#include <QTimer>
#include <algorithm>
#include <functional>

namespace mlash {
namespace {
using Glyph=UiIcons::Glyph;
enum class Tone { Idle, Ready, Busy, Error };

// 总览状态卡断点（P4.2）：内容宽度低于该值时两张卡改为上下堆叠，让 840×560 与
// 120% 字号下的状态/行动仍有完整宽度；这是布局断点，不随主题或 DPI 变化。
inline constexpr int kOverviewCardsStackBelow = 760;

// 尺寸变化转发器：QBoxLayout 不监听父窗口尺寸，用它把视口 resize 转成重排动作。
class ResizeRelay final : public QObject {
public:
    std::function<void()> onResize;
protected:
    bool eventFilter(QObject* watched,QEvent* event) override {
        if (event->type()==QEvent::Resize&&onResize) onResize();
        return QObject::eventFilter(watched,event);
    }
};

struct Activity {
    QString text;
    Tone tone;
};

Activity proxyActivity(const AppState& state) {
    if (state.core==CoreState::Starting || (state.core==CoreState::Running&&!state.ready))
        return {"正在启动",Tone::Busy};
    if (state.core==CoreState::Stopping) return {"正在停止",Tone::Busy};
    if (state.core==CoreState::Failed) return {"启动或运行失败",Tone::Error};
    return state.ready?Activity{"运行中",Tone::Ready}:Activity{"未启动",Tone::Idle};
}

Activity tunnelActivity(const TunnelDetail& detail) {
    if (detail.phase=="connecting") return {"正在连接",Tone::Busy};
    if (detail.phase=="disconnecting") return {"正在清理",Tone::Busy};
    if (detail.cleanupPending) return {"待清理",Tone::Error};
    if (detail.active) return {"已连接",Tone::Ready};
    if (!detail.error.isEmpty()) return {"连接失败",Tone::Error};
    return {"未连接",Tone::Idle};
}

class WorkspaceChoice final : public QToolButton {
public:
    WorkspaceChoice(const QString& name,Glyph glyph,QWidget* parent)
        : QToolButton(parent), name_(name), glyph_(glyph) {
        setText(name);
        setCheckable(true);
        setFocusPolicy(Qt::StrongFocus);
        setCursor(Qt::PointingHandCursor);
        setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Fixed);
        setFixedHeight(UiTheme::SidebarItemHeight);
        // 分段与四链接同档图标（16）；即使自绘 paint 也保留 iconSize 供门禁/断言读取。
        setIconSize(QSize(design::ShadowrocketStyle::icons.nav,design::ShadowrocketStyle::icons.nav));
    }

    void setPresentation(bool collapsed,const Activity& activity) {
        collapsed_=collapsed;
        tone_=activity.tone;
        const auto description=name_+" · "+activity.text;
        if (accessibleName()!=description) {
            setAccessibleName(description);
            setToolTip(description);
            setProperty("observedStatus",activity.text);
        }
        update();
    }
    void setPeer(WorkspaceChoice* peer,bool left) { peer_=peer; left_=left; }

protected:
    void keyPressEvent(QKeyEvent* event) override {
        const int towardPeer=collapsed_?(left_?Qt::Key_Down:Qt::Key_Up):(left_?Qt::Key_Right:Qt::Key_Left);
        if (peer_&&event->key()==towardPeer) {
            peer_->setFocus(Qt::TabFocusReason);
            peer_->click();
            event->accept();
            return;
        }
        QToolButton::keyPressEvent(event);
    }
    void paintEvent(QPaintEvent*) override {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        const auto inset=QRectF(rect()).adjusted(.5,.5,-.5,-.5);
        if (hasFocus()&&property("keyboardFocus").toBool()) {
            painter.setBrush(Qt::NoBrush);
            painter.setPen(QColor(UiTheme::Focus));
            painter.drawRoundedRect(inset,8,8);
        }
        auto font=UiTheme::rowCaptionFont(UiTheme::bodyFont());
        font.setWeight(isChecked()?QFont::DemiBold:QFont::Normal);
        painter.setFont(font);
        const QColor ink(isChecked()?UiTheme::Brand:UiTheme::Ink);
        const int labelWidth=QFontMetrics(font).horizontalAdvance(name_);
        const bool drawLabel=!collapsed_;
        const bool drawIcon=collapsed_||labelWidth+30<=width();
        const int iconSize=design::ShadowrocketStyle::icons.nav;
        const int iconLeft=drawLabel?(width()-(iconSize+3+labelWidth+10))/2:(width()-iconSize)/2;
        if (drawIcon)
            UiIcons::icon(glyph_,ink.name()).paint(&painter,QRect(iconLeft,(height()-iconSize)/2,iconSize,iconSize));
        if (drawLabel) {
            painter.setPen(ink);
            const int labelLeft=drawIcon?iconLeft+iconSize+3:(width()-labelWidth-8)/2;
            painter.drawText(QRect(labelLeft,0,labelWidth+1,height()),Qt::AlignVCenter,name_);
        }
        const QPointF dot(width()-(drawLabel?6:7),drawLabel?height()/2.0:8);
        if (tone_==Tone::Error) {
            painter.setPen(Qt::NoPen);
            painter.setBrush(QColor(UiTheme::Error));
            const qreal r=4;
            painter.drawPolygon(QPolygonF{dot+QPointF(0,-r),dot+QPointF(r,0),dot+QPointF(0,r),dot+QPointF(-r,0)});
        } else {
            const QColor color(tone_==Tone::Ready?UiTheme::Success:tone_==Tone::Busy?UiTheme::Warning:UiTheme::Secondary);
            painter.setPen(QPen(color,1.2));
            painter.setBrush(tone_==Tone::Ready?QBrush(color):QBrush(Qt::NoBrush));
            painter.drawEllipse(dot,3,3);
            if (tone_==Tone::Busy) painter.drawLine(dot+QPointF(-1.3,0),dot+QPointF(1.3,0));
        }
    }
private:
    QString name_;
    Glyph glyph_;
    Tone tone_ = Tone::Idle;
    bool collapsed_ = false;
    WorkspaceChoice* peer_ = nullptr;
    bool left_ = true;
};

class WorkspaceSelector final : public QWidget {
public:
    explicit WorkspaceSelector(QWidget* parent) : QWidget(parent) {
        motion_.setDuration(145);
        motion_.setEasingCurve(QEasingCurve::OutCubic);
        connect(&motion_,&QVariantAnimation::valueChanged,this,[this](const QVariant& value) {
            position_=value.toReal();
            update();
        });
    }

    void select(int index,bool collapsed,bool active) {
        if (index!=selected_ || collapsed!=collapsed_ || active!=active_) {
            motion_.stop();
            const bool slide=isVisible()&&active&&active_&&!collapsed&&!collapsed_;
            selected_=index;
            collapsed_=collapsed;
            active_=active;
            if (slide) {
                motion_.setStartValue(position_);
                motion_.setEndValue(qreal(selected_));
                motion_.start();
            } else position_=selected_;
        }
        update();
    }

protected:
    void paintEvent(QPaintEvent*) override {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(Qt::NoPen);
        const QRectF track(rect());
        painter.setBrush(QColor(UiTheme::Control));
        painter.drawRoundedRect(track,8,8);
        if (!active_) return;
        QRectF selection=track.adjusted(3,3,-3,-3);
        if (collapsed_) {
            selection.setHeight(selection.height()/2);
            selection.translate(0,selection.height()*position_);
        } else {
            selection.setWidth(selection.width()/2);
            selection.translate(selection.width()*position_,0);
        }
        // 选中段与其他选中态同一语义：Selection 填充 + Brand 字，不再用白 pill + 描边。
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(UiTheme::Selection));
        painter.drawRoundedRect(selection.adjusted(.5,.5,-.5,-.5),4,4);
    }
private:
    QVariantAnimation motion_;
    qreal position_=0;
    int selected_=0;
    bool collapsed_=false;
    bool active_=false;
};

int workspaceIndex(WorkspaceArea area) { return area==WorkspaceArea::Tunnel?1:0; }

QString areaCaption(WorkspaceArea area) { return area==WorkspaceArea::Tunnel?QStringLiteral("隧道"):QStringLiteral("代理"); }

// 工作区页面槽位（§10.1 固定位置）：运行(0) / 成员(1) / 配置(2) / 连接(3) / 测试(4) / 日志(5)。
// 隧道工作区没有连接与测试，但日志仍占末位槽 5；切回代理时六项顺序不重排。
// 2026-11-30：代理工作区不再有「节点与组」入口——节点列表/搜索/筛选/测速/选择已回到运行页，
// 因此成员槽 1 只服务隧道工作区的 Peer 页；代理侧栏渲染为五项（运行/代理配置/连接/网站测试/日志）。
QString workspacePageLabel(WorkspaceArea area,int slot) {
    const bool tunnel=area==WorkspaceArea::Tunnel;
    switch (slot) {
    case 0: return QStringLiteral("运行");
    case 1: return QStringLiteral("Peer");
    case 2: return tunnel?QStringLiteral("隧道配置"):QStringLiteral("代理配置");
    case 3: return QStringLiteral("连接");
    case 4: return QStringLiteral("网站测试");
    default: return QStringLiteral("日志");
    }
}

Glyph workspacePageGlyph(WorkspaceArea area,int slot) {
    switch (slot) {
    case 0: return Glyph::Rocket;
    case 1: return area==WorkspaceArea::Tunnel?Glyph::Link:Glyph::Layers;
    case 2: return Glyph::Sliders;
    case 3: return Glyph::Route;
    case 4: return Glyph::Globe;
    default: return Glyph::List;
    }
}

bool workspacePageVisible(WorkspaceArea area,int slot) {
    // 成员槽 1（Peer）只属于隧道工作区：代理的节点信息就在运行页内，不再单列为入口。
    if (slot==1) return area==WorkspaceArea::Tunnel;
    // 隧道工作区没有「连接 / 网站测试」两种能力：直接不渲染，而不是渲染成禁用项。
    return area==WorkspaceArea::Proxy || (slot!=3 && slot!=4);
}

Route workspacePageRoute(WorkspaceArea area,int slot) {
    switch (slot) {
    case 0: return workspaceRoute(area,WorkspacePage::Run);
    case 1: return workspaceRoute(area,WorkspacePage::Members);
    case 2: return area==WorkspaceArea::Tunnel
        ? Route{ViewIds::TunnelProfiles,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Tunnel}
        : Route{ViewIds::ProxyProfiles,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Proxy};
    case 3: return Route{ViewIds::ProxyConnections,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Proxy};
    case 4: return Route{ViewIds::ProxyTests,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Proxy};
    default: return workspaceRoute(area,WorkspacePage::Logs);
    }
}
}

QWidget* MainWindow::workspaceNavigation() {
    auto* box=new QWidget;
    box->setObjectName("workspaceNavigation");
    auto* layout=new QVBoxLayout(box);
    layout->setContentsMargins(0,0,0,0);
    layout->setSpacing(UiTheme::Spacing1);
    auto* separator=new QFrame;
    separator->setObjectName("sidebarDivider");
    separator->setFixedHeight(UiTheme::SpacingLineTight);
    layout->addWidget(separator);
    layout->addSpacing(UiTheme::Spacing1);
    // 组标题写当前工作区名（代理工作区 / 隧道工作区）：页面项的区名靠它，折叠态改为 tooltip。
    workspaceGroupTitle_=new QLabel(box);
    workspaceGroupTitle_->setObjectName("workspaceGroupTitle");
    workspaceGroupTitle_->setProperty("secondary",true);
    workspaceGroupTitle_->setProperty("groupTitle",true);
    workspaceGroupTitle_->setFixedHeight(UiTheme::RowSection);
    layout->addWidget(workspaceGroupTitle_);
    workspaceSelector_=new WorkspaceSelector(box);
    workspaceSelector_->setObjectName("workspaceSelector");
    workspaceSelector_->setAccessibleName("切换工作区");
    workspaceSegments_=new QBoxLayout(QBoxLayout::LeftToRight,workspaceSelector_);
    // 光学补偿：分段控件内轨与按钮之间各留 3px，使选中块不贴圆角边框；
    // 3 不在 4 网格，改成 4 会让内轨明显内缩，因此作为已改为具名 token（见 UiTheme::OpticalInset）。
    workspaceSegments_->setContentsMargins(UiTheme::OpticalInset,UiTheme::OpticalInset,UiTheme::OpticalInset,UiTheme::OpticalInset);
    workspaceSegments_->setSpacing(0);
    const std::array areas{WorkspaceArea::Proxy,WorkspaceArea::Tunnel};
    for (const auto area:areas) {
        const int index=workspaceIndex(area);
        auto* button=new WorkspaceChoice(index?"隧道":"代理",index?Glyph::Link:Glyph::Globe,workspaceSelector_);
        workspaceChoices_[index]=button;
        button->setObjectName(index?"tunnelWorkspaceChoice":"proxyWorkspaceChoice");
        workspaceSegments_->addWidget(button,1);
        // §10.1：切区恢复该区上次页面（显式取代 ADR 0062 §3 的「总回运行」）。
        // 书签里保存的是该区最近一次实际路由（syncSectionNavigation 写入），
        // 从未进入过的区保持默认「运行」。
        connect(button,&QToolButton::clicked,this,[this,area] {
            const int index=workspaceIndex(area);
            const Route stored=workspace_.routes[index];
            navigate(stored.area==area?stored:workspaceRoute(area,WorkspacePage::Run));
        });
    }
    static_cast<WorkspaceChoice*>(workspaceChoices_[0])->setPeer(static_cast<WorkspaceChoice*>(workspaceChoices_[1]),true);
    static_cast<WorkspaceChoice*>(workspaceChoices_[1])->setPeer(static_cast<WorkspaceChoice*>(workspaceChoices_[0]),false);
    layout->addWidget(workspaceSelector_);
    // 页面项按区渲染：代理五项、隧道四项，槽位固定；点击直达对应视图。
    // 数据类页面（连接 / 测试 / 日志）自此各有独立视图，侧栏不再有旧的四链接数组。
    const std::array names{"workspaceRun","workspaceMembers","workspaceProfiles",
                           "workspaceConnections","workspaceTests","workspaceLogs"};
    for (int slot=0;slot<int(workspacePages_.size());++slot) {
        auto* button=new QToolButton(box);
        workspacePages_[slot]=button;
        // 初次构造即可有名字：updateWorkspaceNavigation 会按当前区/槽位覆盖成正式标签。
        button->setAccessibleName(workspacePageLabel(WorkspaceArea::Proxy,slot));
        button->setObjectName(QString::fromLatin1(names[slot]));
        button->setProperty("workspaceLink",true);
        button->setProperty("workspacePage",slot);
        button->setCheckable(true);
        button->setIconSize(QSize(design::ShadowrocketStyle::icons.nav,design::ShadowrocketStyle::icons.nav));
        button->setFocusPolicy(Qt::StrongFocus);
        button->setCursor(Qt::PointingHandCursor);
        button->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Fixed);
        button->setFixedHeight(UiTheme::RowStandard);
        layout->addWidget(button);
        connect(button,&QToolButton::clicked,this,[this,slot] {
            navigate(workspacePageRoute(workspace_.area,slot));
        });
    }
    return box;
}

void MainWindow::resizeWorkspaceNavigation() {
    if (!workspaceSelector_) return;
    workspaceSegments_->setDirection(sidebarCollapsed_?QBoxLayout::TopToBottom:QBoxLayout::LeftToRight);
    workspaceSelector_->setFixedHeight((sidebarCollapsed_?2:1)*UiTheme::SidebarItemHeight+UiTheme::WorkspaceSelectorGap);
    for (auto* button:workspacePages_) button->setToolButtonStyle(sidebarCollapsed_?Qt::ToolButtonIconOnly:Qt::ToolButtonTextBesideIcon);
    updateWorkspaceNavigation();
}

void MainWindow::updateWorkspaceNavigation() {
    if (!workspaceSelector_||!workspaceGroupTitle_) return;
    // 选中态由 activeNavigation() 唯一派生：只有工作区路由才点亮分段与页面项。
    const auto highlight=activeNavigation(route_);
    const bool workspaceActive=highlight.area>=0;
    const int areaIndex=workspaceActive?workspaceIndex(WorkspaceArea(highlight.area)):workspaceIndex(workspace_.area);
    static_cast<WorkspaceSelector*>(workspaceSelector_)->select(areaIndex,sidebarCollapsed_,workspaceActive);
    const auto proxy=proxyActivity(controller_->state());
    const auto tunnel=tunnelActivity(controller_->tunnelDetail());
    for (int i=0;i<int(workspaceChoices_.size());++i) {
        workspaceChoices_[i]->setChecked(workspaceActive&&areaIndex==i);
        static_cast<WorkspaceChoice*>(workspaceChoices_[i])->setPresentation(sidebarCollapsed_,i?tunnel:proxy);
    }
    // 组标题随区名变化；折叠态不显示文字（保留行高），但 tooltip 与可访问名仍带区名。
    const auto area=areaIndex==1?WorkspaceArea::Tunnel:WorkspaceArea::Proxy;
    const auto caption=areaCaption(area)+QStringLiteral("工作区");
    workspaceGroupTitle_->setText(sidebarCollapsed_?QString():caption);
    workspaceGroupTitle_->setToolTip(caption);
    workspaceGroupTitle_->setAccessibleName(caption);
    // 页面项：可见性、文案、图标、选中与 tooltip 全部由「当前区域 + 固定槽位」派生。
    // 2026-11-30：代理运行页是代理工作区唯一的节点屏幕；旧 Home@Nodes 兼容路由仍可能带
    // Nodes 锚点，但侧栏只有「运行」一项可点亮（成员槽只属于隧道，代理不渲染）。
    const int activeSlot=workspaceActive&&route_.view==ViewIds::Home?0:highlight.page;
    for (int slot=0;slot<int(workspacePages_.size());++slot) {
        auto* button=workspacePages_[slot];
        button->setVisible(workspacePageVisible(area,slot));
        const auto label=workspacePageLabel(area,slot);
        const bool active=workspaceActive&&activeSlot==slot;
        if (button->text()!=label) button->setText(label);
        button->setAccessibleName(label);
        // 折叠态看不到组标题，tooltip 必须带区名才能区分同名的「运行 / 配置 / 日志」。
        const auto tooltip=sidebarCollapsed_?areaCaption(area)+QStringLiteral("工作区 · ")+label:label;
        if (button->toolTip()!=tooltip) button->setToolTip(tooltip);
        if (button->isChecked()!=active) button->setChecked(active);
        button->setIcon(UiIcons::icon(workspacePageGlyph(area,slot),active?UiTheme::Brand:UiTheme::Secondary));
    }
}

void MainWindow::updateWorkspacePage() {
    // 2026-11-30：代理节点信息回到运行页，节点区固定留在首页（由 homePage 构造时挂载）；
    // Peer 表仍按路由在「隧道运行页」与「Peer 页」之间共用同一份控件（不复制实现）。
    if (nodeSection_ && homeNodeHost_ && nodeSection_->parentWidget()!=homeNodeHost_)
        homeNodeHost_->layout()->addWidget(nodeSection_);
    auto* tunnelBody=tunnelScroll_?tunnelScroll_->widget():nullptr;
    // 表可能在 Peer 页上，必须以窗口为根查找，否则迁移一次后就再也找不到。
    auto* peers=findChild<QTableWidget*>("workspaceTunnelPeers");
    auto* peersPage=findChild<QWidget*>("tunnelPeersPage");
    if (peers && peersPage && peersPage->layout()) {
        // Tunnel@Nodes 是旧键兼容形态：仍让同一份 Peer 表在隧道页内展开列。
        const bool onPeersPage=route_.view==ViewIds::TunnelPeers
            ||(route_.view==ViewIds::Tunnel && route_.anchor==HomeAnchor::Nodes);
        if (onPeersPage && peers->parentWidget()!=peersPage) peersPage->layout()->addWidget(peers);
        else if (!onPeersPage && tunnelBody && peers->parentWidget()!=tunnelBody) {
            auto* bodyLayout=qobject_cast<QBoxLayout*>(tunnelBody->layout());
            auto* empty=tunnelBody->findChild<QLabel*>("workspaceTunnelEmpty");
            const int before=(bodyLayout&&empty)?bodyLayout->indexOf(empty):-1;
            if (bodyLayout && before>=0) bodyLayout->insertWidget(before,peers);
            else if (bodyLayout) bodyLayout->addWidget(peers);
        }
        peers->setColumnHidden(2,!onPeersPage);
        peers->setColumnHidden(3,!onPeersPage);
        peers->horizontalHeader()->setVisible(onPeersPage);
        peers->setFixedHeight((onPeersPage?peers->horizontalHeader()->sizeHint().height():0)+
            qMin(peers->rowCount(),7)*peers->verticalHeader()->defaultSectionSize()+2);
        for (int row=0;row<peers->rowCount();++row)
            if (auto* handshake=peers->item(row,1))
                handshake->setTextAlignment((onPeersPage?Qt::AlignLeft:Qt::AlignRight)|Qt::AlignVCenter);
        // Peer 页空态 + 下一步（P4.3）：表为空时不能只剩一个标题。空态与表互斥，
        // 下一步按真实状态给出：导入配置 / 打开隧道配置 / 查看运行页。
        const auto syncPeerEmpty=[this,peers,peersPage] {
            auto* peerEmpty=peersPage->findChild<QWidget*>("tunnelPeerEmptyState");
            if (!peerEmpty) return;
            const bool empty=route_.view==ViewIds::TunnelPeers&&peers->rowCount()==0;
            peerEmpty->setVisible(empty);
            if (!empty) return;
            const auto& catalog=controller_->wireGuardProfiles();
            const auto detail=controller_->tunnelDetail();
            const auto text=catalog.isEmpty()?QStringLiteral("导入隧道配置后即可查看 Peer。"):
                detail.active?QStringLiteral("隧道已连接，正在等待 Peer 握手。"):
                QStringLiteral("连接隧道或打开对应配置查看 Peer。");
            auto* copy=peerEmpty->findChild<QLabel*>("tunnelPeerEmptyText");
            copy->setText(text); copy->setToolTip(text);
            auto* next=peerEmpty->findChild<QPushButton*>("tunnelPeerEmptyAction");
            next->setText(catalog.isEmpty()?QStringLiteral("导入配置"):
                detail.active?QStringLiteral("查看运行页"):QStringLiteral("打开隧道配置"));
            next->setAccessibleName(next->text());
            next->setToolTip(text);
        };
        if (!peersPage->findChild<QWidget*>("tunnelPeerEmptyState")) {
            auto* peerEmpty=new QWidget(peersPage);
            peerEmpty->setObjectName("tunnelPeerEmptyState");
            auto* emptyLayout=new QVBoxLayout(peerEmpty);
            emptyLayout->setContentsMargins(0,UiTheme::Spacing4,0,0);
            emptyLayout->setSpacing(UiTheme::InlineGap1);
            auto* copy=new QLabel;
            copy->setObjectName("tunnelPeerEmptyText");
            copy->setTextFormat(Qt::PlainText); copy->setWordWrap(true); copy->setProperty("secondary",true);
            copy->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);
            emptyLayout->addWidget(copy);
            auto* next=WindowParts::button(QString(),WindowParts::ButtonTier::Secondary);
            next->setObjectName("tunnelPeerEmptyAction");
            emptyLayout->addWidget(next,0,Qt::AlignLeft);
            emptyLayout->addStretch(1);
            peersPage->layout()->addWidget(peerEmpty);
            connect(next,&QPushButton::clicked,this,[this] {
                if (controller_->wireGuardProfiles().isEmpty()) { auto* dialog=new ImportDialog(this); presentImport(dialog); return; }
                navigate(controller_->tunnelDetail().active
                    ?Route{ViewIds::Tunnel,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Tunnel}
                    :Route{ViewIds::TunnelProfiles,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Tunnel});
            });
            const auto refresh=[syncPeerEmpty] { syncPeerEmpty(); };
            connect(controller_,&AppController::wireGuardChanged,peerEmpty,refresh);
            connect(controller_,&AppController::profilesChanged,peerEmpty,refresh);
        }
        syncPeerEmpty();
    }
    if (tunnelControl_ && route_.view==ViewIds::Tunnel) tunnelControl_->setVisible(route_.anchor!=HomeAnchor::Nodes);
    // W3 起连接/测试/日志各有独立视图与页面对象：原「数据页」的页签与日志过滤分支已随 Data 退役删除。
    emit displayRouteChanged();
}

WorkspaceBookmark MainWindow::workspaceBookmark() const {
    auto bookmark=workspace_;
    bookmark.collapsed=sidebarCollapsed_;
    if (const auto* scroll=qobject_cast<QScrollArea*>(homeScroll_.data())) bookmark.proxyScroll=scroll->verticalScrollBar()->value();
    if (tunnelScroll_) bookmark.tunnelScroll=tunnelScroll_->verticalScrollBar()->value();
    return bookmark;
}

void MainWindow::restoreWorkspaceBookmark(const WorkspaceBookmark& value) {
    workspace_=value;
    sidebarCollapsed_=value.collapsed;
    updateSidebar();
    QTimer::singleShot(0,this,[this,value] {
        if (auto* scroll=qobject_cast<QScrollArea*>(homeScroll_.data())) scroll->verticalScrollBar()->setValue(value.proxyScroll);
        if (tunnelScroll_) tunnelScroll_->verticalScrollBar()->setValue(value.tunnelScroll);
    });
}

QWidget* MainWindow::overviewPage() {
    auto* page=new QWidget;
    page->setObjectName("workspaceOverview");
    // 总览是单一滚动仪表盘：840×560 由纵向滚动承载，永不横向滚动（§四.5）。
    auto* pageLayout=new QVBoxLayout(page);
    pageLayout->setContentsMargins(0,0,0,0);
    pageLayout->setSpacing(0);
    auto* scroll=new QScrollArea(page);
    scroll->setObjectName("overviewScroll");
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    pageLayout->addWidget(scroll);
    auto* surface=new QWidget;
    surface->setObjectName("overviewSurface");
    scroll->setWidget(surface);
    auto* content=new QVBoxLayout(surface);
    content->setContentsMargins(0,0,0,0);
    content->setSpacing(UiTheme::PanelGap);
    auto* cards=new QBoxLayout(QBoxLayout::LeftToRight);
    cards->setObjectName("overviewCards");
    cards->setSpacing(UiTheme::PanelGap);
    // 卡片拥有的控件集合：状态/字段/错误行/主行动。刷新只写变化的值。
    struct Card {
        WorkspaceArea area = WorkspaceArea::Proxy;
        QLabel* dot = nullptr;
        QLabel* status = nullptr;
        QLabel* error = nullptr;
        QPushButton* retry = nullptr;
        QPushButton* action = nullptr;
        std::array<QLabel*,3> fields{};
    };
    const auto addCard=[this,cards](const QString& name,Glyph glyph,WorkspaceArea area,
                                   const char* prefix,const char* statusName,
                                   const std::array<const char*,3>& fieldLabels,
                                   const std::array<const char*,3>& fieldNames) {
        Card card; card.area=area;
        const auto object=[prefix](const char* suffix) { return QString::fromLatin1(prefix)+QString::fromLatin1(suffix); };
        auto* panel=WindowParts::panel();
        panel->setObjectName(object("Card"));
        auto* layout=new QVBoxLayout(panel);
        layout->setContentsMargins(UiTheme::Spacing3,UiTheme::Spacing3,UiTheme::Spacing3,UiTheme::Spacing3);
        layout->setSpacing(UiTheme::Spacing1);
        // 标题行：图标 + 标题 + 状态点 + 状态文本（同一行），行尾是主行动。
        auto* header=new QHBoxLayout;
        header->setContentsMargins(0,0,0,0);
        header->setSpacing(UiTheme::Spacing1);
        auto* icon=new QLabel;
        icon->setFixedSize(design::ShadowrocketStyle::icons.large,design::ShadowrocketStyle::icons.large);
        const auto redraw=[icon,glyph] { icon->setPixmap(UiIcons::icon(glyph,UiTheme::Brand).pixmap(design::ShadowrocketStyle::icons.large,design::ShadowrocketStyle::icons.large)); };
        redraw();
        connect(UiTheme::notifier(),&UiTheme::AppearanceNotifier::changed,icon,redraw);
        header->addWidget(icon,0,Qt::AlignVCenter);
        auto* title=new QLabel(name);
        title->setObjectName("sectionTitle");
        header->addWidget(title,0,Qt::AlignVCenter);
        card.dot=new QLabel;
        card.dot->setObjectName(object("StatusDot"));
        card.dot->setFixedSize(design::ShadowrocketStyle::statusMark.badge,design::ShadowrocketStyle::statusMark.badge);
        card.dot->setAccessibleName("链路状态");
        header->addWidget(card.dot,0,Qt::AlignVCenter);
        // 状态文本是可变的（运行中/未启动/清理待确认…）：用 ElidedLabel 收缩，
        // 长状态只省略自身，不把标题、状态点或主行动挤出卡片。
        card.status=new ElidedLabel;
        card.status->setObjectName(QString::fromLatin1(statusName));
        card.status->setTextFormat(Qt::PlainText);
        card.status->setFont(UiTheme::bodyFont());
        card.status->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);
        // 首次应用状态时必须重画状态点：空字符串是合法状态（未运行），用哨兵区分「尚未绘制」。
        card.status->setProperty("statusState",QStringLiteral("unset"));
        header->addWidget(card.status,0,Qt::AlignVCenter);
        header->addStretch(1);
        card.action=WindowParts::button(QString(),WindowParts::ButtonTier::Secondary);
        card.action->setObjectName(object("Action"));
        card.action->setIcon(UiIcons::icon(UiIcons::Glyph::ChevronRight,UiTheme::Secondary));
        card.action->setLayoutDirection(Qt::RightToLeft);
        connect(card.action,&QPushButton::clicked,this,[this,area] {
            const auto action=area==WorkspaceArea::Proxy
                ? overviewProxyAction(!controller_->profiles().isEmpty(),controller_->state())
                : overviewTunnelAction(!controller_->wireGuardProfiles().isEmpty(),controller_->tunnelDetail());
            if (action.opensImport) { auto* dialog=new ImportDialog(this); presentImport(dialog); return; }
            navigate(workspaceRoute(area,WorkspacePage::Run));
        });
        header->addWidget(card.action,0,Qt::AlignVCenter);
        layout->addLayout(header);
        auto* divider=new QFrame;
        divider->setObjectName("sidebarDivider");
        divider->setFixedHeight(UiTheme::SpacingLineTight);
        layout->addWidget(divider);
        // 字段：标签 + 左对齐的值（ElideRight + tooltip），行距 Space1。
        auto* grid=new QGridLayout;
        grid->setContentsMargins(0,0,0,0);
        grid->setHorizontalSpacing(UiTheme::Spacing1);
        grid->setVerticalSpacing(UiTheme::Spacing1);
        for (int i=0;i<int(fieldLabels.size());++i) {
            auto* label=new QLabel(QString::fromUtf8(fieldLabels[i]));
            label->setProperty("secondary",true);
            grid->addWidget(label,i,0,Qt::AlignTop|Qt::AlignLeft);
            auto* value=new ElidedLabel;
            value->setObjectName(fieldNames[i]);
            value->setAlignment(Qt::AlignLeft|Qt::AlignVCenter);
            value->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);
            grid->addWidget(value,i,1,Qt::AlignTop);
            card.fields[i]=value;
        }
        grid->setColumnStretch(1,1);
        layout->addLayout(grid);
        // 错误行固定占位：无错误时保留一行高度的占位符，不用 setVisible 抖动布局。
        auto* errorRow=new QWidget;
        errorRow->setObjectName(object("ErrorRow"));
        errorRow->setFixedHeight(UiTheme::RowHeight);
        auto* errorLayout=new QHBoxLayout(errorRow);
        errorLayout->setContentsMargins(0,0,0,0);
        errorLayout->setSpacing(UiTheme::Spacing1);
        card.error=new ElidedLabel(errorRow);
        card.error->setObjectName(object("Error"));
        card.error->setAlignment(Qt::AlignLeft|Qt::AlignVCenter);
        card.error->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);
        errorLayout->addWidget(card.error,1);
        card.retry=WindowParts::button(QString(),WindowParts::ButtonTier::Secondary);
        card.retry->setObjectName(object("Retry"));
        card.retry->hide();
        // 总览只读（ADR 0063）：错误行的入口只导航到该工作区的运行页，
        // 启动/清理等命令一律在运行页执行，总览不再直发任何控制器命令。
        connect(card.retry,&QPushButton::clicked,this,[this,area] {
            navigate(workspaceRoute(area,WorkspacePage::Run));
        });
        errorLayout->addWidget(card.retry,0,Qt::AlignVCenter);
        layout->addWidget(errorRow);
        layout->addStretch(1);
        cards->addWidget(panel,1);
        return card;
    };
    const auto proxy=addCard("本地代理",Glyph::Globe,WorkspaceArea::Proxy,"overviewProxy","overviewProxyStatus",
        {"配置","路由 / 节点","本地入口"},{"overviewProxyProfile","overviewProxyRoute","overviewProxyEndpoint"});
    const auto tunnel=addCard("分流隧道",Glyph::Link,WorkspaceArea::Tunnel,"overviewTunnel","overviewTunnelStatus",
        {"配置","分流网段","最近握手"},{"overviewTunnelProfile","overviewTunnelRoutes","overviewTunnelHandshake"});
    content->addLayout(cards);
    content->addSpacing(UiTheme::Spacing3);
    // 流量区：代理与隧道两条独立序列（不求和），直连不计入；面板只读、不自建定时器。
    auto* trafficPanel=new OverviewTrafficPanel;
    content->addWidget(trafficPanel);
    content->addSpacing(UiTheme::Spacing3);
    auto* footer=new QHBoxLayout;
    footer->setContentsMargins(UiTheme::Spacing3,0,UiTheme::Spacing3,0);
    auto* direct=new QLabel("Windows 直连 · 系统选路 · 未统计");
    direct->setObjectName("overviewDirectStatus");
    direct->setProperty("secondary",true);
    direct->setWordWrap(true);
    footer->addWidget(direct,1);
    content->addLayout(footer);
    content->addStretch(1);
    // 断点重排：视口变窄时两张状态卡上下堆叠（每卡保持完整宽度），变宽后恢复并排。
    // 单滚动源仍是 overviewScroll；重排只改方向与伸缩，不新增滚动区域。
    auto* reflow=new ResizeRelay;
    reflow->setParent(scroll->viewport());
    reflow->onResize=[surface,cards] {
        const int available=surface->width();
        const bool stacked=available>0&&available<kOverviewCardsStackBelow;
        const auto direction=stacked?QBoxLayout::TopToBottom:QBoxLayout::LeftToRight;
        if (cards->direction()!=direction) {
            cards->setDirection(direction);
            cards->setStretch(0,stacked?0:1);
            cards->setStretch(1,stacked?0:1);
        }
    };
    scroll->viewport()->installEventFilter(reflow);
    QTimer::singleShot(0,reflow,[reflow] { if (reflow->onResize) reflow->onResize(); });
    // 总览不驱动采样：数据只从控制器的账本/速率快照读取，离开总览后采样照常继续。
    const auto refreshTraffic=[this,trafficPanel] {
        OverviewTrafficPanel::Data data;
        const auto& app=controller_->state();
        const auto rates=controller_->trafficRates();
        data.totals=controller_->trafficSnapshot();
        data.proxyUpRate=rates.proxyUp;
        data.proxyDownRate=rates.proxyDown;
        data.tunnelUpRate=rates.tunnelUp;
        data.tunnelDownRate=rates.tunnelDown;
        data.proxyRateKnown=rates.proxyKnown;
        data.tunnelRateKnown=rates.tunnelKnown;
        // 空态区分「未启动」与「已启动但还没有采样」：只看链路运行态，不猜数据。
        data.proxyRunning=app.core==CoreState::Running;
        const auto link=controller_->tunnelLink();
        data.tunnelRunning=link&&link->session==LinkSession::Running;
        data.sampledAt=controller_->trafficSampledAt();
        trafficPanel->setData(data);
    };
    const auto refresh=[this,proxy,tunnel] {
        const auto& app=controller_->state();
        const auto links=controller_->linkStates();
        const auto applyStatus=[](QLabel* dot,QLabel* text,const OverviewStatus& status) {
            if (text->text()!=status.text) {
                text->setText(status.text);
                text->setAccessibleName(status.text);
                text->setToolTip(status.text);
            }
            if (text->property("statusState").toString()!=status.state) {
                text->setProperty("statusState",status.state);
                auto font=UiTheme::bodyFont();
                font.setWeight(status.emphasized?QFont::DemiBold:QFont::Normal);
                text->setFont(font);
                const auto key=status.state.isEmpty()?QStringLiteral("idle"):status.state;
                dot->setPixmap(StatusShape::pixmap(key,dot->devicePixelRatioF()));
                dot->setAccessibleName(StatusShape::accessibleName(key));
            }
        };
        applyStatus(proxy.dot,proxy.status,overviewProxyStatus(app));
        applyStatus(tunnel.dot,tunnel.status,overviewTunnelStatus(controller_->tunnelDetail()));
        const auto setField=[](QLabel* value,const QString& text) {
            if (value->text()!=text) { value->setText(text); value->setToolTip(text); }
        };
        const auto applyAlert=[this](const Card& card,const OverviewAlert& alert) {
            const auto text=alert.reason.isEmpty()?QStringLiteral("—"):alert.reason;
            if (card.error->text()!=text) { card.error->setText(text); card.error->setToolTip(alert.reason); }
            const bool hasError=!alert.reason.isEmpty();
            // 错误行只靠 text + secondary 两个实际被读的属性表达状态；
            // 以前的 alertState 没有任何 QSS 选择器读它，是死属性，已删除。
            if (card.error->property("secondary").toBool()!=!hasError) {
                card.error->setProperty("secondary",!hasError);
                card.error->style()->unpolish(card.error);
                card.error->style()->polish(card.error);
            }
            if (!alert.actionText.isEmpty() && card.retry->text()!=alert.actionText) card.retry->setText(alert.actionText);
            // 入口是纯导航：不随内核忙碌/只读禁用，只在退出流程中不再导航。
            const bool show=hasError&&!card.retry->text().isEmpty();
            const bool enabled=!controller_->state().exiting;
            if (card.retry->isEnabled()!=enabled) card.retry->setEnabled(enabled);
            if (card.retry->isHidden()!=!show) card.retry->setVisible(show);
        };
        const auto applyAction=[](QPushButton* button,const OverviewAction& action) {
            if (button->text()!=action.text) button->setText(action.text);
            button->setProperty("opensImport",action.opensImport);
            button->setAccessibleName(action.opensImport?QStringLiteral("导入配置"):action.text);
            button->setToolTip(action.opensImport?QStringLiteral("打开导入对话框"):QStringLiteral("进入该工作区的运行页"));
        };
        applyAction(proxy.action,overviewProxyAction(!controller_->profiles().isEmpty(),app));
        applyAction(tunnel.action,overviewTunnelAction(!controller_->wireGuardProfiles().isEmpty(),controller_->tunnelDetail()));
        const auto profileName=activeProfileName();
        const auto mode=app.mode=="rule"?QString("规则模式"):app.mode=="global"?QString("全局模式"):
            app.mode=="direct"?QString("直连模式"):QString("模式未确认");
        const auto node=controller_->homeNode();
        setField(proxy.fields[0],profileName.isEmpty()?WindowParts::profileSetupCopy(!controller_->profiles().isEmpty()).title:
            app.ready?profileName:"已选用 · "+profileName);
        setField(proxy.fields[1],app.ready?mode+(node.isEmpty()?QString():" · "+node):QString("未生效"));
        setField(proxy.fields[2],app.ready?QString("127.0.0.1:%1").arg(controller_->settings().mixedPort):QString("未监听"));

        const auto seen=controller_->tunnelDetail();
        const auto& catalog=controller_->wireGuardProfiles();
        const bool active=seen.active&&seen.phase.isEmpty();
        const auto id=seen.profileId;
        const auto running=std::find_if(catalog.cbegin(),catalog.cend(),[&id](const auto& item) { return item.id==id; });
        QDateTime latest;
        if (active) for (const auto& peer:seen.peers) {
            const auto stamp=QDateTime::fromString(peer.lastHandshake,Qt::ISODate);
            if (stamp.isValid()&&(!latest.isValid()||stamp>latest)) latest=stamp;
        }
        setField(tunnel.fields[0],active?(running!=catalog.cend()?running->name:QString("运行配置未确认")):
            catalog.isEmpty()?QString("还没有配置"):QString("已保存 %1 份").arg(catalog.size()));
        setField(tunnel.fields[1],active?QStringLiteral("已回读 %1 条").arg(seen.routes.size()):
            seen.cleanupPending?QStringLiteral("清理待确认"):QStringLiteral("未生效"));
        setField(tunnel.fields[2],active?(latest.isValid()?latest.toLocalTime().toString("MM-dd HH:mm:ss"):QString("等待握手")):QString("—"));

        applyAlert(proxy,overviewProxyAlert(findLink(links,LinkKind::Proxy)));
        applyAlert(tunnel,overviewTunnelAlert(findLink(links,LinkKind::Tunnel),seen));
        // 主行动是纯导航（「导入配置」除外）：导航不因内核忙碌/只读而失效，
        // 否则总览在操作进行中连「看一眼运行页」都做不到。
        const bool idle=!app.busy&&!app.exiting&&!app.readOnly;
        for (auto* button:{proxy.action,tunnel.action}) {
            const bool navigation=!button->property("opensImport").toBool();
            const bool enabled=navigation||idle;
            if (button->isEnabled()!=enabled) button->setEnabled(enabled);
        }
    };
    connect(controller_,&AppController::stateChanged,page,refresh);
    connect(controller_,&AppController::profilesChanged,page,refresh);
    connect(controller_,&AppController::proxiesChanged,page,refresh,Qt::QueuedConnection);
    connect(controller_,&AppController::wireGuardChanged,page,refresh);
    // 采样不等总览可见：页面对控制器信号保持订阅，离开总览期间的样本照样进面板序列。
    connect(controller_,&AppController::trafficChanged,page,refreshTraffic);
    connect(this,&MainWindow::displayRouteChanged,page,refresh);
    // 外观/DPR 变化时状态点需要按新 token 重绘：清掉状态缓存键后整页刷新。
    connect(UiTheme::notifier(),&UiTheme::AppearanceNotifier::changed,page,[this,proxy,tunnel,refresh] {
        proxy.status->setProperty("statusState",QStringLiteral("unset"));
        tunnel.status->setProperty("statusState",QStringLiteral("unset"));
        proxy.action->setIcon(UiIcons::icon(UiIcons::Glyph::ChevronRight,UiTheme::Secondary));
        tunnel.action->setIcon(UiIcons::icon(UiIcons::Glyph::ChevronRight,UiTheme::Secondary));
        refresh();
    });
    // 复核③：序列只由真实采样 tick 追加。首帧只同步一次只读快照（此时尚无样本，
    // 不会产生伪样本）；stateChanged / displayRouteChanged 只刷新文字与状态，不碰序列。
    refreshTraffic();
    refresh();
    return page;
}
} // namespace mlash