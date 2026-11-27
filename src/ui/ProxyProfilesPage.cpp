#include "ProxyProfilesPage.h"

#include "ElidedLabel.h"
#include "ImportSource.h"
#include "ProfileCardList.h"
#include "UiIcons.h"
#include "UiTheme.h"
#include "WindowUiFactories.h"
#include "app/AppController.h"
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QTimer>
#include <QToolButton>
#include <QUrl>
#include <QVBoxLayout>

namespace mlash {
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
        const auto full=QStringLiteral("粘贴订阅 URL，或选择 YAML 文件");
        setPlaceholderText(width()>=fontMetrics().horizontalAdvance(full)+36
            ? full : QStringLiteral("订阅 URL 或 YAML 文件"));
    }
};
}

ProxyProfilesPage::ProxyProfilesPage(AppController* controller, QWidget* parent)
    : QWidget(parent), controller_(controller) {
    setObjectName("proxyProfilesPage");
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(UiTheme::Spacing2,UiTheme::Spacing3,UiTheme::Spacing2,UiTheme::Spacing4);
    layout->setSpacing(UiTheme::Spacing2);

    // 导入入口：URL 或本地 YAML。没有 .conf 选择，也没有粘贴框。
    auto* quick = new QWidget(this);
    quick->setObjectName("proxyProfileQuickImport");
    quick->setAttribute(Qt::WA_StyledBackground);
    auto* quickRow = new QHBoxLayout(quick);
    quickRow->setContentsMargins(UiTheme::Spacing3,UiTheme::Spacing2,UiTheme::Spacing3,UiTheme::Spacing2);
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
    importInput_->setMaxLength(4096);
    importInput_->setClearButtonEnabled(true);
    importInput_->setAcceptDrops(false);
    fieldRow->addWidget(importInput_,1);
    browse_ = new QToolButton(field);
    browse_->setAccessibleName(QStringLiteral("选择 YAML 文件"));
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
    layout->addWidget(quick);

    hint_ = new ElidedLabel(this);
    hint_->setObjectName("proxyProfileImportHint");
    hint_->setProperty("secondary",true);
    hint_->setAccessibleName(QStringLiteral("代理配置导入结果"));
    hint_->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);
    hint_->hide();
    layout->addWidget(hint_);

    auto* tools = new QHBoxLayout;
    tools->setSpacing(UiTheme::InlineGap2);
    auto* heading = new QLabel(QStringLiteral("代理配置"),this);
    heading->setObjectName("proxyProfileCollectionHeading");
    tools->addWidget(heading);
    auto* count = new QLabel(this);
    count->setObjectName("proxyProfileCollectionCount");
    count->setProperty("secondary",true);
    count->setAccessibleName(QStringLiteral("代理配置数量"));
    tools->addWidget(count);
    tools->addStretch();
    layout->addLayout(tools);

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
    });

    connect(browse_,&QToolButton::clicked,this,[this] {
        const auto path=QFileDialog::getOpenFileName(this,QStringLiteral("选择 YAML 配置"),{},
                                                     QStringLiteral("YAML (*.yaml *.yml)"));
        if (!path.isEmpty()) importInput_->setText(QDir::toNativeSeparators(path));
    });
    connect(submit_,&QPushButton::clicked,this,&ProxyProfilesPage::submitImport);
    connect(importInput_,&QLineEdit::returnPressed,this,&ProxyProfilesPage::submitImport);
    connect(importInput_,&QLineEdit::textChanged,this,[this](const QString&) {
        if (importInput_->echoMode()!=QLineEdit::Normal) importInput_->setEchoMode(QLineEdit::Normal);
        syncAvailability();
    });
    connect(controller_,&AppController::profilesChanged,this,&ProxyProfilesPage::refreshProfiles);
    connect(controller_,&AppController::stateChanged,this,&ProxyProfilesPage::syncAvailability);
    connect(controller_,&AppController::operationFinished,this,
            [this](bool ok,const QString& message,OperationId operation) {
        if (!importPending_ || operation!=OperationId::ProfileImport) return;
        importPending_=false;
        if (ok) { importInput_->clear(); setHint(QStringLiteral("代理配置已导入")); }
        else setHint(message);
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
}

void ProxyProfilesPage::syncAvailability() {
    const auto& state=controller_->state();
    const bool writable=!state.busy&&!state.readOnly&&!state.exiting;
    const bool enabled=writable&&!importPending_;
    importInput_->setReadOnly(!enabled);
    browse_->setEnabled(enabled);
    submit_->setEnabled(enabled&&!importInput_->text().trimmed().isEmpty());
    submit_->setText(importPending_?QStringLiteral("导入中…"):QStringLiteral("导入"));
    cards_->setWritable(writable);
}

void ProxyProfilesPage::setHint(const QString& text) {
    hint_->setText(text);
    hint_->setToolTip(text);
    hint_->setVisible(!text.isEmpty());
}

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
        setHint(QStringLiteral("代理配置只支持订阅 URL 或 YAML 文件"));
        return;
    }
    importPending_=true;
    setHint(QStringLiteral("正在导入代理配置…"));
    syncAvailability();
    if (source.remote) controller_->importUrl({},QUrl(source.value));
    else controller_->importFile({},source.value);
}

} // namespace mlash