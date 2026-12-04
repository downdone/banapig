#include "FormLayout.h"
#pragma once
#include "UiTheme.h"
#include "WindowUiFactories.h"
#include <QComboBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>
namespace banapig {
// Pure input surface; RuleOverlayDialog owns validation and the overlay draft.
class RuleBuilderPanel final : public QWidget {
public:
    explicit RuleBuilderPanel(QWidget* parent=nullptr):QWidget(parent) {
        setObjectName("ruleBuilder"); setMinimumWidth(UiTheme::DrawerLabelMinWidth*2); setMaximumWidth(UiTheme::DrawerLabelMinWidth*2+UiTheme::ControlHeight);
        auto* layout=new QVBoxLayout(this); layout->setContentsMargins(0,0,UiTheme::Spacing3,0); layout->setSpacing(UiTheme::Spacing2);
        auto* title=new QLabel("添加规则",this); title->setProperty("sectionTitle",true); layout->addWidget(title);
        auto* form=new FormLayout; form->setLabelAlignment(Qt::AlignLeft); form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow); form->setVerticalSpacing(UiTheme::Spacing2);
        type=new QComboBox(this); type->setObjectName("newRuleType"); type->setAccessibleName("新规则类型"); type->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon); type->setMinimumContentsLength(10);
        type->addItems({"DOMAIN-SUFFIX","DOMAIN","DOMAIN-KEYWORD","PROCESS-NAME","IP-CIDR","GEOIP","RULE-SET"});
        value=new QLineEdit(this); value->setObjectName("newRuleValue"); value->setPlaceholderText("example.com"); value->setAccessibleName("规则内容");
        target=new QComboBox(this); target->setObjectName("newRuleTarget"); target->setAccessibleName("目标策略"); target->addItem("DIRECT");
        form->addRow("类型",type); form->addRow("内容",value); form->addRow("策略",target); layout->addLayout(form);
        error_=new QLabel(this); error_->setObjectName("newRuleError"); error_->setProperty("error",true); error_->setWordWrap(true); setError({}); layout->addWidget(error_);
        auto* actions=new QHBoxLayout; actions->setSpacing(UiTheme::Spacing2);
        prepend=WindowParts::button("添加前置"); prepend->setObjectName("addPrependRule"); prepend->setToolTip("在订阅原规则之前匹配");
        append=WindowParts::button("添加追加"); append->setObjectName("addAppendRule"); append->setToolTip("在订阅原规则之后匹配");
        actions->addWidget(prepend); actions->addWidget(append); layout->addLayout(actions); layout->addStretch();
    }
    void setError(const QString& message) {error_->setText(message);error_->setVisible(!message.isEmpty());}
    QComboBox *type,*target;
    QLineEdit* value;
    QPushButton *prepend,*append;
private:
    QLabel* error_;
};
}
