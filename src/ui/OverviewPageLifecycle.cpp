#include "PageLifecycle.h"
#include "PageServices.h"
namespace banapig {
namespace {
class OverviewPage final:public PageLifecycle {
public:
    explicit OverviewPage(PageServices& services):services_(services){}
    // 只复用既有指标采样；不沿用运行页刷新/选组/启动命令。
    void onEnter(const Route&)override{services_.setHomeVisible(services_.hostVisible());}
    void onLeave()override{services_.setHomeVisible(false);}
private:PageServices& services_;
};
}
PageLifecycle* makeOverviewPage(PageServices& services){return new OverviewPage(services);}
}
