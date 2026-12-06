#include <QCoreApplication>
#include "TaskFooter.h"
// CONTRACT owner=ui layer=ui
// invariant: only this command's receipt completes saving; observed updates never overwrite a local draft
// forbidden: OS writes in UI, unrelated receipts, silent replacement of a stale draft
// lifecycle: UI-thread editor; parent owns callbacks; explicit discard reloads current saved state
// tests: proxy_bypass_tests, flat_workspace_tests
// spec: docs/design/settings-information-architecture.md
#include "WindowUiFactories.h"
#include "app/AppController.h"
#include "domain/Validation.h"
#include "DialogDraftGuard.h"
#include "ProxyBypassDialog.h"
#include "common/TranslationScope.h"
#include <QDialogButtonBox>
#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QVBoxLayout>
namespace banapig {
ProxyBypassDialog::ProxyBypassDialog(AppController* controller,QWidget* parent,bool inlineMode)
    :TaskDialog(parent),controller_(controller),saved_(controller->settings().proxyBypass) {
    setAttribute(Qt::WA_DeleteOnClose);
    setProperty("inlineOptions",inlineMode);
    setObjectName("proxyBypassDialog");
    setWindowTitle(QCoreApplication::translate("ProxyBypass","System proxy exclusions"));auto* layout=new QVBoxLayout(this);WindowParts::dialogInsets(layout);
    editor_=new QPlainTextEdit(saved_.split(';').join('\n'));
    editor_->setObjectName("proxyBypassEditor");
    editor_->setPlaceholderText(QCoreApplication::translate("ProxyBypass","One host, IP or wildcard pattern per line"));
    editor_->setToolTip(QCoreApplication::translate("ProxyBypass","Semicolons also separate entries. <local> excludes local hostnames without a dot. Applies only to the Windows system proxy."));
    if(inlineMode)editor_->setFixedHeight(UiTheme::linesHeight(editor_->font(),4));
    layout->addWidget(editor_,1);
    defaults_=WindowParts::button(QCoreApplication::translate("ProxyBypass","Restore defaults"));defaults_->setObjectName("defaultProxyBypass");
    layout->addWidget(defaults_,0,Qt::AlignLeft);
    hint_=new QLabel;hint_->setTextFormat(Qt::PlainText);hint_->setWordWrap(true);
    hint_->setObjectName("proxyBypassHint");hint_->setProperty("cardState",true);hint_->setProperty("tone","error");
    UiTheme::applyTextRole(hint_,UiTheme::TextRole::Caption);layout->addWidget(hint_);
    auto* buttons=new TaskFooter(QDialogButtonBox::Save|QDialogButtonBox::Cancel);
    buttons->setObjectName("proxyBypassActions");
    save_=buttons->button(QDialogButtonBox::Save);save_->setObjectName("saveProxyBypass");
    save_->setProperty("primary",true);buttons->setActionText(QDialogButtonBox::Save,QCoreApplication::translate("ProxyBypass","Save exclusions"));
    buttons->button(QDialogButtonBox::Cancel)->setText(inlineMode?QCoreApplication::translate("ProxyBypass","Discard changes"):QCoreApplication::translate("ProxyBypass","Cancel"));
    layout->addWidget(buttons);
    if(inlineMode) {
        auto* discard=buttons->button(QDialogButtonBox::Cancel);
        buttons->removeButton(discard);buttons->addButton(discard,QDialogButtonBox::ResetRole);
        discard->setObjectName("discardProxyBypass");
        connect(discard,&QPushButton::clicked,this,[this] {
            if(saving_)return;
            saved_=controller_->settings().proxyBypass;
            editor_->setPlainText(saved_.split(';').join('\n'));hint_->clear();updateActions();
        });
    }
    connect(buttons,&QDialogButtonBox::rejected,this,&QDialog::reject);
    connect(buttons,&QDialogButtonBox::accepted,this,[this] {
        saving_=true;claim_.arm(OperationId::ProxyBypassSettings,this);updateActions();
        controller_->updateProxyBypass(editor_->toPlainText(),saved_);
    });
    connect(defaults_,&QPushButton::clicked,this,[this] {
        editor_->setPlainText(Settings{}.proxyBypass.split(';').join('\n'));
    });
    connect(editor_,&QPlainTextEdit::textChanged,this,[this] {
        if(!saving_)hint_->clear();updateActions();
    });
    connect(controller,&AppController::stateChanged,this,&ProxyBypassDialog::observedSettingsChanged);
    connect(controller,&AppController::operationFinished,this,[this](bool ok,const QString& message,OperationId id) {
        if(!claim_.onFinished(ok,message,id)||!saving_)return;
        saving_=false;
        if(ok)accept();else{hint_->setText(message);updateActions();}
    });
    connect(this,&QDialog::finished,this,[this]{claim_.disarm();});
    DialogDraftGuard::protect(this,[this] {
        const auto value=normalizeProxyBypass(editor_->toPlainText());
        return !value.ok||value.data.value("bypass").toString()!=saved_;
    },[this]{return saving_;});
    updateActions();
    auto* language=new TranslationScope(this);language->bind(this,[this,buttons]{
        setWindowTitle(QCoreApplication::translate("ProxyBypass","System proxy exclusions"));editor_->setPlaceholderText(QCoreApplication::translate("ProxyBypass","One host, IP or wildcard pattern per line"));
        editor_->setToolTip(QCoreApplication::translate("ProxyBypass","Semicolons also separate entries. <local> excludes local hostnames without a dot. Applies only to the Windows system proxy."));
        defaults_->setText(QCoreApplication::translate("ProxyBypass","Restore defaults"));buttons->setActionText(QDialogButtonBox::Save,QCoreApplication::translate("ProxyBypass","Save exclusions"));
        if(!property("inlineOptions").toBool())buttons->setActionText(QDialogButtonBox::Cancel,QCoreApplication::translate("ProxyBypass","Cancel"));
        // Recompute only local validation text; never reload saved values during a language change.
        const auto checked=normalizeProxyBypass(editor_->toPlainText());if(!checked.ok&&!hint_->text().isEmpty())hint_->setText(checked.error);
        updateActions();
    });
}
void ProxyBypassDialog::observedSettingsChanged() {
    const auto current=controller_->settings().proxyBypass;
    const auto checked=normalizeProxyBypass(editor_->toPlainText());
    if(!saving_&&current!=saved_&&checked.ok&&checked.data.value("bypass").toString()==saved_) {
        saved_=current;editor_->setPlainText(saved_.split(';').join('\n'));hint_->clear();
    }
    updateActions();
}
void ProxyBypassDialog::updateActions() {
    const auto checked=normalizeProxyBypass(editor_->toPlainText());
    const bool available=!saving_&&!controller_->state().busy&&!controller_->state().readOnly&&!controller_->state().exiting;
    const bool changed=!checked.ok||checked.data.value("bypass").toString()!=saved_;
    const bool stale=!saving_&&saved_!=controller_->settings().proxyBypass;
    const bool inlineMode=property("inlineOptions").toBool();
    if(stale)hint_->setText(inlineMode?QCoreApplication::translate("ProxyBypass","The exclusion list changed. Discard local edits to load the new value."):QCoreApplication::translate("ProxyBypass","The exclusion list changed. Reopen this window to load it; your draft is kept."));
    hint_->setVisible(!hint_->text().isEmpty());save_->setEnabled(available&&changed&&!stale);
    if(inlineMode)if(auto* actions=findChild<QDialogButtonBox*>("proxyBypassActions"))
        actions->setVisible(changed||stale||saving_||!hint_->text().isEmpty());
    if(auto* discard=findChild<QPushButton*>("discardProxyBypass")) {
        discard->setText(stale?QCoreApplication::translate("ProxyBypass","Discard and reload"):QCoreApplication::translate("ProxyBypass","Discard changes"));
        discard->setEnabled(available&&(changed||stale||!hint_->text().isEmpty()));
    }
    editor_->setEnabled(available);
    defaults_->setEnabled(available&&!stale&&(!checked.ok||checked.data.value("bypass").toString()!=Settings{}.proxyBypass));
}
}
