#pragma once
#include <QList>
#include <QStringList>

namespace banapig::SettingsCatalog {
// CONTRACT owner=ui layer=ui
// invariant: ordinary settings sections and fields have one catalog used by UI mapping checks
// forbidden: a second copied field list in tests or hidden search-only placeholder controls
// lifecycle: locale-projected metadata; no page or transaction state
// tests: flat_workspace_tests, settings_inline_ui
// spec: docs/design/settings-information-architecture.md
struct SectionSpec {
    QString key;      // 根分区键
    QString title;    // 根分区标题
    QStringList fields; // Ordinary preference rows only; task actions have stable directory IDs.
};

QList<SectionSpec> sections();
} // namespace banapig::SettingsCatalog
