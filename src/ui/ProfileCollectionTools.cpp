// CONTRACT owner=ui layer=ui
// invariant: collection and current-object commands occupy separate, fixed icon groups
// forbidden: inferring the target from a hovered or batch-selected profile, or starting processes here
// lifecycle: the application header owns this renderer and supplies command availability
// tests: subscription_cards_ui
// spec: docs/design/banapig-ui-ux-program.md
#include "ProfileCollectionTools.h"
#include "UiTheme.h"
#include "UiIcons.h"
#include <QHBoxLayout>
#include <QToolButton>
#include <QFrame>
#include <QSignalBlocker>
namespace banapig {
ProfileCollectionTools::ProfileCollectionTools(QWidget* parent):QWidget(parent) {
    setObjectName("profileCollectionTools");
    auto* row=new QHBoxLayout(this);row->setContentsMargins(0,0,0,0);row->setSpacing(UiTheme::Spacing2);
    const auto tool=[this,row](const QString& id,const QString& label) {
        auto* button=new QToolButton(this);button->setObjectName(id);button->setProperty("quiet",true);
        button->setFixedSize(UiTheme::MinimumTarget,UiTheme::MinimumTarget);
        button->setIconSize(QSize(design::ShadowrocketStyle::icons.body,design::ShadowrocketStyle::icons.body));
        button->setAccessibleName(label);button->setToolTip(label);button->setFocusPolicy(Qt::StrongFocus);
        row->addWidget(button);return button;
    };
    batch_=tool("manageProfileSelection","批量管理");batch_->setCheckable(true);
    update_=tool("updateAllProfiles","全部检查更新");
    auto* divider=new QFrame(this);divider->setObjectName("profileToolDivider");divider->setFixedWidth(UiTheme::SpacingLineTight);
    divider->setFixedHeight(design::ShadowrocketStyle::icons.body);row->addWidget(divider);
    preview_=tool("previewCurrentProfile","查看当前配置（脱敏）");
    reload_=tool("reapplyCurrentProfile","重新应用当前订阅");
    connect(batch_,&QToolButton::toggled,this,&ProfileCollectionTools::batchToggled);
    connect(update_,&QToolButton::clicked,this,&ProfileCollectionTools::updateRequested);
    connect(preview_,&QToolButton::clicked,this,&ProfileCollectionTools::previewRequested);
    connect(reload_,&QToolButton::clicked,this,&ProfileCollectionTools::reloadRequested);
    connect(UiTheme::notifier(),&UiTheme::AppearanceNotifier::changed,this,&ProfileCollectionTools::applyIcons);applyIcons();
}
void ProfileCollectionTools::applyIcons() {
    using G=UiIcons::Glyph;
    batch_->setIcon(UiIcons::icon(G::Check,UiTheme::Secondary));update_->setIcon(UiIcons::icon(G::Refresh,UiTheme::Secondary));
    preview_->setIcon(UiIcons::icon(G::List,UiTheme::Secondary));reload_->setIcon(UiIcons::icon(G::Play,UiTheme::Secondary));
}
void ProfileCollectionTools::sync(const State& state) {
    const QSignalBlocker block(batch_);batch_->setChecked(state.batch);batch_->setEnabled(state.hasItems);
    update_->setEnabled(state.updating||(state.canUpdate&&state.writable));update_->setToolTip(state.updating?"查看更新进度":"全部检查更新");
    preview_->setEnabled(state.hasCurrent&&state.writable);reload_->setEnabled(state.hasCurrent&&state.writable);
}
}
