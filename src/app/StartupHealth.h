#pragma once
// CONTRACT owner=app layer=app
// invariant: initialized event loop precedes bounded-worker confirmation; result is never discarded
// forbidden: perform confirmation on GUI thread; infer health from network readiness or exit code
// lifecycle: Controller child; delayed work and completion are receiver-lifetime guarded
// tests: app_update_tests, managed_install_tests
// spec: docs/adr/0077-explicit-update-startup-health.md
#include "domain/Completion.h"
#include <QObject>
namespace banapig {
class StartupHealth final : public QObject {
public:
    using Confirm = std::function<Result()>;
    explicit StartupHealth(QObject* parent=nullptr, Confirm confirm={});
    void schedule(Completion done,int delayMs=2000);
private:
    Confirm confirm_;
    bool pending_=false;
};
}
