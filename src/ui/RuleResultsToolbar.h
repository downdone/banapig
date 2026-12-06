#pragma once
#include "WrapLayout.h"
#include <QComboBox>
#include <QLineEdit>
#include <QWidget>
#include <QCoreApplication>
#include <QEvent>
#include <QSignalBlocker>
namespace banapig {
class RuleResultsToolbar final : public QWidget {
public:
    explicit RuleResultsToolbar(QWidget* parent=nullptr):QWidget(parent) {
        setObjectName("ruleResultsToolbar"); auto* layout=new WrapLayout(this);
        scope=new QComboBox(this); scope->setObjectName("ruleScope"); scope->setAccessibleName(QCoreApplication::translate("RuleResultsToolbar","Rule scope"));
        scope->addItems({QCoreApplication::translate("RuleResultsToolbar","Prepend rules"),QCoreApplication::translate("RuleResultsToolbar","Subscription rules"),QCoreApplication::translate("RuleResultsToolbar","Append rules"),QCoreApplication::translate("RuleResultsToolbar","Rule set declarations")});
        scope->setToolTip(QCoreApplication::translate("RuleResultsToolbar","Match order: prepend → subscription → append"));
        search=new QLineEdit(this); search->setObjectName("ruleSearch"); search->setPlaceholderText(QCoreApplication::translate("RuleResultsToolbar","Search rules")); search->setAccessibleName(QCoreApplication::translate("RuleResultsToolbar","Search rules"));
        layout->addWidget(scope); layout->addWidget(search);
    }
    QComboBox* scope;
    QLineEdit* search;
protected:
    void changeEvent(QEvent* event) override {
        QWidget::changeEvent(event);
        if(event->type()!=QEvent::LanguageChange) return;
        // Update labels in place: scope selection and the search draft are user state.
        const QSignalBlocker block(scope);
        const QStringList labels{QCoreApplication::translate("RuleResultsToolbar","Prepend rules"),QCoreApplication::translate("RuleResultsToolbar","Subscription rules"),QCoreApplication::translate("RuleResultsToolbar","Append rules"),QCoreApplication::translate("RuleResultsToolbar","Rule set declarations")};
        for(int i=0;i<labels.size();++i) scope->setItemText(i,labels[i]);
        scope->setAccessibleName(QCoreApplication::translate("RuleResultsToolbar","Rule scope"));
        scope->setToolTip(QCoreApplication::translate("RuleResultsToolbar","Match order: prepend → subscription → append"));
        search->setPlaceholderText(QCoreApplication::translate("RuleResultsToolbar","Search rules"));
        search->setAccessibleName(search->placeholderText());
    }
};
}
