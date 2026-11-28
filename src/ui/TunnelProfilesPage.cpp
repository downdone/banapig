#include "TunnelProfilesPage.h"

#include "ElidedLabel.h"
#include "ProfileCardList.h"
#include "UiIcons.h"
#include "UiTheme.h"
#include "WindowUiFactories.h"
#include "app/AppController.h"
#include <QFileDialog>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QStyle>
#include <QToolButton>
#include <QVBoxLayout>

namespace mlash {
namespace {
const char* const kTunnelFileFilter = "WireGuard (*.conf)";
}

TunnelProfilesPage::TunnelProfilesPage(AppController* controller, QWidget* parent)
    : QWidget(parent), controller_(controller) {
    setObjectName("tunnelProfilesPage");
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(UiTheme::Spacing2,UiTheme::Spacing3,UiTheme::Spacing2,UiTheme::Spacing4);
    layout->setSpacing(UiTheme::Spacing2);

    // 导入入口：只收 .conf 或粘贴，没有订阅 URL 输入。
    auto* importRow = new QWidget(this);
    importRow->setObjectName("tunnelProfileImportRow");
    importRow->setAttribute(Qt::WA_StyledBackground);
    auto* row = new QHBoxLayout(importRow);
    row->setContentsMargins(UiTheme::Spacing3,UiTheme::Spacing2,UiTheme::Spacing3,UiTheme::Spacing2);
    row->setSpacing(UiTheme::Spacing2);
    auto* hint = new QLabel(QStringLiteral("导入 WireGuard 配置"),importRow);
    hint->setProperty("secondary",true);
    row->addWidget(hint,1);
    browse_ = new QToolButton(importRow);
    browse_->setAccessibleName(QStringLiteral("选择 WireGuard CONF 文件"));
    browse_->setAccessibleDescription(QStringLiteral("打开文件选择器，导入 .conf 或粘贴配置"));
    browse_->setObjectName("tunnelProfileBrowse");
    browse_->setProperty("quiet",true);
    browse_->setProperty("importKinds",QStringLiteral("conf"));
    browse_->setToolTip(QStringLiteral("选择 WireGuard CONF 文件"));
    browse_->setFocusPolicy(Qt::StrongFocus);
    browse_->setIcon(UiIcons::icon(UiIcons::Glyph::Folder,UiTheme::Secondary));
    browse_->setIconSize(QSize(design::ShadowrocketStyle::icons.nav,design::ShadowrocketStyle::icons.nav));
    row->addWidget(browse_);
    paste_ = WindowParts::button(QStringLiteral("粘贴配置…"),WindowParts::ButtonTier::Secondary);
    paste_->setObjectName("tunnelProfilePaste");
    paste_->setAccessibleName(QStringLiteral("粘贴 WireGuard 配置"));
    paste_->setAccessibleDescription(QStringLiteral("从剪贴板读取完整的 .conf 文本并预览"));
    row->addWidget(paste_);
    layout->addWidget(importRow);

    // 页面级操作回执（P2 复核②）：WireGuard 导入/保存的结果由本页承接，
    // 不能写到代理配置页的导入提示里。
    hint_ = new ElidedLabel(this);
    hint_->setObjectName("tunnelProfileImportHint");
    hint_->setProperty("secondary",true);
    // P5 错误语义色：与代理配置页同一条 QSS 状态色规则（QLabel[cardState][tone]）。
    hint_->setProperty("cardState",true);
    hint_->setAccessibleName(QStringLiteral("隧道配置操作结果"));
    hint_->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);
    hint_->hide();
    layout->addWidget(hint_);

    auto* tools = new QHBoxLayout;
    tools->setSpacing(UiTheme::InlineGap2);
    auto* heading = new QLabel(QStringLiteral("隧道配置"),this);
    heading->setObjectName("tunnelProfileCollectionHeading");
    tools->addWidget(heading);
    auto* count = new QLabel(this);
    count->setObjectName("tunnelProfileCollectionCount");
    count->setProperty("secondary",true);
    count->setAccessibleName(QStringLiteral("隧道配置数量"));
    tools->addWidget(count);
    tools->addStretch();
    layout->addLayout(tools);

