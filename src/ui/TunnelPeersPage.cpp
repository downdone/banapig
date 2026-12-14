#include "common/TranslationScope.h"
#include <QCoreApplication>
#include "UiText.h"
#include "TunnelPeersPage.h"
#include "domain/TunnelMetrics.h"
#include "app/AppController.h"
#include "UiTheme.h"
#include "WindowUiFactories.h"
#include <QDateTime>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>

namespace banapig {
TunnelPeersPage::TunnelPeersPage(AppController* controller,QWidget* parent):QWidget(parent) {
    setObjectName("tunnelPeersPage");
    auto* content=new QVBoxLayout(this);
    content->setContentsMargins(0,0,0,0);
    UiTheme::bindSpacing(content,UiTheme::LayoutRhythm::Sections);
    content->setAlignment(Qt::AlignTop);
    auto* header=new QHBoxLayout;
    header->setSpacing(UiTheme::Spacing3);
    auto* run=WindowParts::button(localized("TunnelPeersPage","Back to runtime"),WindowParts::ButtonTier::Quiet);
    run->setObjectName("tunnelPeerRun");
    header->addWidget(run);
    auto* context=new QLabel;
    context->setObjectName("tunnelPeerContext"); context->setWordWrap(true);
    context->setTextFormat(Qt::PlainText);
    context->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);
    header->addWidget(context,1);
    content->addLayout(header);
    auto* sample=new QLabel;
    sample->setObjectName("tunnelPeerSample");
    sample->setProperty("secondary",true);
    UiTheme::applyTextRole(sample,UiTheme::TextRole::Caption);
    content->addWidget(sample);
    content->addStretch(1);
    connect(run,&QPushButton::clicked,this,&TunnelPeersPage::runPageRequested);
    const auto refresh=[controller,context,sample] {
        const auto detail=controller->tunnelDetail();
        QString name;
        for (const auto& profile:controller->wireGuardProfiles())
            if (profile.id==detail.profileId) name=profile.name;
        context->setText(name);
        const auto stamp=QDateTime::fromString(detail.sampledAt,Qt::ISODateWithMs).toLocalTime();
        sample->setVisible(detail.active);
        sample->setText(stamp.isValid()?QCoreApplication::translate("TunnelPeersPage","Sampled at ")+stamp.toString("MM-dd HH:mm:ss"):QCoreApplication::translate("TunnelPeersPage","No samples yet"));
        const auto version=detail.version.isEmpty()?QCoreApplication::translate("TunnelPeersPage","Unconfirmed"):detail.version;
        context->setToolTip(QCoreApplication::translate("TunnelPeersPage","Runtime version ")+version+QCoreApplication::translate("TunnelPeersPage","\nSession split subnets: ")+
            (detail.routes.isEmpty()?QCoreApplication::translate("TunnelPeersPage","No observed subnets yet"):detail.routes.join("、")));
        UiText::set(sample,"toolTip",localized("TunnelPeersPage","Session totals; subnets belong to the whole session and do not identify individual peer routes"));
    };
    connect(controller,&AppController::wireGuardChanged,this,refresh);
    connect(controller,&AppController::profilesChanged,this,refresh);
    // Repaint the current snapshot without restarting work.
    auto* language=new TranslationScope(this);language->bind(this,refresh);
    refresh();
}
}
