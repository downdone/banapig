#pragma once
// CONTRACT owner=platform layer=platform
// invariant: all ancestors and digest-bound files remain locked until removal finishes
// forbidden: recursive deletion, following reparse points or deleting an unverified file
// lifecycle: one worker-scoped batch; caller checks its final guard after prepare and before erase
// tests: managed_install_tests, version_gc_tests, application_data_cleanup_tests
// spec: docs/adr/0087-owned-application-data-removal.md
#include "platform/Distribution.h"
#include <memory>
namespace banapig::distribution {
class VerifiedRemoval final {
public:
    VerifiedRemoval();
    ~VerifiedRemoval();
    Outcome prepare(const fs::path&,const std::vector<Entry>&,const std::function<bool()>& cancelled={});
    Outcome erase(bool requireEmptyDirectories,const std::function<bool()>& cancelled={});
    bool changed()const;
private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
}
