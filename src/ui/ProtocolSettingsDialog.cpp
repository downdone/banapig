// CONTRACT owner=ui layer=ui
// invariant: association actions use Controller observations and their own receipt
// forbidden: registry writes in UI, claiming another command, replacing another application's association
// lifecycle: asynchronous reads use QPointer; parent owns the single inline editor
// tests: protocol_tests, flat_workspace_tests
// spec: docs/design/settings-information-architecture.md
#include "WindowUiFactories.h"
#include "app/AppController.h"
#include "ProtocolSettingsDialog.h"
#include "SettingRow.h"
#include "DialogDraftGuard.h"
#include <QDialogButtonBox>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>
namespace banapig {
ProtocolSettingsDialog::ProtocolSettingsDialog(AppController* controller,QWidget* parent,bool inlineMode)
    :TaskDialog(parent),controller_(controller) {
    setAttribute(Qt::WA_DeleteOnClose);setObjectName("protocolSettingsDialog");setWindowTitle("链接关联");
    setProperty("inlineOptions",inlineMode);resize(460,250);
    auto* layout=new QVBoxLayout(this);WindowParts::dialogInsets(layout);
    auto* controls=new QWidget;auto* row=new QHBoxLayout(controls);row->setContentsMargins(0,0,0,0);row->setSpacing(UiTheme::Spacing2);
    status_=new QLabel;status_->setObjectName("urlProtocolStatus");status_->setTextFormat(Qt::PlainText);status_->setWordWrap(true);
    status_->setMinimumWidth(UiTheme::SettingFieldWidth);status_->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);row->addWidget(status_,1);
    enable_=WindowParts::button("关联此程序");disable_=WindowParts::button("移除关联");
    enable_->setObjectName("enableUrlProtocol");disable_->setObjectName("disableUrlProtocol");
    enable_->setToolTip("关联当前账户的 banapig://import 链接；外部订阅仍需确认后才下载。");
    row->addWidget(enable_);row->addWidget(disable_);
    controls->setMinimumWidth(UiTheme::SettingFieldWidth+UiTheme::CompactButtonWidth+UiTheme::Spacing3);
    WindowParts::settingRow(layout,"链接关联",{},controls,false,{},UiIcons::Glyph::Globe);layout->itemAt(0)->widget()->setProperty("last",true);
    if(!inlineMode){
        auto* buttons=new QDialogButtonBox(QDialogButtonBox::Close);buttons->button(QDialogButtonBox::Close)->setText("关闭");
        layout->addWidget(buttons);connect(buttons,&QDialogButtonBox::rejected,this,&QDialog::reject);
    }
    const auto set=[this](bool enabled){saving_=true;claim_.arm(OperationId::ProtocolSettings,this);enable_->setEnabled(false);disable_->setEnabled(false);controller_->setUrlProtocol(enabled);};
    connect(enable_,&QPushButton::clicked,this,[set]{set(true);});connect(disable_,&QPushButton::clicked,this,[set]{set(false);});
    connect(controller,&AppController::stateChanged,this,[this]{if(controller_->state().busy){enable_->setEnabled(false);disable_->setEnabled(false);}else if(!saving_&&!reading_)refresh();});
    connect(this,&QDialog::finished,this,[this]{claim_.disarm();});
    connect(controller,&AppController::operationFinished,this,[this](bool ok,const QString& message,OperationId id){
        if(!claim_.onFinished(ok,message,id)||!saving_)return;saving_=false;refresh(ok?QString():message);
    });DialogDraftGuard::protect(this,[]{return false;},[this]{return saving_;});refresh();
}
void ProtocolSettingsDialog::refresh(const QString& feedback) {
    if(reading_)return;reading_=true;enable_->setEnabled(false);disable_->setEnabled(false);
    status_->setText("正在读取关联…");
    const QPointer<ProtocolSettingsDialog> guard(this);
    controller_->inspectUrlProtocol([guard,feedback](Result result){
        if(!guard)return;guard->reading_=false;
        if(!result.ok){guard->status_->setText("无法读取关联");guard->status_->setToolTip(result.error);guard->enable_->hide();guard->disable_->hide();return;}
        const bool conflict=result.data.value("conflict").toBool(),enabled=result.data.value("enabled").toBool();
        const QString observed=conflict?"已关联其他程序":enabled?"已关联此程序":"未关联";
        guard->status_->setText((feedback.isEmpty()?QString():feedback+'\n')+observed);
        guard->status_->setToolTip(conflict?"保留现有关联；不会覆盖其他程序":"banapig://import");
        const bool available=!guard->controller_->state().busy&&!guard->controller_->state().readOnly&&!guard->controller_->state().exiting;
        const bool inlineMode=guard->property("inlineOptions").toBool();
        guard->enable_->setVisible(!inlineMode||(!conflict&&!enabled));guard->disable_->setVisible(!inlineMode||(!conflict&&enabled));
        guard->enable_->setEnabled(available&&!conflict&&!enabled);guard->disable_->setEnabled(available&&!conflict&&enabled);
    });
}
}
