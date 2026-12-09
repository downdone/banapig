#pragma once
// CONTRACT owner=app layer=app
// invariant: 租约闸门只回答「是否拒绝用户动作」，不代替真实清理确认
// forbidden: 不得在此判断内核就绪、代理归属或节点健康；不得从此处触发清理
// lifecycle: 纯值对象，由控制器按当前观测构造；不持有连接或定时器
// tests: session_gate_tests
// spec: docs/development/feature-contracts.md
#include <QCoreApplication>
#include "domain/CleanupState.h"
#include <QString>

namespace banapig {

// 被租约影响的操作。枚举只收「用户可发起、可能被租约拒绝」的动作。
enum class SessionIntent {
    ProxyTakeover,          // 接管系统代理
    TunEnable,              // 开启 TUN
    TunServiceMaintenance,  // 安装、修复或移除 TUN 服务
    ProfileDelete,          // 删除配置
    ProfileActivation,      // 激活配置（仅当目标要求 TUN）
    TunnelConnect,          // 连接隧道
};

// 三类语义必须分开，不能压成一个 isBlocked()：
//   blocks()            → 拒绝用户动作，需要就近提示原因
//   skipsProxyRestore() → 静默跳过（连接中或清理未确认时不恢复代理意图）
//   cleanupPending()    → 派生观测，供界面显示「待清理」
struct SessionGate {
    bool leaseHeld = false;     // 系统路由租约仍可能被占用
    bool tunnelActive = false;  // 隧道正在运行
    bool connecting = false;    // 正在建立隧道

    // 租约存在但隧道已停：清理结果尚未确认。
    // 隧道仍在运行或正在建立时是 Active（不能开始第二个会话），不是 None。
    // Confirmed/Failed 由服务端清理回执决定，这三个布尔观测推不出来。
    CleanupState cleanupState() const {
        if (!leaseHeld) return CleanupState::None;
        if (tunnelActive || connecting) return CleanupState::Active;
        return CleanupState::Pending;
    }

    bool cleanupPending() const { return cleanupState() == CleanupState::Pending; }

    // Healthy split routing and WinINet ownership are independent; uncertain cleanup is not.
    bool skipsProxyRestore() const { return blocks(SessionIntent::ProxyTakeover); }

    bool blocks(SessionIntent intent, bool tunRequested = false) const;

    // 只在 blocks() 为真时非空；与判定同源，避免出现「没有拦截却有提示」。
    QString reason(SessionIntent intent, bool tunRequested = false) const;
};

inline bool SessionGate::blocks(SessionIntent intent, bool tunRequested) const {
    if (!leaseHeld) return false;
    if (intent == SessionIntent::ProxyTakeover) return !tunnelActive || connecting;
    if (intent == SessionIntent::ProfileActivation) return tunRequested;
    return true;
}

inline QString SessionGate::reason(SessionIntent intent, bool tunRequested) const {
    if (!blocks(intent, tunRequested)) return {};
    switch (intent) {
    case SessionIntent::ProxyTakeover:
        return QCoreApplication::translate("SessionGate","Wait for tunnel connection or cleanup to finish before enabling the system proxy");
    case SessionIntent::TunEnable:
        return QCoreApplication::translate("SessionGate","WireGuard owns system routes; disconnect it safely first");
    case SessionIntent::TunServiceMaintenance:
        return QCoreApplication::translate("SessionGate","Disconnect WireGuard and confirm route cleanup first");
    case SessionIntent::ProfileDelete:
        return QCoreApplication::translate("SessionGate","Disconnect WireGuard and confirm route cleanup before deleting the profile");
    case SessionIntent::ProfileActivation:
        return QCoreApplication::translate("SessionGate","WireGuard owns system routes; disconnect it safely first");
    case SessionIntent::TunnelConnect:
        return QCoreApplication::translate("SessionGate","Disconnect the current tunnel and confirm cleanup first");
    }
    return {};
}

} // namespace banapig
