#pragma once
// CONTRACT owner=ui layer=ui
// invariant: 只把"链路是否持有系统资源"这一判断集中一处，避免各处各写一遍
// forbidden: 在此做 UI 更新；头文件不得包含实现头（由 .cpp 承担）
// lifecycle: 无状态；不持有控制器引用
// tests: ui_components
// spec: docs/design/ui-improvement-program.md

namespace banapig {

class AppController;

// 隧道正在运行、待清理或正在连接，都意味着它占着系统资源。
bool tunnelHoldsResources(const AppController& controller);

} // namespace banapig
