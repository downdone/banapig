#pragma once
#include "domain/LinkState.h"
#include "domain/Types.h"
#include <QString>

namespace banapig {

// 常驻状态句的唯一实现：侧栏状态条与托盘 tooltip 都从这里取文案（分层设计 P1/P2）。
// 纯函数，只读 state 与 settings，不缓存、不判断可见性。
struct StatusSentence {
    QString line1;   // 可判断的连接结果；未知不生成默认标签
    QString line2;   // 当前配置
    QString accent;  // 状态点颜色角色名："success" / "warning" / "error" / "secondary"
};

// 拼装所需事实。profileName 为空表示未选择订阅。
struct StatusFacts {
    CoreState core = CoreState::Stopped;
    bool ready = false;
    ProxyState proxy = ProxyState::Disabled;
    bool tunObserved = false;
    bool tunRequested = false;
    QString profileName;
};

QString listenerText(const LinkState* link);

StatusSentence statusSentence(const StatusFacts& facts);
QString takeoverText(const StatusFacts& facts);
// 顶栏等紧凑位置用的短状态词；与 accent/takeoverText 同源同判。
QString shortStatus(const StatusFacts& facts);
StatusFacts statusFacts(const AppState& state, const Settings& settings, const QString& profileName);
// 有实时投影时优先用它判定接管归属；投影由 AppController::linkStates() 现算，不会过期。
StatusFacts statusFacts(const AppState& state, const Settings& settings, const QString& profileName,
                        const QVector<LinkState>& links);

} // namespace banapig
