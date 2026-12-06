#include <QCoreApplication>
#include "TaskFooter.h"
// CONTRACT owner=ui layer=ui
// invariant: association actions use Controller observations and their own receipt
// forbidden: registry writes in UI, claiming another command, replacing another application's association
// lifecycle: asynchronous reads use QPointer; parent owns the single inline editor
// tests: protocol_tests, flat_workspace_tests
// spec: docs/design/settings-information-architecture.md
#include "WindowUiFactories.h"
#include "app/AppController.h"
#include "ProtocolSettingsDialog.h"
#include "common/TranslationScope.h"
#include "SettingRow.h"
#include "DialogDraftGuard.h"
#include <QDialogButtonBox>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>
namespace banapig {
ProtocolSettingsDialog::ProtocolSettingsDialog(AppController* controller,QWidget* parent,bool inlineMode)
    :TaskDialog(parent),controller_(controller) {
    setAttribute(Qt::WA_DeleteOnClose);setObjectName("protocolSettingsDialog");setWindowTitle(QCoreApplication::translate("Settings","Link association"));
    setProperty("inlineOptions",inlineMode);auto* layout=new QVBoxLayout(this);WindowParts::dialogInsets(layout);
    auto* controls=new QWidget;controls->setObjectName("protocolAssociation");auto* row=new QHBoxLayout(controls);row->setContentsMargins(0,0,0,0);row->setSpacing(UiTheme::Spacing2);
    status_=new QLabel;status_->setObjectName("urlProtocolStatus");status_->setTextFormat(Qt::PlainText);status_->setWordWrap(true);
    status_->setMinimumWidth(UiTheme::SettingFieldWidth);status_->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);row->addWidget(status_,1);
    enable_=WindowParts::button(QCoreApplication::translate("Settings","Associate app"));disable_=WindowParts::button(QCoreApplication::translate("Settings","Remove association"));
    enable_->setObjectName("enableUrlProtocol");disable_->setObjectName("disableUrlProtocol");
    enable_->setToolTip(QCoreApplication::translate("Settings","Associate banapig://import links with this application for the current account; confirm external subscriptions before download"));
    row->addWidget(enable_);row->addWidget(disable_);
    retry_=WindowParts::quietButton(UiIcons::icon(UiIcons::Glyph::Refresh),QCoreApplication::translate("Settings","Read link association again"));retry_->setObjectName("refreshUrlProtocol");retry_->hide();row->addWidget(retry_);
    connect(retry_,&QPushButton::clicked,this,[this]{refresh({},true);});
    controls->setMinimumWidth(UiTheme::SettingFieldWidth+UiTheme::CompactButtonWidth+UiTheme::Spacing3);
    WindowParts::settingRow(layout,QCoreApplication::translate("Settings","Link association"),{},controls,false,{},UiIcons::Glyph::Globe);layout->itemAt(0)->widget()->setProperty("last",true);
    error_=new QLabel;error_->setObjectName("urlProtocolError");error_->setWordWrap(true);error_->setTextFormat(Qt::PlainText);error_->setProperty("cardState",true);error_->setProperty("tone","error");error_->hide();layout->addWidget(error_);
    if(!inlineMode){
        auto* buttons=new TaskFooter(QDialogButtonBox::Close);buttons->button(QDialogButtonBox::Close)->setText(QCoreApplication::translate("Settings","Close"));
        layout->addWidget(buttons);connect(buttons,&QDialogButtonBox::rejected,this,&QDialog::reject);
    }
    const auto set=[this](bool enabled){saving_=true;claim_.arm(OperationId::ProtocolSettings,this);enable_->setEnabled(false);disable_->setEnabled(false);controller_->setUrlProtocol(enabled);};
    connect(enable_,&QPushButton::clicked,this,[set]{set(true);});connect(disable_,&QPushButton::clicked,this,[set]{set(false);});
    connect(controller,&AppController::stateChanged,this,[this]{if(controller_->state().busy){enable_->setEnabled(false);disable_->setEnabled(false);}else if(!saving_&&!reading_)refresh();});
    connect(this,&QDialog::finished,this,[this]{claim_.disarm();});
    connect(controller,&AppController::operationFinished,this,[this](bool ok,const QString& message,OperationId id){
        if(!claim_.onFinished(ok,message,id)||!saving_)return;saving_=false;refresh(ok?QString():message,ok);
    });DialogDraftGuard::protect(this,[]{return false;},[this]{return saving_;});refresh();
    auto* language=new TranslationScope(this);language->bind(this,[this]{retranslate();});
}
void ProtocolSettingsDialog::refresh(const QString& feedback,bool clearError) {
    if(clearError)lastError_.clear();if(!feedback.isEmpty())lastError_=feedback;
    if(reading_)return;reading_=true;enable_->setEnabled(false);disable_->setEnabled(false);
    status_->setText(QCoreApplication::translate("Settings","Reading association…"));retry_->setEnabled(false);
    const QPointer<ProtocolSettingsDialog> guard(this);
    controller_->inspectUrlProtocol([guard](Result result){
        if(!guard)return;guard->reading_=false;
        if(!result.ok){guard->status_->setText(QCoreApplication::translate("Settings","Could not read association"));guard->status_->setToolTip(result.error);guard->enable_->hide();guard->disable_->hide();guard->readFailure_=true;guard->lastError_=QCoreApplication::translate("Settings","Could not read the link association. Please retry.");guard->error_->setText(guard->lastError_);guard->error_->setToolTip(result.error);guard->error_->show();guard->retry_->show();guard->retry_->setEnabled(!guard->controller_->state().busy);return;}
        if(guard->readFailure_){guard->lastError_.clear();guard->readFailure_=false;}
        const bool conflict=result.data.value("conflict").toBool(),enabled=result.data.value("enabled").toBool();
        guard->associationConflict_=conflict;guard->associationEnabled_=enabled;
        const QString observed=conflict?QCoreApplication::translate("Settings","Associated with another application"):enabled?QCoreApplication::translate("Settings","Associated with this application"):QCoreApplication::translate("Settings","Not associated");
        guard->status_->setText(observed);
        guard->error_->setText(guard->lastError_);guard->error_->setVisible(!guard->lastError_.isEmpty());guard->retry_->setVisible(!guard->lastError_.isEmpty());guard->retry_->setEnabled(!guard->controller_->state().busy);
        guard->error_->setToolTip(QCoreApplication::translate("Settings","Retry; if another application owns the association, remove it there first"));
        guard->status_->setToolTip(conflict?QCoreApplication::translate("Settings","Keep the existing association without replacing another application"):"banapig://import");
        const bool available=!guard->controller_->state().busy&&!guard->controller_->state().readOnly&&!guard->controller_->state().exiting;
        const bool inlineMode=guard->property("inlineOptions").toBool();
        guard->enable_->setVisible(!inlineMode||(!conflict&&!enabled));guard->disable_->setVisible(!inlineMode||(!conflict&&enabled));
        guard->enable_->setEnabled(available&&!conflict&&!enabled);guard->disable_->setEnabled(available&&!conflict&&enabled);
    });
}
void ProtocolSettingsDialog::retranslate(){
    setWindowTitle(QCoreApplication::translate("Settings","Link association"));enable_->setText(QCoreApplication::translate("Settings","Associate app"));disable_->setText(QCoreApplication::translate("Settings","Remove association"));
    enable_->setToolTip(QCoreApplication::translate("Settings","Associate banapig://import links with this application for the current account; confirm external subscriptions before download"));
    retry_->setToolTip(QCoreApplication::translate("Settings","Read link association again"));retry_->setAccessibleName(QCoreApplication::translate("Settings","Read link association again"));
    WindowParts::setSettingRowText(findChild<QWidget*>("protocolAssociation"),QCoreApplication::translate("Settings","Link association"));
    // Re-render the last observation; changing language must not read the registry again.
    status_->setText(reading_?QCoreApplication::translate("Settings","Reading association…"):readFailure_?QCoreApplication::translate("Settings","Could not read association"):associationConflict_?QCoreApplication::translate("Settings","Associated with another application"):associationEnabled_?QCoreApplication::translate("Settings","Associated with this application"):QCoreApplication::translate("Settings","Not associated"));
    if(readFailure_)error_->setText(QCoreApplication::translate("Settings","Could not read the link association. Please retry."));
    else {error_->setText(lastError_);error_->setToolTip(QCoreApplication::translate("Settings","Retry; if another application owns the association, remove it there first"));status_->setToolTip(associationConflict_?QCoreApplication::translate("Settings","Keep the existing association without replacing another application"):"banapig://import");}
}
}
