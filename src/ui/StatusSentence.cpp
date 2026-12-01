#include "StatusSentence.h"
#include <QStringList>

namespace banapig {

namespace {
QString coreText(CoreState core, bool ready) {
    switch (core) {
    case CoreState::Stopped: return QStringLiteral("内核已停止");
    case CoreState::Starting: return QStringLiteral("内核启动中");
    case CoreState::Stopping: return QStringLiteral("内核停止中");
    case CoreState::Failed: return QStringLiteral("内核启动或运行失败");
    case CoreState::Running: return ready ? QStringLiteral("内核运行中") : QStringLiteral("正在确认内核");
    }
    return QStringLiteral("内核状态未知");
}

// tunObserved 目前是意图的影子，因此「请求开启但未观测到」只能说「未确认」，不能声称已开启。
QString tunText(const StatusFacts& facts) {
    if (facts.tunObserved) return QStringLiteral("TUN 已开启");
    if (facts.tunRequested) return QStringLiteral("TUN 未确认");
    return QStringLiteral("TUN 未开启");
}

QString accentName(const StatusFacts& facts) {
    if (facts.core == CoreState::Failed) return QStringLiteral("error");
    if (facts.core == CoreState::Starting || facts.core == CoreState::Stopping || facts.proxy == ProxyState::Unknown) return QStringLiteral("warning");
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
    if (facts.core == CoreState::Starting) return QStringLiteral("启动中");
    if (facts.core == CoreState::Failed) return QStringLiteral("启动失败");
    if (facts.core == CoreState::Stopping) return QStringLiteral("停止中");
    if (!facts.ready) return QStringLiteral("未就绪");
    if (facts.proxy == ProxyState::Owned || facts.tunObserved) return QStringLiteral("已接管");
    return QStringLiteral("内核就绪");
}

QString takeoverText(const StatusFacts& facts) {
    QStringList observed;
    switch (facts.proxy) {
    case ProxyState::Owned: observed.append(QStringLiteral("系统代理已接管")); break;
    case ProxyState::External: observed.append(QStringLiteral("系统代理由其他程序管理")); break;
    case ProxyState::Unknown: observed.append(QStringLiteral("系统代理状态未知")); break;
    case ProxyState::Disabled: break;
    }
    if (facts.tunObserved) observed.append(QStringLiteral("TUN 已接管"));
    else if (facts.tunRequested) observed.append(QStringLiteral("TUN 未确认"));
    return observed.isEmpty() ? QStringLiteral("未接管流量") : observed.join(QStringLiteral(" · "));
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
    sentence.line1 = coreText(facts.core, facts.ready) + QStringLiteral(" · ") + takeoverText(facts);
    sentence.line2 = tunText(facts) + QStringLiteral(" · ")
        + (facts.profileName.isEmpty() ? QStringLiteral("未选择订阅") : facts.profileName);
    sentence.accent = accentName(facts);
    return sentence;
}

} // namespace banapig
