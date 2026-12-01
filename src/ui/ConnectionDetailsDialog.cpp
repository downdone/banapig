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
    if (!ace.isEmpty()&&ace.size()<=253&&!hostAddress.setAddress(host)&&domain.match(ace).hasMatch()) values.append(QJsonObject{{"label","按域名创建规则…"},{"type","DOMAIN"},{"payload",ace.toLower()}});
    const auto ip=metadata.value("destinationIP").toString(); QHostAddress address; if (ip.size()<=64&&address.setAddress(ip)&&address.scopeId().isEmpty()) { const bool v6=address.protocol()==QAbstractSocket::IPv6Protocol; values.append(QJsonObject{{"label","按目标 IP 创建规则…"},{"type",v6?"IP-CIDR6":"IP-CIDR"},{"payload",address.toString()+(v6?"/128":"/32")},{"option","no-resolve"}}); }
    const auto process=ActivityTableModel::processName(metadata); bool safe=process!="—"&&!process.isEmpty()&&process.size()<=256&&process.trimmed()==process;
    for (const auto ch:process) if (ch==','||ch.isNull()||ch.category()==QChar::Other_Control) safe=false;
    if (safe) values.append(QJsonObject{{"label","按进程创建规则…"},{"type","PROCESS-NAME"},{"payload",process}});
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
        auto* action = menu->addAction(candidate.value("label").toString());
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
        if (QMessageBox::question(drawer_, "关闭此连接", "关闭所选连接可能中断当前请求。继续？",
                                  QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes) return;
        disconnecting_ = true;
        feedback_.clear();
        feedbackTone_.clear();
        claim_.arm(OperationId::ConnectionClose, this);
        controller_->closeConnection(row_.value("id").toString());
    });
    connect(controller_, &AppController::operationFinished, this, [this](bool ok, const QString& message, OperationId id) {
        if (!claim_.onFinished(ok, message, id) || !disconnecting_) return;
        disconnecting_ = false;
        feedback_ = ok ? QString("连接关闭已回读确认") : message;
        feedbackTone_ = ok ? QStringLiteral("success") : QStringLiteral("error");
        updateContext();
    });
    connect(controller_, &AppController::stateChanged, this, &ConnectionDetailsInspector::updateContext);
    connect(controller_, &AppController::connectionsChanged, this, &ConnectionDetailsInspector::updateContext);
    connect(controller_, &AppController::proxiesChanged, this, &ConnectionDetailsInspector::updateContext);
    connect(groups_, &QComboBox::currentIndexChanged, this, &ConnectionDetailsInspector::updateContext);
    updateContext();
}

void ConnectionDetailsInspector::buildFields() {
    const auto metadata = row_.value("metadata").toObject();
    drawer_->addSection("目标");
    addField("host", "主机", metadata.value("host").toString());
    addField("destination", "目标 IP / 端口",
             ActivityTableModel::endpoint(metadata.value("destinationIP").toString(),
                                          metadata.value("destinationPort").toVariant().toString()));
    addField("network", "网络", metadata.value("network").toString().toUpper());
    addField("inbound", "入站类型", metadata.value("type").toString());
    drawer_->addSection("来源与进程");
    addField("source", "来源",
             ActivityTableModel::endpoint(metadata.value("sourceIP").toString(),
                                          metadata.value("sourcePort").toVariant().toString()));
    addField("process", "进程", ActivityTableModel::processName(metadata));
    addField("processPath", "进程路径", metadata.value("processPath").toString());
    drawer_->addSection("规则与链");
    QString profileName;
    for (const auto& profile : controller_->profiles()) if (profile.id == profile_) profileName = profile.name;
    addField("profile", "来源订阅", profileName);
    addField("rule", "命中规则", row_.value("rule").toString());
    addField("rulePayload", "匹配内容", row_.value("rulePayload").toString());
    QStringList chain;
    for (const auto& item : row_.value("chains").toArray()) chain.append(item.toString());
    addField("chain", "核心返回链", chain.join(" › "));
    drawer_->addSection("流量与采样");
    const auto bytes = [&](const QString& key) {
        return row_.value(key).isDouble() ? ActivityTableModel::formatBytes(row_.value(key).toDouble()) : QString();
    };
    const auto rate = [&](const QString& key) {
        return row_.value(key).isDouble() ? ActivityTableModel::formatBytes(row_.value(key).toDouble()) + "/s" : QString();
    };
    addField("state", "记录状态",
             !row_.value("_active").toBool(true) ? QString("离开快照")
             : row_.value("_paused").toBool()       ? QString("暂停快照")
                                                    : QString("活动观察快照"));
    addField("upload", "上传量", bytes("upload"));
    addField("download", "下载量", bytes("download"));
    const auto up = rate("_upload_rate"), down = rate("_download_rate");
    addField("rates", "上传 / 下载速率",
             up.isEmpty() && down.isEmpty() ? QString()
                                            : (up.isEmpty() ? QString("—") : up) + " / " + (down.isEmpty() ? QString("—") : down));
    addField("start", "开始时间", row_.value("start").toString());
    addField("observed", "采样时间", row_.value("_observed_at").toString());
    addField("left", "离开观察时间", row_.value("_left_at").toString());
    addField("id", "连接 ID", row_.value("id").toString());

    // 策略组选择 + 定位：只改浏览，不写规则/配置。
    route_ = new QWidget;
    auto* line = new QHBoxLayout(route_);
    line->setContentsMargins(0, UiTheme::Spacing2, 0, 0);
    line->setSpacing(UiTheme::InlineGap2);
    groups_ = new CompactComboBox;
    groups_->setObjectName("connectionGroups");
    groups_->setAccessibleName(QStringLiteral("连接经过的策略组"));
    for (const auto& name : chain)
        if (controller_->proxies().value(name).toObject().value("all").isArray() && groups_->findData(name) < 0)
            groups_->addItem(name, name);
    line->addWidget(groups_, 1);
    locate_ = WindowParts::button("定位策略组");
    locate_->setObjectName("locateConnectionGroup");
    line->addWidget(locate_);
    route_->setVisible(groups_->count() > 0);
    drawer_->addWidget(route_);

    hint_ = drawer_->addHint(QString());
    hint_->setMinimumHeight(UiTheme::linesHeight(hint_->font(), 2));

    auto* runtimeRules = WindowParts::button("查看运行规则");
    runtimeRules->setObjectName("viewConnectionRuntimeRules");
    const auto refreshRulesAction=[this,runtimeRules] {
        runtimeRules->setEnabled(contextCurrent());
        runtimeRules->setToolTip(contextCurrent() ? QString("打开当前运行版本的规则；不按快照行号定位")
                                                 : QString("运行版本已变化，无法定位原规则"));
    };
    connect(controller_, &AppController::stateChanged, runtimeRules, refreshRulesAction);
    refreshRulesAction();
    connect(runtimeRules, &QPushButton::clicked, this, [this] {
        if (contextCurrent()) emit browseRules();
    });
    drawer_->addWidget(runtimeRules);
    rule_ = WindowParts::button("添加规则…");
    rule_->setObjectName("createConnectionRule");
    disconnect_ = WindowParts::button("断开连接");
    disconnect_->setObjectName("disconnectConnection");
    disconnect_->setProperty("danger", true);
    drawer_->actions()->addWidget(rule_);
    drawer_->actions()->addWidget(disconnect_);
}

