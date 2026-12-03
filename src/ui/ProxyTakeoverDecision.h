#pragma once
#include <QMessageBox>
#include <QPushButton>
#include "domain/Types.h"
namespace banapig {
inline bool needsProxyConsent(const AppState& state,const Settings& settings,bool enabled,bool systemOnly=false) {
    return enabled&&state.proxy==ProxyState::External&&(systemOnly||!settings.tunEnabled);
}
// Shared decision renderer for explicit UI/tray requests. It never issues a network command.
inline bool confirmProxyTakeover(QWidget* parent) {
    QMessageBox choice(QMessageBox::Question,"是否接管系统代理？",
        "检测到已有代理、PAC 或自动检测设置。接管后，遵循系统代理的应用将通过 Banapig 连接。",QMessageBox::NoButton,parent);
    choice.setObjectName("proxyTakeoverDecision");
    choice.setInformativeText("原设置会被保存；仅当系统设置仍属于 Banapig 时才恢复，避免覆盖其他程序后续的修改。");
    auto* cancel=choice.addButton("取消",QMessageBox::RejectRole);
    auto* accept=choice.addButton("接管系统代理",QMessageBox::AcceptRole);
    choice.setDefaultButton(cancel);choice.setEscapeButton(cancel);choice.exec();
    return choice.clickedButton()==accept;
}
}
