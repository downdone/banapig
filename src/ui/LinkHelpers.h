#pragma once
#include <QString>
// CONTRACT owner=ui layer=ui
// invariant: 集中链路资源及共享快捷控件投影，避免运行页与总览语义漂移
// forbidden: 在此做 UI 更新；头文件不得包含实现头（由 .cpp 承担）
// lifecycle: 无状态；不持有控制器引用
// tests: ui_components
// spec: docs/adr/0093-overview-quick-controls.md

namespace banapig {

class AppController;
class LocalizedText;
struct AppState;
struct TunnelDetail;
struct WireGuardProfile;
struct QuickControlView {bool checked=false,enabled=false,visible=true;QString hint;};
// 总览、运行页和托盘共享观测/可用性；此投影不提交意图、不替代Controller最终校验。
QuickControlView proxyControlView(const AppController& controller);
QuickControlView systemProxyControlView(const AppController& controller);
QuickControlView proxyControlView(const AppState& state,bool hasProfile,bool tunnelBlocksProxy);
// 接管提示的唯一源：代理控件tooltip与首页菜单共用，禁止反读已显示文字。
LocalizedText proxyTakeoverHint(bool tunnelBlocks);
QuickControlView tunnelControlView(const AppState& state,const TunnelDetail& detail,bool hasProfile,bool review);
bool tunnelNeedsReview(const WireGuardProfile& profile);

// 隧道正在运行、待清理或正在连接，都意味着它占着系统资源。
bool tunnelHoldsResources(const AppController& controller);
bool tunnelBlocksProxyTakeover(const AppController& controller);

} // namespace banapig
