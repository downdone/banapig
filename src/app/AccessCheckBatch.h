#pragma once
// CONTRACT owner=app layer=app
// invariant: at most three explicit target checks run, all results share one runtime identity
// forbidden: implicit starts, OS writes, or clearing completed peers when cancelling a batch
// lifecycle: target/context replacement revokes sessions and late completions; completed results remain bounded
// tests: access_check_tests
// spec: docs/adr/0093-overview-quick-controls.md
#include "AccessCheckSession.h"
#include <QSet>
#include <QStringList>
#include <map>
namespace banapig {
class AccessCheckBatch final:public QObject {
    Q_OBJECT
public:
    using SessionFactory=std::function<std::unique_ptr<AccessCheckSession>()>;
    explicit AccessCheckBatch(SessionFactory factory,QObject* parent=nullptr);
    void configure(const QList<WebsiteTarget>& targets);
    void setContext(AccessCheckContext context);
    void start(const QString& id);
    void startAll();
    void cancel();
    bool running()const{return !active_.isEmpty()||!queue_.isEmpty();}
    const QList<WebsiteTarget>& targets()const{return targets_;}
    AccessCheckResult result(const QString& id)const;
    const AccessCheckSession* session(const QString& id)const;
signals:
    void changed();
private:
    void dispatch();
    SessionFactory factory_;AccessCheckContext context_;QList<WebsiteTarget> targets_;
    std::map<QString,std::unique_ptr<AccessCheckSession>> sessions_;
    QSet<QString> active_,cancelled_;QStringList queue_;bool stopping_=false,dispatching_=false;
};
}
