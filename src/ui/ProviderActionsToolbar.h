#include "TaskFooter.h"
#pragma once
#include "WindowUiFactories.h"
#include "WrapLayout.h"
#include <QDialogButtonBox>
#include <QPushButton>
#include <array>
#include <utility>
namespace banapig {
// Presentation only: the owning task connects commands and projects availability.
class ProviderActionsToolbar final : public QWidget {
public:
    enum class Action { Reload, Refresh, Policy, All, Compare };
    explicit ProviderActionsToolbar(QWidget* parent=nullptr):QWidget(parent) {
        setObjectName("providerToolbar");auto* row=new WrapLayout(this);
        const std::array<std::pair<LocalizedText,const char*>,5> entries{{
            {localized("ProviderActionsToolbar","Refresh list"),"reloadProviderList"},{localized("ProviderActionsToolbar","Update selected"),"refreshProvider"},{localized("ProviderActionsToolbar","Download and updates\u2026"),"providerPolicy"},{localized("ProviderActionsToolbar","Update all"),"refreshAllProviders"},{localized("ProviderActionsToolbar","Review changes / Apply"),"providerApplyCandidate"}}};
        for(size_t i=0;i<entries.size();++i){auto* control=WindowParts::button(entries[i].first);control->setObjectName(QString::fromUtf8(entries[i].second));buttons_[i]=control;row->addWidget(control);}
        close_=new TaskFooter(QDialogButtonBox::Close);row->addWidget(close_);
    }
    QPushButton* button(Action action)const{return buttons_[size_t(action)];}
    QDialogButtonBox* closeButtons()const{return close_;}
private:
    std::array<QPushButton*,5> buttons_{};
    QDialogButtonBox* close_;
};
}
