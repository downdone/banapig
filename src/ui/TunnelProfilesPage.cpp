#include "common/TranslationScope.h"
#include <QCoreApplication>
#include "UiText.h"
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

namespace banapig {
namespace {
const char* const kTunnelFileFilter = "WireGuard (*.conf)";
}

TunnelProfilesPage::TunnelProfilesPage(AppController* controller, QWidget* parent)
    : QWidget(parent), controller_(controller) {
    setObjectName("tunnelProfilesPage");
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0,0,0,0);
    UiTheme::bindSpacing(layout,UiTheme::LayoutRhythm::Rows);

    // 导入入口：只收 .conf 或粘贴，没有订阅 URL 输入。
    auto* importRow = new QWidget(this);
    importRow->setObjectName("tunnelProfileImportRow");
    importRow->setAttribute(Qt::WA_StyledBackground);
    auto* row = new QHBoxLayout(importRow);
    row->setContentsMargins(0,0,0,0);
    row->setSpacing(UiTheme::Spacing2);
    browse_ = new QToolButton(importRow);
    UiText::set(browse_,"accessibleName",localized("TunnelProfilesPage","Choose WireGuard CONF file"));
    UiText::set(browse_,"accessibleDescription",localized("TunnelProfilesPage","Open a file picker to import .conf, or paste a configuration"));
    browse_->setObjectName("tunnelProfileBrowse");
    WindowParts::applyButtonTier(browse_,WindowParts::ButtonTier::Quiet);
    browse_->setProperty("importKinds",QStringLiteral("conf"));
    UiText::set(browse_,"toolTip",localized("TunnelProfilesPage","Choose WireGuard CONF file"));
    browse_->setFocusPolicy(Qt::StrongFocus);
    browse_->setIcon(UiIcons::icon(UiIcons::Glyph::Folder,UiTheme::Secondary));
    browse_->setIconSize(QSize(design::ShadowrocketStyle::icons.nav,design::ShadowrocketStyle::icons.nav));
    UiText::set(browse_,"text",localized("TunnelProfilesPage","Choose file…"));
    browse_->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    row->addWidget(browse_);
    paste_ = WindowParts::button(localized("TunnelProfilesPage","Paste configuration…"),WindowParts::ButtonTier::Secondary);
    paste_->setObjectName("tunnelProfilePaste");
    UiText::set(paste_,"accessibleName",localized("TunnelProfilesPage","Paste WireGuard configuration"));
    UiText::set(paste_,"accessibleDescription",localized("TunnelProfilesPage","Read a complete .conf from the clipboard and preview it"));
    row->addWidget(paste_);
    row->addStretch(1);
    layout->addWidget(importRow);

    auto* tools = new QHBoxLayout;
    tools->setSpacing(UiTheme::InlineGap2);
    auto* heading = UiText::label(localized("Navigation","Tunnel"),this);
    heading->setObjectName("tunnelProfileCollectionHeading");UiTheme::applyTextRole(heading,UiTheme::TextRole::Section);
    tools->addWidget(heading);
    auto* count = new QLabel(this);
    count->setObjectName("tunnelProfileCollectionCount");UiTheme::applyTextRole(count,UiTheme::TextRole::Caption);
    count->setProperty("secondary",true);
    UiText::set(count,"accessibleName",localized("TunnelProfilesPage","Tunnel profile count"));
    tools->addWidget(count);
    tools->addStretch();
    layout->addLayout(tools);

    cards_ = new ProfileCardList(this);
    cards_->view()->setObjectName("tunnelProfileList");
    ProfileCardList::Capabilities capabilities;
    capabilities.accessibleName=QCoreApplication::translate("TunnelProfilesPage","Tunnel profile cards");
    capabilities.emptyText=QCoreApplication::translate("TunnelProfilesPage","No tunnel profiles yet");
    capabilities.refresh=false;capabilities.selectCurrent=true;
    // 候选对比（更新变化）属于隧道能力：详情第 3 个页签展示新增网段/密钥变更。
    capabilities.reviewUpdate=true;
    cards_->setCapabilities(capabilities);
    layout->addWidget(cards_,1);

    connect(cards_,&ProfileCardList::renameRequested,controller_,&AppController::renameProfile);
    connect(cards_,&ProfileCardList::currentRequested,controller_,&AppController::selectWireGuardProfile);
    connect(cards_,&ProfileCardList::openRequested,this,&TunnelProfilesPage::openRequested);
    connect(cards_,&ProfileCardList::menuRequested,this,&TunnelProfilesPage::menuRequested);
    connect(cards_,&ProfileCardList::reviewUpdateRequested,this,&TunnelProfilesPage::reviewUpdateRequested);
    connect(cards_,&ProfileCardList::rowCountChanged,this,[this](int count) {
        if (auto* label=findChild<QLabel*>("tunnelProfileCollectionCount"))
            label->setText(QCoreApplication::translate("TunnelProfilesPage","Items: %1").arg(count));
    });
    connect(browse_,&QToolButton::clicked,this,[this] {
        const auto path=QFileDialog::getOpenFileName(this,QCoreApplication::translate("TunnelProfilesPage","Choose WireGuard profile"),{},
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
    // Repaint the current snapshot without restarting work.
    auto* language=new TranslationScope(this);language->bind(this,[this]{auto capabilities=cards_->capabilities();capabilities.accessibleName=QCoreApplication::translate("TunnelProfilesPage","Tunnel profile cards");capabilities.emptyText=QCoreApplication::translate("TunnelProfilesPage","No tunnel profiles yet");cards_->setCapabilities(capabilities);if(auto* label=findChild<QLabel*>("tunnelProfileCollectionCount"))label->setText(QCoreApplication::translate("TunnelProfilesPage","Items: %1").arg(controller_->wireGuardProfiles().size()));});
    refreshProfiles();
    syncAvailability();
}

void TunnelProfilesPage::refreshProfiles() {
    // 只把 WireGuard 数据集交给共享网格；订阅不在本页出现。
    cards_->setProfiles({},controller_->wireGuardProfiles());
    syncRunningState();
    if (auto* label=findChild<QLabel*>("tunnelProfileCollectionCount"))
        label->setText(QCoreApplication::translate("TunnelProfilesPage","Items: %1").arg(controller_->wireGuardProfiles().size()));
}

void TunnelProfilesPage::syncRunningState() {
    const auto link=controller_->tunnelLink();
    cards_->setWireGuardState(link&&link->session==LinkSession::Running?link->profileId:QString());
    cards_->model()->setWireGuardSelection(controller_->selectedWireGuardProfile());
}

void TunnelProfilesPage::syncAvailability() {
    const auto& state=controller_->state();
    const bool writable=!state.busy&&!state.readOnly&&!state.exiting;
    browse_->setEnabled(writable);
    paste_->setEnabled(writable);
    cards_->setWritable(writable);
}

void TunnelProfilesPage::focusImport() {
    findChild<QWidget*>("tunnelProfileImportRow")->show();
    browse_->setFocus(Qt::ShortcutFocusReason);
}

void TunnelProfilesPage::select(const QString& id) { cards_->select(id); }
void TunnelProfilesPage::setFeedback(const QString& text,const QString& tone) {
    if(!text.isEmpty())emit feedbackRequested(tone=="error"?Result::fail(text):Result::notice(text));
}
QString TunnelProfilesPage::currentId() const { return cards_->currentId(); }
int TunnelProfilesPage::scrollPosition() const { return cards_->scrollPosition(); }
void TunnelProfilesPage::restoreScroll(int position) { cards_->restoreScroll(position); }

} // namespace banapig
