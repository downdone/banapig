#include "PageLifecycle.h"
#include "PageServices.h"

namespace banapig {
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

// 连接页：进入时打开采样，离开时停采样并清空快照（PageServices 承担破坏性副作用）。
class ConnectionsPage final : public PageLifecycle {
public:
    explicit ConnectionsPage(PageServices& services) : services_(services) {}
    void onEnter(const Route&) override { services_.connectionsPageEntered(); }
    void onLeave() override { services_.connectionsPageLeft(); }

private:
    PageServices& services_;
};

// 网站测试页：进入时允许测试并给出建议组，离开即取消（保留"离开即取消"生命周期）。
class TestsPage final : public PageLifecycle {
public:
    explicit TestsPage(PageServices& services) : services_(services) {}
    void onEnter(const Route&) override { services_.testsPageEntered(services_.selectedGroup()); }
    void onLeave() override { services_.testsPageLeft(); }

private:
    PageServices& services_;
};

// 日志页：代理与隧道各一个生命周期对象，带区域参数；进入开流、离开停流。
class LogsPage final : public PageLifecycle {
public:
    LogsPage(PageServices& services, WorkspaceArea area) : services_(services), area_(area) {}
    void onEnter(const Route&) override { services_.logsPageEntered(area_); }
    void onLeave() override { services_.logsPageLeft(area_); }

private:
    PageServices& services_;
    WorkspaceArea area_;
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
PageLifecycle* makeConnectionsPage(PageServices& services) { return new ConnectionsPage(services); }
PageLifecycle* makeTestsPage(PageServices& services) { return new TestsPage(services); }
PageLifecycle* makeLogsPage(PageServices& services, WorkspaceArea area) { return new LogsPage(services, area); }
PageLifecycle* makeQuietPage() { return new QuietPage; }

} // namespace banapig