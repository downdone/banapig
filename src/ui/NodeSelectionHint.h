// CONTRACT owner=ui layer=ui
// invariant: an offline choice is intent only, scoped to the active profile version
// forbidden: changing the observed selection or writing to the core directly
// lifecycle: consume once after readiness or discard on directory replacement
// tests: navigation_contract_tests, workspace_pages_ui
// spec: docs/design/banapig-task-navigation.md
#pragma once
#include <QLabel>

namespace banapig {
class AppController;
class NodeSelectionHint final : public QLabel {
public:
    explicit NodeSelectionHint(AppController* controller);
    void choose(const QString& group,const QString& member);
private:
    void reconcile();
    struct Choice { QString profile,version,group,member; } pending_;
    AppController* controller_;
};
}
