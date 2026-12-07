// CONTRACT owner=ui layer=ui
// invariant: only an explicit fresh definition is staged; the parent owns persistence
// forbidden: Controller or OS commands, logging YAML, replacing a stale parent draft
// lifecycle: parent-owned dialog; callbacks run on UI thread; draft guard retains unsynced fields
// tests: proxy_edits_tests, yaml_forms_tests
// spec: docs/adr/0095-qt-internationalization.md
#include "ProxyDefinitionDialog.h"
#include "ContextNote.h"
#include "DialogDraftGuard.h"
#include "FormLayout.h"
#include "TaskFooter.h"
#include "WindowUiFactories.h"
#include "YamlFormEditor.h"
#include "common/TranslationScope.h"
#include <QCoreApplication>
#include <QDialogButtonBox>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QVBoxLayout>
namespace banapig {
ProxyDefinitionDialog::ProxyDefinitionDialog(ProxyDefinitionDraft draft,std::function<bool()> current,Stage stage,QWidget* parent):TaskDialog(parent){
    setAttribute(Qt::WA_DeleteOnClose);setObjectName("proxyEntryDialog");setTaskWindowKind(TaskWindowKind::TextEditor);
    auto* layout=new QVBoxLayout(this);auto* name=new QLineEdit(draft.name);name->setMaxLength(256);name->setObjectName("proxyEntryName");name->setReadOnly(!draft.creating);
    auto* form=new FormLayout;auto* nameLabel=new QLabel;form->addRow(nameLabel,name);layout->addLayout(form);
    auto* text=new QPlainTextEdit(draft.yaml);text->setObjectName("proxyEntryYaml");UiTheme::applyTextRole(text,UiTheme::TextRole::Code);
    text->setPlaceholderText(draft.kind=="nodes"?"name: MyNode\ntype: socks5\nserver: example.com\nport: 1080":"name: MyGroup\ntype: select\nproxies: [DIRECT]");
    auto* fields=new YamlFormEditor(draft.kind,text,this,name);layout->addWidget(fields,1);if(draft.kind=="groups")fields->setReferenceOptions(draft.members,draft.providers);
    const auto initial=draft.yaml,selected=draft.name;
    DialogDraftGuard::protect(this,[text,name,initial,selected,fields]{return text->toPlainText()!=initial||name->text()!=selected||fields->unapplied();});
    auto* guidance=contextNote(QString(),QString());layout->addWidget(guidance);
    issueLabel_=new QLabel;issueLabel_->setObjectName("proxyEntryFeedback");issueLabel_->setTextFormat(Qt::PlainText);issueLabel_->setWordWrap(true);layout->addWidget(issueLabel_);
    auto* actions=new TaskFooter(QDialogButtonBox::Ok|QDialogButtonBox::Cancel);auto* keep=actions->button(QDialogButtonBox::Ok);keep->setObjectName("acceptProxyEntry");layout->addWidget(actions);
    connect(actions,&QDialogButtonBox::rejected,this,&QDialog::reject);const auto update=[fields,keep]{keep->setEnabled(fields->readyToStage());};connect(fields,&YamlFormEditor::activityChanged,this,update);update();
    connect(actions,&QDialogButtonBox::accepted,this,[this,draft,current=std::move(current),stage=std::move(stage),name,text,fields]{
        if(!current()){issue_=Issue::Stale;renderIssue();return;}if(!fields->readyToStage())return;const auto value=name->text();
        if(fields->identity()!=value){issue_=Issue::Identity;renderIssue();return;}
        if(value.trimmed()!=value||value.isEmpty()||text->toPlainText().toUtf8().size()>64*1024||(draft.creating&&draft.existingNames.contains(value))){issue_=Issue::Invalid;renderIssue();return;}
        stage(value,text->toPlainText());accept();
    });
    const auto retranslate=[this,creating=draft.creating,nameLabel,name,guidance,actions]{
        // Text refresh must not refill YAML or change the parent freshness snapshot.
        setWindowTitle(creating?QCoreApplication::translate("ProxyDefinition","Add definition"):QCoreApplication::translate("ProxyDefinition","Edit definition"));
        nameLabel->setText(QCoreApplication::translate("ProxyDefinition","Name"));name->setAccessibleName(nameLabel->text());
        setContextNoteText(guidance,QCoreApplication::translate("ProxyDefinition","Use the same name in YAML and above."),QCoreApplication::translate("ProxyDefinition","Enter one mihomo YAML definition with the same name. Node credentials stay in this editor and are never logged."));
        actions->setActionText(QDialogButtonBox::Ok,QCoreApplication::translate("ProxyDefinition","Keep in draft"));actions->setActionText(QDialogButtonBox::Cancel,QCoreApplication::translate("ProxyDefinition","Cancel"));renderIssue();
    };
    auto* language=new TranslationScope(this);language->bind(this,retranslate);retranslate();
}
void ProxyDefinitionDialog::renderIssue(){
    issueLabel_->setText(issue_==Issue::Stale?QCoreApplication::translate("ProxyDefinition","The running state or source version changed. Reopen this task; your draft is preserved."):issue_==Issue::Identity?QCoreApplication::translate("ProxyDefinition","The YAML name must match the name above before staging."):issue_==Issue::Invalid?QCoreApplication::translate("ProxyDefinition","Use a unique non-empty name without surrounding spaces and a definition within 64 KiB."):QString());
}
}
