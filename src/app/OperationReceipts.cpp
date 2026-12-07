// CONTRACT owner=app layer=app
// invariant: typed and legacy observers see one sanitized FIFO snapshot per operation
// forbidden: leaking worker payloads or accessing members after an observer destroys the owner
// lifecycle: GUI-thread queue yields after a bounded delivery batch; QObject cancels queued work
// tests: operation_claim
// spec: docs/adr/0095-qt-internationalization.md
#include "OperationReceipts.h"
#include "domain/ErrorCategory.h"
#include <QPointer>
#include <QThread>
namespace banapig {
OperationReceipts::OperationReceipts(Redactor redact,TypedSink typed,LegacySink legacy,QObject* parent)
    :QObject(parent),redact_(std::move(redact)),typed_(std::move(typed)),legacy_(std::move(legacy)){}
Result OperationReceipts::normalize(Result receipt) const {
    const auto text=redact_(receipt.ok?receipt.data.value("notice").toString():receipt.error);
    const auto code=receipt.data.value("code").toString();const auto cancelled=receipt.data.value("cancelled");
    // Keep the source only when the displayed snapshot survived redaction unchanged.
    receipt.data={};
    if(receipt.ok){receipt.error.clear();receipt.data.insert("notice",text);}else receipt.error=text;
    if(categorizeError(code)!=ErrorCategory::Unspecified)receipt.data.insert("code",code);
    if(cancelled.isBool())receipt.data.insert("cancelled",cancelled);
    return receipt;
}
void OperationReceipts::publish(Result receipt,OperationId id){
    Q_ASSERT(thread()==QThread::currentThread());
    queue_.emplace_back(normalize(std::move(receipt)),id);
    if(!delivering_&&!scheduled_)drain();
}
void OperationReceipts::drain(){
    delivering_=true;scheduled_=false;const QPointer<OperationReceipts> alive(this);
    int delivered=0;
    while(!queue_.empty()&&delivered++<32){
        auto [receipt,id]=std::move(queue_.front());queue_.pop_front();
        // Copy callbacks: a sink may synchronously destroy this dispatcher and its functions.
        const auto typed=typed_;typed(receipt,id);if(!alive)return;
        const auto legacy=legacy_;legacy(receipt.ok,receipt.ok?receipt.data.value("notice").toString():receipt.error,id);if(!alive)return;
    }
    delivering_=false;
    if(!queue_.empty()){
        scheduled_=true;
        QMetaObject::invokeMethod(this,[this]{drain();},Qt::QueuedConnection);
    }
}
}
