#pragma once
// CONTRACT owner=ui layer=ui
// invariant: 页面对象只通过本接口驱动宿主；接口方法都是"把某页的副作用做掉"，不含判断
// forbidden: 页面对象直接持有 MainWindow 引用或访问其成员；在此接口加入页面自身的状态
// lifecycle: 由 MainWindow 实现并随窗口存活；页面对象不拥有它
// tests: page_lifecycle_tests
// spec: docs/design/ui-improvement-program.md

#include "Route.h"
#include <QString>

namespace mlash {

// 页面生命周期可用的宿主能力。页面对象据此实现"进入/离开时要发生什么"。
class PageServices {
public:
    virtual ~PageServices() = default;

    // 宿主是否处于可见状态（隐藏时不启动轮询）。
    virtual bool hostVisible() const = 0;

    // 可见性/刷新：controller 侧的订阅开关。
    virtual void setHomeVisible(bool visible) = 0;
    virtual void setRulesVisible(bool visible) = 0;
    virtual void setConnectionsVisible(bool visible) = 0;
    virtual void setDiagnosticsVisible(bool visible) = 0;
    virtual void setWebsiteTestsActive(bool active, const QString& group) = 0;
    virtual void refreshCore() = 0;
    virtual void refreshRules() = 0;

    // 首页
    virtual void updateHome() = 0;
    virtual void updateActions() = 0;
    virtual void applyHomeAnchor(HomeAnchor anchor) = 0;
    virtual void startHomeTimer(int intervalMs) = 0;
    virtual void stopHomeTimer() = 0;

    // 规则页
    virtual void loadRuleDraft() = 0;
    virtual bool rulesDraftDirty() const = 0;
    virtual int rulesTabIndex() const = 0;

    // 数据页
    virtual int dataTabIndex() const = 0;
    virtual void showDataTab(int tab) = 0;
    virtual void updateDataPanels() = 0;
    virtual void updateConnections() = 0;
    virtual void updateLogs() = 0;
    virtual QString selectedGroup() const = 0;
};

} // namespace mlash