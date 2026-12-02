#pragma once
#include <functional>
class QWidget;
namespace banapig {
// Collapse changes visibility only. False leaves focus dismissal to this policy.
void retainDraftOnDismiss(QWidget* root,const std::function<bool()>& collapse);
}
