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
    setWindowTitle("系统代理排除列表");resize(490,370);
    auto* layout=new QVBoxLayout(this);WindowParts::dialogInsets(layout);
    editor_=new QPlainTextEdit(saved_.split(';').join('\n'));
    editor_->setObjectName("proxyBypassEditor");
    editor_->setPlaceholderText("每行一个主机、IP 或通配模式");
    editor_->setToolTip("也可用分号分隔；<local> 排除不含点的本地主机名。只影响 Windows 系统代理。");
    if(inlineMode)editor_->setFixedHeight(UiTheme::linesHeight(editor_->font(),4));
    layout->addWidget(editor_,1);
    defaults_=WindowParts::button("恢复默认列表");defaults_->setObjectName("defaultProxyBypass");
    layout->addWidget(defaults_,0,Qt::AlignLeft);
    hint_=new QLabel;hint_->setTextFormat(Qt::PlainText);hint_->setWordWrap(true);
    hint_->setObjectName("proxyBypassHint");hint_->setProperty("cardState",true);hint_->setProperty("tone","error");
    UiTheme::applyTextRole(hint_,UiTheme::TextRole::Caption);layout->addWidget(hint_);
    auto* buttons=new QDialogButtonBox(QDialogButtonBox::Save|QDialogButtonBox::Cancel);
    buttons->setObjectName("proxyBypassActions");
    save_=buttons->button(QDialogButtonBox::Save);save_->setObjectName("saveProxyBypass");
    save_->setProperty("primary",true);save_->setText("保存排除列表");
    buttons->button(QDialogButtonBox::Cancel)->setText(inlineMode?"放弃修改":"取消");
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
    if(stale)hint_->setText(inlineMode?"排除列表已更新；放弃本区修改后可编辑新值":"排除列表已更新，请关闭后重新打开；当前草稿保留");
    hint_->setVisible(!hint_->text().isEmpty());save_->setEnabled(available&&changed&&!stale);
    if(inlineMode)if(auto* actions=findChild<QDialogButtonBox*>("proxyBypassActions"))
        actions->setVisible(changed||stale||saving_||!hint_->text().isEmpty());
    if(auto* discard=findChild<QPushButton*>("discardProxyBypass")) {
        discard->setText(stale?"放弃并载入新值":"放弃修改");
        discard->setEnabled(available&&(changed||stale||!hint_->text().isEmpty()));
    }
    editor_->setEnabled(available);
    defaults_->setEnabled(available&&!stale&&(!checked.ok||checked.data.value("bypass").toString()!=Settings{}.proxyBypass));
}
}