    cards_ = new ProfileCardList(this);
    cards_->view()->setObjectName("tunnelProfileList");
    ProfileCardList::Capabilities capabilities;
    capabilities.accessibleName=QStringLiteral("隧道配置卡片");
    capabilities.emptyText=QStringLiteral("还没有隧道配置");
    capabilities.refresh=false;
    // 候选对比（更新变化）属于隧道能力：详情第 3 个页签展示新增网段/密钥变更。
    capabilities.reviewUpdate=true;
    cards_->setCapabilities(capabilities);
    layout->addWidget(cards_,1);

    connect(cards_,&ProfileCardList::openRequested,this,&TunnelProfilesPage::openRequested);
    connect(cards_,&ProfileCardList::menuRequested,this,&TunnelProfilesPage::menuRequested);
    connect(cards_,&ProfileCardList::reviewUpdateRequested,this,&TunnelProfilesPage::reviewUpdateRequested);
    connect(cards_,&ProfileCardList::rowCountChanged,this,[this](int count) {
        if (auto* label=findChild<QLabel*>("tunnelProfileCollectionCount"))
            label->setText(QStringLiteral("%1 个").arg(count));
    });
    connect(browse_,&QToolButton::clicked,this,[this] {
        const auto path=QFileDialog::getOpenFileName(this,QStringLiteral("选择 WireGuard 配置"),{},
                                                     QString::fromLatin1(kTunnelFileFilter));
        if (!path.isEmpty()) emit importFileRequested(path);
    });
    connect(paste_,&QPushButton::clicked,this,&TunnelProfilesPage::pasteRequested);
    connect(controller_,&AppController::wireGuardChanged,this,&TunnelProfilesPage::refreshProfiles);
    // 保存 WireGuard 候选只发 profilesChanged（控制器既有行为），隧道页也必须跟着刷新，
    // 否则导入成功后卡片要等下一次状态变化才出现。
    connect(controller_,&AppController::profilesChanged,this,&TunnelProfilesPage::refreshProfiles);
    connect(controller_,&AppController::stateChanged,this,[this] {
        syncAvailability();
        syncRunningState();
    });
    connect(controller_,&AppController::profilesChanged,this,&TunnelProfilesPage::syncAvailability);
    refreshProfiles();
    syncAvailability();
}

void TunnelProfilesPage::refreshProfiles() {
    // 只把 WireGuard 数据集交给共享网格；订阅不在本页出现。
    cards_->setProfiles({},controller_->wireGuardProfiles());
    cards_->setWireGuardState(controller_->runningWireGuardProfile());
    if (auto* label=findChild<QLabel*>("tunnelProfileCollectionCount"))
        label->setText(QStringLiteral("%1 个").arg(controller_->wireGuardProfiles().size()));
}

void TunnelProfilesPage::syncRunningState() {
    cards_->setWireGuardState(controller_->runningWireGuardProfile());
}

void TunnelProfilesPage::syncAvailability() {
    const auto& state=controller_->state();
    const bool writable=!state.busy&&!state.readOnly&&!state.exiting;
    browse_->setEnabled(writable);
    paste_->setEnabled(writable);
    cards_->setWritable(writable);
}

void TunnelProfilesPage::focusImport() {
    browse_->setFocus(Qt::ShortcutFocusReason);
}

void TunnelProfilesPage::select(const QString& id) { cards_->select(id); }
void TunnelProfilesPage::setFeedback(const QString& text, const QString& tone) {
    hint_->setText(text);
    hint_->setToolTip(text);
    if (hint_->property("tone").toString()!=tone) {
        hint_->setProperty("tone",tone);
        hint_->style()->unpolish(hint_);
        hint_->style()->polish(hint_);
    }
    hint_->setVisible(!text.isEmpty());
}
QString TunnelProfilesPage::currentId() const { return cards_->currentId(); }
int TunnelProfilesPage::scrollPosition() const { return cards_->scrollPosition(); }
void TunnelProfilesPage::restoreScroll(int position) { cards_->restoreScroll(position); }

} // namespace mlash