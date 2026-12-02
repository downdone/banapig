// CONTRACT owner=ui layer=ui
// invariant: configuration cards retain object identity across reorder and refresh
// forbidden: automatic activation on selection or exposing source tokens on cards
// lifecycle: page observes Controller collections and emits explicit object commands
// tests: subscription_cards_ui, profile_navigation_ui
// spec: docs/architecture.md
#include "ProxyProfilesPage.h"
#include "TaskEmbedding.h"

#include "ElidedLabel.h"
#include "ImportSource.h"
#include "ProfileCardList.h"
#include "ProfileRowModel.h"
#include "UiIcons.h"
#include "UiTheme.h"
#include "WindowUiFactories.h"
#include "app/AppController.h"
#include <QDir>
#include <QDialog>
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
        if (event->type()==QEvent::FontChange) updatePrompt();
    }
private:
    void updatePrompt() {
        const auto full=QStringLiteral("粘贴订阅 URL，或拖拽 / 选择 YAML 文件");
        setPlaceholderText(width()>=fontMetrics().horizontalAdvance(full)+36
            ? full : QStringLiteral("订阅 URL 或 YAML 文件"));
    }
};
}

ProxyProfilesPage::ProxyProfilesPage(AppController* controller, QWidget* parent)
    : QWidget(parent), controller_(controller) {
    setObjectName("proxyProfilesPage");
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0,0,0,0);
    layout->setSpacing(UiTheme::Spacing2);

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
    importInput_->setAccessibleName("订阅地址或 YAML 文件路径");
    importInput_->setAccessibleDescription("粘贴订阅 URL 或 YAML 路径后按 Enter 导入");
    importInput_->setMaxLength(4096);
    importInput_->setClearButtonEnabled(true);
    importInput_->setAcceptDrops(false);
    fieldRow->addWidget(importInput_,1);
    browse_ = new QToolButton(field);
    browse_->setAccessibleName(QStringLiteral("选择 YAML 文件"));
    browse_->setAccessibleDescription(QStringLiteral("打开文件选择器，路径会预填到导入框"));
    browse_->setObjectName("proxyProfileBrowse");
    browse_->setProperty("quiet",true);
    browse_->setProperty("importKinds",QStringLiteral("url,yaml"));
    browse_->setToolTip(QStringLiteral("选择 YAML 文件"));
    browse_->setFocusPolicy(Qt::StrongFocus);
    browse_->setIcon(UiIcons::icon(UiIcons::Glyph::Folder,UiTheme::Secondary));
    browse_->setIconSize(QSize(design::ShadowrocketStyle::icons.nav,design::ShadowrocketStyle::icons.nav));
    fieldRow->addWidget(browse_);
    quickRow->addWidget(field,1);
    submit_ = WindowParts::button(QStringLiteral("导入"),WindowParts::ButtonTier::Primary);
    submit_->setObjectName("proxyProfileQuickSubmit");
    submit_->setAccessibleName(QStringLiteral("导入订阅或 YAML"));
    quickRow->addWidget(submit_);
    // 来源和下载选项在本页展开；隧道配置由其自己的工作区拥有。
    advanced_ = WindowParts::button(QStringLiteral("高级"));
    advanced_->setObjectName("importSubscription");
    advanced_->setAccessibleName(QStringLiteral("高级新增配置"));
    advanced_->setAccessibleDescription(QStringLiteral("在当前导入区域展开订阅、YAML 或节点链接选项"));
    advanced_->setLayoutDirection(Qt::RightToLeft);
    advanced_->setIconSize(QSize(design::ShadowrocketStyle::icons.small,design::ShadowrocketStyle::icons.small));
    advanced_->setIcon(UiIcons::icon(UiIcons::Glyph::ChevronDown,UiTheme::Secondary));
    quickRow->addWidget(advanced_);
    layout->addWidget(quick);

    // 页面级操作回执仍由宿主按 page=1 写这一处（状态矩阵登记为 proxyprofiles 的失败标记），
    // 因此回执不会因为影子页退役而落空。
    hint_ = new ElidedLabel(this);
    hint_->setObjectName("proxyProfileImportHint");
    hint_->setProperty("secondary",true);
    // P5 错误语义色：结果行复用既有 QSS 状态色规则（QLabel[cardState][tone]，与配置卡同源），
    // 失败/成功用同一套 token，不新增颜色字面量。
    hint_->setProperty("cardState",true);
    hint_->setAccessibleName(QStringLiteral("代理配置操作结果"));
    hint_->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);
    hint_->hide();
    layout->addWidget(hint_);

    auto* tools = new QHBoxLayout;
    tools->setSpacing(UiTheme::InlineGap2);
    auto* heading = new QLabel(QStringLiteral("已保存"),this);
    heading->setObjectName("proxyProfileCollectionHeading");
    tools->addWidget(heading);
    auto* count = new QLabel(this);
    count->setObjectName("proxyProfileCollectionCount");
    count->setProperty("secondary",true);
    count->setAccessibleName(QStringLiteral("代理配置数量"));
    tools->addWidget(count);
    tools->addStretch();
    // 排序（P2.4 从影子配置页迁移）：只对当前选中项做上移/下移，操作走 controller。
    order_ = new QToolButton(this);
    order_->setObjectName("profileOrder");
    order_->setText(QStringLiteral("排序"));
    order_->setToolTip(QStringLiteral("调整当前选中配置在列表中的位置"));
    order_->setAccessibleName(QStringLiteral("排序"));
    order_->setPopupMode(QToolButton::InstantPopup);
    order_->setFocusPolicy(Qt::StrongFocus);
    orderMenu_ = new QMenu(order_);
    orderMenu_->setObjectName("profileOrderMenu");
    order_->setMenu(orderMenu_);
    tools->addWidget(order_);
    // 批量更新（P2.4 从影子配置页迁移）：会中/多选/多项时可见，逐项结果由宿主对话框呈现。
    batch_ = WindowParts::button(QStringLiteral("更新全部…"));
    batch_->setObjectName("batchProfiles");
    tools->addWidget(batch_);
    layout->addLayout(tools);
    connect(orderMenu_,&QMenu::aboutToShow,this,&ProxyProfilesPage::syncOrderMenu);

    cards_ = new ProfileCardList(this);
    cards_->view()->setObjectName("proxyProfileList");
    ProfileCardList::Capabilities capabilities;
    capabilities.accessibleName=QStringLiteral("代理配置卡片");
    capabilities.emptyText=QStringLiteral("还没有代理配置");
    capabilities.refresh=true;
    capabilities.reviewUpdate=true;
    cards_->setCapabilities(capabilities);
    layout->addWidget(cards_,1);

    connect(cards_,&ProfileCardList::openRequested,this,&ProxyProfilesPage::openRequested);
    connect(cards_,&ProfileCardList::menuRequested,this,&ProxyProfilesPage::menuRequested);
    connect(cards_,&ProfileCardList::reviewUpdateRequested,this,&ProxyProfilesPage::reviewUpdateRequested);
    connect(cards_,&ProfileCardList::refreshRequested,this,&ProxyProfilesPage::refreshRequested);
    connect(cards_,&ProfileCardList::rowCountChanged,this,[this](int count) {
        if (auto* label=findChild<QLabel*>("proxyProfileCollectionCount"))
            label->setText(QStringLiteral("%1 个").arg(count));
        syncBatchActions();
    });
    connect(cards_->view()->selectionModel(),&QItemSelectionModel::selectionChanged,
            this,&ProxyProfilesPage::syncBatchActions);

    connect(browse_,&QToolButton::clicked,this,[this] {
        const auto path=QFileDialog::getOpenFileName(this,QStringLiteral("选择 YAML 配置"),{},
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
    connect(batch_,&QPushButton::clicked,this,&ProxyProfilesPage::batchRequested);
    connect(controller_,&AppController::profilesChanged,this,&ProxyProfilesPage::refreshProfiles);
    connect(controller_,&AppController::stateChanged,this,&ProxyProfilesPage::syncAvailability);
    connect(controller_,&AppController::profileBatchChanged,this,&ProxyProfilesPage::syncBatchActions);
    connect(controller_,&AppController::operationFinished,this,
            [this](bool ok,const QString& message,OperationId operation) {
        if (!importPending_ || operation!=OperationId::ProfileImport) return;
        importPending_=false;
        if (ok) {
            importInput_->clear();
            // 新导入的配置自动成为当前项（与旧配置页一致），右栏动作立即作用于它。
            if (!controller_->profiles().isEmpty()) cards_->select(controller_->profiles().back().id);
            setFeedback(QStringLiteral("代理配置已导入"),QStringLiteral("success"));
        }
        else setFeedback(message,QStringLiteral("error"));
        syncAvailability();
    });
    refreshProfiles();
    syncAvailability();
}

void ProxyProfilesPage::refreshProfiles() {
    // 只把 mihomo 数据集交给共享网格；隧道配置不在本页出现。
    cards_->setProfiles(controller_->profiles(),{});
    cards_->setState(controller_->state().activeProfile,controller_->state().ready);
    const int count=controller_->profiles().size();
    if (auto* label=findChild<QLabel*>("proxyProfileCollectionCount"))
        label->setText(QStringLiteral("%1 个").arg(count));
    order_->setVisible(count>1);
    syncBatchActions();
}

void ProxyProfilesPage::syncOrderMenu() {
    const int row=cards_->view()->currentIndex().isValid()?cards_->view()->currentIndex().row():-1;
    const auto& state=controller_->state();
    const bool writable=!state.busy&&!state.readOnly&&!state.exiting;
    const QString id=row>=0?cards_->view()->model()->index(row,0).data(ProfileRowModel::ProfileId).toString():QString();
    const int rows=cards_->view()->model()->rowCount();
    orderMenu_->clear();
    auto* up=orderMenu_->addAction(QStringLiteral("上移"));
    auto* down=orderMenu_->addAction(QStringLiteral("下移"));
    up->setEnabled(writable&&row>0);
    down->setEnabled(writable&&row>=0&&row+1<rows);
    connect(up,&QAction::triggered,this,[this,id] { if (!id.isEmpty()) controller_->moveProfile(id,-1); });
    connect(down,&QAction::triggered,this,[this,id] { if (!id.isEmpty()) controller_->moveProfile(id,1); });
}

void ProxyProfilesPage::syncBatchActions() {
    const auto& state=controller_->state();
    const bool active=controller_->profileBatch().value("active").toBool();
    const auto scope=batchScope();
    if (batch_->isVisible()!=(active||scope.selected||scope.ids.size()>1))
        batch_->setVisible(active||scope.selected||scope.ids.size()>1);
    batch_->setEnabled(!state.exiting&&(active||(!state.busy&&!state.readOnly&&!scope.ids.isEmpty())));
    batch_->setText(active?QStringLiteral("查看更新进度…"):scope.selected
        ?(scope.ids.isEmpty()?QStringLiteral("更新所选…"):QStringLiteral("更新所选 %1 项…").arg(scope.ids.size()))
        :QStringLiteral("更新全部…"));
    const auto hint=active?QStringLiteral("查看进行中的批量更新，可停止后续项。")
        :scope.ids.isEmpty()?QStringLiteral("所选配置没有可更新的来源。")
        :QStringLiteral("可更新 %1 项。").arg(scope.ids.size())
            +(scope.skipped?QStringLiteral("跳过 %1 项无来源快照。").arg(scope.skipped):QString());
    batch_->setToolTip(hint);
    batch_->setAccessibleDescription(hint);
    batch_->setAccessibleName(batch_->text());
}

ProxyProfilesPage::BatchScope ProxyProfilesPage::batchScope() const {
    const auto selection=selectedIds();
    const QSet<QString> selected(selection.cbegin(),selection.cend());
    BatchScope scope;
    scope.selected=selected.size()>1;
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
    submit_->setText(importPending_?QStringLiteral("导入中…"):QStringLiteral("导入"));
    cards_->setWritable(writable);
    syncBatchActions();
}

void ProxyProfilesPage::setFeedback(const QString& text, const QString& tone, const QString& details) {
    hint_->setText(text);
    hint_->setToolTip(details.isEmpty()?text:details);
    if (hint_->property("tone").toString()!=tone) {
        hint_->setProperty("tone",tone);
        hint_->style()->unpolish(hint_);
        hint_->style()->polish(hint_);
    }
    hint_->setVisible(!text.isEmpty());
}

void ProxyProfilesPage::showInlineImport(QDialog* editor) {
    if (!editor) return;
    auto* quick=findChild<QWidget*>("proxyProfileQuickImport");
    embedTaskEditor(editor,this);
    editor->setMaximumWidth(QWIDGETSIZE_MAX);
    editor->setSizePolicy(QSizePolicy::Preferred,QSizePolicy::Preferred);
    if (editor->layout()) {
        editor->layout()->setContentsMargins(0,0,0,0);
    }
    static_cast<QVBoxLayout*>(layout())->insertWidget(1,editor);
    if (quick) quick->hide();
    cards_->setMinimumHeight(qMax(UiTheme::MinimumTarget,cards_->view()->sizeHintForRow(0))+UiTheme::Spacing3);
    connect(editor,&QDialog::finished,this,[this,editor,quick] {
        editor->hide();
        layout()->removeWidget(editor);
        cards_->setMinimumHeight(0);
        if (quick) quick->show();
        focusImport();
    });
    editor->show();
    editor->setFocus(Qt::OtherFocusReason);
}

void ProxyProfilesPage::focusImport() {
    importInput_->setFocus(Qt::ShortcutFocusReason);
}

void ProxyProfilesPage::prefillImport(const QString& text) {
    if (text.isEmpty()) return;
    importInput_->setText(text);
    importInput_->setFocus(Qt::ShortcutFocusReason);
}

QString ProxyProfilesPage::importText() const {
    return importInput_->text().trimmed();
}

void ProxyProfilesPage::importFile(const QString& path) {
    const auto& state=controller_->state();
    if (importPending_||path.isEmpty()||state.busy||state.readOnly||state.exiting) return;
    // 拖放或「判定为 mihomo 的文件」：与页内导入共用同一 pending 与回执。
    importPending_=true;
    setFeedback(QStringLiteral("正在导入代理配置…"));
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
    const auto source=classifyImport(text);
    // 代理页只收订阅 URL 与 YAML：`.conf` 等其它本地文件即使粘进输入框也不导入。
    const auto suffix=source.remote?QString():QFileInfo(source.value).suffix().toLower();
    const bool yaml=!source.remote&&(suffix==QStringLiteral("yaml")||suffix==QStringLiteral("yml"));
    if (source.value.isEmpty() || (!source.remote&&!yaml)) {
        setFeedback(QStringLiteral("代理配置只支持订阅 URL 或 YAML 文件"),QStringLiteral("error"));
        return;
    }
    importPending_=true;
    setFeedback(QStringLiteral("正在导入代理配置…"));
    syncAvailability();
    if (source.remote) controller_->importUrl({},QUrl(source.value));
    else controller_->importFile({},source.value);
}

} // namespace banapig
