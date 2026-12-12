// CONTRACT owner=ui layer=ui
// invariant: explicit quick controls reuse existing consent and session commands
// forbidden: issuing writes during refresh, navigation or traffic sampling
// lifecycle: Controller snapshots drive controls; cancellation restores observed state
// tests: overview_readonly_tests, ui_components, appearance_tests
// spec: docs/adr/0093-overview-quick-controls.md
#include <QCoreApplication>
#include "MainWindow.h"
#include "WebsiteTestsPage.h"
#include "app/AccessCheckSession.h"
#include "LinkHelpers.h"
#include "ProxySwitch.h"
#include "domain/TunnelMetrics.h"
#include "ElidedLabel.h"
#include "OverviewProjection.h"
#include "OverviewNodeSummary.h"
#include "OverviewAccessCheck.h"
#include "OverviewBanner.h"
#include "design/OverviewLayout.h"
#include "WebsiteTargetsDialog.h"
#include "TaskDialog.h"
#include "OverviewTrafficPanel.h"
#include "SidebarTraffic.h"
#include "StatusShape.h"
#include "StatusSentence.h"
#include "ViewIds.h"
#include "WindowUiFactories.h"
#include "UiIcons.h"
#include "UiText.h"
#include "UiTheme.h"
#include "app/AppController.h"
#include "common/TranslationScope.h"
#include <QBoxLayout>
#include <QStyle>
#include <array>
#include <QDateTime>
#include <QEvent>
#include <QFrame>
#include <QGridLayout>
#include <QJsonArray>
#include <QLabel>
#include <QPushButton>
#include <QScrollArea>
#include <QTimer>
#include <functional>
#include <algorithm>
namespace banapig {
namespace {
using Glyph=UiIcons::Glyph;
inline constexpr int kOverviewCardsStackBelow=760;
class ResizeRelay final : public QObject {
public:
    std::function<void()> onResize;
protected:
    bool eventFilter(QObject* watched,QEvent* event) override {
        if ((event->type()==QEvent::Resize||event->type()==QEvent::LayoutRequest)&&onResize) onResize();
        return QObject::eventFilter(watched,event);
    }
};
}
QWidget* MainWindow::accessCheckPanel(QWidget* parent) {
    const auto host=qobject_cast<QDialog*>(parent);
    return new OverviewAccessCheck(controller_,[this,host](const AccessCheckResult& result){
        if (host) host->accept();
        switch(result.outcome){
            case AccessCheckOutcome::ProxyOff:
                requestProxyEnabled(true);
                break;
            case AccessCheckOutcome::CurrentPathFailed:
                navigate(workspaceRoute(WorkspaceArea::Proxy,WorkspacePage::Run));
                break;
            case AccessCheckOutcome::ProxyFailed:
                navigate(Route{ViewIds::ProxyTests,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Proxy});
                websitePage_->suggestNode(controller_->websiteNode(controller_->homeNode()));
                websitePage_->focusTarget(result.target.id);
                break;
            default:
                break;
        }
    },
        [this,host] {
            auto* editor=new WebsiteTargetsDialog(controller_,host?static_cast<QWidget*>(host):this);
            if (host) {
                editor->setAttribute(Qt::WA_DeleteOnClose);
                editor->open();
            } else {
                presentTaskDialog(editor);
            }
        },parent);
}

void MainWindow::openWebsiteAccessChecks() {
    if (auto* existing=findChild<QDialog*>("websiteAccessChecksDialog")) {
        existing->raise();
        existing->activateWindow();
        return;
    }
    auto* dialog=new TaskDialog(this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setObjectName("websiteAccessChecksDialog");
    UiText::set(dialog,"windowTitle",localized("OverviewAccessCheck","Access checks"));
    auto* body=new QVBoxLayout(dialog);
    body->setContentsMargins(UiTheme::Spacing3,UiTheme::Spacing3,UiTheme::Spacing3,UiTheme::Spacing3);
    body->addWidget(accessCheckPanel(dialog));
    dialog->open();
}

void MainWindow::openTrafficDetails() {
    // Reuse the live chart so a new window keeps the samples already gathered.
    if (auto* existing=findChild<QDialog*>("trafficDetailsDialog")) {
        existing->raise();
        existing->activateWindow();
        return;
    }
    auto* chart=findChild<QWidget*>("overviewTrafficPanel");
    if (!chart) return;
    auto* original=qobject_cast<QVBoxLayout*>(chart->parentWidget()->layout());
    if (!original) return;
    const int index=original->indexOf(chart);
    auto* dialog=new TaskDialog(this);
    dialog->setObjectName("trafficDetailsDialog");
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    UiText::set(dialog,"windowTitle",localized("OverviewTrafficPanel","Traffic trend"));
    auto* body=new QVBoxLayout(dialog);
    body->setContentsMargins(UiTheme::Spacing3,UiTheme::Spacing3,UiTheme::Spacing3,UiTheme::Spacing3);
    body->addWidget(chart);
    connect(dialog,&QDialog::finished,original,[original,chart,index] {original->insertWidget(index,chart);});
    dialog->open();
}

QWidget* MainWindow::overviewPage() {
    auto* page=new QWidget;
    page->setObjectName("workspaceOverview");
    // 保留视口承担宽高事件；实际容器预算须在支持的窗口/字号下一屏呈现。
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
    auto* surfaceLayout=new QVBoxLayout(surface);surfaceLayout->setContentsMargins(0,0,0,0);
    auto* composition=new QWidget;composition->setObjectName("overviewComposition");
    composition->setMaximumWidth(design::OverviewLayout::maximumWidth);
    surfaceLayout->addWidget(composition,1,Qt::AlignHCenter);
    auto* content=new QVBoxLayout(composition);
    content->setContentsMargins(0,0,0,0);
    content->setSpacing(UiTheme::PanelGap);
    auto* banner=new OverviewBanner(controller_,composition);content->addWidget(banner);
    auto* cards=new QBoxLayout(QBoxLayout::LeftToRight);
    cards->setObjectName("overviewCards");
    cards->setSpacing(UiTheme::PanelGap);
    // 卡片拥有的控件集合：状态/字段/错误行/主行动。刷新只写变化的值。
    struct Card {
        WorkspaceArea area = WorkspaceArea::Proxy;
        QWidget* panel=nullptr;QVBoxLayout* body=nullptr;QLabel* title=nullptr;
        QLabel* dot = nullptr;
        QLabel* status = nullptr;
        QLabel* error = nullptr;
        QPushButton* retry = nullptr;
        QPushButton* action = nullptr;
        WindowParts::ProxySwitch* toggle = nullptr;
        std::array<QLabel*,4> fields{};
        std::array<QLabel*,4> labels{};
        QWidget* fieldsHost = nullptr;
        QWidget* errorRow = nullptr;
        QLabel* emptyHint = nullptr;
        QLabel* nodeCaption = nullptr;
    };
    const auto addCard=[this,cards](LocalizedText name,Glyph glyph,WorkspaceArea area,
                                   const char* prefix,const char* statusName,
                                   const std::array<LocalizedText,4>& fieldLabels,
                                   const std::array<const char*,4>& fieldNames) {
        Card card; card.area=area;
        const auto object=[prefix](const char* suffix) { return QString::fromLatin1(prefix)+QString::fromLatin1(suffix); };
        auto* panel=WindowParts::panel();
        panel->setObjectName(object("Card"));
        auto* layout=new QVBoxLayout(panel);card.panel=panel;card.body=layout;
        layout->setContentsMargins(UiTheme::Spacing4,UiTheme::Spacing4,UiTheme::Spacing4,UiTheme::Spacing4);
        layout->setSpacing(UiTheme::Spacing3);
        // 标题行：图标 + 标题 + 状态点 + 状态文本（同一行），行尾是主行动。
        auto* header=new QHBoxLayout;
        header->setContentsMargins(0,0,0,0);
        header->setSpacing(UiTheme::Spacing1);
        auto* icon=new QLabel;
        icon->setFixedSize(design::ShadowrocketStyle::icons.large,design::ShadowrocketStyle::icons.large);
        const auto redraw=[icon,glyph,area] { const auto colors=UiTheme::overviewColors(); icon->setPixmap(UiIcons::icon(glyph,area==WorkspaceArea::Proxy?colors.proxy:colors.tunnel).pixmap(design::ShadowrocketStyle::icons.large,design::ShadowrocketStyle::icons.large)); };
        redraw();
        connect(UiTheme::notifier(),&UiTheme::AppearanceNotifier::changed,icon,redraw);
        header->addWidget(icon,0,Qt::AlignVCenter);
        // 标题随后由 refresh 按「紧凑显示配置名」重写，这里只给创建时的当前语言文字。
        const auto titleText=name.render();
        auto* title=new ElidedLabel(titleText);card.title=title;title->setToolTip(titleText);
        title->setObjectName("sectionTitle");UiTheme::applyTextRole(title,UiTheme::TextRole::Section);
        header->addWidget(title,0,Qt::AlignVCenter);
        card.dot=new QLabel;
        card.dot->setObjectName(object("StatusDot"));
        card.dot->setFixedSize(design::ShadowrocketStyle::statusMark.badge,design::ShadowrocketStyle::statusMark.badge);
        card.dot->setAccessibleName(QCoreApplication::translate("Overview","Link status"));
        header->addWidget(card.dot,0,Qt::AlignVCenter);
        // 状态文本是可变的（运行中/未启动/清理待确认…）：用 ElidedLabel 收缩，
        // 长状态只省略自身，不把标题、状态点或主行动挤出卡片。
        card.status=new ElidedLabel;
        card.status->setObjectName(QString::fromLatin1(statusName));
        card.status->setTextFormat(Qt::PlainText);
        UiTheme::applyTextRole(card.status,UiTheme::TextRole::Body);
        card.status->setSizePolicy(QSizePolicy::Preferred,QSizePolicy::Preferred);
        // 首次应用状态时必须重画状态点：空字符串是合法状态（未运行），用哨兵区分「尚未绘制」。
        card.status->setProperty("statusState",QStringLiteral("unset"));
        header->addWidget(card.status,0,Qt::AlignVCenter);
        header->addStretch(1);
        card.action=WindowParts::button(QString(),WindowParts::ButtonTier::Quiet);
        card.action->setObjectName(object("Action"));
        card.action->setIcon(UiIcons::icon(UiIcons::Glyph::ChevronRight,UiTheme::Secondary));
        card.action->setLayoutDirection(Qt::RightToLeft);
        connect(card.action,&QPushButton::clicked,this,[this,area] {
            if(area==WorkspaceArea::Proxy){
                if(controller_->profiles().isEmpty()){addUrl();return;}
                if(controller_->state().proxy==ProxyState::Unknown){controller_->refresh(true);return;}
            }
            const auto action=area==WorkspaceArea::Proxy
                ? overviewProxyAction(!controller_->profiles().isEmpty(),controller_->state())
                : overviewTunnelAction(!controller_->wireGuardProfiles().isEmpty(),controller_->tunnelDetail());
            if (action.opensImport) {
                navigate(Route{area==WorkspaceArea::Proxy?ViewIds::ProxyProfiles:ViewIds::TunnelProfiles,
                    kNoCategory,HomeAnchor::Control,-1,area});
                const auto name=area==WorkspaceArea::Proxy?"proxyProfileImportInput":"tunnelProfileBrowse";
                if (auto* entry=findChild<QWidget*>(name)) entry->setFocus(Qt::OtherFocusReason);
                return;
            }
            navigate(workspaceRoute(area,WorkspacePage::Run));
        });
        header->addWidget(card.action,0,Qt::AlignVCenter);
        card.toggle=new WindowParts::ProxySwitch;
        card.toggle->setObjectName(object("Toggle"));
        UiText::set(card.toggle,"accessibleName",area==WorkspaceArea::Proxy?localized("Overview","Local proxy switch")
            :localized("Overview","Split tunnel switch"));
        connect(card.toggle,&QCheckBox::clicked,this,[this,area,toggle=card.toggle](bool enabled){
            if(area==WorkspaceArea::Proxy)requestProxyEnabled(enabled);
            else invokeTunnelAction(toggle);
            // 取消确认/进入复审不代表开启；马上从同一观测态恢复开关。
            emit displayRouteChanged();
        });
        header->addWidget(card.toggle,0,Qt::AlignVCenter);
        layout->addLayout(header);
        // 字段：标签 + 左对齐的值（ElideRight + tooltip），行距 Space1。
        card.fieldsHost=new QWidget;
        auto* grid=new QGridLayout(card.fieldsHost);
        grid->setContentsMargins(0,0,0,0);
        grid->setHorizontalSpacing(UiTheme::Spacing3);
        grid->setVerticalSpacing(UiTheme::Spacing1);
        for (int i=0;i<int(fieldLabels.size());++i) {
            auto* label=new QLabel;
            UiText::set(label,"text",fieldLabels[i]);
            label->setProperty("secondary",true);
            UiTheme::applyTextRole(label,UiTheme::TextRole::Caption);
            grid->addWidget(label,i,0,Qt::AlignTop|Qt::AlignLeft);
            card.labels[i]=label;
            auto* value=new ElidedLabel;
            value->setObjectName(fieldNames[i]);
            value->setAlignment(Qt::AlignLeft|Qt::AlignVCenter);
            value->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);
            grid->addWidget(value,i,1,Qt::AlignTop);
            card.fields[i]=value;
        }
        grid->setColumnStretch(1,1);
        if(area==WorkspaceArea::Proxy){
            card.nodeCaption=new QLabel(QCoreApplication::translate("Overview","Current node"));card.nodeCaption->setProperty("secondary",true);
            UiTheme::applyTextRole(card.nodeCaption,UiTheme::TextRole::Caption);
            // 同一个grid拥有所有标签轴，避免独立行用像素补齐造成字体缩放后错列。
            grid->addWidget(card.nodeCaption,4,0,Qt::AlignVCenter|Qt::AlignLeft);
            grid->addWidget(new OverviewNodeSummary(controller_,card.fieldsHost),4,1);
        }
        layout->addWidget(card.fieldsHost);
        card.emptyHint=new QLabel;
        UiText::set(card.emptyHint,"text",area==WorkspaceArea::Proxy
            ?localized("Overview","Subscription link · YAML file")
            :localized("Overview","No tunnel profiles yet"));
        card.emptyHint->setWordWrap(true);
        UiTheme::applyTextRole(card.emptyHint,UiTheme::TextRole::Caption);
        card.emptyHint->setProperty("secondary",true);
        layout->addWidget(card.emptyHint);
        // 无错误时不占用首屏；有原因时展开可读文本。
        auto* errorRow=new QWidget;
        errorRow->setObjectName(object("ErrorRow"));
        card.errorRow=errorRow;
        auto* errorLayout=new QHBoxLayout(errorRow);
        errorLayout->setContentsMargins(0,0,0,0);
        errorLayout->setSpacing(UiTheme::Spacing1);
        card.error=new QLabel(errorRow);
        card.error->setWordWrap(true);
        card.error->setObjectName(object("Error"));
        card.error->setAlignment(Qt::AlignLeft|Qt::AlignVCenter);
        card.error->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);
        errorLayout->addWidget(card.error,1);
        card.retry=WindowParts::button(QString(),WindowParts::ButtonTier::Quiet);
        card.retry->setObjectName(object("Retry"));
        card.retry->hide();
        // 错误行仍只导航，不把查看错误隐式变成重试；显式开关另复用原命令（ADR0093）。
        connect(card.retry,&QPushButton::clicked,this,[this,area] {
            navigate(workspaceRoute(area,WorkspacePage::Run));
        });
        errorLayout->addWidget(card.retry,0,Qt::AlignVCenter);
        layout->addWidget(errorRow);
        layout->addStretch(1);
        cards->addWidget(panel,1);
        return card;
    };
    const auto proxy=addCard(localized("Overview","Local proxy"),Glyph::Globe,WorkspaceArea::Proxy,"overviewProxy","overviewProxyStatus",
        {localized("Overview","Profile"),localized("Overview","Route"),localized("Overview","Local endpoint"),localized("Overview","System proxy")},
        {"overviewProxyProfile","overviewProxyRoute","overviewProxyEndpoint","overviewProxyOwnership"});
    const auto tunnel=addCard(localized("Overview","Split tunnel"),Glyph::Link,WorkspaceArea::Tunnel,"overviewTunnel","overviewTunnelStatus",
        {localized("Overview","Profile"),localized("Overview","Split subnets"),localized("Overview","Last handshake"),localized("Overview","Interface DNS")},
        {"overviewTunnelProfile","overviewTunnelRoutes","overviewTunnelHandshake","overviewTunnelSampledAt"});
    // 摘要字段的 objectName 必须能被静态选择器检查看到：显式赋值优先于经数组/参数转发。
    proxy.fields[0]->setObjectName("overviewProxyProfile");
    proxy.fields[1]->setObjectName("overviewProxyRoute");
    proxy.fields[2]->setObjectName("overviewProxyEndpoint");
    proxy.fields[3]->setObjectName("overviewProxyOwnership");
    tunnel.fields[0]->setObjectName("overviewTunnelProfile");
    tunnel.fields[1]->setObjectName("overviewTunnelRoutes");
    tunnel.fields[2]->setObjectName("overviewTunnelHandshake");
    tunnel.fields[3]->setObjectName("overviewTunnelSampledAt");
    content->addLayout(cards);
    auto* accessPanel=static_cast<OverviewAccessCheck*>(accessCheckPanel(surface));
    content->addWidget(accessPanel);
    // 流量区：代理与隧道两条独立序列（不求和），直连不计入；面板只读、不自建定时器。
    auto* trafficPanel=new OverviewTrafficPanel;trafficPanel->setSummaryOnly();
    content->addWidget(trafficPanel);
    UiText::set(trafficPanel,"toolTip",localized("Overview","Only traffic managed by the app is counted; Windows direct traffic is not included"));
    content->addStretch(1);
    // 宽度决定卡片并排/堆叠，高度决定摘要密度；不能只隐藏滚动条掩盖溢出。
    // 单滚动源仍是 overviewScroll；重排只改方向与伸缩，不新增滚动区域。
    auto* reflow=new ResizeRelay;
    reflow->setParent(scroll->viewport());
    reflow->onResize=[this,page,scroll,cards,content,proxy,tunnel,accessPanel,trafficPanel,banner,composition] {
        const int height=scroll->viewport()->height();
        const auto density=design::overviewLayout(height,UiTheme::textScale());
        const bool compact=density.compact,micro=density.shortScreen;
        if(page->property("overviewHeight").toInt()!=height||page->property("overviewScale").toInt()!=UiTheme::textScale()){
            page->setProperty("overviewHeight",height);page->setProperty("overviewScale",UiTheme::textScale());
            page->setProperty("overviewCompact",compact);page->setProperty("overviewMicro",micro);
            content->setSpacing(density.gap);cards->setSpacing(density.gap);
            for(const auto& card:{proxy,tunnel}){card.body->setContentsMargins(density.inset,density.inset,density.inset,density.inset);card.body->setSpacing(compact?UiTheme::Spacing2:UiTheme::Spacing3);}
            banner->setMinimumHeight(density.bannerHeight);
            banner->setShortScreen(micro);
            accessPanel->setLayoutDensity(density);trafficPanel->setLayoutDensity(density);
            trafficPanel->setChartHeight(density.chartHeight);
            QTimer::singleShot(0,page,[this]{emit displayRouteChanged();});
        }
        const int available=qMin(scroll->viewport()->width(),design::OverviewLayout::maximumWidth);
        composition->setMinimumWidth(qMax(0,available));
        if(page->property("overviewWidth").toInt()!=available){page->setProperty("overviewWidth",available);QTimer::singleShot(0,page,[this]{emit displayRouteChanged();});}
        // Height-for-width includes the balanced website rows; spend spare space on the plot only.
        const int preferred=content->totalHeightForWidth(available);
        const int minimum=trafficPanel->minimumChartHeight();
        const int budget=height-(preferred-trafficPanel->chartHeight());
        const int target=qBound(minimum,budget,qMax(minimum,density.chartHeight));
        if(trafficPanel->chartHeight()!=target)trafficPanel->setChartHeight(target);
        const int measured=cards->itemAt(0)->widget()->minimumSizeHint().width()+
            cards->itemAt(1)->widget()->minimumSizeHint().width()+cards->spacing();
        const bool stacked=available>0&&available<(compact?measured:qMax(kOverviewCardsStackBelow,measured));
        const auto direction=stacked?QBoxLayout::TopToBottom:QBoxLayout::LeftToRight;
        if (cards->direction()!=direction) {
            cards->setDirection(direction);
            cards->setStretch(0,stacked?0:1);
            cards->setStretch(1,stacked?0:1);
        }
    };
    scroll->viewport()->installEventFilter(reflow);
    // 字号或动作文字改变也必须重新算两列预算，不能只等窗口Resize。
    surface->installEventFilter(reflow);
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
        sidebarTraffic_->setTrends(trafficPanel->seriesFor(TrafficLink::Proxy),trafficPanel->seriesFor(TrafficLink::Tunnel));
    };
    const auto refresh=[this,page,proxy,tunnel] {
        const bool compact=page->property("overviewCompact").toBool(),micro=page->property("overviewMicro").toBool();
        const auto& app=controller_->state();
        const auto links=controller_->linkStates();
        const auto applyStatus=[](QLabel* dot,QLabel* text,const OverviewStatus& status) {
            if (text->text()!=status.text) {
                text->setText(status.text);
                text->setAccessibleName(status.text);
                text->setVisible(!status.text.isEmpty());
                text->setToolTip(status.text);
            }
            text->setVisible(!status.text.isEmpty());dot->setVisible(!status.text.isEmpty());
            const auto key=status.state.isEmpty()?QStringLiteral("idle"):status.state;
            if (text->property("statusState").toString()!=status.state) {
                text->setProperty("statusState",status.state);
                text->setProperty("emphasized",status.emphasized);
                UiTheme::applyTextRole(text,status.emphasized?UiTheme::TextRole::Emphasis:UiTheme::TextRole::Body);
                dot->setPixmap(StatusShape::pixmap(key,dot->devicePixelRatioF()));
            }
            text->setMinimumWidth(qMin(text->fontMetrics().horizontalAdvance(status.text),UiTheme::RowControl*3));
            // 状态点名称随语言重绘；点的形态仍只由状态缓存键决定。
            const auto accessible=StatusShape::accessibleName(key);
            if (dot->accessibleName()!=accessible) dot->setAccessibleName(accessible);
        };
        applyStatus(proxy.dot,proxy.status,overviewProxyStatus(app));
        const auto seen=controller_->tunnelDetail();
        auto tunnelStatus=overviewTunnelStatus(seen);
        if(micro&&tunnelStatus.state.isEmpty())tunnelStatus.text=QCoreApplication::translate("Navigation","Off");
        applyStatus(tunnel.dot,tunnel.status,tunnelStatus);
        const auto applyControl=[](WindowParts::ProxySwitch* toggle,const QuickControlView& view){
            const QSignalBlocker blocked(toggle);
            if(toggle->isChecked()!=view.checked)toggle->setChecked(view.checked);
            if(toggle->isEnabled()!=view.enabled)toggle->setEnabled(view.enabled);
            if(toggle->isHidden()==view.visible)toggle->setVisible(view.visible);
            if(toggle->toolTip()!=view.hint)toggle->setToolTip(view.hint);
        };
        const bool hasProxyProfiles=!controller_->profiles().isEmpty();
        auto proxyControl=proxyControlView(*controller_);
        proxyControl.visible=proxyControl.checked||(hasProxyProfiles&&app.proxy!=ProxyState::Unknown);
        applyControl(proxy.toggle,proxyControl);
        const auto setField=[](QLabel* value,const QString& text) {
            if (value->text()!=text) { value->setText(text); value->setToolTip(text); }
        };
        const auto applyAlert=[this,micro](const Card& card,const OverviewAlert& alert) {
            // 首页不泄露原始底层错误；完整原因留给运行页的诊断入口。
            const auto text=alert.reason.isEmpty()?QString():QCoreApplication::translate("Overview","Connection problem");
            if (card.error->text()!=text) { card.error->setText(text); card.error->setToolTip(QString()); }
            const bool hasError=!alert.reason.isEmpty();
            card.errorRow->setVisible(hasError&&!micro);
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
        const auto profileName=activeProfileName();
        const auto proxyTitle=QCoreApplication::translate("Overview","Local proxy");
        proxy.title->setText(compact&&!profileName.isEmpty()?profileName:proxyTitle);
        proxy.title->setToolTip(profileName.isEmpty()?proxyTitle:QCoreApplication::translate("Overview","%1 · %2").arg(proxyTitle,profileName));
        if(proxy.nodeCaption)proxy.nodeCaption->setText(compact?(app.mode=="global"?QCoreApplication::translate("Overview","Global"):
            app.mode=="rule"?QCoreApplication::translate("Overview","Rule"):app.mode=="direct"?QCoreApplication::translate("Overview","Direct"):
            QCoreApplication::translate("Overview","Node")):QCoreApplication::translate("Overview","Current node"));
        const auto mode=app.mode=="rule"?QCoreApplication::translate("Overview","Rule mode"):app.mode=="global"?QCoreApplication::translate("Overview","Global mode"):
            app.mode=="direct"?QCoreApplication::translate("Overview","Direct mode"):QString("—");
        const auto firstField=profileName.isEmpty()?WindowParts::profileSetupCopy(!controller_->profiles().isEmpty()).title:
            app.ready?LocalizedText::literal(profileName):localized("Overview","Selected · %1").arg(profileName);
        UiText::set(proxy.fields[0],"text",firstField);
        UiText::set(proxy.fields[0],"toolTip",firstField);
        setField(proxy.fields[1],app.ready?mode:QCoreApplication::translate("Overview","Not in effect"));
        const auto* proxyLink = findLink(links, LinkKind::Proxy);
        setField(proxy.fields[2], proxyLink && proxyLink->owns(OwnsLocalPort)
            ? QCoreApplication::translate("Overview","127.0.0.1:%1 · listener confirmed").arg(proxyLink->listenerPort)
            : listenerText(proxyLink));

        setField(proxy.fields[3],takeoverText(statusFacts(app,controller_->settings(),profileName,links)));
        const bool noProxy=controller_->profiles().isEmpty()&&app.core==CoreState::Stopped;
        proxy.emptyHint->setVisible(noProxy&&!compact);
        proxy.fieldsHost->setVisible(!noProxy);
        proxy.nodeCaption->setVisible(app.ready&&app.core==CoreState::Running);
        const auto& catalog=controller_->wireGuardProfiles();
        const bool active=seen.active&&seen.phase.isEmpty();
        tunnel.emptyHint->setVisible(!compact&&catalog.isEmpty()&&!seen.active&&!seen.cleanupPending);
        tunnel.fieldsHost->setVisible(!compact&&(!catalog.isEmpty()||seen.active||seen.cleanupPending));
        const auto id=seen.active||seen.cleanupPending||!seen.phase.isEmpty()?seen.profileId:controller_->selectedWireGuardProfile();
        const auto running=std::find_if(catalog.cbegin(),catalog.cend(),[&id](const auto& item) { return item.id==id; });
        const auto tunnelTitle=QCoreApplication::translate("Overview","Split tunnel");
        const bool showTunnelProfile=compact&&active&&running!=catalog.cend();
        tunnel.title->setText(showTunnelProfile?running->name:micro?QCoreApplication::translate("Navigation","Tunnel"):tunnelTitle);
        // 标题在 refresh 里重算；tooltip 必须同源刷新，否则切语言后仍显示创建时的语言。
        tunnel.title->setToolTip(showTunnelProfile?QCoreApplication::translate("Overview","%1 · %2").arg(tunnelTitle,running->name):tunnelTitle);
        for(int i:{0,1}){proxy.fields[i]->setVisible(!compact);proxy.labels[i]->setVisible(!compact);tunnel.fields[i]->setVisible(!compact);tunnel.labels[i]->setVisible(!compact);}
        applyControl(tunnel.toggle,tunnelControlView(app,seen,running!=catalog.cend(),
            running!=catalog.cend()&&tunnelNeedsReview(*running)));
        QDateTime latest;
        if (active) for (const auto& peer:seen.peers) {
            const auto stamp=QDateTime::fromString(peer.lastHandshake,Qt::ISODate);
            if (stamp.isValid()&&(!latest.isValid()||stamp>latest)) latest=stamp;
        }
        setField(tunnel.fields[0],active?(running!=catalog.cend()?running->name:QString("—")):
            catalog.isEmpty()?QCoreApplication::translate("Overview","No profiles yet"):running!=catalog.cend()?running->name
            :QCoreApplication::translate("Overview","Profiles: %1").arg(catalog.size()));
        // 分流网段是用户/协议数据（CIDR 列表）：只呈现原值，不翻译条目。
        setField(tunnel.fields[1],active?(seen.routes.isEmpty()?QString("—"):seen.routes.join("、")):
            seen.cleanupPending?QCoreApplication::translate("Overview","Previous connection is still open")
            :QCoreApplication::translate("Overview","Takes effect after connecting"));
        setField(tunnel.fields[2],active?(latest.isValid()?latest.toLocalTime().toString("MM-dd HH:mm:ss"):
            QCoreApplication::translate("Overview","Waiting for handshake")):QString("—"));
        setField(tunnel.fields[3],seen.dnsConfigured?QCoreApplication::translate("Overview","Configured")
            :QCoreApplication::translate("Overview","Not configured"));
        tunnel.fields[3]->setToolTip(seen.sampledAt.isEmpty()?QString()
            :QCoreApplication::translate("Overview","Last sampled %1").arg(seen.sampledAt));
        // 首屏保留任务摘要，完整技术回读仍在运行页；不增加折叠或菜单让用户找字段。
        for(int i:{2,3}){
            tunnel.fields[i]->hide();tunnel.labels[i]->hide();
            proxy.fields[i]->hide();proxy.labels[i]->hide();
        }
        proxy.status->setToolTip(QString());
        const auto applyAction=[&](const Card& card,bool import,bool check,const QString& importText){
            auto* button=card.action;
            const auto title=import?importText:check?QCoreApplication::translate("Overview","Check connection")
                :QCoreApplication::translate("Overview","Run page");
            const bool iconOnly=!import&&(micro||card.panel->width()<kOverviewCardsStackBelow);
            const auto label=iconOnly?QString():import&&compact?QCoreApplication::translate("ProxyProfilesPage","Import"):title;
            const auto glyph=import?Glyph::Folder:check?Glyph::Refresh:Glyph::ChevronRight;
            if(button->property("iconOnly").toBool()!=iconOnly){button->setProperty("iconOnly",iconOnly);button->style()->unpolish(button);button->style()->polish(button);button->updateGeometry();}
            // Project the final control once so unchanged refreshes don't invalidate the layout.
            if(button->text()!=label)button->setText(label);
            if(button->property("actionGlyph").toInt()!=int(glyph)+1){button->setProperty("actionGlyph",int(glyph)+1);button->setIcon(UiIcons::icon(glyph,UiTheme::Secondary));}
            button->setProperty("opensImport",import);
            button->setAccessibleName(title);
            button->setToolTip(import?QCoreApplication::translate("Overview","Open the import dialog")
                :check?title:QCoreApplication::translate("Overview","Open the run page for this workspace"));
            button->setEnabled(!app.exiting&&(!(import||check)||(!app.busy&&!app.readOnly)));
        };
        applyAction(proxy,!hasProxyProfiles,hasProxyProfiles&&app.proxy==ProxyState::Unknown,QCoreApplication::translate("Overview","Import proxy profile"));
        applyAction(tunnel,overviewTunnelAction(!catalog.isEmpty(),seen).opensImport,false,QCoreApplication::translate("Overview","Import tunnel profile"));
        applyAlert(proxy,overviewProxyAlert(findLink(links,LinkKind::Proxy)));
        applyAlert(tunnel,overviewTunnelAlert(findLink(links,LinkKind::Tunnel),seen));
    };
    connect(controller_,&AppController::stateChanged,page,refresh);
    connect(controller_,&AppController::profilesChanged,page,refresh);
    connect(controller_,&AppController::proxiesChanged,page,refresh,Qt::QueuedConnection);
    connect(controller_,&AppController::wireGuardChanged,page,refresh);
    // 采样不等总览可见：页面对控制器信号保持订阅，离开总览期间的样本照样进面板序列。
    connect(controller_,&AppController::trafficChanged,page,refreshTraffic);
    connect(this,&MainWindow::displayRouteChanged,page,refresh);
    // 外观/DPR 变化时状态点需要按新 token 重绘：清掉状态缓存键后整页刷新。
    connect(UiTheme::notifier(),&UiTheme::AppearanceNotifier::changed,page,[proxy,tunnel,refresh] {
        proxy.status->setProperty("statusState",QStringLiteral("unset"));
        tunnel.status->setProperty("statusState",QStringLiteral("unset"));
        proxy.action->setProperty("actionGlyph",0);
        tunnel.action->setProperty("actionGlyph",0);
        refresh();
    });
    // 复核③：序列只由真实采样 tick 追加。首帧只同步一次只读快照（此时尚无样本，
    // 不会产生伪样本）；stateChanged / displayRouteChanged 只刷新文字与状态，不碰序列。
    // 语言事件只按同一投影重绘已显示文字：不重建卡片、不追加采样、不重测、不改请求代次。
    auto* overviewLanguage=new TranslationScope(page);
    overviewLanguage->bind(page,[page,refresh] {
        refresh();
        // The scroll surface can keep its size across languages, but nested rows still need new text widths.
        for(auto* layout:page->findChildren<QLayout*>())layout->invalidate();
    });
    refreshTraffic();
    refresh();
    return page;
}
}
