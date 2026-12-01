#pragma once
// 总览卡的状态/主行动/错误摘要派生。
// 页面只负责布局与写值；「这一行该说什么、该给哪个动作」集中在这里，
// 三态（无配置 / 有配置未运行 / 运行中）与两类错误因此可以被单独断言。
// CONTRACT owner=ui layer=ui
// invariant: 只读 domain 投影与 AppState，不写 controller、不发起任何命令
// forbidden: 在此包含 Widgets；在页面里重复 if/else 推导状态或重试动作
// lifecycle: 纯函数，无状态
// tests: ui_components
// spec: docs/design/navigation-and-overview-fix-plan.md

#include "domain/LinkState.h"
#include "domain/TunnelMetrics.h"
#include "domain/Types.h"
#include <QString>

namespace banapig {

struct OverviewStatus {
    QString text;
    // StatusShape 的状态键：success / error / warning；空表示空闲（Secondary 小点）。
    QString state;
    // 运行中等强调态使用 DemiBold；其余保持 Normal。
    bool emphasized = false;
};

struct OverviewAction {
    QString text;
    // true = 打开导入对话框；false = 进入该工作区的运行页。
    bool opensImport = false;
};

struct OverviewAlert {
    QString reason;      // 空 = 无错误；错误行显示固定占位，避免抖动
    // 空 = 无动作。非空时是**导航**入口文案：总览只解释原因并带去运行页，
    // 绝不在这里直发启停/清理命令（ADR 0063「总览零控制命令」）。
    QString actionText;
};

OverviewStatus overviewProxyStatus(const AppState& state);
OverviewStatus overviewTunnelStatus(const TunnelDetail& detail);
OverviewAction overviewProxyAction(bool hasProfiles, const AppState& state);
OverviewAction overviewTunnelAction(bool hasTunnelProfiles, const TunnelDetail& detail);
// proxy 允许为空（投影缺失时按无错误处理）。函数不接收 AppState：
// 代理卡只能看到代理链路自己的事实，全局 lastError 不是它的输入（否则隧道错误会串卡）。
OverviewAlert overviewProxyAlert(const LinkState* proxy);
OverviewAlert overviewTunnelAlert(const LinkState* tunnel, const TunnelDetail& detail);

} // namespace banapig