#include "WindowUiFactories.h"
#include "ImportDialog.h"
#include "DownloadPolicyEditor.h"
#include "app/AppController.h"
#include "ElidedLabel.h"
#include "NodeLinksEditor.h"
#include "DialogDraftGuard.h"
#include <QTabWidget>
#include <QTabBar>
#include <QLineEdit>
#include <QLabel>
#include <QPushButton>
#include <QDialogButtonBox>
#include <QCheckBox>
#include <QToolButton>
#include <QPlainTextEdit>
#include <QButtonGroup>
#include <QCloseEvent>
#include <QFileDialog>
#include <QFormLayout>
#include <QVBoxLayout>
#include <QUrl>
#include <QScrollArea>

namespace mlash {
namespace {
// Hidden source forms must not dictate the current source's height.
class ImportSourceTabs final : public QTabWidget {
public:
    ImportSourceTabs() { connect(this,&QTabWidget::currentChanged,this,[this] { fitCurrent(); }); }
    void fitCurrent() {
        for (int i=0;i<count();++i) widget(i)->setSizePolicy(QSizePolicy::Ignored,i==currentIndex()?QSizePolicy::Preferred:QSizePolicy::Ignored);
        updateGeometry();
    }
    QSize sizeHint() const override { return sourceSize(false); }
    QSize minimumSizeHint() const override { return sourceSize(true); }
private:
    QSize sourceSize(bool minimum) const {
        const auto* page=currentWidget(); const auto content=page?(minimum?page->minimumSizeHint():page->sizeHint()):QSize();
        const auto tabs=tabBar()->sizeHint(); return {qMax(content.width()+8,tabs.width()),qMax(0,content.height())+tabs.height()+8};
    }
};
}
ImportDialog::ImportDialog(QWidget* parent) : TaskDialog(parent) {
    setWindowTitle("添加订阅 · Mlash"); setObjectName("importDialog"); resize(520, 460); setMinimumSize(420,340);
    auto* outer = new QVBoxLayout(this); WindowParts::dialogInsets(outer);  outer->setSpacing(UiTheme::InlineGap2);
    auto* title = new QLabel("添加订阅"); title->setObjectName("dialogTitle"); outer->addWidget(title);
    auto* scroll=new QScrollArea; scroll->setObjectName("importScroll"); scroll->setWidgetResizable(true); scroll->setFrameShape(QFrame::NoFrame); auto* body=new QWidget; body->setObjectName("importBody"); auto* layout=new QVBoxLayout(body); layout->setContentsMargins(0,0,0,0); layout->setSpacing(UiTheme::InlineGap2); scroll->setWidget(body); outer->addWidget(scroll,1);
    tabs_ = new ImportSourceTabs; tabs_->setObjectName("importTabs");
    auto* urlPage = new QWidget; urlPage->setObjectName("importSource"); urlPage->setAttribute(Qt::WA_StyledBackground, true); auto* urlForm = new QVBoxLayout(urlPage);
    urlForm->addWidget(new QLabel("订阅地址")); url_ = new QLineEdit; url_->setObjectName("subscriptionUrl");
    url_->setPlaceholderText("https://example.com/subscription"); url_->setClearButtonEnabled(true); url_->setEchoMode(QLineEdit::Normal);
    urlForm->addWidget(url_); auto* show = new QCheckBox("隐藏地址"); urlForm->addWidget(show);
    connect(show, &QCheckBox::toggled, this, [this](bool hidden) { url_->setEchoMode(hidden ? QLineEdit::Password : QLineEdit::Normal); });
    auto* filePage = new QWidget; filePage->setObjectName("importSource"); filePage->setAttribute(Qt::WA_StyledBackground, true); auto* fileLayout = new QVBoxLayout(filePage); fileLayout->addWidget(new QLabel("配置文件"));
    auto* fileRow = new QHBoxLayout; file_ = new QLineEdit; file_->setObjectName("subscriptionFile"); file_->setPlaceholderText("选择 YAML 或 WireGuard CONF"); file_->setClearButtonEnabled(true);
    fileRow->addWidget(file_, 1); auto* browse = WindowParts::button("浏览…"); browse->setAutoDefault(false); fileRow->addWidget(browse); fileLayout->addLayout(fileRow);
    connect(browse, &QPushButton::clicked, this, [this] { const auto path = QFileDialog::getOpenFileName(this, "选择配置", {}, "配置文件 (*.yaml *.yml *.conf)"); if (!path.isEmpty()) file_->setText(path); });
    urlForm->addStretch(1); fileLayout->addStretch(1); tabs_->addTab(urlPage, "订阅链接"); tabs_->addTab(filePage, "配置文件"); links_=new NodeLinksEditor(nullptr); tabs_->addTab(links_,"节点链接");
    // 显式类型：高级导入在 mihomo 与 WireGuard 之间切换；默认只显示 mihomo。
    typeRow_ = new QWidget;
    auto* typeLayout = new QHBoxLayout(typeRow_); typeLayout->setContentsMargins(0,0,0,0);
    typeLayout->addWidget(new QLabel("类型"));
    auto* mihomoType = new QToolButton; mihomoType->setObjectName("importTypeMihomo"); mihomoType->setText("Mihomo 订阅/配置");
    mihomoType->setCheckable(true); mihomoType->setChecked(true); mihomoType->setAutoRaise(true);
    auto* wireGuardType = new QToolButton; wireGuardType->setObjectName("importTypeWireGuard"); wireGuardType->setText("WireGuard 配置");
    wireGuardType->setCheckable(true); wireGuardType->setAutoRaise(true);
    auto* typeGroup = new QButtonGroup(this); typeGroup->setExclusive(true); typeGroup->addButton(mihomoType); typeGroup->addButton(wireGuardType);
    typeLayout->addWidget(mihomoType); typeLayout->addWidget(wireGuardType); typeLayout->addStretch(1);
    layout->insertWidget(1, typeRow_);
    wireGuardPage_ = new QWidget; wireGuardPage_->setObjectName("importWireGuardPage");
    auto* wgLayout = new QVBoxLayout(wireGuardPage_); wgLayout->setContentsMargins(0,0,0,0);
    auto* wgForm = new QVBoxLayout;
    wireGuardPaste_ = new QPlainTextEdit; wireGuardPaste_->setObjectName("wireGuardPaste"); wireGuardPaste_->setPlaceholderText("[Interface]\nPrivateKey = ...");
    wireGuardPaste_->setMinimumHeight(UiTheme::linesHeight(UiTheme::bodyFont(), 4)); wgForm->addWidget(new QLabel("粘贴 WireGuard 配置")); wgForm->addWidget(wireGuardPaste_);
    auto* fileRow2 = new QHBoxLayout; wireGuardFile_ = new QLineEdit; wireGuardFile_->setObjectName("wireGuardFile"); wireGuardFile_->setReadOnly(true); wireGuardFile_->setPlaceholderText("选择 .conf 文件");
    auto* pick = WindowParts::button("选择…"); pick->setObjectName("wireGuardFileBrowse"); fileRow2->addWidget(wireGuardFile_,1); fileRow2->addWidget(pick);
    wgForm->addLayout(fileRow2); wgLayout->addLayout(wgForm);
    wireGuardHint_ = new QLabel("WireGuard 配置保存为隧道配置，不会创建 mihomo 订阅。"); wireGuardHint_->setProperty("secondary", true); wireGuardHint_->setWordWrap(true);
    wgLayout->addWidget(wireGuardHint_); wireGuardPage_->hide();
    layout->insertWidget(2, wireGuardPage_);
    connect(pick, &QPushButton::clicked, this, [this] { const auto path = QFileDialog::getOpenFileName(this, "选择 WireGuard 配置", {}, "WireGuard 配置 (*.conf)"); if (!path.isEmpty()) { wireGuardFile_->setText(path); inputChanged(); } });
    connect(wireGuardPaste_, &QPlainTextEdit::textChanged, this, &ImportDialog::inputChanged);
    const auto applyType=[this,mihomoType,wireGuardType] {
        wireGuardMode_ = wireGuardType->isChecked();
        tabs_->setVisible(!wireGuardMode_);
        if (auto* h = findChild<QLabel*>("importTypeHint")) h->setVisible(!wireGuardMode_);
        wireGuardPage_->setVisible(wireGuardMode_);
        if (wireGuardMode_) { download_->hide(); if (auto* adv = findChild<QWidget*>("importAdvanced")) adv->hide(); }
        else if (auto* adv = findChild<QWidget*>("importAdvanced")) adv->show();
        import_->setText(wireGuardMode_ ? "继续导入" : "确认导入");
        inputChanged();
    };
    connect(mihomoType, &QToolButton::toggled, this, [applyType](bool) { applyType(); });
    connect(wireGuardType, &QToolButton::toggled, this, [applyType](bool) { applyType(); });
    typeRow_->hide();
    auto* typeHint = new QLabel("URL 仅支持 mihomo 订阅；WireGuard 请选择 .conf 文件（会按内容自动识别）或使用首页的「粘贴 WireGuard 配置」。");
    typeHint->setObjectName("importTypeHint"); typeHint->setProperty("secondary", true); typeHint->setWordWrap(true);
    layout->insertWidget(layout->count() - 2, typeHint); static_cast<ImportSourceTabs*>(tabs_)->fitCurrent(); layout->addWidget(tabs_,0,Qt::AlignTop);
    auto* form = new QFormLayout; name_ = new QLineEdit; name_->setObjectName("subscriptionName"); name_->setMaxLength(120); name_->setPlaceholderText("可选，留空使用默认名称"); form->addRow("名称", name_); layout->addLayout(form);
    auto* advanced = WindowParts::button("下载设置"); advanced->setObjectName("importAdvanced"); advanced->setCheckable(true); advanced->setAutoDefault(false); layout->addWidget(advanced, 0, Qt::AlignLeft);
    download_ = new DownloadPolicyEditor; download_->hide(); layout->addWidget(download_); connect(advanced, &QPushButton::toggled, download_, &QWidget::setVisible);
    connect(tabs_, &QTabWidget::currentChanged, this, [this, advanced](int index) { advanced->setVisible(index == 0); download_->setVisible(index == 0 && advanced->isChecked()); });
    connect(download_->userAgentEditor(), &QLineEdit::textChanged, this, &ImportDialog::inputChanged);
    hint_ = new ElidedLabel; hint_->setObjectName("importHint"); hint_->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred); hint_->setMinimumHeight(hint_->fontMetrics().height()+6); outer->addWidget(hint_);
    auto* note = new QLabel("导入后需手动使用。"); note->setToolTip("端口、控制接口和 TUN 由 Mlash 设置管理；仅监听本机。"); note->setObjectName("importNote"); note->setProperty("secondary",true); note->setWordWrap(true); layout->addWidget(note);
    layout->addStretch(1);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Cancel); buttons->button(QDialogButtonBox::Cancel)->setText("取消");
    import_ = buttons->addButton("导入并校验", QDialogButtonBox::AcceptRole); import_->setObjectName("importSubmit"); import_->setProperty("primary", true); import_->setDefault(true); outer->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept); connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(tabs_, &QTabWidget::currentChanged, this, &ImportDialog::inputChanged);
    connect(links_,&NodeLinksEditor::changed,this,&ImportDialog::inputChanged);
    connect(url_, &QLineEdit::textChanged, this, &ImportDialog::inputChanged); connect(file_, &QLineEdit::textChanged, this, &ImportDialog::inputChanged);
    rememberInputs();
    DialogDraftGuard::protect(this,[this] { return !pending_&&inputs()!=initialInputs_; },[this] { return pending_||links_->checking(); });
    validateInput();
}
bool ImportDialog::acceptsUrl(const QUrl& url) {
    return url.isValid() && (url.scheme()=="http" || url.scheme()=="https") &&
           !url.host().isEmpty() && url.userInfo().isEmpty() && !url.hasFragment();
}
void ImportDialog::enableWireGuardImport(std::function<void(const QString&,const QByteArray&)> handler) {
    wireGuardHandler_ = std::move(handler);
    if (typeRow_) typeRow_->setVisible(bool(wireGuardHandler_));
}
bool ImportDialog::isWireGuard() const { return wireGuardMode_; }
bool ImportDialog::isUrl() const { return tabs_->currentIndex() == 0; }
bool ImportDialog::isNodeLinks() const { return tabs_->currentIndex()==2; }
void ImportDialog::bindController(AppController* controller) {
    if (controller_) return;
    controller_=controller;
    links_->bindController(controller);
    const auto update=[this] {
        setImportAvailable(!controller_->state().busy&&!controller_->state().exiting&&!controller_->state().readOnly);
    };
    connect(controller_,&AppController::stateChanged,this,update);
    connect(controller_,&AppController::operationFinished,this,[this](bool ok,const QString& message) {
        if (!pending_||controller_->state().busy) return;
        pending_=false;
        tabs_->setEnabled(true); name_->setEnabled(true); download_->setEnabled(true);
        auto* close=findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Cancel);
        close->setText("取消"); close->setToolTip({});
        if (ok) { QDialog::accept(); return; }
        failure_=message; validateInput();
    });
    update();
}
void ImportDialog::accept() {
    if (wireGuardMode_) {
        if (!wireGuardHandler_) return;
        const auto path = wireGuardFile_ ? wireGuardFile_->text().trimmed() : QString();
        const QByteArray pasted = wireGuardPaste_ ? wireGuardPaste_->toPlainText().trimmed().toUtf8() : QByteArray();
        if (path.isEmpty() && pasted.isEmpty()) return;
        auto handler = wireGuardHandler_;
        QDialog::accept();
        if (handler) handler(path, pasted);
        return;
    }

    if (!controller_) { QDialog::accept(); return; }
    if (!import_->isEnabled()||pending_) return;
    pending_=true; failure_.clear();
    auto* close=findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Cancel);
    close->setText("关闭"); close->setToolTip("返回页面后，已提交的导入仍继续；结果显示在状态栏。");
    tabs_->setEnabled(false); name_->setEnabled(false); download_->setEnabled(false);
    import_->setEnabled(false); hint_->setText("正在导入并校验；返回后可在状态栏查看结果。");
    if (isNodeLinks()) controller_->importNodeLinks(profileName(),source());
    else if (isUrl()) controller_->importUrl(profileName(),QUrl(source()),downloadPolicy());
    else controller_->importFile(profileName(),source());
}
void ImportDialog::reject() {
    // Once submitted, closing only hides the form; the Controller operation
    // continues and reports through the status bar. Drafts still use the guard.
    if (pending_) QDialog::reject();
    else TaskDialog::reject();
}
void ImportDialog::closeEvent(QCloseEvent* event) {
    // The window close follows the standalone tools' close policy; Cancel and
    // Escape use the explicit draft confirmation in TaskDialog::reject.
    event->accept();
    QDialog::reject();
}
QString ImportDialog::source() const { return isNodeLinks()?links_->text():(isUrl() ? url_ : file_)->text().trimmed(); }
QString ImportDialog::profileName() const { return name_->text().trimmed(); }
DownloadPolicy ImportDialog::downloadPolicy() const { return download_->policy(); }
void ImportDialog::setSourceTab(bool url) { tabs_->setCurrentIndex(url ? 0 : 1); }
void ImportDialog::setPrefill(const QString& source,bool url) { setSourceTab(url); (url?url_:file_)->setText(source); rememberInputs(); }
void ImportDialog::setNodeLinks(const QString& text) { tabs_->setCurrentIndex(2); links_->setText(text); rememberInputs(); }
void ImportDialog::setProtocolSource(const QString& url,const QString& name) { setWindowTitle("确认链接订阅 · Mlash"); setSourceTab(true); url_->setText(url); name_->setText(name); rememberInputs(); auto* origin=new QLabel("网站请求添加来自 "+QUrl(url).host()+" 的订阅；只有点击“导入并校验”才会下载，不会自动启动或切换订阅。"); origin->setTextFormat(Qt::PlainText); origin->setWordWrap(true); qobject_cast<QVBoxLayout*>(tabs_->parentWidget()->layout())->insertWidget(0,origin); }
QStringList ImportDialog::inputs() const { return {url_->text(),file_->text(),links_->text(),name_->text(),download_->userAgentEditor()->text()}; }
void ImportDialog::validateInput() {
    if (wireGuardMode_) {
        const bool ready = wireGuardPaste_ && !wireGuardPaste_->toPlainText().trimmed().isEmpty();
        const bool fileReady = wireGuardFile_ && !wireGuardFile_->text().trimmed().isEmpty();
        import_->setEnabled(available_ && (ready || fileReady));
        if (!wireGuardHandler_) { import_->setEnabled(false); wireGuardHint_->setText("未启用 WireGuard 导入。"); }
        else if (!ready && !fileReady) wireGuardHint_->setText("粘贴 WireGuard 配置或选择 .conf 文件；保存为隧道配置。");
        else wireGuardHint_->setText("WireGuard 配置保存为隧道配置，不会创建 mihomo 订阅。");
        hint_->clear();
        return;
    }

    bool valid = !source().isEmpty(); QString hint;
    if (isNodeLinks()) { valid=links_->ready(); hint=valid?"检查已完成；导入后创建本地订阅快照，仍需明确使用。":"请先检查链接并确认节点预览。"; }
    else if (isUrl()) {
        const QUrl url(source());
        valid = valid && acceptsUrl(url);
        hint = valid||source().isEmpty()?QString():QString("地址无效：需 HTTP/HTTPS，且不含账户信息或片段。");
    } else hint.clear();
    if (isUrl() && !download_->policy().valid()) { valid = false; hint = "User-Agent 仅支持最多 256 个单行 ASCII 字符"; }
    if (!pending_) {
        hint_->setText(failure_.isEmpty()?hint:failure_);
        hint_->setToolTip(failure_); hint_->setAccessibleDescription(failure_);
    }
    import_->setEnabled(valid&&available_&&!pending_);
}
}
