#pragma once
// CONTRACT owner=platform layer=platform
// invariant: redirect fixtures are restricted to the test TEMP tree
// forbidden: create redirects outside temporary roots or forward this capability to product flows
// lifecycle: compiled only into the Windows install test target; test removes each link
// tests: version_gc_tests, application_data_cleanup_tests
// spec: docs/adr/0078-verified-version-garbage-collection.md
#include "Distribution.h"
namespace banapig::distribution::testing {
Outcome makeDirectoryRedirect(const fs::path& link,const fs::path& target);
Outcome withMaintenanceLock(const fs::path& root,const std::function<Outcome()>& work);
Outcome withReadLease(const fs::path& file,const std::function<Outcome()>& work);
Outcome makeFileHardLink(const fs::path& link,const fs::path& target);
}
