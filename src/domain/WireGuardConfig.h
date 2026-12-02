#pragma once
// CONTRACT owner=domain layer=domain
// invariant: 有界解析保留私钥仅在配置值中，summary只含公开能力
// forbidden: 不得记录源配置、私钥或预共享密钥，不得在解析中改OS
// lifecycle: worker解析生成值，存储加密和会话生命周期由调用者拥有
// tests: wireguard_profile_tests
// spec: docs/adr/0076-maturity-layer-ownership.md

#include "domain/Types.h"
#include <QHostAddress>
#include <QByteArrayView>

namespace banapig {
struct WireGuardPrefix {
    QHostAddress address;
    int length = 0;
    QString text() const;
};

struct WireGuardPeer {
    QByteArray publicKey, presharedKey;
    QString endpointHost;
    quint16 endpointPort = 0, keepalive = 0;
    QVector<WireGuardPrefix> allowed;
};

struct WireGuardConfig {
    static constexpr qsizetype sourceLimit = 128 * 1024;
    QByteArray privateKey;
    QVector<WireGuardPrefix> addresses;
    QVector<QHostAddress> dns;
    QVector<WireGuardPeer> peers;
    quint16 listenPort = 0, mtu = 0;

    // Contains only addresses, prefix scopes and capabilities.
    QJsonObject summary() const;
};

bool hasWireGuardHeader(QByteArrayView source);
Result parseWireGuard(QByteArrayView source, WireGuardConfig& config);
// Supported split-tunnel DNS policy; parsing/storage remains independent.
Result checkWireGuardSplitDns(const WireGuardConfig& config);
}
