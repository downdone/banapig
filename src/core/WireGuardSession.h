#pragma once
// CONTRACT owner=core layer=core
// invariant: 租约未确认清理前不得开始新隧道；active 只来自服务回读的接口状态
// forbidden: 不得把启动意图当作握手完成；清理未确认时不得清除租约债务
// lifecycle: 租约由本会话持有，服务回读 cleanup_confirmed 才解除；失败保留恢复目标
// tests: wireguard_profile_tests, wireguard_ui
// spec: docs/adr/0059-wireguard-windows-service-scope.md

#include "domain/Types.h"
#include "platform/PlatformServices.h"
#include <QLocalSocket>
#include <QTimer>

namespace banapig {
class WireGuardSession final : public QObject {
    Q_OBJECT
public:
    explicit WireGuardSession(std::shared_ptr<PlatformServices> platform, QObject* parent = nullptr,
                              QString pipeName = "Banapig.Tun.v1");
    ~WireGuardSession() override;
    using Done = std::function<void(Result)>;
    void start(QByteArray source,const QStringList& endpoints,Done done);
    void stop(Done done, bool verifyIdle = false);
    bool active() const { return active_; }
    bool leasePending() const { return lease_; }
    bool serviceIssue() const { return serviceIssue_; }
    const QJsonObject& observation() const { return observation_; }

signals:
    void changed();
    void lost(const QString& reason);

private:
    void connectToService(bool cleanup);
    void openPipe(quint64 epoch,bool cleanup);
    void sendInitial(bool cleanup);
    void readReplies();
    void write(const QJsonObject& request);
    void finishStop(Result result);
    void fail(const QString& reason,bool serviceIssue=false);
    void clearPayload();

    std::shared_ptr<PlatformServices> platform_;
    QString pipeName_;
    QLocalSocket socket_;
    QTimer deadline_,heartbeat_;
    QByteArray pending_,input_;
    Done startDone_,stopDone_;
    QJsonObject observation_;
    quint64 epoch_=0;
    bool active_=false,lease_=false,serviceIssue_=false;
};
}
