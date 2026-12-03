#pragma once
// CONTRACT owner=app layer=app
// invariant: recovery intent precedes integration writes; unresolved rollback retains the journal
// forbidden: overwriting foreign registrations, touching proxy or starting application runtime
// lifecycle: exclusive installer worker; recover a previous transaction before starting another
// tests: installer_integration_tests
// spec: docs/design/managed-installation-update.md
#include "domain/Types.h"
#include <memory>
#include <optional>
namespace banapig {
class PlatformServices;
Result reconcileInstallerIntegration(const QString& journal,const QString& executable,
    std::optional<bool> autoStart,std::optional<bool> protocol,const std::shared_ptr<PlatformServices>& platform);
}
