#pragma once
// CONTRACT owner=app layer=app
// invariant: 监听事实绑定原 PID/端口；每次观测递增序号，迟到结果不覆盖当前观测
// forbidden: 从进程阶段推断监听；worker 访问 QObject；把原 PID 释放解释为端口空闲
// lifecycle: Controller 持有；reset 使在途回调失效，QPointer 守卫销毁
// tests: listener_observation_tests
// spec: docs/design/dual-link-ui-implementation.md
#include "domain/Types.h"
#include <QObject>
#include <functional>

namespace banapig {
class ListenerObservation final : public QObject {
    Q_OBJECT
public:
    using Query = std::function<Result(qint64, int)>;
    ListenerObservation(Query query, QObject* parent = nullptr);
    void reset();
    void ownerExited();
    void follow(qint64 pid, int port);
    void refresh();
    ListenerState state() const { return state_; }
    int port() const { return port_; }
    QString sampledAt() const { return sampledAt_; }
signals:
    void changed();
private:
    Query query_;
    qint64 pid_ = 0;
    int port_ = 0;
    quint64 sequence_ = 0;
    ListenerState state_ = ListenerState::Unknown;
    QString sampledAt_;
};
}
