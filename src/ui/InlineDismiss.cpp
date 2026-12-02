// CONTRACT owner=ui layer=ui
// invariant: an in-flight write vetoes dismissal; ordinary dismissal never discards a draft
// forbidden: editor completion, settings writes or deleting content in the collapse callback
// lifecycle: synchronous UI-thread call with parent-owned root and non-retained callback
// tests: flat_workspace_tests, tun_tests
// spec: docs/design/settings-information-architecture.md
#include "InlineDismiss.h"
#include "DialogDraftGuard.h"
#include <QApplication>
#include <QWidget>
namespace banapig {
void retainDraftOnDismiss(QWidget* root,const std::function<bool()>& collapse) {
    if(!root||DialogDraftGuard::hasPending(root))return;
    if(collapse&&collapse())return;
    if(auto* focused=QApplication::focusWidget();focused&&root->isAncestorOf(focused))focused->clearFocus();
}
}
