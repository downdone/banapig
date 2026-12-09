// CONTRACT owner=app layer=app
// invariant: a response describes only its explicit node and tested URL
// forbidden: treating HTTP response as unlock or bandwidth qualification
// lifecycle: one node probe and bounded access batch; separate cancellation and generation guards
// tests: home_probe_tests, access_check_tests
// spec: docs/architecture.md
#include "ConnectivityProbe.h"
#include "AccessCheckBatch.h"
#include <QDateTime>
#include <QNetworkReply>
namespace banapig {

namespace {
constexpr qint64 kStaleSeconds = 600;   // 10 分钟：超过即视为过期，界面需标注
}

ConnectivityProbe::ConnectivityProbe(CoreApi* api, QObject* parent) : QObject(parent), api_(api) {
    access_=std::make_unique<AccessCheckBatch>([api]{return std::make_unique<AccessCheckSession>([api](const QString& node,const QString& url,Completion done){
        QPointer<QNetworkReply> reply=api->delay(node,std::move(done),5000,url);
        return [reply]{if(reply)reply->abort();};
    });});
    connect(access_.get(),&AccessCheckBatch::changed,this,&ConnectivityProbe::changed);
}
void ConnectivityProbe::setAccessContext(QString profile,QString node,quint64 generation,bool enabled,bool known){access_->setContext({std::move(profile),std::move(node),generation,enabled,known});}
void ConnectivityProbe::configureAccessTargets(const QList<WebsiteTarget>& targets){access_->configure(targets);}
void ConnectivityProbe::checkAccess(const QString& id){if(id=="*")access_->startAll();else access_->start(id);}

ConnectivityProbe::~ConnectivityProbe() {
    ++generation_;
    if (request_) request_->abort();
}

void ConnectivityProbe::setUrl(const QString& url) {
    if (url_ == url) return;
    url_ = url;
    if (!running()) { result_ = {}; emit changed(); }
}

void ConnectivityProbe::run(const QString& node) {
    if (node.isEmpty() || node.size() > 512 || request_) return;
    const auto token = ++generation_;
    node_ = node;
    result_ = {{"status", "running"}, {"node", node}, {"url", url_}};
    emit changed();
    request_ = api_->delay(node, [this, token, node](Result observed) {
        if (token != generation_) return;
        request_ = nullptr;
        const int delay = observed.data.value("delay").toInt(-1);
        const bool ok = observed.ok && delay >= 0;
        // 0 ms 是有效响应，不是「未测」；只有失败才把 delay 记为 -1。
        finish({{"status", ok ? QString("ok") : QString("failed")},
                {"node", node},
                {"url", url_},
                {"delay", ok ? delay : -1},
                {"error", ok ? QString() : (observed.error.isEmpty() ? QString("This check failed") : observed.error.left(256))},
                {"measured_utc", QDateTime::currentDateTimeUtc().toString(Qt::ISODate)}});
    }, 5000, url_);
}

void ConnectivityProbe::cancelAccess(){access_->cancel();}
void ConnectivityProbe::cancel() {
    ++generation_;
    const auto request = request_;
    request_ = nullptr;
    if (request) request->abort();
    if (!result_.isEmpty()) { result_ = {}; emit changed(); }
}

void ConnectivityProbe::finish(const QJsonObject& result) {
    if (result_ == result) return;
    result_ = result;
    emit changed();
}

bool ConnectivityProbe::stale() const {
    const auto measured = QDateTime::fromString(result_.value("measured_utc").toString(), Qt::ISODate);
    if (!measured.isValid()) return false;
    return measured.secsTo(QDateTime::currentDateTimeUtc()) > kStaleSeconds;
}
} // namespace banapig
