#include "PageLifecycle.h"
#include "PageServices.h"

namespace mlash {
namespace {

// 首页：进入时刷新首页并挂上轮询，离开时停止并关闭订阅。
class HomePage final : public PageLifecycle {
public:
    explicit HomePage(PageServices& services) : services_(services) {}
    void onEnter(const Route& route) override {
        services_.updateHome();
        services_.updateActions();
        services_.setHomeVisible(services_.hostVisible());
        services_.refreshCore();
        if (services_.hostVisible()) services_.startHomeTimer(8000);
        services_.applyHomeAnchor(route.anchor);
    }
    void onLeave() override {
        services_.stopHomeTimer();
        services_.setHomeVisible(false);
    }

private:
    PageServices& services_;
};

// 规则页：草稿未编辑时才重新载入；"规则"页签可见时才订阅规则刷新。
class RulesPage final : public PageLifecycle {
public:
    explicit RulesPage(PageServices& services) : services_(services) {}
    void onEnter(const Route&) override {
        services_.setRulesVisible(services_.hostVisible() && services_.rulesTabIndex() == 1);
        if (!services_.rulesDraftDirty() && services_.hostVisible()) services_.loadRuleDraft();
        if (services_.rulesTabIndex() == 1) services_.refreshRules();
    }
    void onLeave() override { services_.setRulesVisible(false); }

private:
    PageServices& services_;
};

// 数据页：进入时把路由页签与控件页签对齐，并刷新可见面板。
class DataPage final : public PageLifecycle {
public:
    explicit DataPage(PageServices& services) : services_(services) {}
    void onEnter(const Route&) override {
        const int tab = services_.dataTabIndex();
        if (tab >= 0) services_.showDataTab(tab);
        services_.updateDataPanels();
        services_.updateConnections();
        services_.updateLogs();
        services_.updateHome();
        services_.setWebsiteTestsActive(tab == 2, services_.selectedGroup());
    }
    void onLeave() override {
        services_.setHomeVisible(false);
        services_.setConnectionsVisible(false);
        services_.setDiagnosticsVisible(false);
        services_.setWebsiteTestsActive(false, services_.selectedGroup());
    }

private:
    PageServices& services_;
};

// 其余视图没有进入/离开副作用，显式保留空实现而不是让它们落到 default 分支。
class QuietPage final : public PageLifecycle {
public:
    void onEnter(const Route&) override {}
    void onLeave() override {}
};

} // namespace

PageLifecycle* makeHomePage(PageServices& services) { return new HomePage(services); }
PageLifecycle* makeRulesPage(PageServices& services) { return new RulesPage(services); }
PageLifecycle* makeDataPage(PageServices& services) { return new DataPage(services); }
PageLifecycle* makeQuietPage() { return new QuietPage; }

} // namespace mlash