#pragma once
#include <QPointer>
#include <functional>
#include "domain/Types.h"

namespace mlash {
// CONTRACT(owner=src/ui/OperationClaim.cpp; invariant=对话框只兑现自己提交时记下的
// OperationId；forbidden=未 arm 时兑现任何结果、上下文销毁后兑现；lifecycle=提交时
// arm、匹配后自动 disarm、对话框 finished 时 disarm；tests=ui_components、
// tun_tests、geo_tests、protocol_tests、backup_tests、provider_edits_tests、
// connection_view_tests、dns_tests；spec=docs/design/page-optimization-plan.md §11.2 P1.1b)
//
// 对话框级回执归属：AppController::operationFinished 是全局面板广播，所有页面/对话框
// 都会收到。P1.1b 之前对话框只按「我是否在等待」判断，于是任何无关操作结束都会被误认
// 成本次提交的结果。OperationClaim 把「本次提交归属哪个 OperationId」记录下来，只有
// 该 id（或提交命令本身未标注时的 Unspecified）才允许兑现。
//
// Unspecified 的窄场景：部分命令尚未在 AppController 里声明 OperationScope
// （updateTunSettings/manageTunService/setUrlProtocol/updateGeoData/updateDnsOverride/
// updateProviderPolicy/updateWebsiteTargets/updateLocalBackupConfig 等），提交时只能记
// Unspecified。此时 claim 仍拒绝所有带明确归属的结果（例如 CoreStart、SettingsApply），
// 只接受「控制器自己没有更具体归属」的结果，以保持旧语义；要彻底消除残余歧义需给这些
// 命令补 OperationScope（属于 AppController.cpp 的后续项）。
class OperationClaim {
public:
    using Handler = std::function<void(bool ok, const QString& message)>;

    OperationClaim() = default;
    explicit OperationClaim(QObject* context) : context_(context) {}
    OperationClaim(OperationId own, QObject* context) : own_(own), context_(context), armed_(true) {}
    OperationClaim(OperationId own, QObject* context, Handler handler)
        : own_(own), context_(context), armed_(true), handler_(std::move(handler)) {}

    // 提交前调用：记录本次提交的归属与上下文。QPointer 保证上下文销毁后不再兑现。
    void arm(OperationId own, QObject* context) { own_ = own; context_ = context; armed_ = true; }
    void setHandler(Handler handler) { handler_ = std::move(handler); }
    void disarm() { armed_ = false; }
    bool active() const { return armed_ && !context_.isNull(); }
    OperationId own() const { return own_; }
    QObject* context() const { return context_.data(); }

    // 只有归属匹配时才回调（若设置了 handler）并自动解除 claim；返回 true 表示本次结果
    // 归本 claim，调用方应执行自己的处理；false 表示必须忽略，不能改动本次界面状态。
    bool onFinished(bool ok, const QString& message, OperationId id);

private:
    OperationId own_ = OperationId::Unspecified;
    QPointer<QObject> context_;
    bool armed_ = false;
    Handler handler_;
};
}