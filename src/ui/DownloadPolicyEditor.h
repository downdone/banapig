#pragma once
#include "domain/Types.h"
#include "CompactComboBox.h"
#include <QFormLayout>
#include <QLineEdit>
#include <QHBoxLayout>
#include <QSpinBox>

namespace mlash {
class DownloadPolicyEditor final : public QWidget {
public:
    explicit DownloadPolicyEditor(const DownloadPolicy& policy = {}, QWidget* parent = nullptr) : QWidget(parent) {
        auto* form = new QFormLayout(this); form->setContentsMargins(0, 0, 0, 0);
        route_ = new CompactComboBox; route_->setObjectName("downloadRoute");
        route_->addItem("直连（不使用代理）", "direct"); route_->addItem("经应用内核（需先启动代理）", "core");
        route_->addItem("系统代理（Windows 设置）", "system"); route_->addItem("自定义代理（主机与端口）", "custom");
        route_->setCurrentIndex(qMax(0, route_->findData(policy.route)));  // 未知 route 回落到第一项
        route_->setToolTip("直连会固定已校验的公网地址；代理路径把域名交给代理解析（HTTP 绝对 URI，HTTPS 走 CONNECT）。系统代理读取 Windows 代理设置。");
        form->addRow("下载路径", route_);
        proxyHost_ = new QLineEdit(policy.proxyHost.isEmpty() ? "127.0.0.1" : policy.proxyHost);
        proxyHost_->setObjectName("downloadProxyHost"); proxyHost_->setMaxLength(255);
        proxyPort_ = new QSpinBox; proxyPort_->setObjectName("downloadProxyPort");
        proxyPort_->setButtonSymbols(QAbstractSpinBox::NoButtons); proxyPort_->setRange(1, 65535);
        proxyPort_->setValue(policy.proxyPort);
        proxyHostRow_ = new QWidget; auto* hostLayout = new QHBoxLayout(proxyHostRow_); hostLayout->setContentsMargins(0,0,0,0);
        hostLayout->addWidget(proxyHost_, 1); hostLayout->addWidget(proxyPort_, 0);
        form->addRow("代理主机", proxyHostRow_);
        const auto syncProxyRows = [this] {
            const bool custom = route_->currentData().toString() == "custom";
            if (auto* form = qobject_cast<QFormLayout*>(layout())) form->setRowVisible(proxyHostRow_, custom);
            else proxyHostRow_->setVisible(custom);
        };
        connect(route_, &QComboBox::currentIndexChanged, this, [syncProxyRows](int) { syncProxyRows(); });
        syncProxyRows();
        agent_ = new QLineEdit(policy.userAgent); agent_->setObjectName("downloadUserAgent"); agent_->setMaxLength(256); agent_->setPlaceholderText("默认 Mlash User-Agent"); form->addRow("User-Agent", agent_);
        timeout_ = new QSpinBox; timeout_->setObjectName("downloadTimeout"); timeout_->setButtonSymbols(QAbstractSpinBox::NoButtons); timeout_->setRange(5, 120); timeout_->setSuffix(" 秒"); timeout_->setValue(policy.timeoutSeconds); form->addRow("总超时", timeout_);
    }
    DownloadPolicy policy() const { DownloadPolicy policy; policy.route = route_->currentData().toString(); policy.userAgent = agent_->text(); policy.timeoutSeconds = timeout_->value(); policy.proxyHost = proxyHost_->text().trimmed(); policy.proxyPort = proxyPort_->value(); return policy; }
    QLineEdit* userAgentEditor() const { return agent_; }
private:
    QComboBox* route_;
    QLineEdit* agent_;
    QSpinBox* timeout_;
    QLineEdit* proxyHost_ = nullptr;
    QSpinBox* proxyPort_ = nullptr;
    QWidget* proxyHostRow_ = nullptr;
};
}
