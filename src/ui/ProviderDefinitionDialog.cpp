#include "FormLayout.h"
#include "TaskFooter.h"
// CONTRACT owner=ui layer=ui
// invariant: provider edits remain bound to the explicit profile and provider identity
// forbidden: logging provider source credentials or overwriting a changed object
// lifecycle: one draft and expected snapshot settle only through Controller receipt
// tests: provider_edits_tests, appearance_prefs_tests
// spec: docs/architecture.md
#include "WindowUiFactories.h"
#include "ProviderDefinitionDialog.h"
#include "ContextNote.h"
#include "CompactComboBox.h"
#include "DialogDraftGuard.h"
#include "domain/ProviderEdits.h"
#include "domain/RuleDraft.h"
#include "UiText.h"
#include "common/TranslationScope.h"
#include <QSignalBlocker>
#include <QCheckBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>

namespace banapig {
ProviderDefinitionDialog::ProviderDefinitionDialog(const QString& name,const QJsonObject& initial,const QSet<QString>& occupied,const QStringList& targets,bool canAddRule,QWidget* parent):TaskDialog(parent),occupied_(occupied),adding_(name.isEmpty()) {
    setAttribute(Qt::WA_DeleteOnClose); setObjectName("providerDefinitionDialog"); UiText::set(this,"windowTitle",adding_?localized("ProviderDefinition","Add remote rule set"):localized("ProviderDefinition","Edit rule set declaration")); auto* box=new QVBoxLayout(this); WindowParts::dialogInsets(box);  auto* form=new FormLayout;
    name_=new QLineEdit(name); name_->setObjectName("ruleProviderName"); name_->setMaxLength(qMax(128,name.size())); name_->setReadOnly(!adding_); UiText::set(name_,"placeholderText",localized("ProviderDefinition","For example, CustomSites")); form->addRow(localized("ProviderDefinition","Name"),name_);
    url_=new QLineEdit(initial.value("url").toString()); url_->setObjectName("ruleProviderUrl"); url_->setMaxLength(qMax(2048,initial.value("url").toString().size())); url_->setEchoMode(QLineEdit::Password); url_->setPlaceholderText("https://example.com/rules.yaml"); form->addRow(localized("ProviderDefinition","HTTPS URL"),url_);
    behavior_=new CompactComboBox; behavior_->setObjectName("ruleProviderBehavior"); behavior_->addItem(QString(),"domain"); behavior_->addItem(QString(),"ipcidr"); behavior_->addItem(QString(),"classical"); behavior_->setCurrentIndex(qMax(0,behavior_->findData(initial.value("behavior").toString("domain")))); form->addRow(localized("ProviderDefinition","Behavior"),behavior_);
    format_=new CompactComboBox; format_->setObjectName("ruleProviderFormat"); for (const auto& item:QStringList{"yaml","text","mrs"}) format_->addItem(item.toUpper(),item); format_->setCurrentIndex(qMax(0,format_->findData(initial.value("format").toString("yaml")))); form->addRow(localized("ProviderDefinition","Format"),format_); box->addLayout(form);
    auto* show=new QCheckBox;show->setObjectName("showPrivateRuleProviderAddress");UiText::set(show,"text",localized("ProviderDefinition","Show private address")); box->addWidget(show); connect(show,&QCheckBox::toggled,this,[this](bool visible) { url_->setEchoMode(visible?QLineEdit::Normal:QLineEdit::Password); });
    reference_=new QCheckBox;UiText::set(reference_,"text",localized("ProviderDefinition","Also prepend a reference rule")); reference_->setObjectName("addRuleProviderReference"); reference_->setEnabled(canAddRule); box->addWidget(reference_); target_=new CompactComboBox; target_->setObjectName("ruleProviderTarget"); for (const auto& item:targets) target_->addItem(QString(),item); target_->setEnabled(false); box->addWidget(target_); connect(reference_,&QCheckBox::toggled,target_,&QWidget::setEnabled);
    box->addWidget(contextNote(localized("ProviderDefinition","Downloaded and validated when rules are saved."),localized("ProviderDefinition","Adding to the draft makes no network request. Saving the rules downloads and validates; failure preserves the previous version. Source subscription content is unchanged."))); hint_=new QLabel;hint_->setObjectName("providerDefinitionHint"); hint_->setTextFormat(Qt::PlainText); hint_->setWordWrap(true); box->addWidget(hint_);
    auto* buttons=new TaskFooter(QDialogButtonBox::Save|QDialogButtonBox::Cancel); save_=buttons->button(QDialogButtonBox::Save); buttons->setActionText(QDialogButtonBox::Save,localized("ProviderDefinition","Add to draft")); save_->setObjectName("stageRuleProvider"); buttons->setActionText(QDialogButtonBox::Cancel,localized("ProviderDefinition","Cancel")); box->addStretch(1);box->addWidget(buttons); connect(buttons,&QDialogButtonBox::accepted,this,&QDialog::accept); connect(buttons,&QDialogButtonBox::rejected,this,&QDialog::reject);
    const auto baseline=definition(); const auto baselineName=providerName(); DialogDraftGuard::protect(this,[this,baseline,baselineName] { return providerName()!=baselineName||definition()!=baseline||reference_->isChecked(); });
    for (auto* field:{name_,url_}) connect(field,&QLineEdit::textChanged,this,[this] { validate(); }); for (auto* field:{behavior_,format_,target_}) connect(field,&QComboBox::currentIndexChanged,this,[this] { validate(); }); connect(reference_,&QCheckBox::toggled,this,[this] { validate(); });
    const auto retranslate=[this]{
        const QSignalBlocker behaviorBlock(behavior_),targetBlock(target_);
        behavior_->setItemText(0,localized("ProviderDefinition","Domains · domain").render());behavior_->setItemText(1,localized("ProviderDefinition","IP subnets · ipcidr").render());behavior_->setItemText(2,localized("ProviderDefinition","Full rules · classical").render());
        for(int i=0;i<target_->count();++i)target_->setItemText(i,RuleDraft::policyLabel(target_->itemData(i).toString()));
        validate();
    };
    auto* language=new TranslationScope(this);language->bind(this,retranslate);retranslate();
}
QString ProviderDefinitionDialog::providerName() const { return name_->text().trimmed(); }
QJsonObject ProviderDefinitionDialog::definition() const { return {{"url",url_->text().trimmed()},{"behavior",behavior_->currentData().toString()},{"format",format_->currentData().toString()}}; }
bool ProviderDefinitionDialog::addReference() const { return reference_->isChecked(); }
QString ProviderDefinitionDialog::target() const { return target_->currentData().toString(); }
void ProviderDefinitionDialog::validate() { auto result=validateRuleProviderEdits({{providerName(),definition()}}); if (adding_&&occupied_.contains(providerName())) result=Result::fail(localized("ProviderDefinition","A rule set with this name already exists; edit or restore its declaration")); if (reference_->isChecked()&&target().isEmpty()) result=Result::fail(localized("ProviderDefinition","Choose a target policy for the reference")); UiText::set(hint_,"text",result.ok?LocalizedText{}:result.errorMessage()); save_->setEnabled(result.ok); }
}
