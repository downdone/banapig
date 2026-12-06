#include <QCoreApplication>
#include "SettingsDnsSection.h"
#include "common/TranslationScope.h"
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
    :SettingsGroup(QCoreApplication::translate("Settings","Proxy DNS"),parent),controller_(controller) {
    setObjectName("settingsDnsSection");
    auto* row=new QHBoxLayout; row->setSpacing(UiTheme::Spacing2);
    auto* label=new QLabel(QCoreApplication::translate("Settings","Profiles"));label->setObjectName("dnsProfileLabel"); row->addWidget(label);
    profiles_=new CompactComboBox; profiles_->setObjectName("settingsDnsProfile"); profiles_->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon); profiles_->setMinimumContentsLength(0); profiles_->setAccessibleName(QCoreApplication::translate("Settings","Proxy profile for DNS")); label->setBuddy(profiles_); row->addWidget(profiles_,1);
    edit_=WindowParts::button(QCoreApplication::translate("Settings","Edit DNS")); edit_->setObjectName("settingsDnsRow"); row->addWidget(edit_); body()->addLayout(row);
    status_=new QLabel; status_->setObjectName("settingsDnsSummary"); status_->setWordWrap(true); UiTheme::applyTextRole(status_,UiTheme::TextRole::Caption); status_->setProperty("secondary",true); body()->addWidget(status_);
    import_=WindowParts::button(QCoreApplication::translate("Settings","Import proxy profile"),WindowParts::ButtonTier::Quiet); import_->setObjectName("settingsDnsImport"); body()->addWidget(import_,0,Qt::AlignLeft);
    connect(import_,&QPushButton::clicked,this,&SettingsDnsSection::importRequested);
    connect(edit_,&QPushButton::clicked,this,[this] { if(!selectedProfile().isEmpty()) emit editRequested(selectedProfile()); });
    connect(profiles_,&QComboBox::currentIndexChanged,this,&SettingsDnsSection::updateSelection);
    connect(controller_,&AppController::profilesChanged,this,&SettingsDnsSection::refresh);
    connect(controller_,&AppController::stateChanged,this,&SettingsDnsSection::updateSelection);
    refresh();
    auto* language=new TranslationScope(this);language->bind(this,[this,label]{
        setTitle(QCoreApplication::translate("Settings","Proxy DNS"));label->setText(QCoreApplication::translate("Settings","Profiles"));profiles_->setAccessibleName(QCoreApplication::translate("Settings","Proxy profile for DNS"));
        {const QSignalBlocker block(profiles_);profiles_->setItemText(0,QCoreApplication::translate("Settings","Select profile"));}
        edit_->setText(QCoreApplication::translate("Settings","Edit DNS"));import_->setText(QCoreApplication::translate("Settings","Import proxy profile"));updateSelection();
    });
}
QString SettingsDnsSection::selectedProfile() const {return profiles_->currentData().toString();}
void SettingsDnsSection::refresh() {
    const auto previous=selectedProfile(); const QSignalBlocker blocked(profiles_);
    profiles_->clear(); profiles_->addItem(QCoreApplication::translate("Settings","Select profile"),QString());
    for(const auto& profile:controller_->profiles()) profiles_->addItem(profile.name,profile.id);
    const auto selected=initialized_?previous:controller_->state().activeProfile;
    const int index=profiles_->findData(selected); profiles_->setCurrentIndex(qMax(0,index)); initialized_=true;
    updateSelection();
}
void SettingsDnsSection::updateSelection() {
    const auto id=selectedProfile(); const bool empty=controller_->profiles().isEmpty();
    QString summary;
    for(const auto& profile:controller_->profiles()) if(profile.id==id) {summary=profile.dnsOverrideEnabled?QCoreApplication::translate("Settings","Custom DNS override"):QCoreApplication::translate("Settings","Use the profile DNS");break;}
    status_->setText(empty?QCoreApplication::translate("Settings","No proxy profiles yet"):summary); status_->setVisible(empty||!summary.isEmpty());
    import_->setVisible(empty);profiles_->setVisible(!empty);edit_->setVisible(!empty);findChild<QLabel*>("dnsProfileLabel")->setVisible(!empty);profiles_->setEnabled(!empty); edit_->setEnabled(!id.isEmpty()&&!controller_->state().exiting&&!controller_->state().busy);
}
}
