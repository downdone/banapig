#include "FormLayout.h"
#pragma once
#include "domain/Types.h"
#include "CompactComboBox.h"
#include "UiTheme.h"
#include "FormField.h"
#include "UiText.h"
#include "common/TranslationScope.h"
#include <QSignalBlocker>
#include <QFormLayout>
#include <QLineEdit>
#include <QHBoxLayout>
#include <QSpinBox>
#include <functional>

namespace banapig {
class DownloadPolicyEditor final : public QWidget {
public:
    explicit DownloadPolicyEditor(const DownloadPolicy& policy = {}, QWidget* parent = nullptr) : QWidget(parent) {
        auto* form = new FormLayout(this); form->setContentsMargins(0, 0, 0, 0);form->setVerticalSpacing(UiTheme::Spacing2);form->setHorizontalSpacing(UiTheme::Spacing2);form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
        route_ = new CompactComboBox; route_->setObjectName("downloadRoute");
        for(const auto& code:QStringList{"auto","direct","core","system","custom"})route_->addItem(QString(),code);
        route_->setCurrentIndex(qMax(0, route_->findData(policy.route)));  // 未知 route 回落到第一项
        UiText::set(route_,"accessibleName",localized("DownloadPolicy","Download route"));
        UiText::set(route_,"toolTip",localized("DownloadPolicy","Direct downloads pin a validated public address. Proxy routes let the proxy resolve the hostname (absolute HTTP URI or HTTPS CONNECT). System proxy reads Windows proxy settings."));
        form->addRow(localized("DownloadPolicy","Download route"), route_);
        proxyHost_ = new QLineEdit(policy.proxyHost.isEmpty() ? "127.0.0.1" : policy.proxyHost);
        proxyHost_->setObjectName("downloadProxyHost"); proxyHost_->setMaxLength(255);
        UiText::set(proxyHost_,"accessibleName",localized("DownloadPolicy","Download proxy host"));
        UiText::set(proxyHost_,"placeholderText",localized("DownloadPolicy","Hostname or IP, for example 127.0.0.1"));
        proxyPort_ = new QSpinBox; proxyPort_->setObjectName("downloadProxyPort");
        proxyPort_->setButtonSymbols(QAbstractSpinBox::NoButtons); proxyPort_->setRange(0, 65535);
        proxyPort_->setValue(policy.proxyPort);
        // 主机与端口各占一行：此前端口挤在「代理主机」行里没有标签，读屏只能报「数值框」。
        UiText::set(proxyPort_,"accessibleName",localized("DownloadPolicy","Download proxy port"));
        UiText::set(proxyPort_,"toolTip",localized("DownloadPolicy","1–65535; combines with the proxy host above to form the custom proxy address"));
        const int proxyHostRow = form->rowCount(); form->addRow(localized("DownloadPolicy","Proxy host"), proxyHost_);
        const int proxyPortRow = form->rowCount(); form->addRow(localized("DownloadPolicy","Proxy port"), proxyPort_);
        const auto syncProxyRows = [this, form, proxyHostRow, proxyPortRow] {
            const bool custom = route_->currentData().toString() == "custom";
            form->setRowVisible(proxyHostRow, custom);
            form->setRowVisible(proxyPortRow, custom);
        };
        connect(route_, &QComboBox::currentIndexChanged, this, [syncProxyRows](int) { syncProxyRows(); });
        syncProxyRows();
        agent_ = new QLineEdit(policy.userAgent); agent_->setObjectName("downloadUserAgent"); agent_->setMaxLength(256); UiText::set(agent_,"placeholderText",localized("DownloadPolicy","Default application User-Agent")); form->addRow(localized("DownloadPolicy","User-Agent"), agent_);
        timeout_ = new QSpinBox; timeout_->setObjectName("downloadTimeout"); timeout_->setButtonSymbols(QAbstractSpinBox::NoButtons); timeout_->setRange(5, 120); UiText::set(timeout_,"suffix",localized("DownloadPolicy"," seconds")); timeout_->setValue(policy.timeoutSeconds); form->addRow(localized("DownloadPolicy","Total timeout"), timeout_);
        // Caption changes must not notify consumers of a policy edit.
        const auto retranslate=[this]{
            const QSignalBlocker block(route_);
            const QStringList names{localized("DownloadPolicy","Automatic").render(),localized("DownloadPolicy","Direct").render(),localized("DownloadPolicy","Application proxy").render(),localized("DownloadPolicy","System proxy").render(),localized("DownloadPolicy","Custom proxy").render()};
            for(int i=0;i<names.size();++i)route_->setItemText(i,names[i]);
            proxyPort_->setSpecialValueText(localized("DownloadPolicy","Not set").render());
        };
        auto* language=new TranslationScope(this);language->bind(this,retranslate);retranslate();
        applyFieldWidth(route_,FieldWidth::Medium);applyFieldWidth(timeout_,FieldWidth::Short);applyFieldWidth(proxyPort_,FieldWidth::Short);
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
