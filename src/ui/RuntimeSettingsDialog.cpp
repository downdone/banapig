#include "FormLayout.h"
#include "TaskFooter.h"
#include "RuntimeSettingsDialog.h"
#include "app/AppController.h"
#include "WindowUiFactories.h"
#include "CompactComboBox.h"
#include "CompactSpinBox.h"
#include "FormField.h"
#include <QHBoxLayout>
#include <QLineEdit>
#include <QFileDialog>
#include <QFormLayout>
#include <QDialogButtonBox>
#include <QLabel>
#include <QPushButton>
#include <QScrollArea>
namespace banapig {
namespace {
bool sameRuntime(const Settings& left,const Settings& right) {
    return left.mixedPort==right.mixedPort&&left.corePath==right.corePath
        &&left.logLevel==right.logLevel&&left.ipv6Mode==right.ipv6Mode
        &&left.unifiedDelayMode==right.unifiedDelayMode;
}
}
RuntimeSettingsDialog::RuntimeSettingsDialog(AppController* controller,QWidget* parent)
    :TaskDialog(parent),controller_(controller),initial_(controller->settings()) {
    setObjectName("runtimeSettingsDialog");setWindowTitle("代理运行参数");
    setWindowModality(Qt::WindowModal);TaskScrolling::declareEditorOwnsScrolling(this);
    auto* layout=new QVBoxLayout(this);WindowParts::dialogInsets(layout);
    auto* scroll=new QScrollArea;scroll->setWidgetResizable(true);scroll->setFrameShape(QFrame::NoFrame);scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto* body=new QWidget;fieldsBody_=body;fields_=new QVBoxLayout(body);fields_->setContentsMargins(0,0,0,0);scroll->setWidget(body);layout->addWidget(scroll,1);
    auto* form=new FormLayout;form->setVerticalSpacing(UiTheme::Spacing2);fields_->addLayout(form);
    auto* port=new CompactSpinBox;port->setObjectName("mixedPort");port->setRange(1024,65535);port->setValue(initial_.mixedPort);port->setButtonSymbols(QAbstractSpinBox::NoButtons);applyFieldWidth(port,FieldWidth::Short);form->addRow("本地端口",port);
    auto* path=new QLineEdit(initial_.corePath);path->setObjectName("customCorePath");auto* fileRow=new QHBoxLayout;fileRow->setSpacing(UiTheme::Spacing2);fileRow->addWidget(path,1);
    auto* browse=WindowParts::quietButton(UiIcons::icon(UiIcons::Glyph::Folder),"选择可信内核文件");browse->setObjectName("runtimeBrowseCore");fileRow->addWidget(browse);form->addRow("内核文件",fileRow);
    connect(browse,&QPushButton::clicked,this,[this,path]{const auto file=QFileDialog::getOpenFileName(this,"选择可信 mihomo",{},"程序 (*.exe)");if(!file.isEmpty())path->setText(file);});
    auto* log=new CompactComboBox;log->setObjectName("coreLogLevel");for(const auto& entry:QList<QPair<QString,QString>>{{"警告","warning"},{"信息","info"},{"错误","error"},{"调试","debug"},{"关闭","silent"}})log->addItem(entry.first,entry.second);log->setCurrentIndex(log->findData(initial_.logLevel));applyFieldWidth(log,FieldWidth::Medium);form->addRow("日志等级",log);
    auto* ipv6=new CompactComboBox;ipv6->setObjectName("ipv6Mode");auto* delay=new CompactComboBox;delay->setObjectName("unifiedDelayMode");
    for(auto* option:{ipv6,delay}){option->addItem("跟随订阅","source");option->addItem("开启","enabled");option->addItem("关闭","disabled");}
    ipv6->setCurrentIndex(ipv6->findData(initial_.ipv6Mode));delay->setCurrentIndex(delay->findData(initial_.unifiedDelayMode));applyFieldWidth(ipv6,FieldWidth::Medium);applyFieldWidth(delay,FieldWidth::Medium);form->addRow("IPv6",ipv6);form->addRow("统一延迟",delay);
    auto* impact=new QLabel("确认后校验配置；正在运行的代理会安全重启。",this);impact->setWordWrap(true);impact->setProperty("secondary",true);fields_->addWidget(impact);fields_->addStretch();
    draft_=[this,port,path,log,ipv6,delay]{auto next=controller_->settings();next.mixedPort=port->value();next.corePath=path->text().trimmed();next.logLevel=log->currentData().toString();next.ipv6Mode=ipv6->currentData().toString();next.unifiedDelayMode=delay->currentData().toString();return next;};
    for(auto* combo:{log,ipv6,delay})connect(combo,&QComboBox::currentIndexChanged,this,&RuntimeSettingsDialog::refresh);
    connect(port,&QSpinBox::valueChanged,this,&RuntimeSettingsDialog::refresh);connect(path,&QLineEdit::textChanged,this,&RuntimeSettingsDialog::refresh);
    error_=new QLabel;error_->setWordWrap(true);error_->setObjectName("runtimeSettingsError");error_->setTextFormat(Qt::PlainText);error_->setProperty("cardState",true);error_->setProperty("tone","error");layout->addWidget(error_);
    actions_=new TaskFooter(QDialogButtonBox::Ok|QDialogButtonBox::Cancel);actions_->button(QDialogButtonBox::Ok)->setText("确认并生效");layout->addWidget(actions_);
    connect(actions_,&QDialogButtonBox::accepted,this,&RuntimeSettingsDialog::submit);connect(actions_,&QDialogButtonBox::rejected,this,&QDialog::reject);
    connect(controller_,&AppController::stateChanged,this,&RuntimeSettingsDialog::refresh);
    connect(controller_,&AppController::operationFinished,this,[this](bool ok,const QString& reason,OperationId id){
        if(!claim_.onFinished(ok,reason,id)||!saving_)return;saving_=false;
        if(ok){initial_=controller_->settings();accept();}else{error_->setText("未能保存："+reason);refresh();}
    });
    bind(draft_);
}
void RuntimeSettingsDialog::bind(std::function<Settings()> draft) {
    draft_=std::move(draft);DialogDraftGuard::protect(this,[this]{return draft_&&!sameRuntime(draft_(),initial_);},[this]{return saving_;});refresh();
}
void RuntimeSettingsDialog::refresh(){
    fieldsBody_->setEnabled(!saving_&&!controller_->state().readOnly&&!controller_->state().exiting);
    const bool available=!saving_&&!controller_->state().busy&&!controller_->state().readOnly&&!controller_->state().exiting;
    const bool stale=!sameRuntime(controller_->settings(),initial_);
    actions_->button(QDialogButtonBox::Ok)->setEnabled(available&&!stale&&draft_&&!sameRuntime(draft_(),initial_));
    if(stale&&!saving_)error_->setText("设置已在其他位置更新，请取消后重新打开；当前输入仍保留。");
    error_->setVisible(!error_->text().isEmpty());actions_->button(QDialogButtonBox::Cancel)->setEnabled(!saving_);
}
void RuntimeSettingsDialog::submit(){
    refresh();if(!actions_->button(QDialogButtonBox::Ok)->isEnabled())return;
    error_->clear();saving_=true;claim_.arm(OperationId::SettingsApply,this);refresh();controller_->updateSettings(draft_());
}
}
