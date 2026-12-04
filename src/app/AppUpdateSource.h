#pragma once
// CONTRACT owner=app layer=app
// invariant: 固定发布源、独立签名身份、精确版本资产及 SHA-256
// forbidden: 无签名回退；放宽来源/摘要/大小校验；覆盖运行程序
// lifecycle: Controller 持有；取消撤销代次，下载只写独立候选
// tests: app_update_tests
// spec: docs/adr/0070-banapig-product-identity.md
#include "profile/SubscriptionDownloader.h"
#include <QJsonObject>
#include <memory>

namespace banapig {
struct SignedUpdatePolicy;
// Fetches only immutable Banapig releases. The controller owns staging and never
// replaces the executable while it is running.
class AppUpdateSource final : public QObject {
    Q_OBJECT
public:
    using DownloadDone=std::function<void(Result,QByteArray)>;
    explicit AppUpdateSource(QObject* parent=nullptr,std::unique_ptr<SubscriptionDownloader> downloader={});
    AppUpdateSource(QObject* parent,std::unique_ptr<SubscriptionDownloader> downloader,const SignedUpdatePolicy& policy);
    ~AppUpdateSource() override;
    static Result parseReleases(const QByteArray& bytes,const QString& currentVersion,bool managed=false);
    static Result verifyArchive(const QByteArray& bytes,const QJsonObject& release);
    static Result stageArchive(const QByteArray& bytes,const QJsonObject& release,const QString& dataRoot);
    void check(const QString& currentVersion,Completion done,bool managed=false);
    void download(DownloadDone done);
    void cancel();
    const QJsonObject& release() const { return release_; }
    bool busy() const { return busy_; }
private:
    void checkMetadata(Result selected,quint64 token);
    void finishCheck(Result result);
    std::unique_ptr<SignedUpdatePolicy> signaturePolicy_;
    std::unique_ptr<SubscriptionDownloader> downloader_;
    QJsonObject release_;
    bool busy_=false;
    quint64 generation_=0;
    DownloadDone done_;
};
}
