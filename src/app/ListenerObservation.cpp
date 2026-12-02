// CONTRACT owner=app layer=app
// invariant: listener readiness requires an owned PID and port observation
// forbidden: late worker observation promoting a replaced or exited owner
// lifecycle: sequence invalidation suppresses obsolete observations
// tests: listener_observation_tests
// spec: docs/architecture.md
#include "ListenerObservation.h"
#include "common/Async.h"
#include <QDateTime>

namespace banapig {
ListenerObservation::ListenerObservation(Query query, QObject* parent)
    : QObject(parent), query_(std::move(query)) {}

void ListenerObservation::reset() {
    ++sequence_;
    pid_ = 0;
    port_ = 0;
    state_ = ListenerState::Unknown;
    sampledAt_.clear();
    emit changed();
}

void ListenerObservation::ownerExited() {
    ++sequence_;
    if (pid_ <= 0) return;
    pid_ = 0;
    state_ = ListenerState::Released;
    sampledAt_ = QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs);
    emit changed();
}

void ListenerObservation::follow(qint64 pid, int port) {
    if (pid_ != pid || port_ != port) reset();
    pid_ = pid;
    port_ = port;
    refresh();
}

void ListenerObservation::refresh() {
    if (pid_ <= 0 || port_ <= 0) return;
    const auto sequence = ++sequence_;
    const auto query = query_;
    const auto pid = pid_;
    const auto port = port_;
    state_ = ListenerState::Unknown;
    sampledAt_.clear();
    emit changed();
    runTask(this, [query, pid, port] { return query(pid, port); },
        [this, sequence](Result result) {
            if (sequence != sequence_) return;
            state_ = !result.ok || !result.data.contains("owned") ? ListenerState::Unknown
                : result.data.value("owned").toBool() ? ListenerState::Owned : ListenerState::Released;
            sampledAt_ = QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs);
            emit changed();
        });
}
}
