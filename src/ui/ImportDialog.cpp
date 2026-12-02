// CONTRACT owner=ui layer=ui
// invariant: source kind follows the owning workspace and imported content remains a candidate
// forbidden: switching workspace or activating a downloaded configuration implicitly
// lifecycle: one retained draft per source kind; cancellation does not publish partial input
// tests: subscription_cards_ui, workspace_profiles_ui
// spec: docs/architecture.md
#include "WindowUiFactories.h"
#include "ImportDialog.h"
#include "TaskSection.h"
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
#include <QCloseEvent>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QVBoxLayout>
#include <QUrl>
#include <QScrollArea>

namespace banapig {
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
    setWindowTitle("添加代理配置 · Banapig"); setObjectName("importDialog"); resize(520, 460); setMinimumSize(420,340);setMaximumWidth(UiTheme::TaskFormMaxWidth);TaskScrolling::declareEditorOwnsScrolling(this);
    auto* outer = new QVBoxLayout(this); WindowParts::dialogInsets(outer);  outer->setSpacing(UiTheme::InlineGap2);
    auto* scroll=new QScrollArea; scroll->setObjectName("importScroll"); scroll->setSizeAdjustPolicy(QAbstractScrollArea::AdjustToContents); scroll->setWidgetResizable(true); scroll->setFrameShape(QFrame::NoFrame); auto* body=new QWidget; body->setObjectName("importBody"); auto* bodyLayout=new QVBoxLayout(body);bodyLayout->setContentsMargins(0,0,0,0);bodyLayout->setSpacing(UiTheme::PanelGap);
    auto* section=new TaskSection;bodyLayout->addWidget(section);auto* layout=section->body(); scroll->setWidget(body); outer->addWidget(scroll,1);
    tabs_ = new ImportSourceTabs; tabs_->setObjectName("importTabs");
    auto* urlPage = new QWidget; urlPage->setObjectName("importSource"); urlPage->setAttribute(Qt::WA_StyledBackground, true); auto* urlForm = new QVBoxLayout(urlPage);urlForm->setContentsMargins(0,UiTheme::Spacing3,0,0);urlForm->setSpacing(UiTheme::Spacing2);
    urlForm->addWidget(new QLabel("订阅地址")); url_ = new QLineEdit; url_->setObjectName("subscriptionUrl");
    url_->setPlaceholderText("https://example.com/subscription"); url_->setClearButtonEnabled(true); url_->setEchoMode(QLineEdit::Normal);
    urlForm->addWidget(url_); auto* show = new QCheckBox("隐藏地址"); urlForm->addWidget(show);
    connect(show, &QCheckBox::toggled, this, [this](bool hidden) { url_->setEchoMode(hidden ? QLineEdit::Password : QLineEdit::Normal); });
    auto* filePage = new QWidget; filePage->setObjectName("importSource"); filePage->setAttribute(Qt::WA_StyledBackground, true); auto* fileLayout = new QVBoxLayout(filePage);fileLayout->setContentsMargins(0,UiTheme::Spacing3,0,0);fileLayout->setSpacing(UiTheme::Spacing2); fileLayout->addWidget(new QLabel("配置文件"));
    auto* fileRow = new QHBoxLayout; file_ = new QLineEdit; file_->setObjectName("subscriptionFile"); file_->setPlaceholderText("选择 YAML 配置"); file_->setClearButtonEnabled(true);
    fileRow->addWidget(file_, 1); auto* browse = WindowParts::button("浏览…"); browse->setAutoDefault(false); fileRow->addWidget(browse); fileLayout->addLayout(fileRow);
    connect(browse, &QPushButton::clicked, this, [this] { const auto path = QFileDialog::getOpenFileName(this, "选择配置", {}, "代理配置 (*.yaml *.yml)"); if (!path.isEmpty()) file_->setText(path); });
    urlForm->addStretch(1); fileLayout->addStretch(1); tabs_->addTab(urlPage, "订阅链接"); tabs_->addTab(filePage, "配置文件"); links_=new NodeLinksEditor(nullptr); tabs_->addTab(links_,"节点链接");
    static_cast<ImportSourceTabs*>(tabs_)->fitCurrent(); layout->addWidget(tabs_,0,Qt::AlignTop);
    auto* form = new QVBoxLayout;form->setSpacing(UiTheme::Spacing2);form->addWidget(new QLabel("名称（可选）")); name_ = new QLineEdit; name_->setObjectName("subscriptionName"); name_->setMaxLength(120); name_->setPlaceholderText("可选，留空使用默认名称"); form->addWidget(name_); layout->addLayout(form);
    auto* advanced = WindowParts::button("下载设置",WindowParts::ButtonTier::Quiet); advanced->setObjectName("importAdvanced"); advanced->setCheckable(true); advanced->setAutoDefault(false); layout->addWidget(advanced, 0, Qt::AlignLeft);
    download_ = new DownloadPolicyEditor; download_->hide(); layout->addWidget(download_); connect(advanced, &QPushButton::toggled, download_, &QWidget::setVisible);
    connect(tabs_, &QTabWidget::currentChanged, this, [this, advanced](int index) { advanced->setVisible(index == 0); download_->setVisible(index == 0 && advanced->isChecked()); });
    connect(download_->userAgentEditor(), &QLineEdit::textChanged, this, &ImportDialog::inputChanged);
    hint_ = new ElidedLabel; hint_->setObjectName("importHint"); hint_->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred); hint_->setMinimumHeight(hint_->fontMetrics().height()+6); outer->addWidget(hint_);
    bodyLayout->addStretch(1);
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
    if (!controller_) { QDialog::accept(); return; }
    if (!import_->isEnabled()||pending_) return;
    pending_=true; failure_.clear();
    auto* close=findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Cancel);
    close->setText("关闭"); close->setToolTip("返回页面后，已提交的导入仍继续；结果显示在状态栏。");
    tabs_->setEnabled(false); name_->setEnabled(false); download_->setEnabled(false);
    import_->setEnabled(false); hint_->setText("正在导入…");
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
void ImportDialog::setProtocolSource(const QString& url,const QString& name) { setWindowTitle("确认链接订阅 · Banapig"); setSourceTab(true); url_->setText(url); name_->setText(name); rememberInputs(); auto* origin=new QLabel("网站请求添加来自 "+QUrl(url).host()+" 的订阅；只有点击“导入并校验”才会下载，不会自动启动或切换订阅。"); origin->setTextFormat(Qt::PlainText); origin->setWordWrap(true); qobject_cast<QVBoxLayout*>(tabs_->parentWidget()->layout())->insertWidget(0,origin); }
QStringList ImportDialog::inputs() const { return {url_->text(),file_->text(),links_->text(),name_->text(),download_->userAgentEditor()->text()}; }
void ImportDialog::validateInput() {
    bool valid = !source().isEmpty(); QString hint;
    if (isNodeLinks()) { valid=links_->ready(); hint=valid?"检查已完成；导入后创建本地订阅快照，仍需明确使用。":"请先检查链接并确认节点预览。"; }
    else if (isUrl()) {
        const QUrl url(source());
        valid = valid && acceptsUrl(url);
        hint = valid||source().isEmpty()?QString():QString("地址无效：需 HTTP/HTTPS，且不含账户信息或片段。");
    } else {
        const auto suffix=QFileInfo(source()).suffix().toLower();
        valid=valid&&(suffix=="yaml"||suffix=="yml");
        hint=valid||source().isEmpty()?QString():QString("请选择 YAML 代理配置；WireGuard CONF 请在隧道配置中导入。");
    }
    if (isUrl() && !download_->policy().valid()) { valid = false; hint = "User-Agent 仅支持最多 256 个单行 ASCII 字符"; }
    if (!pending_) {
        hint_->setText(failure_.isEmpty()?hint:failure_);
        hint_->setToolTip(failure_); hint_->setAccessibleDescription(failure_);
        hint_->setVisible(!hint_->text().isEmpty());
    }
    import_->setEnabled(valid&&available_&&!pending_);
}
}
