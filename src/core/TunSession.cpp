// CONTRACT owner=core layer=core
// invariant: privileged core sessions use the authenticated scoped service protocol
// forbidden: falling back to unowned privileged process control
// lifecycle: session lease owns connect, stop and cleanup observation
// tests: tun_tests, service_tests
// spec: docs/architecture.md
#include <QCoreApplication>
#include "domain/LocalizedText.h"
#include "TunSession.h"
#include "domain/TunPolicy.h"
#include "common/Async.h"
#include "common/AtomicFile.h"
#include <QCryptographicHash>
#include <QJsonDocument>

namespace banapig {
TunSession::~TunSession() { socket_.disconnect(this); socket_.abort(); }
TunSession::TunSession(std::shared_ptr<PlatformServices> platform,QObject* parent,QString pipeName):QObject(parent),platform_(std::move(platform)),pipeName_(std::move(pipeName)) {
    deadline_.setSingleShot(true); heartbeat_.setInterval(1000);
    connect(&deadline_,&QTimer::timeout,this,[this] { fail("TUN service communication timed out"); });
    connect(&heartbeat_,&QTimer::timeout,this,[this] { send({{"op","status"}}); if (!deadline_.isActive()) deadline_.start(4500); });
    connect(&socket_,&QLocalSocket::readyRead,this,[this] {
        input_+=socket_.readAll();
        if (input_.size()>16384) { fail("The TUN service response exceeds the budget"); return; }
        while (input_.contains('\n')) {
            const auto row=input_.left(input_.indexOf('\n')); input_.remove(0,row.size()+1); QJsonParseError error;
            const auto doc=QJsonDocument::fromJson(row,&error); const auto r=doc.object();
            if (error.error!=QJsonParseError::NoError||!doc.isObject()||r.value("protocol").toInt()!=1||!r.value("ok").isBool()) { fail("Incompatible TUN service protocol"); return; }
            if (!r.value("ok").toBool()) { fail(r.value("error").toString("TUN service request failed").left(500)); return; }
            if (stopping_) { if (r.value("op")!="stopped"&&r.value("op")!="idle") continue; if (!r.value("cleanup_confirmed").toBool()) { fail("TUN route cleanup is not confirmed"); return; } deadline_.stop(); heartbeat_.stop(); leaseMayExist_=false; active_=false; pid_=0; observed_={}; socket_.abort(); auto done=std::move(stopDone_); stopping_=false; idleProbe_=false; if (done) done({true,{},r}); return; }
            deadline_.stop();
            const auto pid=qint64(r.value("pid").toDouble()); const auto apiPid=qint64(r.value("api_pid").toDouble()); if (pid<1||apiPid<1||!r.value("adapter_up").isBool()||!r.value("routes").isBool()) { fail("The TUN service returned no valid core or interface identity"); return; }
            const bool wasReady=ready();
            pid_=pid; observed_=r; active_=true; heartbeat_.start();
            if (wasReady&&!ready()) { fail("The TUN interface or automatic routes are no longer ready"); return; }
            auto done=std::move(startDone_); if (done) done({true,{},r});
        }
    });
    connect(&socket_,&QLocalSocket::disconnected,this,[this] { if (active_||startDone_) fail("The TUN service disconnected; waiting for session cleanup confirmation"); });
    connect(&socket_,&QLocalSocket::errorOccurred,this,[this](QLocalSocket::LocalSocketError) {
        if (stopping_&&idleProbe_&&stopDone_) { const auto generation=generation_; QTimer::singleShot(200,this,[this,generation] { if (generation==generation_&&stopping_&&idleProbe_) connectPipe(true); }); return; }
        if (active_||startDone_) fail(QCoreApplication::translate("TunSession","Could not connect to the TUN service; check its installation and account ownership"));
    });
}
void TunSession::send(const QJsonObject& request) { socket_.write(QJsonDocument(request).toJson(QJsonDocument::Compact)+'\n'); }
void TunSession::fail(const QString& error) {
    ++generation_; deadline_.stop(); heartbeat_.stop(); const bool had=active_; active_=false; pid_=0; observed_={};
    auto started=std::move(startDone_); auto stopped=std::move(stopDone_); socket_.abort(); if (started) started(Result::fail(error)); if (stopped) stopped(Result::fail(error)); if (had&&!stopping_) emit lost(error); stopping_=false;
}
void TunSession::start(const QString& executable,const QString& work,Completion done) {
    if (active_||startDone_||stopDone_||leaseMayExist_) { done(Result::fail("A TUN session exists or its cleanup is not confirmed")); return; }
    stopping_=false; input_.clear(); startDone_=std::move(done); const auto generation=++generation_; const auto platform=platform_;
    deadline_.start(12000);
    runTask(this,[platform,executable] {
        QByteArray bytes; auto r=readFile(executable,bytes,128*1024*1024);
        if (!r.ok||QCryptographicHash::hash(bytes,QCryptographicHash::Sha256).toHex()!=TunCoreSha256) return Result::fail(localized("TunSession","The TUN service requires the bundled mihomo version; restore the bundled core first"));
        return platform->tunServiceInfo(true);
    },[this,generation,work](Result r) {
        if (generation!=generation_) return;
        if (!r.ok||!r.data.value("installed").toBool()||!r.data.value("running").toBool()) { fail(r.ok?QCoreApplication::translate("TunSession","Install the TUN service in Settings first"):r.error); return; }
        socket_.setProperty("work",work); connectPipe(false);
    });
}
void TunSession::connectPipe(bool idleProbe) {
    idleProbe_=idleProbe; const auto generation=generation_;
    const auto platform=platform_; const auto name=pipeName_;
    runTask(this,[platform,name] { return platform->openTunPipe(name); },[this,generation,idleProbe](TunPipeOpen opened) {
    if (generation!=generation_) return;
    if (opened.native) {
        if (!opened.result.ok||!opened.pipe) {
            if (idleProbe&&stopDone_) { QTimer::singleShot(200,this,[this,generation] { if (generation==generation_&&stopping_&&idleProbe_) connectPipe(true); }); return; }
            fail(opened.result.ok?QString("The TUN service pipe is not ready"):opened.result.error); return;
        }
        const auto handle=opened.pipe->value;
        if (!socket_.setSocketDescriptor(handle,QLocalSocket::ConnectedState,QIODevice::ReadWrite)) { fail("Could not receive the TUN service pipe handle"); return; }
        opened.pipe->take();
        if (idleProbe) send({{"op","idle"},{"protocol",1}});
        else { leaseMayExist_=true; send({{"op","start"},{"protocol",1},{"work",socket_.property("work").toString()}}); }
        return;
    }
    disconnect(&socket_,&QLocalSocket::connected,this,nullptr);
    auto connection=std::make_shared<QMetaObject::Connection>();
    *connection=connect(&socket_,&QLocalSocket::connected,this,[this,generation,idleProbe,connection] {
        disconnect(*connection); if (generation!=generation_) return;
        const auto verified=platform_->verifyTunServer(socket_.socketDescriptor()); if (!verified.ok) { fail(verified.error); return; }
        if (idleProbe) send({{"op","idle"},{"protocol",1}});
        else { leaseMayExist_=true; send({{"op","start"},{"protocol",1},{"work",socket_.property("work").toString()}}); }
    });
    socket_.connectToServer(pipeName_,QIODevice::ReadWrite);
    });
}
void TunSession::stop(Completion done) {
    ++generation_; auto started=std::move(startDone_); if (started) started(Result::fail(localized("TunSession","TUN startup cancelled")));
    if (stopDone_) { done(Result::fail("TUN is stopping")); return; }
    deadline_.stop(); heartbeat_.stop(); stopping_=true;
    if (socket_.state()!=QLocalSocket::ConnectedState) {
        socket_.abort(); input_.clear(); active_=false; pid_=0; observed_={};
        if (leaseMayExist_) {
            stopDone_=std::move(done); deadline_.start(12000); const auto generation=generation_; const auto platform=platform_;
            runTask(this,[platform] { return platform->tunServiceInfo(true); },[this,generation](Result info) { if (generation!=generation_||!stopping_) return; if (!info.ok||!info.data.value("installed").toBool()) { fail(info.ok?QCoreApplication::translate("TunSession","The TUN service is missing; repair it before confirming cleanup"):info.error); return; } connectPipe(true); }); return;
        }
        stopping_=false; done({}); return;
    }
    stopDone_=std::move(done); send({{"op","stop"}}); deadline_.start(10000);
}
void TunSession::confirmCleanup(Completion done) {
    if (active_||startDone_||stopDone_) { done(Result::fail(localized("TunSession","Finish the current TUN session operation first"))); return; }
    leaseMayExist_=true; stop(std::move(done));
}
}
