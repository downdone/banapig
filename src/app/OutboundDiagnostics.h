#pragma once
#include "profile/SubscriptionDownloader.h"
#include "ServiceDiagnostics.h"
#include <QMap>
#include <memory>
namespace banapig {
class OutboundDiagnostics final : public QObject {
    Q_OBJECT
public:
    explicit OutboundDiagnostics(QObject* parent=nullptr,bool allowPrivateForTests=false,QUrl ipTarget=QUrl("https://api.ip.sb/geoip"),QMap<QString,QUrl> serviceUrls={});
    ~OutboundDiagnostics() override;
    LocalizedText errorMessage() const;
    LocalizedText serviceEvidence(const QString& id) const;
    quint64 prepare(const QJsonObject& route);
    void runIp(quint64 token,int corePort);
    void runServices(quint64 token,int corePort,const QString& id={});
    void fail(quint64 token,const QString& error);
    void fail(quint64 token,LocalizedText error);
    void cancel();
    bool busy() const { return busy_; }
    const QJsonObject& result() const { return result_; }
    static Result parseIp(const QByteArray& bytes);
signals:
    void changed();
private:
    struct Presentation;
    std::unique_ptr<Presentation> presentation_;
    QPointer<SubscriptionDownloader> downloader_;
    QUrl ipTarget_;
    bool allowPrivateForTests_=false,busy_=false;
    quint64 token_=0;
    QJsonObject route_,result_;
    QList<ServiceTarget> serviceQueue_;
    QMap<QString,QUrl> serviceUrls_;
    void runNextService(quint64 token,int corePort);
};
}
