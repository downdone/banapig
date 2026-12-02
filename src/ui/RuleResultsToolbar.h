#pragma once
#include "WrapLayout.h"
#include <QComboBox>
#include <QLineEdit>
#include <QWidget>
namespace banapig {
class RuleResultsToolbar final : public QWidget {
public:
    explicit RuleResultsToolbar(QWidget* parent=nullptr):QWidget(parent) {
        setObjectName("ruleResultsToolbar"); auto* layout=new WrapLayout(this);
        scope=new QComboBox(this); scope->setObjectName("ruleScope"); scope->setAccessibleName("规则范围");
        scope->addItems({"前置规则","订阅原规则","追加规则","规则集声明"});
        scope->setToolTip("匹配顺序：前置规则 → 订阅原规则 → 追加规则");
        search=new QLineEdit(this); search->setObjectName("ruleSearch"); search->setPlaceholderText("搜索规则"); search->setAccessibleName("搜索规则");
        layout->addWidget(scope); layout->addWidget(search);
    }
    QComboBox* scope;
    QLineEdit* search;
};
}
