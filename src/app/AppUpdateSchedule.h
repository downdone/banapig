#pragma once
#include "domain/Completion.h"
#include <QObject>
#include <QDateTime>
#include <optional>
namespace banapig {
// Owns only daily attempt timing; effects remain behind Controller callbacks.
class AppUpdateSchedule final : public QObject {
public:
 using Clock=std::function<QDateTime()>;
 using Check=std::function<void(Completion)>;
 AppUpdateSchedule(QString root,std::function<bool()> eligible,Check check,Completion found,QObject* parent=nullptr,Clock clock={});
 void start();
 void poll();
 void noteManualAttempt();
private:
 void persist(qint64 stamp,std::function<void(bool)> done);
 void flushManual();
 QString path_;std::function<bool()> eligible_;Check check_;Completion found_;Clock clock_;
 qint64 attempted_=0;quint64 manualRevision_=0;bool loaded_=false,working_=false,pending_=false;
 // A manual attempt can arrive before the timing file has been read or while a write is in flight.
 std::optional<qint64> manualStamp_;
};
}
