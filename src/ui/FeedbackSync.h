#pragma once
#include "Route.h"
#include "domain/Types.h"
#include <QObject>
#include <QStringList>

namespace banapig {

// 反馈路由（界面分层设计 P4.1 / ADR 0046）。
//
// 一次操作的结果要么属于某个页面/对象（页面级），要么属于整次会话（跨页级）。
// 之前所有结果都写进全局状态栏，页面内没有归属，`state.lastError` 还会把刚发生的
// 操作结果顶掉。这里把「归哪里」抽成可单测的纯逻辑，MainWindow 只负责渲染。
struct FeedbackTarget {
    enum Kind { StatusNotice, PageHint };
    Kind kind = StatusNotice;
    // 页面级结果落到的视图 ID 或旧页面序号；kSurfaceOwnedPage 表示由发起操作的页面自行承接。
    int page = -1;
};

// 页面级结果由发起操作的页面承接、交给宿主页缓存：用于导入这类「两个配置页各有一套入口」的结果。
inline constexpr int kSurfaceOwnedPage = -1;

// 页面级：结果就是该页面的答案，写全局状态栏只会让它在别的页面看起来像是全局故障。
FeedbackTarget feedbackTarget(OperationId id);

// 带上下文的归属：ProfileImport 的回执属于导入发生的配置页（代理配置页 / 隧道配置页）。
// 返回值 page 是视图 ID（ViewIds），因为两个配置页在旧整数入口空间里都映射到 1，只有视图 ID
// 能区分；其它操作沿用无上下文路由，返回值语义不变。
FeedbackTarget feedbackTarget(OperationId id, WorkspaceArea area);

// 跨页操作结果的状态栏文案。失败保留前缀，便于与「当前告警」段区分。
QString statusNoticeText(bool ok, const QString& message);

// 页面级回执的语义色：成功/失败各一档，其余为中性空串。取值与 QSS 的
// QLabel[cardState][tone] 规则同源，页面侧只设置属性，不再各自拼颜色判断。
QString feedbackTone(bool ok);

enum class RecoveryTarget { Runtime, Proxy, Profiles, Network, Component, Updates, Data };
struct AlarmPresentation {
    QString title, explanation, technical;
    RecoveryTarget target=RecoveryTarget::Runtime;
    bool warning=false;
    bool visible() const { return !title.isEmpty(); }
};
AlarmPresentation alarmPresentation(const AppState& state,const QString& readOnlyReason,
    const QString& operationError,OperationId operation,const QString& errorCode = {});
AlarmPresentation updateWarningPresentation(const AppState& state);

} // namespace banapig
