// CONTRACT owner=ui layer=ui
// invariant: configuration cards retain object identity across reorder and refresh
// forbidden: activation on programmatic list selection or exposing source tokens on cards
// lifecycle: page observes Controller collections and emits explicit object commands
// tests: subscription_cards_ui, profile_navigation_ui
// spec: docs/architecture.md
#include "common/TranslationScope.h"
#include <QCoreApplication>
#include "UiText.h"
#include "ProxyProfilesPage.h"

#include "ImportSource.h"
#include "ProfileCardList.h"
#include "ProfileCollectionTools.h"
#include "ProfileRowModel.h"
#include "UiIcons.h"
#include "UiTheme.h"
#include "WindowUiFactories.h"
#include "app/AppController.h"
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QItemSelectionModel>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QPushButton>
#include <QSet>
#include <QStyle>
#include <QTimer>
#include <QToolButton>
#include <QUrl>
#include <QVBoxLayout>

namespace banapig {
namespace {
// 页内导入框：窄宽度时用短提示，避免把「粘贴订阅地址」截成半句。
class ProxyImportInput final : public QLineEdit {
public:
    using QLineEdit::QLineEdit;
protected:
    void resizeEvent(QResizeEvent* event) override {
        QLineEdit::resizeEvent(event);
        updatePrompt();
    }
    void changeEvent(QEvent* event) override {
        QLineEdit::changeEvent(event);
        if (event->type()==QEvent::FontChange||event->type()==QEvent::LanguageChange) updatePrompt();
    }
private:
    void updatePrompt() {
        const auto full=QCoreApplication::translate("ProxyProfilesPage","Paste a subscription URL, or drop / choose a YAML file");
        setPlaceholderText(width()>=fontMetrics().horizontalAdvance(full)+36
            ? full : QCoreApplication::translate("ProxyProfilesPage","Subscription URL or YAML file"));
    }
};
}

ProxyProfilesPage::ProxyProfilesPage(AppController* controller, QWidget* parent)
    : QWidget(parent), controller_(controller) {
    setObjectName("proxyProfilesPage");
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0,0,0,0);
    UiTheme::bindSpacing(layout,UiTheme::LayoutRhythm::Rows);

