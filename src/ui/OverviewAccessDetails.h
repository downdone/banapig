#pragma once
#include "TaskDialog.h"
#include "app/AccessCheckSession.h"
#include <functional>
namespace banapig {
class OverviewAccessDetails final:public TaskDialog {
public:
    OverviewAccessDetails(const AccessCheckResult& result,std::function<void()> recover,std::function<void()> retry,QWidget* parent=nullptr);
};
}
