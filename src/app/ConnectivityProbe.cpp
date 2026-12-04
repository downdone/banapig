// CONTRACT owner=app layer=app
// invariant: a response describes only its explicit node and tested URL
// forbidden: treating HTTP response as unlock or bandwidth qualification
// lifecycle: one active request; generation changes cancel and discard late completion
// tests: home_probe_tests
// spec: docs/architecture.md
#include "ConnectivityProbe.h"
#include "AccessCheckSession.h"
#include <QDateTime>
#include <QNetworkReply>
namespace banapig {

namespace {
constexpr qint64 kStaleSeconds = 600;   // 10 分钟：超过即视为过期，界面需标注
}

ConnectivityProbe::ConnectivityProbe(CoreApi* api, QObject* parent) : QObject(parent), api_(api) {
    access_=std::make_unique<AccessCheckSession>([api](const QString& node,const QString& url,Completion done){
        QPointer<QNetworkReply> reply=api->delay(node,std::move(done),5000,url);
        return [reply]{if(reply)reply->abort();};
    });
    connect(access_.get(),&AccessCheckSession::changed,this,&ConnectivityProbe::changed);
}
void ConnectivityProbe::setAccessContext(QString profile,QString node,quint64 generation,bool enabled,bool known){access_->setContext({std::move(profile),std::move(node),generation,enabled,known});}
void ConnectivityProbe::checkAccess(const WebsiteTarget& target){access_->start(target);}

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
                {"error", ok ? QString() : (observed.error.isEmpty() ? QString("本次探测失败") : observed.error.left(256))},
                {"measured_utc", QDateTime::currentDateTimeUtc().toString(Qt::ISODate)}});
    }, 5000, url_);
}

void ConnectivityProbe::cancel() {
    access_->cancel();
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