    // 导入入口：URL 或本地 YAML。没有 .conf 选择，也没有粘贴框。
    auto* quick = new QWidget(this);
    quick->setObjectName("proxyProfileQuickImport");
    quick->setAttribute(Qt::WA_StyledBackground);
    auto* quickRow = new QHBoxLayout(quick);
    quickRow->setContentsMargins(0,0,0,0);
    quickRow->setSpacing(UiTheme::Spacing2);
    auto* field = new QWidget(quick);
    field->setObjectName("proxyProfileImportField");
    field->setAttribute(Qt::WA_StyledBackground);
    auto* fieldRow = new QHBoxLayout(field);
    fieldRow->setContentsMargins(UiTheme::Spacing2,0,UiTheme::Spacing2,0);
    fieldRow->setSpacing(UiTheme::Spacing2);
    auto* link = new QLabel(field);
    link->setObjectName("proxyProfileImportLink");
    link->setFixedSize(design::ShadowrocketStyle::icons.body,design::ShadowrocketStyle::icons.body);
    link->setPixmap(UiIcons::icon(UiIcons::Glyph::Link,UiTheme::Brand)
        .pixmap(design::ShadowrocketStyle::icons.body,design::ShadowrocketStyle::icons.body));
    fieldRow->addWidget(link);
    importInput_ = new ProxyImportInput(field);
    importInput_->setObjectName("proxyProfileImportInput");
    UiText::set(importInput_,"accessibleName",localized("ProxyProfilesPage","Subscription URL or YAML file path"));
    UiText::set(importInput_,"accessibleDescription",localized("ProxyProfilesPage","Paste a subscription URL or YAML path and press Enter to import"));
    importInput_->setMaxLength(4096);
    importInput_->setClearButtonEnabled(true);
    importInput_->setAcceptDrops(false);
    fieldRow->addWidget(importInput_,1);
    browse_ = new QToolButton(field);
    UiText::set(browse_,"accessibleName",localized("ProxyProfilesPage","Choose YAML file"));
    UiText::set(browse_,"accessibleDescription",localized("ProxyProfilesPage","Open a file picker and fill the import field with the path"));
    browse_->setObjectName("proxyProfileBrowse");
    WindowParts::applyButtonTier(browse_,WindowParts::ButtonTier::Quiet);
    browse_->setProperty("importKinds",QStringLiteral("url,yaml"));
    UiText::set(browse_,"toolTip",localized("ProxyProfilesPage","Choose YAML file"));
    browse_->setFocusPolicy(Qt::StrongFocus);
    browse_->setIcon(UiIcons::icon(UiIcons::Glyph::Folder,UiTheme::Secondary));
    browse_->setIconSize(QSize(design::ShadowrocketStyle::icons.nav,design::ShadowrocketStyle::icons.nav));
    fieldRow->addWidget(browse_);
    quickRow->addWidget(field,1);
    submit_ = WindowParts::button(localized("ProxyProfilesPage","Import"),WindowParts::ButtonTier::Primary);
    submit_->setObjectName("proxyProfileQuickSubmit");
    UiText::set(submit_,"accessibleName",localized("ProxyProfilesPage","Import subscription or YAML"));
    quickRow->addWidget(submit_);
    // 高级来源与下载选项在独立紧凑弹窗中编辑。
    advanced_ = WindowParts::button(localized("ProxyProfilesPage","New"),WindowParts::ButtonTier::Quiet);
    advanced_->setObjectName("importSubscription");
    UiText::set(advanced_,"accessibleName",localized("ProxyProfilesPage","Advanced profile import"));
    UiText::set(advanced_,"accessibleDescription",localized("ProxyProfilesPage","Open advanced import to set the source, name and download route"));
    quickRow->addWidget(advanced_);
    layout->addWidget(quick);

    auto* tools = new QHBoxLayout;
    tools->setSpacing(UiTheme::InlineGap2);
    auto* heading = UiText::label(localized("ProxyProfilesPage","Saved"),this);
    heading->setObjectName("proxyProfileCollectionHeading");UiTheme::applyTextRole(heading,UiTheme::TextRole::Section);
    tools->addWidget(heading);
    auto* count = new QLabel(this);
    count->setObjectName("proxyProfileCollectionCount");UiTheme::applyTextRole(count,UiTheme::TextRole::Caption);
    count->setProperty("secondary",true);
    UiText::set(count,"accessibleName",localized("ProxyProfilesPage","Proxy profile count"));
    tools->addWidget(count);
    tools->addStretch();
    collectionTools_ = new ProfileCollectionTools(this);
    tools->addWidget(collectionTools_);
    auto* common=WindowParts::button(localized("ProxyProfilesPage","General proxy options"),WindowParts::ButtonTier::Quiet);
    common->setObjectName("profileCommonOptions");
    UiText::set(common,"toolTip",localized("ProxyProfilesPage","Ports, test URL and local proxy options"));
    common->setIcon(UiIcons::icon(UiIcons::Glyph::Sliders,UiTheme::Secondary));
    tools->addWidget(common);
    connect(common,&QPushButton::clicked,this,&ProxyProfilesPage::commonOptionsRequested);
    // 批量更新（P2.4 从影子配置页迁移）：会中/多选/多项时可见，逐项结果由宿主对话框呈现。
    batch_ = WindowParts::button(localized("ProxyProfilesPage","Update all…"));
    batch_->setObjectName("batchProfiles");
    tools->addWidget(batch_);
    auto* finishSelection=WindowParts::button(localized("ProxyProfilesPage","Done"),WindowParts::ButtonTier::Quiet);finishSelection->setObjectName("finishProfileSelection");finishSelection->hide();
    tools->addWidget(finishSelection);
    layout->addLayout(tools);

