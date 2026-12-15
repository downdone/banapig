// CONTRACT owner=ui layer=ui
// invariant: collection and current-object commands occupy separate, fixed icon groups
// forbidden: inferring the target from a hovered or batch-selected profile, or starting processes here
// lifecycle: the proxy profile collection owns this renderer; the host supplies command availability
// tests: subscription_cards_ui
// spec: docs/design/banapig-ui-ux-program.md
#include "ButtonTier.h"
#include "UiText.h"
#include <QCoreApplication>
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
    const auto tool=[this,row](const QString& id,const LocalizedText& label) {
        auto* button=new QToolButton(this);button->setObjectName(id);WindowParts::applyButtonTier(button,WindowParts::ButtonTier::Quiet);
        button->setFixedSize(UiTheme::MinimumTarget,UiTheme::MinimumTarget);
        button->setIconSize(QSize(design::ShadowrocketStyle::icons.body,design::ShadowrocketStyle::icons.body));
        UiText::set(button,"accessibleName",label);UiText::set(button,"toolTip",label);button->setFocusPolicy(Qt::StrongFocus);
        row->addWidget(button);return button;
    };
    batch_=tool("manageProfileSelection",localized("ProfileCollectionTools","Manage selection"));batch_->setCheckable(true);
    update_=tool("updateAllProfiles",localized("ProfileCollectionTools","Check all for updates"));
    auto* divider=new QFrame(this);divider->setObjectName("profileToolDivider");divider->setFixedWidth(UiTheme::SpacingLineTight);
    divider->setFixedHeight(design::ShadowrocketStyle::icons.body);row->addWidget(divider);
    preview_=tool("previewCurrentProfile",localized("ProfileCollectionTools","View current profile (redacted)"));
    reload_=tool("reapplyCurrentProfile",localized("ProfileCollectionTools","Reapply current subscription"));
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
    setVisible(state.hasItems || state.updating);
    const QSignalBlocker block(batch_);batch_->setChecked(state.batch);batch_->setEnabled(state.hasItems);
    update_->setEnabled(state.updating||(state.canUpdate&&state.writable));UiText::set(update_,"toolTip",state.updating?localized("ProfileCollectionTools","View update progress"):localized("ProfileCollectionTools","Check all for updates"));
    preview_->setEnabled(state.hasCurrent&&state.writable);reload_->setEnabled(state.hasCurrent&&state.writable);
}
}
