#pragma once
// CONTRACT owner=app layer=app
// invariant: authenticated complete version installed before publishing pending
// forbidden: replace running files or launch version executable directly on restart
// lifecycle: Controller worker owns install; native updater waits graceful exit
// tests: managed_install_tests, update_archive_tests
// spec: docs/design/managed-installation-update.md
#include "domain/Types.h"
#include <atomic>
#include <memory>
namespace banapig {
class ManagedAppUpdate final {
public:
 static QString root();
 static QString entryExecutable();
 static Result install(const QByteArray&,const QJsonObject&,const std::shared_ptr<std::atomic_bool>& cancelled);
 static Result confirmStart();
 static Result collectVersions(const std::shared_ptr<std::atomic_bool>& cancelled);
 static Result scheduleRestart(const QString& dataRoot);
};
}
