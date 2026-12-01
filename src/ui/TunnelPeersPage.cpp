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
    content->setSpacing(UiTheme::PanelGap);
    content->setAlignment(Qt::AlignTop);
    auto* header=new QHBoxLayout;
    header->setSpacing(UiTheme::Spacing3);
    auto* run=WindowParts::button("返回运行",WindowParts::ButtonTier::Quiet);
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
        sample->setText(stamp.isValid()?"采样于 "+stamp.toString("MM-dd HH:mm:ss"):QString("尚无采样"));
        const auto version=detail.version.isEmpty()?QString("待确认"):detail.version;
        context->setToolTip("运行版本 "+version+"\n会话分流范围："+
            (detail.routes.isEmpty()?QString("尚无回读网段"):detail.routes.join("、")));
        sample->setToolTip("会话累计量；网段属于整个会话，不表示单个 Peer 的路由归属");
    };
    connect(controller,&AppController::wireGuardChanged,this,refresh);
    connect(controller,&AppController::profilesChanged,this,refresh);
    refresh();
}
}
