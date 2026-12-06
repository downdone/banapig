#include "domain/LinkProjection.h"
#include "domain/LinkState.h"

#include "platform/GlobalHotkeys.h"
#include "profile/SubscriptionDownloader.h"
#include "profile/WebDavClient.h"
#include "platform/ProxyCoordinator.h"
#include <QtTest>

using namespace banapig;

namespace {

LinkState proxyRunningWith(LinkOwnerships ownership) {
    LinkState state;
    state.kind = LinkKind::Proxy;
    state.session = LinkSession::Running;
    state.ownership = ownership;
    return state;
}

} // namespace

class LinkStateTests : public QObject {
    Q_OBJECT

private slots:
    void recoveryTargetDoesNotDependOnLanguageOrErrorContents() {
        LinkInputs input;input.hasTunnelProfiles=true;input.tunnelError="opaque";input.tunnelServiceIssue=true;
        QVERIFY(projectLinks(input).last().serviceIssue);
        input.tunnelServiceIssue=false;input.tunnelError=QString::fromUtf8("服务");
        QVERIFY(!projectLinks(input).last().serviceIssue);
    }
    void listenerOwnershipRequiresObservedFact() {
        LinkInputs input;
        input.core = CoreState::Starting;
        input.proxy = ProxyState::Owned;
        QVERIFY(!projectLinks(input).first().owns(OwnsLocalPort));
        QVERIFY(projectLinks(input).first().owns(OwnsSystemProxy));
        input.core = CoreState::Stopping;
        input.listener = ListenerState::Owned;
        input.listenerPort = 17891;
        QCOMPARE(projectLinks(input).first().listenerPort,17891);
        QVERIFY(projectLinks(input).first().owns(OwnsLocalPort));
        input.listener = ListenerState::Released;
        QVERIFY(!projectLinks(input).first().owns(OwnsLocalPort));
        input.core = CoreState::Running;
        input.ready = false;
        QCOMPARE(projectLinks(input).first().session, LinkSession::Running);
    }
    void activeOnlyForTransitionalAndRunningSessions() {
        const auto make = [](LinkSession session) {
            LinkState state;
            state.session = session;
            return state;
        };
        QVERIFY(make(LinkSession::Starting).active());
        QVERIFY(make(LinkSession::Running).active());
        QVERIFY(make(LinkSession::Stopping).active());
        QVERIFY(!make(LinkSession::Configured).active());
        QVERIFY(!make(LinkSession::CleanupPending).active());
        QVERIFY(!make(LinkSession::Failed).active());
    }

    // 真实组合：本地端口可以同时与系统代理或 TUN 并存，单值枚举表达不了。
    void ownershipKeepsConcurrentFacts() {
        const LinkState state = proxyRunningWith(OwnsLocalPort | OwnsSystemProxy | OwnsRouteLease);
        QVERIFY(state.owns(OwnsLocalPort));
        QVERIFY(state.owns(OwnsSystemProxy));
        QVERIFY(state.owns(OwnsRouteLease));
        QVERIFY(!state.owns(OwnsTun));
    }

    // 托盘必须能区分"系统代理接管"与"TUN 运行"，这是 U1 的判别性要求。
    void systemProxyAndTunNeedDistinctDisplay() {
        QVERIFY(ownershipsNeedDistinctDisplay(OwnsSystemProxy, OwnsTun));
        QVERIFY(ownershipsNeedDistinctDisplay(OwnsSystemProxy | OwnsLocalPort, OwnsTun | OwnsLocalPort));
        QVERIFY(ownershipsNeedDistinctDisplay(OwnsTun, ManagedExternally));
        // 仅本地端口不同不构成展示差异。
        QVERIFY(!ownershipsNeedDistinctDisplay(OwnsLocalPort, OwnsLocalPort | OwnsRouteLease));
        QVERIFY(!ownershipsNeedDistinctDisplay(OwnsNothing, OwnsLocalPort));
        QVERIFY(!ownershipsNeedDistinctDisplay(OwnsSystemProxy, OwnsSystemProxy));
    }

