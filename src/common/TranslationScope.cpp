// CONTRACT owner=common layer=common
// invariant: language refresh preserves registration order and skips destroyed targets
// forbidden: invoking callbacks after owner destruction or running business operations
// lifecycle: owner-thread QObject; queued refreshes coalesce and die with this scope
// tests: translation_tests
// spec: docs/adr/0095-qt-internationalization.md
#include "TranslationScope.h"
#include <QEvent>
#include <QThread>
namespace banapig {
TranslationScope::TranslationScope(QObject* owner):QObject(owner){Q_ASSERT(owner);owner->installEventFilter(this);}
void TranslationScope::bind(QObject* target,std::function<void()> refresh){
    Q_ASSERT(target&&target->thread()==thread()&&QThread::currentThread()==thread());
    bindings_.push_back({target,std::move(refresh)});
}
bool TranslationScope::eventFilter(QObject* watched,QEvent* event){
    if(watched==parent()&&event->type()==QEvent::LanguageChange&&!pending_){
        pending_=true;
        // Let Qt finish its child LanguageChange handlers before restoring container text/metadata.
        QMetaObject::invokeMethod(this,[this]{
            pending_=false;const auto callbacks=bindings_;const QPointer<TranslationScope> guard(this);
            for(const auto& binding:callbacks){if(!guard)return;if(binding.target)binding.refresh();}
        },Qt::QueuedConnection);
    }
    return QObject::eventFilter(watched,event);
}
}
