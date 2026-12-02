#include "FeedbackSync.h"
#include "ViewIds.h"

namespace banapig {

// 归属表就是 ADR 0046 的「反馈路由」一行一条。没列出的（Unspecified 与跨页任务）
// 走状态栏「最近操作」段。
FeedbackTarget feedbackTarget(OperationId id) {
    switch (id) {
    case OperationId::ProxyBypassSettings:
    case OperationId::HotkeysSettings:
    case OperationId::LocalBackupConfig:
    case OperationId::RemoteBackupConfig:
    case OperationId::TunSettings:
        return {FeedbackTarget::PageHint,kSurfaceOwnedPage};
    case OperationId::ProfileImport:
        // 导入回执属于发起导入的配置页（代理配置页 / 隧道配置页），由页面自身承接；
        // 不再固定 page=1，否则隧道配置的保存结果会显示在代理配置页。带上下文时用下面的
        // area 重载取得具体归属视图。
        return {FeedbackTarget::PageHint, kSurfaceOwnedPage};
    case OperationId::ProfileUpdate:
    case OperationId::ProfileActivate:
    case OperationId::ProfileBatch:
        return {FeedbackTarget::PageHint, 1};
    case OperationId::ModeSwitch:
    case OperationId::MemberSelect:
    case OperationId::ProxyToggle:
    case OperationId::TunToggle:
        // 首页控制区的三个开关/选择：结果回填到控制区提示行，不进状态栏。
        return {FeedbackTarget::PageHint, 0};
    case OperationId::ConnectionClose:
    case OperationId::ConnectionCloseAll:
    case OperationId::ConnectionViewSave:
        return {FeedbackTarget::PageHint, 4};
    case OperationId::SettingsApply:
        return {FeedbackTarget::PageHint, 6};
    case OperationId::RulesSave:
        return {FeedbackTarget::PageHint, 3};
    case OperationId::CoreStart:
    case OperationId::CoreStop:
    case OperationId::CoreUpdate:
    case OperationId::Backup:
    case OperationId::Restore:
    // 对话框/页面的具名结果由提交方自己的 hint 展示（P1 收口）；这里沿用旧的
    // Unspecified 落点，只在窗口外失败时由托盘气泡提示，不额外写页面提示。
    case OperationId::TunServiceManage:
    case OperationId::TunServiceRepair:
    case OperationId::TunCleanupRetry:
    case OperationId::ProtocolSettings:
    case OperationId::GeoUpdate:
    case OperationId::GeoImport:
    case OperationId::DnsSave:
    case OperationId::ProviderPolicySave:
    case OperationId::WebsiteTargetsSave:
    case OperationId::BackupExport:
    case OperationId::WireGuardDisconnect:
    case OperationId::SystemProxy:
    case OperationId::Unspecified:
        break;
    }
    return {FeedbackTarget::StatusNotice, -1};
}

FeedbackTarget feedbackTarget(OperationId id, WorkspaceArea area) {
    if (id == OperationId::ProfileImport)
        return {FeedbackTarget::PageHint,
            area == WorkspaceArea::Tunnel ? int(ViewIds::TunnelProfiles) : int(ViewIds::ProxyProfiles)};
    return feedbackTarget(id);
}

QString statusNoticeText(bool ok, const QString& message) {
    return ok ? message : QStringLiteral("操作未完成 · ") + message;
}

QString feedbackTone(bool ok) {
    return ok ? QStringLiteral("success") : QStringLiteral("error");
}

} // namespace banapig
