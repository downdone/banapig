// CONTRACT owner=core layer=core
// invariant: core readiness requires observed API and listener ownership for the current process
// forbidden: promoting startup intent to ready or adopting an unrelated process
// lifecycle: owned process and generation end before a replacement begins
// tests: core_readiness_tests, engine
// spec: docs/architecture.md
#include <QCoreApplication>
#include "domain/LocalizedText.h"
#include "domain/RuntimeFailure.h"
#include "CoreManager.h"
#include "diagnostics/Diagnostics.h"
#include <QFileInfo>
#include <QTcpSocket>
#include <QNetworkProxy>
#include <memory>
#include <QProcessEnvironment>
#include <QTcpServer>

namespace banapig {
void CoreManager::confirmTunCleanup(Completion done) {
    if (process_.state()!=QProcess::NotRunning||state_==CoreState::Starting||state_==CoreState::Stopping) { done(Result::fail(localized("CoreManager","Stop the core and confirm cleanup of the previous TUN session first"))); return; }
    tun_->confirmCleanup([this,done=std::move(done)](Result result) mutable { if (result.ok) { usingTun_=false; setState(CoreState::Stopped); } done(result); });
}
namespace {
QProcessEnvironment cleanEnvironment() {
    auto env = QProcessEnvironment::systemEnvironment();
    for (const auto& key : env.keys()) if (key.startsWith("CLASH_") || key == "SAFE_PATHS" || key == "SKIP_SAFE_PATH_CHECK") env.remove(key);
    env.insert("SKIP_SAFE_PATH_CHECK", "false"); return env;
}
}
CoreManager::CoreManager(CoreApi* api, std::shared_ptr<PlatformServices> platform, QObject* parent,std::unique_ptr<TunSession> tun)
    : QObject(parent), api_(api), platform_(std::move(platform)),tun_(tun?std::move(tun):std::make_unique<TunSession>(platform_)) {
    connect(tun_.get(),&TunSession::lost,this,[this](const QString& error) {
        if (!usingTun_||state_==CoreState::Stopped||state_==CoreState::Stopping) return;
        deadline_.stop(); api_->cancelAll(); ++generation_; setState(CoreState::Failed);
        auto done=std::move(startDone_); if (done) done(Result::fail(error)); else emit crashed(error);
    });
    deadline_.setSingleShot(true); stopDeadline_.setSingleShot(true);
    connect(&deadline_, &QTimer::timeout, this, [this] { failStart("Core readiness timed out: " + probeError_); });
    connect(&stopDeadline_, &QTimer::timeout, this, [this] { process_.kill(); });
    connect(&process_, &QProcess::readyReadStandardOutput, this, [this] { emit output(QString::fromUtf8(process_.readAllStandardOutput())); });
    connect(&process_, &QProcess::readyReadStandardError, this, [this] { emit output(QString::fromUtf8(process_.readAllStandardError())); });
    connect(&process_, &QProcess::started, this, [this] {
        auto r = platform_->attachChild(process_.processId());
        if (!r.ok) { failStart(r.error); return; }
        probe(generation_);
    });
    connect(&process_, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) {
            setState(CoreState::Failed); deadline_.stop();
            auto done = std::move(startDone_); if (done) done(Result::fail("Could not start the core: " + process_.errorString()));
        }
    });
    connect(&process_, &QProcess::finished, this, [this](int code, QProcess::ExitStatus status) {
        deadline_.stop(); stopDeadline_.stop(); api_->cancelAll();
        const bool expected = state_ == CoreState::Stopping;
        setState(expected ? CoreState::Stopped : CoreState::Failed);
        auto started = std::move(startDone_); if (started) started(Result::fail(QString("The core exited before becoming ready (%1)").arg(code)));
        auto stopped = std::move(stopDone_); if (stopped) stopped({});
        if (!expected) emit crashed(QString("The core exited unexpectedly (%1, %2)").arg(code).arg(status == QProcess::CrashExit ? "crash" : "exit"));
    });
}
void CoreManager::setState(CoreState state) { state_ = state; emit stateChanged(state); }
CoreManager::~CoreManager() {
    process_.disconnect(this); tun_->disconnect(this);
    if (validation_) { validation_->disconnect(this); validation_->kill(); validation_->waitForFinished(1500); }
    if (process_.state()!=QProcess::NotRunning) { process_.kill(); process_.waitForFinished(2000); }
}
void CoreManager::start(const QString& executable, const QString& config, const QString& work, int mixedPort, int apiPort, const QString& secret, Completion done,bool tun) {
    if (process_.state() != QProcess::NotRunning||tun_->active()||state_==CoreState::Starting||state_==CoreState::Stopping) { done(runtimeFailure("BUSY","The core is still running or stopping")); return; }
    if (!QFileInfo(executable).isFile()) { done(Result::fail(localized("CoreManager","The mihomo core was not found; select its file in Settings"))); return; }
    QTcpServer mixedReservation, apiReservation;
    mixedReservation.setProxy(QNetworkProxy::NoProxy); apiReservation.setProxy(QNetworkProxy::NoProxy);
    if (!mixedReservation.listen(QHostAddress::LocalHost, mixedPort)) { done(runtimeFailure("PORT_CONFLICT",QCoreApplication::translate("CoreManager","Mixed port %1 is in use or cannot be bound").arg(mixedPort))); return; }
    if (!apiReservation.listen(QHostAddress::LocalHost, apiPort)) { done(runtimeFailure("PORT_CONFLICT",QCoreApplication::translate("CoreManager","The management port is in use; reactivate to allocate a new port"))); return; }
    mixedReservation.close(); apiReservation.close();
    mixedPort_ = mixedPort; apiPort_ = apiPort; startDone_ = std::move(done); ++generation_; usingTun_=tun;
    probeError_.clear();
    api_->configure(apiPort, secret); setState(CoreState::Starting);
    if (usingTun_) {
        const auto generation=generation_; deadline_.start(20000);
        tun_->start(executable,work,[this,generation](Result result) { if (generation!=generation_||state_!=CoreState::Starting) return; if (!result.ok) { failStart(result.error); return; } probe(generation); }); return;
    }
    process_.setProgram(executable); process_.setArguments({"-d", work, "-f", config});
    process_.setWorkingDirectory(work); process_.setProcessEnvironment(cleanEnvironment());
    deadline_.start(12000); process_.start();
}
void CoreManager::probe(quint64 generation) {
    if (generation != generation_ || state_ != CoreState::Starting) return;
    const auto ownership = platform_->ownsTcpPort(usingTun_?tun_->apiProcessId():processId(), apiPort_);
    const auto proxyOwnership = platform_->ownsTcpPort(processId(), mixedPort_);
    if (!ownership.ok || !proxyOwnership.ok) { failStart(ownership.ok ? proxyOwnership.error : ownership.error); return; }
    if (!ownership.data.value("owned").toBool() || !proxyOwnership.data.value("owned").toBool()) {
        probeError_ = QString("Listener identity is not confirmed (API %1 / Mixed %2)").arg(apiPort_).arg(mixedPort_);
        QTimer::singleShot(150, this, [this, generation] { probe(generation); }); return;
    }
    api_->versionInfo([this, generation](CoreObservation<CoreVersionInfo> version) {
        if (generation != generation_ || state_ != CoreState::Starting) return;
        if (!version.ok()) {
            probeError_ = version.result.error;
            QTimer::singleShot(150, this, [this, generation] { probe(generation); }); return;
        }
        api_->configInfo([this, generation, version](CoreObservation<CoreConfigInfo> config) {
            if (generation != generation_ || state_ != CoreState::Starting) return;
            if (!config.ok() || config.value.mixedPort != mixedPort_) {
                probeError_ = config.ok() ? "Mixed port readback mismatch" : config.result.error;
                QTimer::singleShot(150, this, [this, generation] { probe(generation); }); return;
            }
            if (usingTun_&&(!config.value.tunEnabled||!tun_->ready())) {
                probeError_="TUN configuration, interface or automatic routing is not confirmed";
                QTimer::singleShot(150,this,[this,generation] { probe(generation); }); return;
            }
            auto* socket = new QTcpSocket(this); socket->setProxy(QNetworkProxy::NoProxy);
            auto* timer = new QTimer(socket); timer->setSingleShot(true);
            const auto settled=std::make_shared<bool>(false);
            const auto complete=[this,socket,timer,generation,version,config,settled](bool connected,const QString& error) {
                if (*settled) return;
                *settled=true; timer->stop(); socket->disconnect(this); socket->abort(); socket->deleteLater();
                if (generation!=generation_||state_!=CoreState::Starting) return;
                if (!connected) { probeError_=error; QTimer::singleShot(150,this,[this,generation] { probe(generation); }); return; }
                deadline_.stop(); setState(CoreState::Running);
                Result result{true,{},config.result.data}; result.data["version"]=version.value.version;
                auto done=std::move(startDone_); if (done) done(result);
            };
            connect(timer,&QTimer::timeout,this,[complete] { complete(false,"Proxy listener connection timed out"); });
            connect(socket,&QTcpSocket::connected,this,[complete] { complete(true,{}); });
            connect(socket,&QTcpSocket::errorOccurred,this,[complete,socket](QAbstractSocket::SocketError) { complete(false,"Proxy listener connection failed: "+socket->errorString()); });
            timer->start(700); socket->connectToHost(QHostAddress::LocalHost,mixedPort_);
        });
    });
}
void CoreManager::failStart(const QString& error) {
    if (state_ != CoreState::Starting) return;
    deadline_.stop(); ++generation_;
    auto done = std::move(startDone_); setState(CoreState::Stopping);
    if (usingTun_) { tun_->stop([this,done=std::move(done),error](Result stopped) mutable { setState(stopped.ok?CoreState::Stopped:CoreState::Failed); if (done) done(Result::fail(error+(stopped.ok?QString():"; TUN stop is not confirmed: "+stopped.error))); }); return; }
    process_.kill();
    if (done) done(Result::fail(error));
}
void CoreManager::stop(Completion done) {
    ++generation_; deadline_.stop(); api_->cancelAll();
    auto started = std::move(startDone_); if (started) started(Result::fail("Startup cancelled"));
    if (usingTun_) { setState(CoreState::Stopping); tun_->stop([this,done=std::move(done)](Result stopped) mutable { setState(stopped.ok?CoreState::Stopped:CoreState::Failed); if (stopped.ok) usingTun_=false; done(stopped); }); return; }
    if (process_.state() == QProcess::NotRunning) { setState(CoreState::Stopped); done({}); return; }
    if (stopDone_) { done(Result::fail("Stop is still in progress")); return; }
    stopDone_ = std::move(done); setState(CoreState::Stopping); process_.terminate(); stopDeadline_.start(2000);
}
void CoreManager::cancelValidation() { if (validation_) { validation_->setProperty("cancelled", true); validation_->kill(); } }
void CoreManager::validate(const QString& executable, const QString& config, const QString& work, Completion done, int timeoutMs) {
    if (validation_) { done(Result::fail("Configuration validation is already running")); return; }
    if (!QFileInfo(executable).isFile()) { done(Result::fail(localized("CoreManager","Mihomo was not found; real configuration validation is unavailable"))); return; }
    auto* process = new QProcess(this); validation_ = process;
    process->setProcessEnvironment(cleanEnvironment()); process->setWorkingDirectory(work);
    process->setProgram(executable); process->setArguments({"-t", "-d", work, "-f", config});
    auto* timer = new QTimer(process); timer->setSingleShot(true);
    auto completion = std::make_shared<Completion>(std::move(done));
    connect(timer, &QTimer::timeout, process, [process] { process->setProperty("timedOut", true); process->kill(); });
    connect(process, &QProcess::errorOccurred, this, [this, process, completion](QProcess::ProcessError error) {
        if (error != QProcess::FailedToStart) return;
        validation_ = nullptr; auto callback = std::move(*completion); if (callback) callback(Result::fail("Could not start configuration validation")); process->deleteLater();
    });
    connect(process, &QProcess::finished, this, [this, process, completion](int code, QProcess::ExitStatus status) {
        validation_ = nullptr;
        const auto text = Diagnostics::redact(QString::fromUtf8(process->property("output").toByteArray() + process->readAllStandardOutput() + process->readAllStandardError()));
        auto callback = std::move(*completion);
        LocalizedText error = localized("CoreManager","The core rejected this configuration; inspect the validation details in diagnostics");
        if(code!=0||status!=QProcess::NormalExit) {
            for(const auto& line:text.split('\n',Qt::SkipEmptyParts))emit output(line);
            QString failures;
            for(const auto& line:text.split('\n',Qt::SkipEmptyParts))
                if(line.contains("level=error") || line.contains("level=fatal"))failures+=line+'\n';
            if(failures.contains("geosite",Qt::CaseInsensitive))error=localized("CoreManager","GeoSite validation failed; update or import valid data and retry");
            else if(failures.contains("geoip",Qt::CaseInsensitive))error=localized("CoreManager","GeoIP validation failed; update or import valid data and retry");
        }
        const bool cancelled = process->property("cancelled").toBool();
        const bool timedOut = process->property("timedOut").toBool();
        if (cancelled) error = localized("CoreManager","Configuration validation cancelled");
        else if (timedOut) error = localized("CoreManager","Configuration validation timed out; inspect diagnostics and retry");
        if (callback) {
            if (code == 0 && status == QProcess::NormalExit) callback(Result{});
            // 取消/超时是稳定事实：调用方与测试断言布尔标记，不解析本地化文案；false 不落键，避免回执载荷漂移。
            else { auto failure = Result::fail(error); if(cancelled)failure.data.insert("cancelled",true); if(timedOut)failure.data.insert("timed_out",true); callback(failure); }
        }
        process->deleteLater();
    });
    const auto collect = [process] {
        auto bytes = process->property("output").toByteArray(); bytes += process->readAllStandardOutput(); bytes += process->readAllStandardError();
        if (bytes.size() > 64 * 1024) { bytes.truncate(64 * 1024); process->kill(); }
        process->setProperty("output", bytes);
    };
    connect(process, &QProcess::readyReadStandardOutput, process, collect);
    connect(process, &QProcess::readyReadStandardError, process, collect);
    timer->start(qMax(1, timeoutMs)); process->start();
}
}
