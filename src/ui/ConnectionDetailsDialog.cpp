#include "UiText.h"
#include "common/TranslationScope.h"
#include "ConnectionDetailsDialog.h"

#include "ActivityTableModel.h"
#include "CompactComboBox.h"
#include "DetailsDrawer.h"
#include "UiIcons.h"
#include "UiTheme.h"
#include "WidgetStyle.h"
#include "WindowUiFactories.h"
#include "app/AppController.h"

#include <QApplication>
#include <QClipboard>
#include <QComboBox>
#include <QFrame>
#include <QHBoxLayout>
#include <QHostAddress>
#include <QLabel>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QRegularExpression>
#include <QStyle>
#include <QToolButton>
#include <QUrl>
#include <QVBoxLayout>

namespace banapig {

QJsonArray ConnectionDetailsInspector::ruleSuggestions(const QJsonObject& row) {
    QJsonArray values; const auto metadata=row.value("metadata").toObject(); auto host=metadata.value("host").toString();
    if (host.endsWith('.')) host.chop(1);
    const auto ace=host.size()<=253?QString::fromLatin1(QUrl::toAce(host)):QString(); QHostAddress hostAddress;
    static const QRegularExpression domain("^(?:[A-Za-z0-9](?:[A-Za-z0-9-]{0,61}[A-Za-z0-9])?)(?:\\.[A-Za-z0-9](?:[A-Za-z0-9-]{0,61}[A-Za-z0-9])?)*$");
    if (!ace.isEmpty()&&ace.size()<=253&&!hostAddress.setAddress(host)&&domain.match(ace).hasMatch()) values.append(QJsonObject{{"label",QCoreApplication::translate("ConnectionDetails","Create a domain rule…")},{"type","DOMAIN"},{"payload",ace.toLower()}});
    const auto ip=metadata.value("destinationIP").toString(); QHostAddress address; if (ip.size()<=64&&address.setAddress(ip)&&address.scopeId().isEmpty()) { const bool v6=address.protocol()==QAbstractSocket::IPv6Protocol; values.append(QJsonObject{{"label",QCoreApplication::translate("ConnectionDetails","Create a destination IP rule…")},{"type",v6?"IP-CIDR6":"IP-CIDR"},{"payload",address.toString()+(v6?"/128":"/32")},{"option","no-resolve"}}); }
    const auto process=ActivityTableModel::processName(metadata); bool safe=process!="—"&&!process.isEmpty()&&process.size()<=256&&process.trimmed()==process;
    for (const auto ch:process) if (ch==','||ch.isNull()||ch.category()==QChar::Other_Control) safe=false;
    if (safe) values.append(QJsonObject{{"label",QCoreApplication::translate("ConnectionDetails","Create a process rule…")},{"type","PROCESS-NAME"},{"payload",process}});
    return values;
}

ConnectionDetailsInspector::ConnectionDetailsInspector(AppController* controller,
                                                       WindowParts::DetailsDrawer* drawer,
                                                       QJsonObject row, QString profile,
                                                       QString version, QObject* parent)
    : QObject(parent), controller_(controller), drawer_(drawer), row_(std::move(row)),
      profile_(std::move(profile)), version_(std::move(version)) {
    generation_ = controller_->state().generation;
    // 抽屉内容归这里所有：关闭/清空时释放，避免快照状态跨页面存活。
    connect(drawer_, &WindowParts::DetailsDrawer::closed, this, [this] {
        claim_.disarm();
        drawer_->clearContent();
        deleteLater();
    });
    connect(drawer_, &WindowParts::DetailsDrawer::contentCleared, this, &QObject::deleteLater);
    buildFields();
    auto* menu = new QMenu(rule_);
    menu->setObjectName("connectionRuleMenu");
    for (const auto& value : ruleSuggestions(row_)) {
        const auto candidate = value.toObject();
        const auto type=candidate.value("type").toString();
        auto* action=UiText::action(menu,type=="DOMAIN"?localized("ConnectionDetails","Create a domain rule…"):type=="PROCESS-NAME"?localized("ConnectionDetails","Create a process rule…"):localized("ConnectionDetails","Create a destination IP rule…"));
        action->setObjectName("connectionRule_" + candidate.value("type").toString());
        connect(action, &QAction::triggered, this, [this, candidate] {
            if (!contextCurrent()) return;
            auto suggestion = candidate;
            suggestion["target"] = target();
            suggestion["profile"] = profile_;
            suggestion["generation"] = static_cast<qint64>(generation_);
            suggestion["active_version"] = version_;
            suggestion["observed_at"] = row_.value("_observed_at");
            emit createRule(suggestion);
        });
    }
    rule_->setProperty("hasSuggestions", !menu->actions().isEmpty());
    connect(rule_, &QPushButton::clicked, this, [this, menu] {
        WidgetStyle::popupMenu(menu, rule_->mapToGlobal(QPoint(0, rule_->height())));
    });
    connect(locate_, &QPushButton::clicked, this, [this] {
        const auto group = groups_->currentData().toString();
        if (contextCurrent() && controller_->proxies().value(group).toObject().value("all").isArray())
            emit browseGroup(group);
    });
    connect(disconnect_, &QPushButton::clicked, this, [this] {
        if (!disconnect_->isEnabled()) return;
        if (QMessageBox::question(drawer_, QCoreApplication::translate("ConnectionDetails","Close this connection"), QCoreApplication::translate("ConnectionDetails","Close the selected connection? The current request may be interrupted."),
                                  QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes) return;
        disconnecting_ = true;
        feedback_ = {};
        feedbackTone_.clear();
        claim_.arm(OperationId::ConnectionClose, this);
        controller_->closeConnection(row_.value("id").toString());
    });
    connect(controller_, &AppController::operationFinished, this, [this](bool ok, const QString& message, OperationId id) {
        if (!claim_.onFinished(ok, message, id) || !disconnecting_) return;
        disconnecting_ = false;
        feedback_ = ok ? localized("ConnectionDetails","Connection closure confirmed") : LocalizedText::literal(message);
        feedbackTone_ = ok ? QStringLiteral("success") : QStringLiteral("error");
        updateContext();
    });
    connect(controller_, &AppController::stateChanged, this, &ConnectionDetailsInspector::updateContext);
    connect(controller_, &AppController::connectionsChanged, this, &ConnectionDetailsInspector::updateContext);
    connect(controller_, &AppController::proxiesChanged, this, &ConnectionDetailsInspector::updateContext);
    connect(groups_, &QComboBox::currentIndexChanged, this, &ConnectionDetailsInspector::updateContext);
    updateContext();
    auto* language=new TranslationScope(drawer_);language->bind(this,[this]{updateContext();});
}

void ConnectionDetailsInspector::buildFields() {
    const auto metadata = row_.value("metadata").toObject();
    drawer_->addSection(localized("ConnectionDetails","Target"));
    addField("host", localized("ConnectionDetails","Host"), metadata.value("host").toString());
    addField("destination", localized("ConnectionDetails","Destination IP / Port"),
             ActivityTableModel::endpoint(metadata.value("destinationIP").toString(),
                                          metadata.value("destinationPort").toVariant().toString()));
    addField("network", localized("ConnectionDetails","Network"), metadata.value("network").toString().toUpper());
    addField("inbound", localized("ConnectionDetails","Inbound type"), metadata.value("type").toString());
    drawer_->addSection(localized("ConnectionDetails","Source and process"));
    addField("source", localized("ConnectionDetails","Source"),
             ActivityTableModel::endpoint(metadata.value("sourceIP").toString(),
                                          metadata.value("sourcePort").toVariant().toString()));
    addField("process", localized("ConnectionDetails","Process"), ActivityTableModel::processName(metadata));
    addField("processPath", localized("ConnectionDetails","Process path"), metadata.value("processPath").toString());
    drawer_->addSection(localized("ConnectionDetails","Rules and chain"));
    QString profileName;
    for (const auto& profile : controller_->profiles()) if (profile.id == profile_) profileName = profile.name;
    addField("profile", localized("ConnectionDetails","Source profile"), profileName);
    addField("rule", localized("ConnectionDetails","Matched rule"), row_.value("rule").toString());
    addField("rulePayload", localized("ConnectionDetails","Match"), row_.value("rulePayload").toString());
    QStringList chain;
    for (const auto& item : row_.value("chains").toArray()) chain.append(item.toString());
    addField("chain", localized("ConnectionDetails","Chain reported by core"), chain.join(" › "));
    drawer_->addSection(localized("ConnectionDetails","Traffic and sampling"));
    const auto bytes = [&](const QString& key) {
        return row_.value(key).isDouble() ? ActivityTableModel::formatBytes(row_.value(key).toDouble()) : QString();
    };
    const auto rate = [&](const QString& key) {
        return row_.value(key).isDouble() ? ActivityTableModel::formatBytes(row_.value(key).toDouble()) + "/s" : QString();
    };
    addField("state", localized("ConnectionDetails","Record status"),
             !row_.value("_active").toBool(true) ? QString(QCoreApplication::translate("ConnectionDetails","Ended snapshot"))
             : row_.value("_paused").toBool()       ? QString(QCoreApplication::translate("ConnectionDetails","Paused snapshot"))
                                                    : QString(QCoreApplication::translate("ConnectionDetails","Active observation snapshot")));
    addField("upload", localized("ConnectionDetails","Uploaded"), bytes("upload"));
    addField("download", localized("ConnectionDetails","Downloaded"), bytes("download"));
    const auto up = rate("_upload_rate"), down = rate("_download_rate");
    addField("rates", localized("ConnectionDetails","Upload / Download rate"),
             up.isEmpty() && down.isEmpty() ? QString()
                                            : (up.isEmpty() ? QString("—") : up) + " / " + (down.isEmpty() ? QString("—") : down));
    addField("start", localized("ConnectionDetails","Started"), row_.value("start").toString());
    addField("observed", localized("ConnectionDetails","Sampled"), row_.value("_observed_at").toString());
    addField("left", localized("ConnectionDetails","Left observation"), row_.value("_left_at").toString());
    addField("id", localized("ConnectionDetails","Connection ID"), row_.value("id").toString());

    // 策略组选择 + 定位：只改浏览，不写规则/配置。
    route_ = new QWidget;
    auto* line = new QHBoxLayout(route_);
    line->setContentsMargins(0, UiTheme::Spacing2, 0, 0);
    line->setSpacing(UiTheme::InlineGap2);
    groups_ = new CompactComboBox;
    groups_->setObjectName("connectionGroups");
    UiText::set(groups_,"accessibleName",localized("ConnectionDetails","Groups in the connection chain"));
    for (const auto& name : chain)
        if (controller_->proxies().value(name).toObject().value("all").isArray() && groups_->findData(name) < 0)
            groups_->addItem(name, name);
    line->addWidget(groups_, 1);
    locate_ = WindowParts::button(localized("ConnectionDetails","Locate group"));
    locate_->setObjectName("locateConnectionGroup");
    line->addWidget(locate_);
    route_->setVisible(groups_->count() > 0);
    drawer_->addWidget(route_);

    auto* stateLanguage=new TranslationScope(drawer_);stateLanguage->bind(this,[this] {
        if(auto* value=drawer_->findChild<QLabel*>("connectionField_state"))value->setText(!row_.value("_active").toBool(true)?QCoreApplication::translate("ConnectionDetails","Ended snapshot"):row_.value("_paused").toBool()?QCoreApplication::translate("ConnectionDetails","Paused snapshot"):QCoreApplication::translate("ConnectionDetails","Active observation snapshot"));
    });
    hint_ = drawer_->addHint(QString());
    hint_->setMinimumHeight(UiTheme::linesHeight(hint_->font(), 2));

    auto* runtimeRules = WindowParts::button(localized("ConnectionDetails","View runtime rules"));
    runtimeRules->setObjectName("viewConnectionRuntimeRules");
    const auto refreshRulesAction=[this,runtimeRules] {
        runtimeRules->setEnabled(contextCurrent());
        runtimeRules->setToolTip(contextCurrent() ? QString(QCoreApplication::translate("ConnectionDetails","Open the current runtime rules; snapshot row numbers are not used"))
                                                 : QString(QCoreApplication::translate("ConnectionDetails","The runtime version has changed; the original rule cannot be located")));
    };
    connect(controller_, &AppController::stateChanged, runtimeRules, refreshRulesAction);
    refreshRulesAction();
    auto* rulesLanguage=new TranslationScope(drawer_);rulesLanguage->bind(runtimeRules,refreshRulesAction);
    connect(runtimeRules, &QPushButton::clicked, this, [this] {
        if (contextCurrent()) emit browseRules();
    });
    drawer_->addWidget(runtimeRules);
    rule_ = WindowParts::button(localized("ConnectionDetails","Add rule…"));
    rule_->setObjectName("createConnectionRule");
    disconnect_ = WindowParts::button(localized("ConnectionDetails","Disconnect"));
    disconnect_->setObjectName("disconnectConnection");
    disconnect_->setProperty("danger", true);
    drawer_->actions()->addWidget(rule_);
    drawer_->actions()->addWidget(disconnect_);
}

void ConnectionDetailsInspector::addField(const QString& key, LocalizedText label, const QString& value) {
    // 打开时快照：超长值显示省略，但复制按钮永远取得完整原值（不改写、不截断快照）。
    constexpr int DisplayLimit = 512;
    QLabel* valueLabel = nullptr;
    auto* row = drawer_->addKeyValueRow(label, value.isEmpty() ? QStringLiteral("—") : value, &valueLabel);
    valueLabel->setObjectName(QStringLiteral("connectionField_") + key);
    UiText::set(valueLabel,"accessibleName",label);
    if (value.size() > DisplayLimit) {
        valueLabel->setText(value.left(DisplayLimit) + QStringLiteral("…"));
    }
    valueLabel->setTextInteractionFlags(Qt::TextSelectableByMouse | Qt::TextSelectableByKeyboard);
    valueLabel->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    valueLabel->setToolTip(QStringLiteral("<qt>") + value.left(4096).toHtmlEscaped()
                           + (value.size() > DisplayLimit
                                  ? QCoreApplication::translate("ConnectionDetails","<br>Display shortened; copy retrieves the complete original value.")
                                  : QStringLiteral(""))
                           + QStringLiteral("</qt>"));
    auto* tooltipLanguage=new TranslationScope(drawer_);tooltipLanguage->bind(valueLabel,[valueLabel,value] {
        valueLabel->setToolTip(QStringLiteral("<qt>")+value.left(4096).toHtmlEscaped()+(value.size()>DisplayLimit?QCoreApplication::translate("ConnectionDetails","<br>Display shortened; copy retrieves the complete original value."):QString())+QStringLiteral("</qt>"));
    });
    auto* copy = new QToolButton; UiText::set(copy,"accessibleName",localized("ConnectionDetails","Copy field"));
    copy->setObjectName(QStringLiteral("copyConnection_") + key);
    copy->setProperty("quiet", true);
    copy->setIcon(UiIcons::icon(UiIcons::Glyph::Copy));
    UiText::set(copy,"accessibleDescription",label);
    UiText::set(copy,"toolTip",localized("ConnectionDetails","Copy the complete original value"));
    copy->setEnabled(!value.isEmpty() && value != QStringLiteral("—"));
    // 抽屉长期存在：DPR 变化时必须重设已存的 QIcon 副本（与抽屉关闭按钮同一规则）。
    QObject::connect(UiTheme::notifier(), &UiTheme::AppearanceNotifier::changed, copy,
                     [copy] { copy->setIcon(UiIcons::icon(UiIcons::Glyph::Copy)); });
    connect(copy, &QToolButton::clicked, this, [this, label, value] {
        QApplication::clipboard()->setText(value);
        feedback_ = localized("ConnectionDetails","Copied %1").arg(label);
        feedbackTone_.clear();
        updateContext();
    });
    row->addWidget(copy);
}

bool ConnectionDetailsInspector::contextCurrent() const {
    if (controller_->state().generation != generation_ || !controller_->state().ready
        || controller_->state().activeProfile != profile_ || profile_.isEmpty() || version_.isEmpty())
        return false;
    for (const auto& profile : controller_->profiles()) if (profile.id == profile_) return profile.active == version_;
    return false;
}

QString ConnectionDetailsInspector::target() const {
    auto target = groups_->currentData().toString();
    if (target.isEmpty())
        for (const auto& value : row_.value("chains").toArray()) {
            const auto name = value.toString();
            if (name == "DIRECT" || name == "REJECT" || controller_->proxies().contains(name)) { target = name; break; }
        }
    if (target == "GLOBAL" || target.contains(',') || target.contains('\n') || target.contains('\r')
        || target.contains(QChar::Null))
        return {};
    return target;
}

void ConnectionDetailsInspector::setStatus(const QString& text, const QString& tone) {
    hint_->setText(text);
    if (hint_->property("tone").toString() == tone) return;
    hint_->setProperty("tone", tone);
    // 状态色由既有 QSS 属性选择器给出；属性变化后必须重刷（与抽屉模式切换同规则）。
    hint_->style()->unpolish(hint_);
    hint_->style()->polish(hint_);
}

void ConnectionDetailsInspector::updateContext() {
    // 内容已随抽屉清空（控件排队销毁）时直接返回：回执/刷新不得触碰已释放的控件。
    if (!hint_ || !groups_ || !locate_ || !rule_ || !disconnect_) return;
    const bool context = contextCurrent(), idle = !controller_->state().busy && !controller_->state().exiting;
    bool present = false;
    for (const auto& value : controller_->connections())
        if (value.toObject().value("id") == row_.value("id")) present = true;
    const bool group = context && controller_->proxies().value(groups_->currentData().toString()).toObject().value("all").isArray();
    if (groups_) groups_->setEnabled(context && idle);
    if (locate_) locate_->setEnabled(group && idle);
    if (rule_) rule_->setEnabled(context && idle && !controller_->state().readOnly && rule_->property("hasSuggestions").toBool());
    if (disconnect_)
        disconnect_->setEnabled(context && idle && !controller_->state().readOnly
                                && controller_->connectionsCurrent() && present && !disconnecting_);
    QString status;
    QString tone;
    if (!context) {
        status = QCoreApplication::translate("ConnectionDetails","Source context changed or core not ready; viewing the snapshot only");
        tone = QStringLiteral("warning");
    } else if (!controller_->connectionsCurrent()) {
        status = QCoreApplication::translate("ConnectionDetails","Viewing the snapshot only; current activity is unconfirmed");
        tone = QStringLiteral("warning");
    } else if (!present) {
        status = QCoreApplication::translate("ConnectionDetails","This ID is no longer in the current observation snapshot");
        tone = QStringLiteral("warning");
    } else {
        status = QCoreApplication::translate("ConnectionDetails","This ID is still observed; fields retain their values from when opened");
    }
    if (!feedback_.render().isEmpty()) {
        status += "\n" + feedback_.render();
        if (!feedbackTone_.isEmpty()) tone = feedbackTone_;
    }
    setStatus(status, tone);
}

} // namespace banapig