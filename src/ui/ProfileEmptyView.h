#pragma once
#include "WindowUiFactories.h"
#include <QVBoxLayout>

namespace banapig {
inline QPushButton* populateProfileEmptyView(QWidget* host, const QString& actionName) {
    auto* layout=new QVBoxLayout(host);
    layout->addStretch(1);
    const auto copy=WindowParts::profileSetupCopy(false);
    auto* title=UiText::label(copy.title);
    title->setAlignment(Qt::AlignCenter);
    layout->addWidget(title);
    auto* action=WindowParts::button(copy.action,WindowParts::ButtonTier::Primary);
    action->setObjectName(actionName);
    layout->addWidget(action,0,Qt::AlignHCenter);
    layout->addStretch(2);
    return action;
}
}
