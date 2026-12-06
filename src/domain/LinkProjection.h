#pragma once
// CONTRACT owner=domain layer=domain
// invariant: projectLinks 是"链路状态"的唯一映射；输入全是可观测事实，输出不含推导中的分支判断
// forbidden: 在此文件访问 AppController、Qt Widgets 或文件系统；在别处复制同类映射
// lifecycle: 纯函数，无状态
// tests: link_state_tests
// spec: docs/design/ui-improvement-program.md

#include "LinkState.h"
#include "Types.h"

namespace banapig {

// 代理与隧道两条链路的可观测事实。调用方只负责填值，不参与判断。
struct LinkInputs {
    // 代理链路
    CoreState core = CoreState::Stopped;
    ProxyState proxy = ProxyState::Unknown;
    bool ready = false;
    ListenerState listener = ListenerState::Unknown;
    QString listenerSampledAt;
    int listenerPort = 0;
    bool tunObserved = false;
    QString mode;
    QString activeProfileId;
    QString activeProfileName;
    // 代理链路自己的失败原因。只由 app 侧从代理来源填入；隧道错误不得写入这里。
    QString proxyError;

    // 隧道链路
    bool tunnelActive = false;
    bool tunnelConnecting = false;
    bool leaseHeld = false;
    bool hasTunnelProfiles = false;
    QString tunnelProfileId;
    QString tunnelProfileName;
    QString tunnelPhase;
    QString tunnelBlockedReason;
    QString tunnelError;
    bool tunnelServiceIssue = false;
};

QVector<LinkState> projectLinks(const LinkInputs& inputs);

} // namespace banapig