    cards_ = new ProfileCardList(this);
    cards_->view()->setObjectName("proxyProfileList");
    ProfileCardList::Capabilities capabilities;
    capabilities.accessibleName=QCoreApplication::translate("ProxyProfilesPage","Proxy profile cards");
    capabilities.emptyText=QCoreApplication::translate("ProxyProfilesPage","No proxy profiles yet");
    capabilities.selectCurrent=true;capabilities.batchSelection=true;capabilities.reorder=true;
    capabilities.refresh=true;
    capabilities.reviewUpdate=true;
    cards_->setCapabilities(capabilities);
    layout->addWidget(cards_,1);

    connect(cards_,&ProfileCardList::reorderRequested,controller_,&AppController::reorderProfiles);
    connect(cards_,&ProfileCardList::renameRequested,controller_,&AppController::renameProfile);
    connect(cards_,&ProfileCardList::currentRequested,this,&ProxyProfilesPage::currentRequested);
    connect(cards_,&ProfileCardList::openRequested,this,&ProxyProfilesPage::openRequested);
    connect(cards_,&ProfileCardList::menuRequested,this,&ProxyProfilesPage::menuRequested);
    connect(cards_,&ProfileCardList::reviewUpdateRequested,this,&ProxyProfilesPage::reviewUpdateRequested);
    connect(cards_,&ProfileCardList::refreshRequested,this,&ProxyProfilesPage::refreshRequested);
    connect(cards_,&ProfileCardList::rowCountChanged,this,[this](int count) {
        if (auto* label=findChild<QLabel*>("proxyProfileCollectionCount"))
            label->setText(QCoreApplication::translate("ProxyProfilesPage","Items: %1").arg(count));
        syncBatchActions();
    });
    connect(cards_->view()->selectionModel(),&QItemSelectionModel::selectionChanged,
            this,&ProxyProfilesPage::syncBatchActions);

    connect(browse_,&QToolButton::clicked,this,[this] {
        const auto path=QFileDialog::getOpenFileName(this,QCoreApplication::translate("ProxyProfilesPage","Choose YAML profile"),{},
                                                     QStringLiteral("YAML (*.yaml *.yml)"));
        if (!path.isEmpty()) prefillImport(QDir::toNativeSeparators(path));
    });
    connect(submit_,&QPushButton::clicked,this,&ProxyProfilesPage::submitImport);
    connect(importInput_,&QLineEdit::returnPressed,this,&ProxyProfilesPage::submitImport);
    connect(importInput_,&QLineEdit::textChanged,this,[this](const QString&) {
        if (importInput_->echoMode()!=QLineEdit::Normal) importInput_->setEchoMode(QLineEdit::Normal);
        syncAvailability();
    });
    connect(advanced_,&QPushButton::clicked,this,&ProxyProfilesPage::advancedImportRequested);
    connect(batch_,&QPushButton::clicked,this,[this] {
        if(controller_->profileBatch().value("active").toBool())emit batchRequested();
        else { const auto scope=batchScope();if(!scope.ids.isEmpty())controller_->updateProfilesBatch(scope.ids); }
    });
    connect(cards_,&ProfileCardList::batchModeChanged,this,&ProxyProfilesPage::syncBatchActions);
    connect(finishSelection,&QPushButton::clicked,this,[this] {cards_->setBatchMode(false);});
    connect(controller_,&AppController::profilesChanged,this,&ProxyProfilesPage::refreshProfiles);
    connect(controller_,&AppController::stateChanged,this,&ProxyProfilesPage::syncAvailability);
    connect(controller_,&AppController::profileBatchChanged,this,&ProxyProfilesPage::syncBatchActions);
    connect(controller_,&AppController::operationFinished,this,
            [this](bool ok,const QString&,OperationId operation) {
        if (!importPending_ || operation!=OperationId::ProfileImport) return;
        importPending_=false;
        if (ok) {
            importInput_->clear();
            // 只恢复浏览焦点；当前订阅由Controller决定，导入不抢占已有选择。
            if (!controller_->profiles().isEmpty()) cards_->select(controller_->profiles().back().id);

        }

        syncAvailability();
    });
    // Repaint the current snapshot without restarting work.
    auto* language=new TranslationScope(this);language->bind(this,[this]{auto capabilities=cards_->capabilities();capabilities.accessibleName=QCoreApplication::translate("ProxyProfilesPage","Proxy profile cards");capabilities.emptyText=QCoreApplication::translate("ProxyProfilesPage","No proxy profiles yet");cards_->setCapabilities(capabilities);syncBatchActions();});
    refreshProfiles();
    syncAvailability();
}

