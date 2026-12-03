#pragma once
// CONTRACT owner=app layer=app
// invariant: explicit deletion uses a fixed validated data root, durable intent and an exclusive instance lock
// forbidden: deleting recovery records, backups, unknown files or paths outside the known data layout
// lifecycle: installer worker; partial deletion retains intent for explicit retry
// tests: application_data_cleanup_tests
// spec: docs/adr/0087-owned-application-data-removal.md
#include "domain/Types.h"
#include <functional>
#include <memory>
namespace banapig {
class PlatformServices;
Result clearApplicationData(const QString& dataRoot,const QString& intentPath,
    const std::shared_ptr<PlatformServices>& platform,bool checkOnly,const std::function<Result()>& installationGuard);
}
