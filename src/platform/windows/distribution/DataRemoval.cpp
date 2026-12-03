// CONTRACT owner=platform layer=platform
// invariant: only the caller's digest-bound known files may be removed after its final recovery guard
// forbidden: recursive deletion, adding unknown files to the plan or ignoring partial deletion
// lifecycle: worker-scoped ancestor/file locks span the guard and deletion
// tests: application_data_cleanup_tests
// spec: docs/adr/0087-owned-application-data-removal.md
#include "VerifiedRemoval.h"
#include "Native.h"
namespace banapig::distribution {
DataRemovalResult removeApplicationData(const fs::path& root,const std::vector<Entry>& entries,const std::function<Outcome()>& guard) {
    if(!guard)return {fail("Data removal requires an ownership guard"),false};
    VerifiedRemoval batch;const auto prepared=batch.prepare(root,entries);if(!prepared)return {prepared,false};
    const auto allowed=guard();if(!allowed)return {allowed,false};
    const auto erased=batch.erase(false);return {erased,batch.changed()};
}
}
