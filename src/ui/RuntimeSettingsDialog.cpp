#include <QSignalBlocker>
#include <QCoreApplication>
#include "FormLayout.h"
#include "TaskFooter.h"
#include "RuntimeSettingsDialog.h"
#include "common/TranslationScope.h"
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
    setObjectName("runtimeSettingsDialog");setWindowTitle(QCoreApplication::translate("RuntimeSettings","Proxy runtime settings"));
    setWindowModality(Qt::WindowModal);TaskScrolling::declareEditorOwnsScrolling(this);
    auto* layout=new QVBoxLayout(this);WindowParts::dialogInsets(layout);
    auto* scroll=new QScrollArea;scroll->setWidgetResizable(true);scroll->setFrameShape(QFrame::NoFrame);scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto* body=new QWidget;fieldsBody_=body;fields_=new QVBoxLayout(body);fields_->setContentsMargins(0,0,0,0);scroll->setWidget(body);layout->addWidget(scroll,1);
    auto* form=new FormLayout;form->setVerticalSpacing(UiTheme::Spacing2);fields_->addLayout(form);
    auto* port=new CompactSpinBox;port->setObjectName("mixedPort");port->setRange(1024,65535);port->setValue(initial_.mixedPort);port->setButtonSymbols(QAbstractSpinBox::NoButtons);applyFieldWidth(port,FieldWidth::Short);form->addRow(QCoreApplication::translate("RuntimeSettings","Local port"),port);
    auto* path=new QLineEdit(initial_.corePath);path->setObjectName("customCorePath");auto* fileRow=new QHBoxLayout;fileRow->setSpacing(UiTheme::Spacing2);fileRow->addWidget(path,1);
    auto* browse=WindowParts::quietButton(UiIcons::icon(UiIcons::Glyph::Folder),QCoreApplication::translate("RuntimeSettings","Choose a trusted core file"));browse->setObjectName("runtimeBrowseCore");fileRow->addWidget(browse);form->addRow(QCoreApplication::translate("RuntimeSettings","Core file"),fileRow);
    connect(browse,&QPushButton::clicked,this,[this,path]{const auto file=QFileDialog::getOpenFileName(this,QCoreApplication::translate("RuntimeSettings","Choose a trusted mihomo executable"),{},QCoreApplication::translate("RuntimeSettings","Executables (*.exe)"));if(!file.isEmpty())path->setText(file);});
    auto* log=new CompactComboBox;log->setObjectName("coreLogLevel");for(const auto& entry:QList<QPair<QString,QString>>{{QCoreApplication::translate("RuntimeSettings","Warning"),"warning"},{QCoreApplication::translate("RuntimeSettings","Info"),"info"},{QCoreApplication::translate("RuntimeSettings","Error"),"error"},{QCoreApplication::translate("RuntimeSettings","Debug"),"debug"},{QCoreApplication::translate("RuntimeSettings","Off"),"silent"}})log->addItem(entry.first,entry.second);log->setCurrentIndex(log->findData(initial_.logLevel));applyFieldWidth(log,FieldWidth::Medium);form->addRow(QCoreApplication::translate("RuntimeSettings","Log level"),log);
    auto* ipv6=new CompactComboBox;ipv6->setObjectName("ipv6Mode");auto* delay=new CompactComboBox;delay->setObjectName("unifiedDelayMode");
    for(auto* option:{ipv6,delay}){option->addItem(QCoreApplication::translate("RuntimeSettings","Follow profile"),"source");option->addItem(QCoreApplication::translate("RuntimeSettings","On"),"enabled");option->addItem(QCoreApplication::translate("RuntimeSettings","Off"),"disabled");}
    ipv6->setCurrentIndex(ipv6->findData(initial_.ipv6Mode));delay->setCurrentIndex(delay->findData(initial_.unifiedDelayMode));applyFieldWidth(ipv6,FieldWidth::Medium);applyFieldWidth(delay,FieldWidth::Medium);form->addRow("IPv6",ipv6);form->addRow(QCoreApplication::translate("RuntimeSettings","Unified delay"),delay);
    auto* impact=new QLabel(QCoreApplication::translate("RuntimeSettings","Confirm to validate the configuration and safely restart the proxy if it is running."),this);impact->setWordWrap(true);impact->setProperty("secondary",true);fields_->addWidget(impact);fields_->addStretch();
    draft_=[this,port,path,log,ipv6,delay]{auto next=controller_->settings();next.mixedPort=port->value();next.corePath=path->text().trimmed();next.logLevel=log->currentData().toString();next.ipv6Mode=ipv6->currentData().toString();next.unifiedDelayMode=delay->currentData().toString();return next;};
    for(auto* combo:{log,ipv6,delay})connect(combo,&QComboBox::currentIndexChanged,this,&RuntimeSettingsDialog::refresh);
    connect(port,&QSpinBox::valueChanged,this,&RuntimeSettingsDialog::refresh);connect(path,&QLineEdit::textChanged,this,&RuntimeSettingsDialog::refresh);
    error_=new QLabel;error_->setWordWrap(true);error_->setObjectName("runtimeSettingsError");error_->setTextFormat(Qt::PlainText);error_->setProperty("cardState",true);error_->setProperty("tone","error");layout->addWidget(error_);
    actions_=new TaskFooter(QDialogButtonBox::Ok|QDialogButtonBox::Cancel);static_cast<TaskFooter*>(actions_)->setActionText(QDialogButtonBox::Ok,QCoreApplication::translate("RuntimeSettings","Confirm and apply"));layout->addWidget(actions_);
    connect(actions_,&QDialogButtonBox::accepted,this,&RuntimeSettingsDialog::submit);connect(actions_,&QDialogButtonBox::rejected,this,&QDialog::reject);
    connect(controller_,&AppController::stateChanged,this,&RuntimeSettingsDialog::refresh);
    connect(controller_,&AppController::operationReceipt,this,[this](const Result& receipt,OperationId id){
        if(!claim_.onFinished(receipt,id)||!saving_)return;saving_=false;
        if(receipt.ok){initial_=controller_->settings();accept();}else{failureReason_=receipt.messageText();refresh();}
    });
    bind(draft_);
    auto* language=new TranslationScope(this);language->bind(this,[this,form,port,path,browse,log,ipv6,delay,impact]{
        setWindowTitle(QCoreApplication::translate("RuntimeSettings","Proxy runtime settings"));
        const QStringList labels{QCoreApplication::translate("RuntimeSettings","Local port"),QCoreApplication::translate("RuntimeSettings","Core file"),QCoreApplication::translate("RuntimeSettings","Log level"),"IPv6",QCoreApplication::translate("RuntimeSettings","Unified delay")};
        for(int row=0;row<labels.size();++row)if(auto* item=form->itemAt(row,QFormLayout::LabelRole))if(auto* label=qobject_cast<QLabel*>(item->widget()))label->setText(labels[row]);
        port->setAccessibleName(labels[0]);path->setAccessibleName(labels[1]);log->setAccessibleName(labels[2]);ipv6->setAccessibleName(labels[3]);delay->setAccessibleName(labels[4]);
        browse->setAccessibleName(QCoreApplication::translate("RuntimeSettings","Choose a trusted core file"));browse->setToolTip(QCoreApplication::translate("RuntimeSettings","Choose a trusted core file"));
        {const QSignalBlocker block(log);const QStringList levels{QCoreApplication::translate("RuntimeSettings","Warning"),QCoreApplication::translate("RuntimeSettings","Info"),QCoreApplication::translate("RuntimeSettings","Error"),QCoreApplication::translate("RuntimeSettings","Debug"),QCoreApplication::translate("RuntimeSettings","Off")};for(int i=0;i<levels.size();++i)log->setItemText(i,levels[i]);}
        for(auto* combo:{ipv6,delay}){const QSignalBlocker block(combo);const QStringList values{QCoreApplication::translate("RuntimeSettings","Follow profile"),QCoreApplication::translate("RuntimeSettings","On"),QCoreApplication::translate("RuntimeSettings","Off")};for(int i=0;i<values.size();++i)combo->setItemText(i,values[i]);}
        impact->setText(QCoreApplication::translate("RuntimeSettings","Confirm to validate the configuration and safely restart the proxy if it is running."));
        static_cast<TaskFooter*>(actions_)->setActionText(QDialogButtonBox::Ok,QCoreApplication::translate("RuntimeSettings","Confirm and apply"));refresh();
    });
}
void RuntimeSettingsDialog::bind(std::function<Settings()> draft) {
    draft_=std::move(draft);DialogDraftGuard::protect(this,[this]{return draft_&&!sameRuntime(draft_(),initial_);},[this]{return saving_;});refresh();
}
void RuntimeSettingsDialog::refresh(){
    fieldsBody_->setEnabled(!saving_&&!controller_->state().readOnly&&!controller_->state().exiting);
    const bool available=!saving_&&!controller_->state().busy&&!controller_->state().readOnly&&!controller_->state().exiting;
    const bool stale=!sameRuntime(controller_->settings(),initial_);
    actions_->button(QDialogButtonBox::Ok)->setEnabled(available&&!stale&&draft_&&!sameRuntime(draft_(),initial_));
    if(stale&&!saving_)error_->setText(QCoreApplication::translate("RuntimeSettings","Settings changed elsewhere. Cancel and reopen this window; your input is still here."));
    else if(!failureReason_.render().isEmpty())error_->setText(localized("RuntimeSettings","Could not save: %1").arg(failureReason_).render());
    error_->setVisible(!error_->text().isEmpty());actions_->button(QDialogButtonBox::Cancel)->setEnabled(!saving_);
}
void RuntimeSettingsDialog::submit(){
    refresh();if(!actions_->button(QDialogButtonBox::Ok)->isEnabled())return;
    error_->clear();failureReason_={};saving_=true;claim_.arm(OperationId::SettingsApply,this);refresh();controller_->updateSettings(draft_());
}
}
