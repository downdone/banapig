// CONTRACT owner=ui layer=ui
// invariant: source kind follows the owning workspace and imported content remains a candidate
// forbidden: switching workspace or activating a downloaded configuration implicitly
// lifecycle: one retained draft per source kind; cancellation does not publish partial input
// tests: subscription_cards_ui, workspace_profiles_ui
// spec: docs/architecture.md
#include "WindowUiFactories.h"
#include "ImportDialog.h"
#include "ImportSourceStack.h"
#include "CompactComboBox.h"
#include "DownloadPolicyEditor.h"
#include "app/AppController.h"
#include "ElidedLabel.h"
#include "NodeLinksEditor.h"
#include "DialogDraftGuard.h"
#include <QStackedWidget>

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
#include <QJsonDocument>
#include <QScrollArea>

namespace banapig {
ImportDialog::ImportDialog(QWidget* parent) : TaskDialog(parent) {
    setWindowTitle("添加代理配置 · Banapig"); setObjectName("importDialog"); resize(560, 440); setMinimumSize(420,340);setMaximumWidth(UiTheme::TaskFormMaxWidth);TaskScrolling::declareEditorOwnsScrolling(this);
    auto* outer = new QVBoxLayout(this); WindowParts::dialogInsets(outer);  outer->setSpacing(UiTheme::InlineGap2);
    auto* scroll=new QScrollArea; scroll->setObjectName("importScroll"); scroll->setSizeAdjustPolicy(QAbstractScrollArea::AdjustToContents); scroll->setWidgetResizable(true); scroll->setFrameShape(QFrame::NoFrame); auto* body=new QWidget; body->setObjectName("importBody"); auto* bodyLayout=new QVBoxLayout(body);bodyLayout->setSizeConstraint(QLayout::SetMinimumSize);bodyLayout->setContentsMargins(0,0,0,0);bodyLayout->setSpacing(UiTheme::Spacing3);
    auto* layout=bodyLayout;scroll->setWidget(body);outer->addWidget(scroll,1);
    const auto formFor=[](QWidget* owner){auto* form=new QFormLayout(owner);form->setContentsMargins(0,0,0,0);form->setVerticalSpacing(UiTheme::Spacing2);form->setHorizontalSpacing(UiTheme::Spacing2);form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);form->setLabelAlignment(Qt::AlignLeft|Qt::AlignVCenter);return form;};
    const auto label=[](const QString& text){auto* value=new QLabel(text);value->setMinimumWidth(UiTheme::DrawerLabelMinWidth);return value;};
    auto* modeForm=formFor(nullptr);mode_=new CompactComboBox;mode_->setObjectName("importMode");mode_->setAccessibleName("输入方式");mode_->addItems({"订阅链接","配置文件","节点链接"});modeForm->addRow(label("输入方式"),mode_);layout->addLayout(modeForm);
    sources_=new ImportSourceStack;sources_->setObjectName("importSources");
    auto* urlPage=new QWidget;auto* urlForm=formFor(urlPage);auto* urlRow=new QHBoxLayout;urlRow->setContentsMargins(0,0,0,0);urlRow->setSpacing(UiTheme::Spacing2);
    url_=new QLineEdit;url_->setObjectName("subscriptionUrl");url_->setAccessibleName("订阅地址");url_->setPlaceholderText("https://example.com/subscription");url_->setClearButtonEnabled(true);urlRow->addWidget(url_,1);
    auto* privacy=new QToolButton;privacy->setObjectName("hideSubscriptionAddress");privacy->setText("隐藏");privacy->setCheckable(true);privacy->setAccessibleName("隐藏订阅地址");privacy->setProperty("quiet",true);privacy->setMinimumHeight(UiTheme::ControlHeight);urlRow->addWidget(privacy);
    connect(privacy,&QToolButton::toggled,this,[this,privacy](bool hidden){url_->setEchoMode(hidden?QLineEdit::Password:QLineEdit::Normal);privacy->setText(hidden?"显示":"隐藏");privacy->setAccessibleName(hidden?"显示订阅地址":"隐藏订阅地址");});
    urlForm->addRow(label("订阅地址"),urlRow);
    auto* filePage=new QWidget;auto* fileForm=formFor(filePage);auto* fileRow=new QHBoxLayout;fileRow->setContentsMargins(0,0,0,0);fileRow->setSpacing(UiTheme::Spacing2);
    file_=new QLineEdit;file_->setObjectName("subscriptionFile");file_->setAccessibleName("配置文件");file_->setPlaceholderText("选择 YAML 配置");file_->setClearButtonEnabled(true);fileRow->addWidget(file_,1);
    auto* browse=WindowParts::quietButton(UiIcons::icon(UiIcons::Glyph::Folder),"选择配置文件");fileRow->addWidget(browse);
    connect(browse,&QPushButton::clicked,this,[this]{const auto path=QFileDialog::getOpenFileName(this,"选择配置",{},"代理配置 (*.yaml *.yml)");if(!path.isEmpty())file_->setText(path);});
    fileForm->addRow(label("配置文件"),fileRow);sources_->addWidget(urlPage);sources_->addWidget(filePage);links_=new NodeLinksEditor(nullptr);sources_->addWidget(links_);
    static_cast<ImportSourceStack*>(sources_)->fitCurrent();layout->addWidget(sources_,0,Qt::AlignTop);
    auto* nameForm=formFor(nullptr);name_=new QLineEdit;name_->setObjectName("subscriptionName");name_->setMaxLength(120);name_->setPlaceholderText("自动命名");nameForm->addRow(label("名称"),name_);layout->addLayout(nameForm);
    DownloadPolicy initialDownload;initialDownload.route="auto";initialDownload.timeoutSeconds=90;download_=new DownloadPolicyEditor(initialDownload);layout->addWidget(download_);
    connect(mode_,&QComboBox::currentIndexChanged,sources_,&QStackedWidget::setCurrentIndex);
    connect(sources_,&QStackedWidget::currentChanged,this,[this](int index){mode_->setCurrentIndex(index);download_->setVisible(index==0);});
    download_->onChanged(this,[this]{inputChanged();});
    hint_ = new ElidedLabel; hint_->setObjectName("importHint"); hint_->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred); hint_->setMinimumHeight(hint_->fontMetrics().height()+6); outer->addWidget(hint_);
    bodyLayout->addStretch(1);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Cancel); buttons->button(QDialogButtonBox::Cancel)->setText("取消");
    import_ = buttons->addButton("导入", QDialogButtonBox::AcceptRole); import_->setObjectName("importSubmit"); import_->setProperty("primary", true); import_->setDefault(true); outer->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept); connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(sources_, &QStackedWidget::currentChanged, this, &ImportDialog::inputChanged);
    connect(links_,&NodeLinksEditor::changed,this,&ImportDialog::inputChanged);
    connect(name_,&QLineEdit::textChanged,this,&ImportDialog::inputChanged);
    connect(url_, &QLineEdit::textChanged, this, &ImportDialog::inputChanged); connect(file_, &QLineEdit::textChanged, this, &ImportDialog::inputChanged);
    rememberInputs();
    DialogDraftGuard::protect(this,[this] { return !pending_&&inputs()!=initialInputs_; },[this] { return pending_||links_->checking(); });
    validateInput();
}
bool ImportDialog::acceptsUrl(const QUrl& url) {
    return url.isValid() && (url.scheme()=="http" || url.scheme()=="https") &&
           !url.host().isEmpty() && url.userInfo().isEmpty() && !url.hasFragment();
}
bool ImportDialog::isUrl() const { return sources_->currentIndex() == 0; }
bool ImportDialog::isNodeLinks() const { return sources_->currentIndex()==2; }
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
        sources_->setEnabled(true); mode_->setEnabled(true); name_->setEnabled(true); download_->setEnabled(true);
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
    sources_->setEnabled(false); mode_->setEnabled(false); name_->setEnabled(false); download_->setEnabled(false);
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
void ImportDialog::setSourceMode(bool url) { sources_->setCurrentIndex(url ? 0 : 1); }
void ImportDialog::setPrefill(const QString& source,bool url) { setSourceMode(url); (url?url_:file_)->setText(source); rememberInputs(); }
void ImportDialog::setNodeLinks(const QString& text) { sources_->setCurrentIndex(2); links_->setText(text); rememberInputs(); }
void ImportDialog::setProtocolSource(const QString& url,const QString& name) { setWindowTitle("确认链接订阅 · Banapig"); setSourceMode(true); url_->setText(url); name_->setText(name); rememberInputs(); auto* origin=new QLabel("网站请求添加来自 "+QUrl(url).host()+" 的订阅；只有点击“导入并校验”才会下载，不会自动启动或切换订阅。"); origin->setTextFormat(Qt::PlainText); origin->setWordWrap(true); qobject_cast<QVBoxLayout*>(sources_->parentWidget()->layout())->insertWidget(0,origin); }
QStringList ImportDialog::inputs() const { return {url_->text(),file_->text(),links_->text(),name_->text(),QString::fromUtf8(QJsonDocument(download_->policy().toJson()).toJson(QJsonDocument::Compact))}; }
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
    if (isUrl() && !download_->policy().valid()) { valid = false; hint = "下载设置无效，请检查代理主机、端口或 User-Agent"; }
    if (!pending_) {
        hint_->setText(failure_.isEmpty()?hint:failure_);
        hint_->setToolTip(failure_); hint_->setAccessibleDescription(failure_);
        hint_->setVisible(!hint_->text().isEmpty());
    }
    import_->setEnabled(valid&&available_&&!pending_);
}
}
