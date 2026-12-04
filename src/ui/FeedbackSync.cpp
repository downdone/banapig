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
    case OperationId::ProtocolSettings:
        return {FeedbackTarget::PageHint,kSurfaceOwnedPage};
    case OperationId::ProfileImport:
    case OperationId::ProfileUpdate:
    case OperationId::ProfileActivate:
    case OperationId::ProfileBatch:
        return {FeedbackTarget::StatusNotice, -1};
    case OperationId::ModeSwitch:
    case OperationId::MemberSelect:
    case OperationId::ProxyToggle:
    case OperationId::TunToggle:
        // Runtime operations have one recovery entry, never a free-floating page error row.
        return {FeedbackTarget::StatusNotice, -1};
    case OperationId::ConnectionClose:
    case OperationId::ConnectionCloseAll:
    case OperationId::ConnectionViewSave:
        return {FeedbackTarget::PageHint, 4};
    case OperationId::SettingsApply:
        return {FeedbackTarget::StatusNotice, -1};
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
    if (id == OperationId::ProfileImport && area == WorkspaceArea::Tunnel)
        return {FeedbackTarget::PageHint,int(ViewIds::TunnelProfiles)};
    return feedbackTarget(id);
}

QString statusNoticeText(bool ok, const QString& message) {
    return ok ? message : QStringLiteral("操作未完成 · ") + message;
}

QString feedbackTone(bool ok) {
    return ok ? QStringLiteral("success") : QStringLiteral("error");
}

AlarmPresentation alarmPresentation(const AppState& state,const QString& readOnlyReason,
    const QString& operationError,OperationId operation,const QString& errorCode) {
    if(state.readOnly)return {"只读保护","应用数据暂时不能安全写入。请查看详情或打开数据目录处理。",readOnlyReason,RecoveryTarget::Data,true};
    const bool operationOwnsError=!operationError.isEmpty()&&state.lastError==operationError;
    if(!state.lastError.isEmpty()&&!operationOwnsError)
        return {"运行需要处理","当前运行遇到问题。可以查看原因、日志，或重新检查运行状态。",state.lastError};
    if(!operationError.isEmpty()) {
        if(operation==OperationId::SettingsApply)
            return {"设置未保存","请回到设置修正输入后重试。已保存的设置仍然有效。",operationError,RecoveryTarget::Network};
        if(errorCode=="PROXY_CONSENT_REQUIRED")return {"需要接管确认","已有系统代理设置保持不变。可以明确选择接管，或继续使用原设置。",operationError,RecoveryTarget::Proxy,true};
        if(operation==OperationId::CoreStart||operation==OperationId::CoreUpdate)
            return {"代理准备失败","运行组件或配置未能准备就绪。请查看具体原因，并检查运行组件。",operationError,RecoveryTarget::Component};
        if(operation==OperationId::ProxyToggle||operation==OperationId::SystemProxy)
            return {"代理操作未完成",state.proxy==ProxyState::External?"系统代理仍由其他设置管理。可以选择接管，或保持现状。":"可以重试代理开关；具体原因见详情。",operationError,RecoveryTarget::Proxy};
        if(operation==OperationId::ProfileImport||operation==OperationId::ProfileUpdate||operation==OperationId::ProfileActivate||operation==OperationId::ProfileBatch)
            return {"配置操作未完成","输入和已有配置保持可用。请回到配置页修正或重试。",operationError,RecoveryTarget::Profiles};
        if(operation==OperationId::TunToggle||operation==OperationId::TunSettings)
            return {"网络设置未完成","请检查网络权限和TUN设置后重试。",operationError,RecoveryTarget::Network};
        return {"操作未完成","可以查看原因和日志，并在原操作位置重试。",operationError};
    }
    return state.appUpdateConfirmationFailed?updateWarningPresentation(state):AlarmPresentation{};
}
AlarmPresentation updateWarningPresentation(const AppState& state) {
    if(state.appUpdateWarning.isEmpty())return {};
    if(state.appUpdateConfirmationFailed)return {"更新确认失败","新版本尚未完成启动确认。请退出后重新打开；仍失败时使用最新安装包修复。",state.appUpdateWarning,RecoveryTarget::Updates,false};
    return {"旧版本已保留","暂时无法完整确认哪些版本仍在使用。为避免误删，已跳过清理；这项维护不修改代理或隧道连接。",state.appUpdateWarning,RecoveryTarget::Updates,true};
}

} // namespace banapig