void ConnectionDetailsInspector::addField(const QString& key, const QString& label, const QString& value) {
    // 打开时快照：超长值显示省略，但复制按钮永远取得完整原值（不改写、不截断快照）。
    constexpr int DisplayLimit = 512;
    QLabel* valueLabel = nullptr;
    auto* row = drawer_->addKeyValueRow(label, value.isEmpty() ? QStringLiteral("—") : value, &valueLabel);
    valueLabel->setObjectName(QStringLiteral("connectionField_") + key);
    valueLabel->setAccessibleName(label);
    if (value.size() > DisplayLimit) {
        valueLabel->setText(value.left(DisplayLimit) + QStringLiteral("…"));
    }
    valueLabel->setTextInteractionFlags(Qt::TextSelectableByMouse | Qt::TextSelectableByKeyboard);
    valueLabel->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    valueLabel->setToolTip(QStringLiteral("<qt>") + value.left(4096).toHtmlEscaped()
                           + (value.size() > DisplayLimit
                                  ? QStringLiteral("<br>显示已省略；复制取得完整原值。")
                                  : QStringLiteral(""))
                           + QStringLiteral("</qt>"));
    auto* copy = new QToolButton; copy->setAccessibleName(QStringLiteral("复制字段"));
    copy->setObjectName(QStringLiteral("copyConnection_") + key);
    copy->setProperty("quiet", true);
    copy->setIcon(UiIcons::icon(UiIcons::Glyph::Copy));
    copy->setAccessibleDescription(label);
    copy->setToolTip(QStringLiteral("复制完整原值"));
    copy->setEnabled(!value.isEmpty() && value != QStringLiteral("—"));
    // 抽屉长期存在：DPR 变化时必须重设已存的 QIcon 副本（与抽屉关闭按钮同一规则）。
    QObject::connect(UiTheme::notifier(), &UiTheme::AppearanceNotifier::changed, copy,
                     [copy] { copy->setIcon(UiIcons::icon(UiIcons::Glyph::Copy)); });
    connect(copy, &QToolButton::clicked, this, [this, label, value] {
        QApplication::clipboard()->setText(value);
        feedback_ = QStringLiteral("已复制") + label;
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
        status = "来源上下文已变化或内核未就绪；仅查看快照";
        tone = QStringLiteral("warning");
    } else if (!controller_->connectionsCurrent()) {
        status = "仅查看快照；当前活动状态未确认";
        tone = QStringLiteral("warning");
    } else if (!present) {
        status = "该 ID 已不在当前观察快照中";
        tone = QStringLiteral("warning");
    } else {
        status = "当前观察仍包含此 ID；字段保持打开时值";
    }
    if (!feedback_.isEmpty()) {
        status += "\n" + feedback_;
        if (!feedbackTone_.isEmpty()) tone = feedbackTone_;
    }
    setStatus(status, tone);
}

} // namespace banapig