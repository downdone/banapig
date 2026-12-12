#include "FeedbackSync.h"
#include "ViewIds.h"

namespace banapig {

// 归属表就是 ADR 0046 的「反馈路由」一行一条。没列出的（Unspecified 与跨页任务）
// 走状态栏「最近操作」段。
FeedbackTarget feedbackTarget(OperationId id) {
    switch (id) {
    case OperationId::ProxyBypassSettings:
    case OperationId::HotkeysSettings:
    case OperationId::AppUpdatePreparation:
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
    return statusNoticeText(ok,LocalizedText::literal(message)).render();
}
LocalizedText statusNoticeText(bool ok, LocalizedText message) {
    return ok ? message : localized("Feedback","Operation incomplete · %1").arg(std::move(message));
}

QString feedbackTone(bool ok) {
    return ok ? QStringLiteral("success") : QStringLiteral("error");
}

AlarmPresentation alarmPresentation(const AppState& state,const QString& readOnlyReason,
    const QString& operationError,OperationId operation,const QString& errorCode) {
    if(state.readOnly)return {localized("Feedback","Read-only protection"),localized("Feedback","App data cannot be written safely right now. View details or open the data folder to resolve it."),readOnlyReason,RecoveryTarget::Data,true};
    const bool operationOwnsError=!operationError.isEmpty()&&state.lastError==operationError;
    if(!state.lastError.isEmpty()&&!operationOwnsError)
        return {localized("Feedback","Runtime needs attention"),localized("Feedback","A runtime problem occurred. View the reason or logs, or check runtime status again."),state.lastError};
    if(!operationError.isEmpty()) {
        if(operation==OperationId::SettingsApply)
            return {localized("Feedback","Settings not saved"),localized("Feedback","Correct the input in Settings and try again. Saved settings remain in effect."),operationError,RecoveryTarget::Network};
        if(errorCode=="PROXY_CONSENT_REQUIRED")return {localized("Feedback","Takeover confirmation required"),localized("Feedback","Existing system proxy settings are unchanged. Choose takeover explicitly or keep the current settings."),operationError,RecoveryTarget::Proxy,true};
        if(operation==OperationId::CoreStart||operation==OperationId::CoreUpdate)
            return {localized("Feedback","Proxy preparation failed"),localized("Feedback","The runtime component or configuration could not be prepared. View the reason and check the runtime component."),operationError,RecoveryTarget::Component};
        if(operation==OperationId::ProxyToggle||operation==OperationId::SystemProxy)
            return {localized("Feedback","Proxy operation incomplete"),state.proxy==ProxyState::External?localized("Feedback","The system proxy is still managed by other settings. Choose takeover or keep the current settings."):localized("Feedback","Try the proxy switch again; view details for the reason."),operationError,RecoveryTarget::Proxy};
        if(operation==OperationId::ProfileImport||operation==OperationId::ProfileUpdate||operation==OperationId::ProfileActivate||operation==OperationId::ProfileBatch)
            return {localized("Feedback","Profile operation incomplete"),localized("Feedback","Your input and existing profiles are retained. Return to Profiles to correct the input or try again."),operationError,RecoveryTarget::Profiles};
        if(operation==OperationId::TunToggle||operation==OperationId::TunSettings)
            return {localized("Feedback","Network settings incomplete"),localized("Feedback","Check network permissions and TUN settings, then try again."),operationError,RecoveryTarget::Network};
        return {localized("Feedback","Operation incomplete"),localized("Feedback","View the reason and logs, then try again where you started the operation."),operationError};
    }
    return state.appUpdateConfirmationFailed?updateWarningPresentation(state):AlarmPresentation{};
}
AlarmPresentation updateWarningPresentation(const AppState& state) {
    if(state.appUpdateWarning.isEmpty())return {};
    if(state.appUpdateConfirmationFailed)return {localized("Feedback","Update confirmation failed"),localized("Feedback","The new version has not completed startup confirmation. Exit and reopen the app. If it still fails, repair it with the latest installer."),state.appUpdateWarning,RecoveryTarget::Updates,false};
    return {localized("Feedback","Previous versions retained"),localized("Feedback","Cleanup was skipped because the versions still in use could not be fully identified. Proxy and tunnel connections are unchanged."),state.appUpdateWarning,RecoveryTarget::Updates,true};
}

} // namespace banapig
