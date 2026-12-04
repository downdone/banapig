#include "StatusSentence.h"
#include <QStringList>

namespace banapig {

namespace {
QString accentName(const StatusFacts& facts) {
    if (facts.core == CoreState::Failed) return QStringLiteral("error");
    if (facts.core == CoreState::Starting || facts.core == CoreState::Stopping) return QStringLiteral("warning");
    if (facts.proxy == ProxyState::External || (facts.tunRequested && !facts.tunObserved)) return QStringLiteral("warning");
    if (facts.ready && (facts.proxy == ProxyState::Owned || facts.tunObserved)) return QStringLiteral("success");
    return QStringLiteral("secondary");
}
} // namespace

QString listenerText(const LinkState* link) {
    if (!link || link->listener == ListenerState::Unknown) return QStringLiteral("监听状态待确认");
    return link->listener == ListenerState::Owned ? QStringLiteral("已确认监听") : QStringLiteral("原会话已释放");
}

QString shortStatus(const StatusFacts& facts) {
    if(facts.core==CoreState::Starting)return QStringLiteral("正在连接");
    if(facts.core==CoreState::Stopping)return QStringLiteral("正在关闭");
    if(facts.core==CoreState::Failed)return QStringLiteral("连接失败");
    if(facts.proxy==ProxyState::Owned||facts.tunObserved)return QStringLiteral("已开启");
    if(facts.proxy==ProxyState::External)return QStringLiteral("其他代理已开启");
    if(facts.proxy==ProxyState::Disabled)return QStringLiteral("未开启");
    return {};
}
QString takeoverText(const StatusFacts& facts) {
    QStringList observed;
    if(facts.proxy==ProxyState::Owned)observed.append(QStringLiteral("系统代理已开启"));
    else if(facts.proxy==ProxyState::External)observed.append(QStringLiteral("其他程序正在使用系统代理"));
    else if(facts.proxy==ProxyState::Disabled)observed.append(QStringLiteral("未开启系统代理"));
    if(facts.tunObserved)observed.append(QStringLiteral("TUN 已开启"));
    return observed.join(QStringLiteral(" · "));
}

StatusFacts statusFacts(const AppState& state, const Settings& settings, const QString& profileName) {
    return statusFacts(state, settings, profileName, {});
}

StatusFacts statusFacts(const AppState& state, const Settings& settings, const QString& profileName,
                        const QVector<LinkState>& links) {
    StatusFacts facts;
    facts.core = state.core;
    facts.ready = state.ready;
    facts.proxy = state.proxy;
    // 有实时投影时以它为准：它是"链路现在怎样"的唯一来源。
    facts.tunObserved = links.isEmpty() ? state.tunObserved
                                        : proxyObservesTun(links, state.tunObserved);
    facts.tunRequested = settings.tunEnabled;
    facts.profileName = profileName;
    return facts;
}

StatusSentence statusSentence(const StatusFacts& facts) {
    StatusSentence sentence;
    sentence.line1 = shortStatus(facts);
    sentence.line2 = facts.profileName.isEmpty()?QStringLiteral("未选择配置"):facts.profileName;
    sentence.accent = accentName(facts);
    return sentence;
}

} // namespace banapig
