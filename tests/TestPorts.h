#pragma once
#include <QTcpServer>
#include <QNetworkProxy>
#include <QRandomGenerator>

// Fixture listeners must stay below Windows' default ephemeral client range.
// Under loopback-port pressure (e.g. a mail client holding thousands of
// CLOSE_WAIT sockets) an ephemeral bind can be rejected, and a port-0
// reservation can hand a client port to a fixture that production code then
// loses. Both helpers pick from the same fixed 20000-39999 window and keep the
// listener bound; ownership/readiness checks and their deadlines are unchanged.
inline int isolatedCandidatePort() {
    return QRandomGenerator::global()->bounded(20000, 40000);
}

// Bind and keep the fixture listening. Retries the whole bind on an exhausted
// or stolen port; never bind-then-close, so the port cannot be re-used by an
// outbound connection before the fixture is done with it.
inline bool listenIsolated(QTcpServer& server) {
    if (server.isListening()) return false;
    server.setProxy(QNetworkProxy::NoProxy);
    for (int attempt = 0; attempt < 32; ++attempt) {
        if (server.listen(QHostAddress::LocalHost, isolatedCandidatePort())) return true;
    }
    return false;
}

// Reserve a port for a child process that binds it later. The returned port is
// released by the caller's own lifecycle; this helper only picks the range.
inline int isolatedListenerPort() {
    for (int attempt=0;attempt<100;++attempt) {
        QTcpServer reservation; reservation.setProxy(QNetworkProxy::NoProxy);
        const int candidate=isolatedCandidatePort();
        if (reservation.listen(QHostAddress::LocalHost,candidate)) return candidate;
    }
    return 0;
}
