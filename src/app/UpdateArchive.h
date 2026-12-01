#pragma once
// CONTRACT owner=app layer=app
// invariant: bounded ZIP extraction into fresh disposable worker directory
// forbidden: traversal, encrypted/ZIP64 archives, duplicate paths, unchecked expansion
// lifecycle: authenticated archive -> extract -> platform immutable publication
// tests: update_archive_tests
// spec: docs/design/managed-installation-update.md
#include "domain/Types.h"
#include <QByteArray>
#include <functional>
namespace banapig {
class UpdateArchive final {
public: static Result extract(const QByteArray&,const QString& directory,const std::function<bool()>& cancelled={});
};
}