void ProxyProfilesPage::refreshProfiles() {
    // 只把 mihomo 数据集交给共享网格；隧道配置不在本页出现。
    cards_->setProfiles(controller_->profiles(),{});
    cards_->setState(controller_->state().activeProfile,controller_->state().ready);
    const int count=controller_->profiles().size();
    if (auto* label=findChild<QLabel*>("proxyProfileCollectionCount"))
        label->setText(QCoreApplication::translate("ProxyProfilesPage","Items: %1").arg(count));
    syncBatchActions();
}

void ProxyProfilesPage::syncBatchActions() {
    if(auto* finish=findChild<QPushButton*>("finishProfileSelection"))finish->setVisible(cards_->batchMode());
    if(auto* heading=findChild<QLabel*>("proxyProfileCollectionHeading"))UiText::set(heading,"text",cards_->batchMode()?localized("ProxyProfilesPage","Manage selection"):localized("Navigation","Proxy"));
    if(auto* count=findChild<QLabel*>("proxyProfileCollectionCount"))count->setText(cards_->batchMode()?QCoreApplication::translate("ProxyProfilesPage","%1 selected").arg(cards_->selectedIds().size()):QCoreApplication::translate("ProxyProfilesPage","Items: %1").arg(controller_->profiles().size()));
    const auto& state=controller_->state();
    const bool active=controller_->profileBatch().value("active").toBool();
    const auto scope=batchScope();
    batch_->setVisible(active||cards_->batchMode());
    batch_->setEnabled(!state.exiting&&(active||(!state.busy&&!state.readOnly&&!scope.ids.isEmpty())));
    UiText::set(batch_,"text",LocalizedText::literal(active?QCoreApplication::translate("ProxyProfilesPage","View update progress…"):scope.selected
        ?(scope.ids.isEmpty()?QCoreApplication::translate("ProxyProfilesPage","Update selected…"):QCoreApplication::translate("ProxyProfilesPage","Update %1 selected…").arg(scope.ids.size()))
        :QCoreApplication::translate("ProxyProfilesPage","Update all…")));
    const auto hint=active?QCoreApplication::translate("ProxyProfilesPage","View the batch update in progress; remaining items can be stopped.")
        :scope.ids.isEmpty()?QCoreApplication::translate("ProxyProfilesPage","The selected profiles have no updatable sources.")
        :QCoreApplication::translate("ProxyProfilesPage","Items that can be updated: %1.").arg(scope.ids.size())
            +(scope.skipped?" "+QCoreApplication::translate("ProxyProfilesPage","Snapshots skipped (no sources): %1.").arg(scope.skipped):QString());
    batch_->setToolTip(hint);
    batch_->setAccessibleDescription(hint);
    batch_->setAccessibleName(batch_->text());
}

