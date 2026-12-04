// CONTRACT owner=app layer=app
// invariant: release observation precedes stopping the same owner-bound Core
// forbidden: bypassing proxy ownership, committing a restore after release or stop failure
// lifecycle: bounded release worker; owner and Core share lifetime; completion on owner thread
// tests: backup_tests, workflow_depth_tests
// spec: docs/api-contracts.md
#include "RuntimeStop.h"
#include "platform/ProxyCoordinator.h"
#include "core/CoreManager.h"
#include "common/Async.h"
namespace banapig {
void stopOwnedRuntime(QObject* owner,std::shared_ptr<ProxyCoordinator> proxy,CoreManager* core,
                      std::function<void(const Result&)> observe,RuntimeStopCompletion done){
    runTask(owner,[proxy]{return proxy->release();},[core,observe=std::move(observe),done=std::move(done)](Result released)mutable{
        observe(released);
        if(!released.ok&&!released.data.value("conflict").toBool()){done({released,false});return;}
        core->stop([released,done=std::move(done)](Result stopped)mutable{done({!stopped.ok?stopped:released,true});});
    });
}
}
