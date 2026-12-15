#include "FormLayout.h"
#include "TaskFooter.h"
// CONTRACT owner=ui layer=ui
// invariant: source kind follows the owning workspace and imported content remains a candidate
// forbidden: switching workspace or activating a downloaded configuration implicitly
// lifecycle: one retained draft per source kind; cancellation does not publish partial input
// tests: subscription_cards_ui, workspace_profiles_ui
// spec: docs/architecture.md
#include "WindowUiFactories.h"
#include "ImportDialog.h"
#include "ImportSourceStack.h"
#include "UiText.h"
#include "common/TranslationScope.h"
#include <QCoreApplication>
#include <QSignalBlocker>
#include "CompactComboBox.h"
#include "DownloadPolicyEditor.h"
#include "app/AppController.h"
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
    UiText::set(this,"windowTitle",localized("Import","Add proxy configuration · Banapig")); setObjectName("importDialog"); setMaximumWidth(UiTheme::TaskFormMaxWidth);TaskScrolling::declareEditorOwnsScrolling(this);
    auto* outer = new QVBoxLayout(this); WindowParts::dialogInsets(outer);  outer->setSpacing(UiTheme::InlineGap2);
    auto* scroll=new QScrollArea; scroll->setObjectName("importScroll"); scroll->setSizeAdjustPolicy(QAbstractScrollArea::AdjustToContents); scroll->setWidgetResizable(true); scroll->setFrameShape(QFrame::NoFrame); auto* body=new QWidget; body->setObjectName("importBody"); auto* bodyLayout=new QVBoxLayout(body);bodyLayout->setSizeConstraint(QLayout::SetMinimumSize);bodyLayout->setContentsMargins(0,0,0,0);bodyLayout->setSpacing(UiTheme::Spacing3);
    auto* layout=bodyLayout;scroll->setWidget(body);outer->addWidget(scroll,1);
    const auto formFor=[](QWidget* owner){auto* form=new FormLayout(owner);form->setContentsMargins(0,0,0,0);form->setVerticalSpacing(UiTheme::Spacing2);form->setHorizontalSpacing(UiTheme::Spacing2);form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);form->setLabelAlignment(Qt::AlignLeft|Qt::AlignVCenter);return form;};
    const auto label=[](LocalizedText text){auto* value=UiText::label(std::move(text));value->setMinimumWidth(UiTheme::DrawerLabelMinWidth);return value;};
    auto* modeForm=formFor(nullptr);mode_=new CompactComboBox;mode_->setObjectName("importMode");UiText::set(mode_,"accessibleName",localized("Import","Source type"));mode_->addItems({QString(),QString(),QString()});modeForm->addRow(label(localized("Import","Source type")),mode_);layout->addLayout(modeForm);
    sources_=new ImportSourceStack;sources_->setObjectName("importSources");
    auto* urlPage=new QWidget;auto* urlForm=formFor(urlPage);auto* urlRow=new QHBoxLayout;urlRow->setContentsMargins(0,0,0,0);urlRow->setSpacing(UiTheme::Spacing2);
    url_=new QLineEdit;url_->setObjectName("subscriptionUrl");UiText::set(url_,"accessibleName",localized("Import","Subscription address"));url_->setPlaceholderText("https://example.com/subscription");url_->setClearButtonEnabled(true);urlRow->addWidget(url_,1);
    auto* privacy=new QToolButton;privacy->setObjectName("hideSubscriptionAddress");privacy->setCheckable(true);WindowParts::applyButtonTier(privacy,WindowParts::ButtonTier::Quiet);privacy->setMinimumHeight(UiTheme::ControlHeight);urlRow->addWidget(privacy);
    const auto renderPrivacy=[privacy]{const bool hidden=privacy->isChecked();privacy->setText(hidden?QCoreApplication::translate("Import","Show"):QCoreApplication::translate("Import","Hide"));privacy->setAccessibleName(hidden?QCoreApplication::translate("Import","Show subscription address"):QCoreApplication::translate("Import","Hide subscription address"));};
    connect(privacy,&QToolButton::toggled,this,[this,renderPrivacy](bool hidden){url_->setEchoMode(hidden?QLineEdit::Password:QLineEdit::Normal);renderPrivacy();});
    urlForm->addRow(label(localized("Import","Subscription address")),urlRow);
    auto* filePage=new QWidget;auto* fileForm=formFor(filePage);auto* fileRow=new QHBoxLayout;fileRow->setContentsMargins(0,0,0,0);fileRow->setSpacing(UiTheme::Spacing2);
    file_=new QLineEdit;file_->setObjectName("subscriptionFile");UiText::set(file_,"accessibleName",localized("Import","Configuration file"));UiText::set(file_,"placeholderText",localized("Import","Choose a YAML configuration"));file_->setClearButtonEnabled(true);fileRow->addWidget(file_,1);
    auto* browse=WindowParts::quietButton(UiIcons::icon(UiIcons::Glyph::Folder),QString());UiText::set(browse,"toolTip",localized("Import","Choose configuration file"));UiText::set(browse,"accessibleName",localized("Import","Choose configuration file"));fileRow->addWidget(browse);
    connect(browse,&QPushButton::clicked,this,[this]{const auto path=QFileDialog::getOpenFileName(this,QCoreApplication::translate("Import","Choose configuration"),{},QCoreApplication::translate("Import","Proxy configurations (*.yaml *.yml)"));if(!path.isEmpty())file_->setText(path);});
    fileForm->addRow(label(localized("Import","Configuration file")),fileRow);sources_->addWidget(urlPage);sources_->addWidget(filePage);links_=new NodeLinksEditor(nullptr);sources_->addWidget(links_);
    static_cast<ImportSourceStack*>(sources_)->fitCurrent();layout->addWidget(sources_,0,Qt::AlignTop);
    auto* nameForm=formFor(nullptr);name_=new QLineEdit;name_->setObjectName("subscriptionName");name_->setMaxLength(120);UiText::set(name_,"placeholderText",localized("Import","Automatic name"));nameForm->addRow(label(localized("Import","Name")),name_);layout->addLayout(nameForm);
    DownloadPolicy initialDownload;initialDownload.route="auto";initialDownload.timeoutSeconds=90;download_=new DownloadPolicyEditor(initialDownload);layout->addWidget(download_);
    connect(mode_,&QComboBox::currentIndexChanged,sources_,&QStackedWidget::setCurrentIndex);
    connect(sources_,&QStackedWidget::currentChanged,this,[this](int index){mode_->setCurrentIndex(index);download_->setVisible(index==0);});
    download_->onChanged(this,[this]{inputChanged();});
    hint_ = new QLabel; hint_->setObjectName("importHint"); hint_->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred); hint_->setTextFormat(Qt::PlainText);hint_->setWordWrap(true); outer->addWidget(hint_);
    bodyLayout->addStretch(1);
    auto* buttons = new TaskFooter(QDialogButtonBox::Cancel);
    import_ = buttons->addButton(QString(), QDialogButtonBox::AcceptRole); import_->setObjectName("importSubmit"); buttons->setPrimaryAction(import_); import_->setDefault(true); outer->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept); connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(sources_, &QStackedWidget::currentChanged, this, &ImportDialog::inputChanged);
    connect(links_,&NodeLinksEditor::changed,this,&ImportDialog::inputChanged);
    connect(name_,&QLineEdit::textChanged,this,&ImportDialog::inputChanged);
    connect(url_, &QLineEdit::textChanged, this, &ImportDialog::inputChanged); connect(file_, &QLineEdit::textChanged, this, &ImportDialog::inputChanged);
    rememberInputs();
    DialogDraftGuard::protect(this,[this] { return !pending_&&inputs()!=initialInputs_; },[this] { return pending_||links_->checking(); });
    auto* language=new TranslationScope(this);language->bind(this,renderPrivacy);language->bind(this,[this]{refreshPresentation();});renderPrivacy();refreshPresentation();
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
        failure_=ok?QString():message;refreshPresentation();
        if (ok) QDialog::accept();
    });
    update();
}
void ImportDialog::accept() {
    if (!controller_) { QDialog::accept(); return; }
    if (!import_->isEnabled()||pending_) return;
    pending_=true; failure_.clear();
    sources_->setEnabled(false); mode_->setEnabled(false); name_->setEnabled(false); download_->setEnabled(false);
    import_->setEnabled(false);refreshPresentation();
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
void ImportDialog::setProtocolSource(const QString& url,const QString& name) {
    UiText::set(this,"windowTitle",localized("Import","Confirm subscription link · Banapig"));setSourceMode(true);url_->setText(url);name_->setText(name);rememberInputs();
    auto* origin=UiText::label(localized("Import","A website requested a subscription from %1. It downloads only when you import; no subscription starts or switches automatically.").arg(QUrl(url).host()));origin->setTextFormat(Qt::PlainText);origin->setWordWrap(true);qobject_cast<QVBoxLayout*>(sources_->parentWidget()->layout())->insertWidget(0,origin);
}

QStringList ImportDialog::inputs() const { return {url_->text(),file_->text(),links_->text(),name_->text(),QString::fromUtf8(QJsonDocument(download_->policy().toJson()).toJson(QJsonDocument::Compact))}; }
void ImportDialog::refreshPresentation() {
    // Caption changes never select a source or clear retained drafts.
    const QSignalBlocker block(mode_);
    mode_->setItemText(0,QCoreApplication::translate("Import","Subscription URL"));mode_->setItemText(1,QCoreApplication::translate("Import","Configuration file"));mode_->setItemText(2,QCoreApplication::translate("Import","Node links"));
    import_->setText(QCoreApplication::translate("Import","Import"));
    auto* footer=static_cast<TaskFooter*>(findChild<QDialogButtonBox*>());
    footer->setActionText(QDialogButtonBox::Cancel,pending_?localized("Import","Close"):localized("Import","Cancel"));
    footer->button(QDialogButtonBox::Cancel)->setToolTip(pending_?QCoreApplication::translate("Import","Import continues after closing this window; results appear in the status bar."):QString());
    if(pending_){hint_->setText(QCoreApplication::translate("Import","Importing…"));hint_->setVisible(true);}
    else validateInput();
}
void ImportDialog::validateInput() {
    bool valid = !source().isEmpty(); QString hint;
    if (isNodeLinks()) { valid=links_->ready(); hint=valid?QCoreApplication::translate("Import","Checked. Import creates a local subscription snapshot; using it remains a separate action."):QCoreApplication::translate("Import","Check the links and confirm the node preview first."); }
    else if (isUrl()) {
        const QUrl url(source());
        valid = valid && acceptsUrl(url);
        hint = valid||source().isEmpty()?QString():QString(QCoreApplication::translate("Import","Invalid address: use HTTP/HTTPS without account information or fragments."));
    } else {
        const auto suffix=QFileInfo(source()).suffix().toLower();
        valid=valid&&(suffix=="yaml"||suffix=="yml");
        hint=valid||source().isEmpty()?QString():QString(QCoreApplication::translate("Import","Choose a YAML proxy configuration; import WireGuard CONF in tunnel configurations."));
    }
    if (isUrl() && !download_->policy().valid()) { valid = false; hint = QCoreApplication::translate("Import","Invalid download settings; check the proxy host, port or User-Agent"); }
    if (!pending_) {
        hint_->setText(failure_.isEmpty()?hint:failure_);
        hint_->setToolTip(failure_); hint_->setAccessibleDescription(failure_);
        hint_->setVisible(!hint_->text().isEmpty());
    }
    import_->setEnabled(valid&&available_&&!pending_);
}
}
