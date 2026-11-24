#include "domain/LinkState.h"

#include "platform/GlobalHotkeys.h"
#include "profile/SubscriptionDownloader.h"
#include "profile/WebDavClient.h"
#include "platform/ProxyCoordinator.h"
#include <QtTest>

using namespace mlash;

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