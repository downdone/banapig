#include "SettingsDnsSection.h"
#include "app/AppController.h"
#include "CompactComboBox.h"
#include "UiTheme.h"
#include "WindowUiFactories.h"
#include <QComboBox>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QSignalBlocker>
namespace banapig {
SettingsDnsSection::SettingsDnsSection(AppController* controller,QWidget* parent)
    :SettingsGroup("代理 DNS",parent),controller_(controller) {
    setObjectName("settingsDnsSection");
    auto* row=new QHBoxLayout; row->setSpacing(UiTheme::Spacing2);
    auto* label=new QLabel("配置");label->setObjectName("dnsProfileLabel"); row->addWidget(label);
    profiles_=new CompactComboBox; profiles_->setObjectName("settingsDnsProfile"); profiles_->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon); profiles_->setMinimumContentsLength(0); profiles_->setAccessibleName("DNS 所属代理配置"); label->setBuddy(profiles_); row->addWidget(profiles_,1);
    edit_=WindowParts::button("编辑 DNS"); edit_->setObjectName("settingsDnsRow"); row->addWidget(edit_); body()->addLayout(row);
    status_=new QLabel; status_->setObjectName("settingsDnsSummary"); status_->setWordWrap(true); UiTheme::applyTextRole(status_,UiTheme::TextRole::Caption); status_->setProperty("secondary",true); body()->addWidget(status_);
    import_=WindowParts::button("导入代理配置",WindowParts::ButtonTier::Quiet); import_->setObjectName("settingsDnsImport"); body()->addWidget(import_,0,Qt::AlignLeft);
    connect(import_,&QPushButton::clicked,this,&SettingsDnsSection::importRequested);
    connect(edit_,&QPushButton::clicked,this,[this] { if(!selectedProfile().isEmpty()) emit editRequested(selectedProfile()); });
    connect(profiles_,&QComboBox::currentIndexChanged,this,&SettingsDnsSection::updateSelection);
    connect(controller_,&AppController::profilesChanged,this,&SettingsDnsSection::refresh);
    connect(controller_,&AppController::stateChanged,this,&SettingsDnsSection::updateSelection);
    refresh();
}
QString SettingsDnsSection::selectedProfile() const {return profiles_->currentData().toString();}
void SettingsDnsSection::refresh() {
    const auto previous=selectedProfile(); const QSignalBlocker blocked(profiles_);
    profiles_->clear(); profiles_->addItem("选择配置",QString());
    for(const auto& profile:controller_->profiles()) profiles_->addItem(profile.name,profile.id);
    const auto selected=initialized_?previous:controller_->state().activeProfile;
    const int index=profiles_->findData(selected); profiles_->setCurrentIndex(qMax(0,index)); initialized_=true;
    updateSelection();
}
void SettingsDnsSection::updateSelection() {
    const auto id=selectedProfile(); const bool empty=controller_->profiles().isEmpty();
    QString summary;
    for(const auto& profile:controller_->profiles()) if(profile.id==id) {summary=profile.dnsOverrideEnabled?QString("自定义 DNS 覆盖"):QString("沿用配置中的 DNS");break;}
    status_->setText(empty?QString("还没有代理配置"):summary); status_->setVisible(empty||!summary.isEmpty());
    import_->setVisible(empty);profiles_->setVisible(!empty);edit_->setVisible(!empty);findChild<QLabel*>("dnsProfileLabel")->setVisible(!empty);profiles_->setEnabled(!empty); edit_->setEnabled(!id.isEmpty()&&!controller_->state().exiting&&!controller_->state().busy);
}
}
