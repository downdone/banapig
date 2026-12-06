#include "RuleBuilderPanel.h"
#include "domain/RuleDraft.h"
#include <QEvent>
#include <QSignalBlocker>

namespace banapig {
RuleBuilderPanel::RuleBuilderPanel(QWidget* parent):QWidget(parent) {
    setObjectName("ruleBuilder");setMinimumWidth(UiTheme::DrawerLabelMinWidth*2);setMaximumWidth(UiTheme::DrawerLabelMinWidth*2+UiTheme::ControlHeight);
    auto* layout=new QVBoxLayout(this);layout->setContentsMargins(0,0,UiTheme::Spacing3,0);layout->setSpacing(UiTheme::Spacing2);
    title_=new QLabel(this);title_->setProperty("sectionTitle",true);layout->addWidget(title_);
    auto* form=new FormLayout;form->setLabelAlignment(Qt::AlignLeft);form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);form->setVerticalSpacing(UiTheme::Spacing2);
    type=new QComboBox(this);type->setObjectName("newRuleType");type->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);type->setMinimumContentsLength(10);
    value=new QLineEdit(this);value->setObjectName("newRuleValue");
    target=new QComboBox(this);target->setObjectName("newRuleTarget");target->addItem(RuleDraft::policyLabel("DIRECT"),"DIRECT");
    typeLabel_=new QLabel(this);valueLabel_=new QLabel(this);targetLabel_=new QLabel(this);
    form->addRow(typeLabel_,type);form->addRow(valueLabel_,value);form->addRow(targetLabel_,target);layout->addLayout(form);
    error_=new QLabel(this);error_->setObjectName("newRuleError");error_->setProperty("error",true);error_->setWordWrap(true);setError({});layout->addWidget(error_);
    auto* actions=new QHBoxLayout;actions->setSpacing(UiTheme::Spacing2);
    prepend=WindowParts::button(QString());prepend->setObjectName("addPrependRule");append=WindowParts::button(QString());append->setObjectName("addAppendRule");
    actions->addWidget(prepend);actions->addWidget(append);layout->addLayout(actions);layout->addStretch();
    connect(type,&QComboBox::currentIndexChanged,this,&RuleBuilderPanel::updateExample);retranslate();
}
void RuleBuilderPanel::retranslate() {
    const auto code=type->currentData().toString();const QSignalBlocker block(type);
    type->clear();for(const auto& rule:RuleDraft::types()){type->addItem(RuleDraft::label(rule).section(" · ",0,0),rule);type->setItemData(type->count()-1,RuleDraft::label(rule),Qt::ToolTipRole);}
    type->setCurrentIndex(qMax(0,type->findData(code)));
    for(int index=0;index<target->count();++index)target->setItemText(index,RuleDraft::policyLabel(target->itemData(index).toString()));
    title_->setText(tr("Add rule"));typeLabel_->setText(tr("Type"));valueLabel_->setText(tr("Match"));targetLabel_->setText(tr("Policy"));
    type->setAccessibleName(tr("Rule type"));value->setAccessibleName(tr("Match value"));target->setAccessibleName(tr("Target policy"));
    prepend->setText(tr("Prepend"));append->setText(tr("Append"));prepend->setToolTip(tr("Match before subscription rules"));append->setToolTip(tr("Match after subscription rules"));updateExample();
}
void RuleBuilderPanel::updateExample() {
    const auto code=type->currentData().toString();
    const bool remaining=code=="MATCH";value->setEnabled(!remaining);
    if(code=="PROCESS-NAME-REGEX")value->setPlaceholderText(QStringLiteral("(?i)^chrome.*\\.exe$"));
    else if(code=="PROCESS-NAME-WILDCARD")value->setPlaceholderText(QStringLiteral("chrome*.exe"));
    else if(code=="PROCESS-PATH-REGEX")value->setPlaceholderText(QStringLiteral("(?i).*[/\\\\]chrome\\.exe$"));
    else if(code=="PROCESS-PATH-WILDCARD")value->setPlaceholderText(QStringLiteral("*\\chrome.exe"));
    else if(code=="PROCESS-PATH")value->setPlaceholderText(QStringLiteral("C:\\Apps\\chrome.exe"));
    else if(code=="PROCESS-NAME")value->setPlaceholderText(QStringLiteral("chrome.exe"));
    else if(code.contains("CIDR"))value->setPlaceholderText(code=="IP-CIDR6"?QStringLiteral("2001:db8::/32"):QStringLiteral("192.168.0.0/16"));
    else if(code.contains("PORT"))value->setPlaceholderText(QStringLiteral("443"));
    else if(code=="GEOIP")value->setPlaceholderText(QStringLiteral("CN"));
    else if(code=="GEOSITE")value->setPlaceholderText(QStringLiteral("category-dev"));
    else if(code=="RULE-SET")value->setPlaceholderText(tr("Declared rule set name"));
    else value->setPlaceholderText(remaining?QString():QStringLiteral("example.com"));
    value->setToolTip(code.endsWith("-WILDCARD")?tr("Use * for any text and ? for one character"):code.endsWith("-REGEX")?tr("Regular expression; the core validates syntax before saving"):QString());
}
void RuleBuilderPanel::changeEvent(QEvent* event) {
    QWidget::changeEvent(event);if(event->type()==QEvent::LanguageChange)retranslate();
}
}
