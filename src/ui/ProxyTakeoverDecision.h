#pragma once
#include <QCoreApplication>
#include "common/Translation.h"
#include <QMessageBox>
#include <QPushButton>
#include "domain/Types.h"
namespace banapig {
inline bool needsProxyConsent(const AppState& state,const Settings& settings,bool enabled,bool systemOnly=false) {
    return enabled&&state.proxy==ProxyState::External&&(systemOnly||!settings.tunEnabled);
}
// Shared decision renderer for explicit UI/tray requests. It never issues a network command.
inline bool confirmProxyTakeover(QWidget* parent) {
    QMessageBox choice(QMessageBox::Question,QCoreApplication::translate("ProxyTakeoverDecision","Take over the system proxy?"),
        QCoreApplication::translate("ProxyTakeoverDecision","Existing proxy, PAC or automatic detection settings were found. After takeover, applications that follow the system proxy will connect through Banapig."),QMessageBox::NoButton,parent);
    choice.setObjectName("proxyTakeoverDecision");
    choice.setInformativeText(QCoreApplication::translate("ProxyTakeoverDecision","The previous settings are saved and restored only while the system settings still belong to Banapig, so later changes by other programs are preserved."));
    auto* cancel=choice.addButton(QCoreApplication::translate("ProxyTakeoverDecision","Cancel"),QMessageBox::RejectRole);
    auto* accept=choice.addButton(QCoreApplication::translate("ProxyTakeoverDecision","Take over system proxy"),QMessageBox::AcceptRole);
    QObject::connect(&Translation::instance(),&Translation::languageChanged,&choice,[&choice,cancel,accept]{
        choice.setWindowTitle(QCoreApplication::translate("ProxyTakeoverDecision","Take over the system proxy?"));
        choice.setText(QCoreApplication::translate("ProxyTakeoverDecision","Existing proxy, PAC or automatic detection settings were found. After takeover, applications that follow the system proxy will connect through Banapig."));
        choice.setInformativeText(QCoreApplication::translate("ProxyTakeoverDecision","The previous settings are saved and restored only while the system settings still belong to Banapig, so later changes by other programs are preserved."));
        cancel->setText(QCoreApplication::translate("ProxyTakeoverDecision","Cancel"));accept->setText(QCoreApplication::translate("ProxyTakeoverDecision","Take over system proxy"));
    });
    choice.setDefaultButton(cancel);choice.setEscapeButton(cancel);choice.exec();
    return choice.clickedButton()==accept;
}
}
