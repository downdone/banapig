#pragma once
// CONTRACT owner=app layer=app
// invariant: release observation precedes stopping the same owner-bound Core
// forbidden: bypassing proxy ownership, committing a restore after release or stop failure
// lifecycle: bounded release worker; owner and Core share lifetime; completion on owner thread
// tests: backup_tests, workflow_depth_tests
// spec: docs/api-contracts.md
#include "domain/Types.h"
#include <memory>
class QObject;
namespace banapig {
class ProxyCoordinator;class CoreManager;
struct RuntimeStopResult { Result result; bool stopAttempted=false; };
using RuntimeStopCompletion=std::function<void(RuntimeStopResult)>;
void stopOwnedRuntime(QObject* owner,std::shared_ptr<ProxyCoordinator> proxy,CoreManager* core,
                      std::function<void(const Result&)> observe,RuntimeStopCompletion done);
}
