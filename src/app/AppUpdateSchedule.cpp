// CONTRACT owner=app layer=app
// invariant: persisted daily attempt precedes background network check; failures stay silent
// forbidden: checking while busy, overwriting unknown timing formats or mutating OS networking
// lifecycle: one owner and bounded workers; destroyed receiver discards callbacks
// tests: app_update_tests
// spec: docs/adr/0090-daily-update-checks.md
#include "AppUpdateSchedule.h"
#include "storage/UpdateCheckStamp.h"
#include "common/Async.h"
#include <QPointer>
#include <QTimer>
namespace banapig {
namespace {constexpr qint64 Day=24LL*60*60*1000;}
AppUpdateSchedule::AppUpdateSchedule(QString root,std::function<bool()> eligible,Check check,Completion found,QObject* parent,Clock clock)
 :QObject(parent),path_(root+"/update-check.dat"),eligible_(std::move(eligible)),check_(std::move(check)),found_(std::move(found)),clock_(clock?std::move(clock):Clock([]{return QDateTime::currentDateTimeUtc();})) {
 // Controller supplies its existing maintenance clock; no second resident timer.
}
void AppUpdateSchedule::start(){
 if(working_||loaded_)return;
 working_=true;
 runTask(this,[path=path_]{return UpdateCheckStamp::read(path);},[this](UpdateCheckStamp read){
  working_=false;if(!read.result.ok)return;attempted_=read.attempted;loaded_=true;QTimer::singleShot(10000,this,&AppUpdateSchedule::poll);
  // A manual check accepted before the read completed still owns its stamp; write it now.
  flushManual();
 });
}
void AppUpdateSchedule::persist(qint64 stamp,std::function<void(bool)> done){
 working_=true;
 runTask(this,[path=path_,stamp]{return UpdateCheckStamp::write(path,stamp);},[this,stamp,done=std::move(done)](Result result){working_=false;if(result.ok)attempted_=stamp;done(result.ok);flushManual();});
}
void AppUpdateSchedule::flushManual(){
 // Never overlap a pending write or a running background check; the check completion retries this.
 if(!manualStamp_||working_)return;
 const auto stamp=*manualStamp_;manualStamp_.reset();
 persist(stamp,[](bool){});
}
void AppUpdateSchedule::poll(){
 if(!loaded_||working_||!eligible_())return;
 const auto now=clock_().toMSecsSinceEpoch();if(now<=0)return;
 const auto request=[this]{
  if(!eligible_()){pending_=true;return;}
  pending_=false;working_=true;const QPointer<AppUpdateSchedule> self(this);
  check_([self](Result result){if(!self)return;self->working_=false;if(result.ok&&!result.data.value("up_to_date").toBool())self->found_(result);self->flushManual();});
 };
 if(pending_){request();return;}
 // A small backward adjustment restarts the daily wait; a far-future record must not suppress checks forever.
 if(attempted_>now&&attempted_-now<=Day){persist(now,[](bool){});return;}
 if(attempted_&&now>=attempted_&&now-attempted_<Day)return;
 const auto revision=manualRevision_;
 persist(now,[this,request,revision](bool saved){if(saved&&revision==manualRevision_)request();});
}
void AppUpdateSchedule::noteManualAttempt(){
 // An accepted manual check supersedes a queued background attempt, even while its stamp is being written.
 ++manualRevision_;pending_=false;manualStamp_=clock_().toMSecsSinceEpoch();
 if(!loaded_||working_)return;
 flushManual();
}
}
