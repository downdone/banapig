#pragma once
#include "domain/Types.h"
#include "CompactComboBox.h"
#include "UiTheme.h"
#include "FormField.h"
#include <QFormLayout>
#include <QLineEdit>
#include <QHBoxLayout>
#include <QSpinBox>
#include <functional>

namespace banapig {
class DownloadPolicyEditor final : public QWidget {
public:
    explicit DownloadPolicyEditor(const DownloadPolicy& policy = {}, QWidget* parent = nullptr) : QWidget(parent) {
        auto* form = new QFormLayout(this); form->setContentsMargins(0, 0, 0, 0);form->setVerticalSpacing(UiTheme::Spacing2);form->setHorizontalSpacing(UiTheme::Spacing2);form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
        route_ = new CompactComboBox; route_->setObjectName("downloadRoute");
        route_->addItem("自动", "auto");
        route_->addItem("直连", "direct"); route_->addItem("应用代理", "core");
        route_->addItem("系统代理", "system"); route_->addItem("自定义代理", "custom");
        route_->setCurrentIndex(qMax(0, route_->findData(policy.route)));  // 未知 route 回落到第一项
        route_->setAccessibleName("下载路径");
        route_->setToolTip("直连会固定已校验的公网地址；代理路径把域名交给代理解析（HTTP 绝对 URI，HTTPS 走 CONNECT）。系统代理读取 Windows 代理设置。");
        form->addRow("下载路径", route_);
        proxyHost_ = new QLineEdit(policy.proxyHost.isEmpty() ? "127.0.0.1" : policy.proxyHost);
        proxyHost_->setObjectName("downloadProxyHost"); proxyHost_->setMaxLength(255);
        proxyHost_->setAccessibleName("下载代理主机");
        proxyHost_->setPlaceholderText("主机名或 IP，例如 127.0.0.1");
        proxyPort_ = new QSpinBox; proxyPort_->setObjectName("downloadProxyPort");
        proxyPort_->setButtonSymbols(QAbstractSpinBox::NoButtons); proxyPort_->setRange(0, 65535);proxyPort_->setSpecialValueText("未设置");
        proxyPort_->setValue(policy.proxyPort);
        // 主机与端口各占一行：此前端口挤在「代理主机」行里没有标签，读屏只能报「数值框」。
        proxyPort_->setAccessibleName("下载代理端口");
        proxyPort_->setToolTip("1–65535；与上面的代理主机一起构成自定义代理地址");
        const int proxyHostRow = form->rowCount(); form->addRow("代理主机", proxyHost_);
        const int proxyPortRow = form->rowCount(); form->addRow("代理端口", proxyPort_);
        const auto syncProxyRows = [this, form, proxyHostRow, proxyPortRow] {
            const bool custom = route_->currentData().toString() == "custom";
            form->setRowVisible(proxyHostRow, custom);
            form->setRowVisible(proxyPortRow, custom);
        };
        connect(route_, &QComboBox::currentIndexChanged, this, [syncProxyRows](int) { syncProxyRows(); });
        syncProxyRows();
        agent_ = new QLineEdit(policy.userAgent); agent_->setObjectName("downloadUserAgent"); agent_->setMaxLength(256); agent_->setPlaceholderText("默认应用 User-Agent"); form->addRow("User-Agent", agent_);
        timeout_ = new QSpinBox; timeout_->setObjectName("downloadTimeout"); timeout_->setButtonSymbols(QAbstractSpinBox::NoButtons); timeout_->setRange(5, 120); timeout_->setSuffix(" 秒"); timeout_->setValue(policy.timeoutSeconds); form->addRow("总超时", timeout_);
        applyFieldWidth(route_,FieldWidth::Medium);applyFieldWidth(timeout_,FieldWidth::Short);applyFieldWidth(proxyPort_,FieldWidth::Short);
        for(int row=0;row<form->rowCount();++row)if(auto* item=form->itemAt(row,QFormLayout::LabelRole);item&&item->widget())item->widget()->setMinimumWidth(UiTheme::DrawerLabelMinWidth);
    }
    void onChanged(QObject* context,std::function<void()> callback) {
        connect(route_,&QComboBox::currentIndexChanged,context,[callback](int){callback();});
        for(auto* field:{agent_,proxyHost_})connect(field,&QLineEdit::textChanged,context,[callback](const QString&){callback();});
        for(auto* field:{timeout_,proxyPort_})connect(field,&QSpinBox::valueChanged,context,[callback](int){callback();});
    }
    DownloadPolicy policy() const { DownloadPolicy policy; policy.route = route_->currentData().toString(); policy.userAgent = agent_->text(); policy.timeoutSeconds = timeout_->value(); policy.proxyHost = proxyHost_->text().trimmed(); policy.proxyPort = proxyPort_->value(); return policy; }
    QLineEdit* userAgentEditor() const { return agent_; }
private:
    QComboBox* route_;
    QLineEdit* agent_;
    QSpinBox* timeout_;
    QLineEdit* proxyHost_ = nullptr;
    QSpinBox* proxyPort_ = nullptr;
};
}
