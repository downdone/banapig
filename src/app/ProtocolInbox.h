#pragma once
// CONTRACT owner=app layer=app
// invariant: current-user bounded exact import or activation messages
// forbidden: mixed commands, arbitrary process arguments, secret logging
// lifecycle: one server per locked data root; clients bounded and timed out
// tests: protocol_tests
// spec: docs/design/managed-installation-update.md
#include "ProtocolLink.h"
#include <QLocalServer>
#include <functional>
namespace banapig {
class ProtocolInbox final:public QObject {
    Q_OBJECT
public:
    explicit ProtocolInbox(QObject* parent=nullptr);
    Result listen(const QString& dataRoot);
    static void forward(QObject* owner,const QString& dataRoot,const QString& link,std::function<void(Result)> done);
static void forwardActivation(QObject* owner,const QString& root,std::function<void(Result)> done);
signals:
    void activated();
    void received(const QString& link);
private:
    static QString name(const QString& root);
    QLocalServer server_;
    int clients_=0;
};
}
