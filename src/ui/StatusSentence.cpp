#include <QCoreApplication>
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
    if (!link || link->listener == ListenerState::Unknown) return QCoreApplication::translate("Status","Listener status unconfirmed");
    return link->listener == ListenerState::Owned ? QCoreApplication::translate("Status","Listener confirmed") : QCoreApplication::translate("Status","Previous session released");
}

QString shortStatus(const StatusFacts& facts) {
    if(facts.core==CoreState::Starting)return QCoreApplication::translate("Status","Connecting");
    if(facts.core==CoreState::Stopping)return QCoreApplication::translate("Status","Turning off");
    if(facts.core==CoreState::Failed)return QCoreApplication::translate("Status","Connection failed");
    if(facts.proxy==ProxyState::Owned||facts.tunObserved)return QCoreApplication::translate("Status","On");
    if(facts.proxy==ProxyState::External)return QCoreApplication::translate("Status","Another proxy is on");
    if(facts.proxy==ProxyState::Disabled)return QCoreApplication::translate("Status","Off");
    return {};
}
QString takeoverText(const StatusFacts& facts) {
    QStringList observed;
    if(facts.proxy==ProxyState::Owned)observed.append(QCoreApplication::translate("Status","System proxy is on"));
    else if(facts.proxy==ProxyState::External)observed.append(QCoreApplication::translate("Status","Another application is using the system proxy"));
    else if(facts.proxy==ProxyState::Disabled)observed.append(QCoreApplication::translate("Status","System proxy is off"));
    if(facts.tunObserved)observed.append(QCoreApplication::translate("Status","TUN is on"));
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
    sentence.line2 = facts.profileName.isEmpty()?QCoreApplication::translate("Status","No profile selected"):facts.profileName;
    sentence.accent = accentName(facts);
    return sentence;
}

} // namespace banapig
