#pragma once
// CONTRACT owner=app layer=app
// invariant: each immutable receipt is sanitized and delivered once in FIFO order
// forbidden: persisting message sources, forwarding business payloads or reentering delivery
// lifecycle: owner-thread QObject; destruction cancels remaining notifications
// tests: operation_claim
// spec: docs/adr/0095-qt-internationalization.md
#include "domain/Types.h"
#include <QObject>
#include <deque>
#include <functional>
#include <utility>
namespace banapig {
class OperationReceipts final:public QObject {
public:
    using Redactor=std::function<QString(const QString&)>;
    using TypedSink=std::function<void(const Result&,OperationId)>;
    using LegacySink=std::function<void(bool,const QString&,OperationId)>;
    OperationReceipts(Redactor,TypedSink,LegacySink,QObject* parent=nullptr);
    void publish(Result,OperationId);
private:
    Result normalize(Result) const;
    void drain();
    Redactor redact_;
    TypedSink typed_;
    LegacySink legacy_;
    std::deque<std::pair<Result,OperationId>> queue_;
    bool delivering_=false,scheduled_=false;
};
}
