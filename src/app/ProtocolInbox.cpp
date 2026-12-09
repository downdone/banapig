// CONTRACT owner=app layer=app
// invariant: single-user local messages have bounded size, schema and delivery time
// forbidden: logging import tokens or executing unvalidated protocol messages
// lifecycle: local server owns sockets; one bounded message per connection
// tests: protocol_tests
// spec: docs/architecture.md
#include <QCoreApplication>
#include "domain/LocalizedText.h"
#include "ProtocolInbox.h"
#include <QLocalSocket>
#include <QCryptographicHash>
#include <QFileInfo>
#include <QJsonDocument>
#include <QTimer>
#include <memory>
namespace banapig {
QString ProtocolInbox::name(const QString& root) { auto path=QFileInfo(root).absoluteFilePath();
#ifdef Q_OS_WIN
    path=path.toLower();
#endif
    return "Banapig-import-"+QString::fromLatin1(QCryptographicHash::hash(path.toUtf8(),QCryptographicHash::Sha256).toHex());
}
ProtocolInbox::ProtocolInbox(QObject* parent):QObject(parent) {
    server_.setSocketOptions(QLocalServer::UserAccessOption); server_.setMaxPendingConnections(4);
    connect(&server_,&QLocalServer::newConnection,this,[this] { while (server_.hasPendingConnections()) { auto* socket=server_.nextPendingConnection(); if (clients_>=4) { socket->abort(); socket->deleteLater(); continue; } ++clients_; connect(socket,&QObject::destroyed,this,[this] { --clients_; }); socket->setReadBufferSize(20000); auto bytes=std::make_shared<QByteArray>(); auto delivered=std::make_shared<bool>(false); auto* timer=new QTimer(socket); timer->setSingleShot(true); connect(timer,&QTimer::timeout,socket,&QLocalSocket::abort); timer->start(2000); connect(socket,&QLocalSocket::disconnected,socket,&QObject::deleteLater);
        connect(socket,&QLocalSocket::readyRead,this,[this,socket,bytes,delivered,timer] { if (*delivered) { socket->abort(); return; } *bytes+=socket->readAll(); if (bytes->size()>19000) { socket->abort(); return; } if (!bytes->endsWith('\n')) return; *delivered=true; timer->stop(); const auto document=QJsonDocument::fromJson(bytes->trimmed()); const auto object=document.object(); const auto link=object.value("import_url").toString(); const bool activation=document.isObject()&&object.size()==1&&object.value("activate").isBool()&&object.value("activate").toBool(); const bool valid=activation||(document.isObject()&&object.size()==1&&object.value("import_url").isString()&&parseProtocolLink(link).ok); socket->write(valid?"1":"0"); socket->disconnectFromServer(); if (activation) emit activated(); else if (valid) emit received(link); });
    } });
}
Result ProtocolInbox::listen(const QString& root) { const auto serverName=name(root); QLocalServer::removeServer(serverName); return server_.listen(serverName)?Result{}:Result::fail("Could not create the import confirmation channel for this account"); }
void ProtocolInbox::forwardActivation(QObject* owner,const QString& root,std::function<void(Result)> done) { forward(owner,root,{},std::move(done)); }
void ProtocolInbox::forward(QObject* owner,const QString& root,const QString& link,std::function<void(Result)> done) {
    const auto valid=link.isEmpty()?Result{}:parseProtocolLink(link); if (!valid.ok) { done(valid); return; } auto* socket=new QLocalSocket(owner); auto completed=std::make_shared<bool>(false); auto* timer=new QTimer(socket); timer->setSingleShot(true);
    auto finish=[socket,completed,done=std::move(done)](Result result) mutable { if (*completed) return; *completed=true; socket->abort(); socket->deleteLater(); done(result); };
    connect(timer,&QTimer::timeout,socket,[finish]() mutable { finish(Result::fail(localized("ProtocolInbox","The running Banapig instance did not accept the link; add it manually in the main window"))); }); connect(socket,&QLocalSocket::errorOccurred,socket,[finish](QLocalSocket::LocalSocketError) mutable { finish(Result::fail("Could not connect to the running Banapig instance")); });
    connect(socket,&QLocalSocket::connected,socket,[socket,link] { socket->write(QJsonDocument(link.isEmpty()?QJsonObject{{"activate",true}}:QJsonObject{{"import_url",link}}).toJson(QJsonDocument::Compact)+'\n'); }); connect(socket,&QLocalSocket::readyRead,socket,[socket,finish]() mutable { finish(socket->readAll()=="1"?Result{}:Result::fail(localized("ProtocolInbox","The import link was not accepted"))); }); timer->start(1500); socket->connectToServer(name(root));
}
}