    // 四态投影：代理接管 / TUN 运行 / 两者 / 全关，必须两两可区分。
    void projectionSeparatesOwnershipStates() {
        LinkInputs base;
        base.core = CoreState::Running;
        base.ready = true;
        base.listener = ListenerState::Owned;
        base.mode = QStringLiteral("rule");
        base.activeProfileId = QStringLiteral("p1");
        base.hasTunnelProfiles = true;

        auto proxyOnly = base;
        proxyOnly.proxy = ProxyState::Owned;
        auto tunOnly = base;
        tunOnly.proxy = ProxyState::Disabled;
        tunOnly.tunnelActive = true;
        auto both = proxyOnly;
        both.tunnelActive = true;
        auto none = base;
        none.proxy = ProxyState::Disabled;

        const auto key = [](const LinkInputs& in) {
            const auto links = projectLinks(in);
            return linkOwnershipKey(links.at(0).ownership) + QStringLiteral("|") +
                   linkOwnershipKey(links.at(1).ownership);
        };
        QVERIFY(key(proxyOnly) != key(tunOnly));
        QVERIFY(key(tunOnly) != key(both));
        QVERIFY(key(proxyOnly) != key(both));
        // 内核在跑就意味着本地端口在监听，所以"全关"仍有 local-port；隧道侧才是 none。
        QCOMPARE(key(none), QStringLiteral("local-port|none"));
        // 归属落在各自的链路上：系统代理属于代理链路，TUN 属于隧道链路。
        QVERIFY(projectLinks(proxyOnly).at(0).owns(OwnsSystemProxy));
        QVERIFY(!projectLinks(proxyOnly).at(1).owns(OwnsTun));
        QVERIFY(projectLinks(tunOnly).at(1).owns(OwnsTun));
        QVERIFY(!projectLinks(tunOnly).at(0).owns(OwnsSystemProxy));
        // 代理链路自己不持有路由租约；租约只归隧道。
        QVERIFY(!projectLinks(proxyOnly).at(0).owns(OwnsRouteLease));
    }

    // 隧道在跑但配置已消失：不能因此报"未配置"。
    void projectionKeepsRunningTunnelWithoutProfiles() {
        LinkInputs in;
        in.core = CoreState::Running;
        in.ready = true;
        in.proxy = ProxyState::Disabled;
        in.tunnelActive = true;
        in.hasTunnelProfiles = false;
        const auto links = projectLinks(in);
        QCOMPARE(links.at(1).session, LinkSession::Running);
        QVERIFY(links.at(1).owns(OwnsTun));
        QVERIFY(links.at(1).owns(OwnsRouteLease));
    }

    void projectionDistinguishesUnconfiguredFromStopped() {
        LinkInputs in;
        in.core = CoreState::Stopped;
        in.proxy = ProxyState::Disabled;
        QCOMPARE(projectLinks(in).at(0).session, LinkSession::Unconfigured);
        in.activeProfileId = QStringLiteral("p1");
        QCOMPARE(projectLinks(in).at(0).session, LinkSession::Configured);
    }

    // 已接管但内核未就绪：会话是"已配置"，但所有权必须如实带上系统代理。
    void projectionOwnedButNotReadyKeepsOwnership() {
        LinkInputs in;
        in.core = CoreState::Running;
        in.ready = false;
        in.proxy = ProxyState::Owned;
        const auto proxy = projectLinks(in).at(0);
        QCOMPARE(proxy.session, LinkSession::Running);
        QVERIFY(proxy.owns(OwnsSystemProxy));
        QVERIFY(proxy.active());
    }

    // 租约在隧道已停时表现为待清理，而不是"未配置"。
    void projectionLeaseWithoutActiveTunnelIsCleanupPending() {
        LinkInputs in;
        in.core = CoreState::Running;
        in.ready = true;
        in.leaseHeld = true;
        in.hasTunnelProfiles = true;
        const auto tunnel = projectLinks(in).at(1);
        QCOMPARE(tunnel.session, LinkSession::CleanupPending);
        QVERIFY(tunnel.owns(OwnsRouteLease));
        QVERIFY(!tunnel.owns(OwnsTun));
    }

    void keysAreStableAndTotal() {
        const QList<LinkSession> sessions{LinkSession::Unconfigured, LinkSession::Configured,
                                          LinkSession::Starting,     LinkSession::Running,
                                          LinkSession::Stopping,     LinkSession::CleanupPending,
                                          LinkSession::Failed,       LinkSession::Stopped};
        QSet<QString> seen;
        for (const auto session : sessions) {
            const auto key = linkSessionKey(session);
            QVERIFY(!key.isEmpty());
            QVERIFY2(!seen.contains(key), qPrintable(key));
            seen.insert(key);
        }
        QCOMPARE(seen.size(), sessions.size());
        QCOMPARE(linkKindKey(LinkKind::Proxy), QStringLiteral("proxy"));
        QCOMPARE(linkKindKey(LinkKind::Tunnel), QStringLiteral("tunnel"));
    }

    void ownershipKeyListsEverySetFlag() {
        QCOMPARE(linkOwnershipKey(OwnsNothing), QStringLiteral("none"));
        QCOMPARE(linkOwnershipKey(OwnsTun), QStringLiteral("tun"));
        QCOMPARE(linkOwnershipKey(OwnsLocalPort | OwnsSystemProxy),
                 QStringLiteral("local-port+system-proxy"));
        QCOMPARE(linkOwnershipKey(OwnsTun | OwnsRouteLease | ManagedExternally),
                 QStringLiteral("tun+route-lease+external"));
    }
};

QTEST_MAIN(LinkStateTests)
#include "LinkStateTests.moc"
