// CONTRACT owner=app layer=app
// invariant: startup acknowledgement is an explicit fallible operation
// forbidden: confirming health from mere process creation or dropping a failed result
// lifecycle: one pending bounded worker returns through the owning QObject
// tests: managed_install_tests, version_gc_tests
// spec: docs/architecture.md
#include "StartupHealth.h"
#include "ManagedAppUpdate.h"
#include "common/Async.h"
#include <QTimer>
#include <utility>
namespace banapig {
StartupHealth::StartupHealth(QObject* parent,Confirm confirm) : QObject(parent),
    confirm_(confirm?std::move(confirm):Confirm{ManagedAppUpdate::confirmStart}) {}
void StartupHealth::schedule(Completion done,int delayMs) {
    if (pending_) { done(Result::fail("Startup confirmation is already running")); return; }
    pending_=true;
    QTimer::singleShot(qMax(0,delayMs),this,[this,done=std::move(done)]() mutable {
        runTask(this,confirm_,[this,done=std::move(done)](Result result) mutable {
            pending_=false;
            done(std::move(result));
        });
    });
}
}