ProxyProfilesPage::BatchScope ProxyProfilesPage::batchScope() const {
    const auto selection=selectedIds();
    const QSet<QString> selected(selection.cbegin(),selection.cend());
    BatchScope scope;
    scope.selected=cards_->batchMode();
    for (const auto& profile:controller_->profiles()) {
        if (scope.selected&&!selected.contains(profile.id)) continue;
        if (profile.source.isEmpty()) ++scope.skipped;
        else scope.ids.append(profile.id);
    }
    return scope;
}

void ProxyProfilesPage::syncAvailability() {
    const auto& state=controller_->state();
    const bool writable=!state.busy&&!state.readOnly&&!state.exiting;
    const bool enabled=writable&&!importPending_;
    importInput_->setReadOnly(!enabled);
    browse_->setEnabled(enabled);
    submit_->setEnabled(enabled&&!importInput_->text().trimmed().isEmpty());
    advanced_->setEnabled(enabled);
    UiText::set(submit_,"text",importPending_?localized("ProxyProfilesPage","Importing…"):localized("ProxyProfilesPage","Import"));
    cards_->setState(state.activeProfile,state.ready);
    cards_->model()->setUpdatingProfile(controller_->profileUpdateId());
    cards_->setWritable(writable);
    syncBatchActions();
}

void ProxyProfilesPage::setFeedback(const QString& text, const QString& tone, const QString& details) {
    Q_UNUSED(details);
    if (!text.isEmpty()) emit feedbackRequested(tone=="error"?Result::fail(text):Result::notice(text));
}

void ProxyProfilesPage::focusImport() {
    findChild<QWidget*>("proxyProfileQuickImport")->show();
    importInput_->setFocus(Qt::ShortcutFocusReason);
}

void ProxyProfilesPage::prefillImport(const QString& text) {
    if (text.isEmpty()) return;
    importInput_->setText(text);
    focusImport();
}

QString ProxyProfilesPage::importText() const {
    return importInput_->text().trimmed();
}

void ProxyProfilesPage::importFile(const QString& path) {
    const auto& state=controller_->state();
    if (importPending_||path.isEmpty()||state.busy||state.readOnly||state.exiting) return;
    // 拖放或「判定为 mihomo 的文件」：与页内导入共用同一 pending 与回执。
    importPending_=true;
    syncAvailability();
    controller_->importFile({},path);
}

QString ProxyProfilesPage::currentId() const { return cards_->currentId(); }
QStringList ProxyProfilesPage::selectedIds() const { return cards_->selectedIds(); }
void ProxyProfilesPage::select(const QString& id) { cards_->select(id); }
int ProxyProfilesPage::scrollPosition() const { return cards_->scrollPosition(); }
void ProxyProfilesPage::restoreScroll(int position) { cards_->restoreScroll(position); }

void ProxyProfilesPage::submitImport() {
    const auto& state=controller_->state();
    if (importPending_ || state.busy || state.readOnly || state.exiting) return;
    const auto text=importInput_->text().trimmed();
    if (text.isEmpty()) return;
    const bool nodes=isNodeImport(text);
    const auto source=classifyImport(text);
    // 代理页只收订阅 URL 与 YAML：`.conf` 等其它本地文件即使粘进输入框也不导入。
    const auto suffix=source.remote?QString():QFileInfo(source.value).suffix().toLower();
    const bool yaml=!source.remote&&(suffix==QStringLiteral("yaml")||suffix==QStringLiteral("yml"));
    if (!nodes&&(source.value.isEmpty() || (!source.remote&&!yaml))) {
        emit feedbackRequested(Result::fail(localized("ProxyProfilesPage","Proxy profiles support subscription URLs or YAML files only")));
        return;
    }
    importPending_=true;
    syncAvailability();
    if(nodes)controller_->importNodeLinks({},text);
    else if (source.remote) { DownloadPolicy policy;policy.route="auto";policy.timeoutSeconds=90;controller_->importUrl({},QUrl(source.value),policy); }
    else controller_->importFile({},source.value);
}

} // namespace banapig
