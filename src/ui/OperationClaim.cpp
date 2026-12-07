#include "OperationClaim.h"
#include "domain/LocalizedText.h"

namespace banapig {
bool OperationClaim::onFinished(const Result& receipt,OperationId id){return onFinished(receipt.ok,receipt.messageText().render(),id);}
bool OperationClaim::onFinished(bool ok, const QString& message, OperationId id) {
    // 上下文已销毁（对话框关闭/嵌入任务移除）或未处于等待提交状态：不兑现。
    if (!active()) return false;
    // 归属匹配：带明确 id 的提交只认同一个 id；提交命令未标注时只认无归属结果，
    // 仍然拒绝其它操作带明确归属的结果。
    if (id != own_) return false;
    // Unspecified 提交无法区分"自己的无归属回执"和其他无归属结果：
    // 不自动解除，由调用方在自己的 finished 路径显式 disarm，避免首个噪声回执吞掉真结果。
    if (own_ != OperationId::Unspecified) disarm();
    if (handler_) handler_(ok, message);
    return true;
}
}