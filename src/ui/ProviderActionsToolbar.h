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
        const std::array<std::pair<const char*,const char*>,5> entries{{
            {"刷新列表","reloadProviderList"},{"更新选中","refreshProvider"},{"下载与更新…","providerPolicy"},{"更新全部","refreshAllProviders"},{"查看变化 / 应用","providerApplyCandidate"}}};
        for(size_t i=0;i<entries.size();++i){auto* control=WindowParts::button(QString::fromUtf8(entries[i].first));control->setObjectName(QString::fromUtf8(entries[i].second));buttons_[i]=control;row->addWidget(control);}
        close_=new TaskFooter(QDialogButtonBox::Close);close_->button(QDialogButtonBox::Close)->setText("关闭");row->addWidget(close_);
    }
    QPushButton* button(Action action)const{return buttons_[size_t(action)];}
    QDialogButtonBox* closeButtons()const{return close_;}
private:
    std::array<QPushButton*,5> buttons_{};
    QDialogButtonBox* close_;
};
}
