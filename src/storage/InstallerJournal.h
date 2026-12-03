#pragma once
// CONTRACT owner=storage layer=storage
// invariant: typed installer intents have strict bounded formats and exact expected path identity
// forbidden: storing secrets, accepting unknown versions or replacing an unreadable recovery record
// lifecycle: exclusive installer worker; caller restores or completes before removing the record
// tests: installer_integration_tests, application_data_cleanup_tests
// spec: docs/design/managed-installation-update.md
#include "domain/Types.h"
#include <array>
namespace banapig {
struct IntegrationIntent {
    QString entry;
    std::array<bool,2> before{},desired{};
};
Result resolveInstallerJournal(const QString& requested,QString& resolved);
Result readIntegrationIntent(const QString& path,const QString& expectedEntry,IntegrationIntent& intent);
Result writeIntegrationIntent(const QString& path,const IntegrationIntent& intent);
Result readCleanupIntent(const QString& path,const QString& expectedRoot);
Result writeCleanupIntent(const QString& path,const QString& root);
}
