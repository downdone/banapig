// CONTRACT owner=common layer=common
// invariant: one application-thread translator owns bundled messages and locale fallback
// forbidden: translating protocol identifiers or loading user-selected translation paths
// lifecycle: application-lifetime owner; locale is changed only on the application thread
// tests: translation_tests
// spec: docs/adr/0095-qt-internationalization.md
#include "Translation.h"
#include <QCoreApplication>
#include <QThread>
#include <QResource>

static void initTranslations() { Q_INIT_RESOURCE(banapig_translations); }

namespace banapig {
Translation::Translation() { initTranslations(); }
Translation& Translation::instance() {
    // Keep bundled messages alive until all application widgets have been destroyed.
    static Translation owner;
    return owner;
}
bool Translation::validPreference(const QString& preference) { return preference=="system"||preference=="en"||preference=="zh_CN"; }
QString Translation::resolve(const QString& preference,const QLocale& system) {
    if (preference=="zh_CN"||preference=="en") return preference;
    return system.language()==QLocale::Chinese?QStringLiteral("zh_CN"):QStringLiteral("en");
}
bool Translation::setLanguage(const QString& preference) {
    Q_ASSERT(QCoreApplication::instance()&&QThread::currentThread()==QCoreApplication::instance()->thread());
    if (!validPreference(preference)) return false;
    const auto next=resolve(preference);if(next==language_)return true;
    if(next=="zh_CN"&&!translator_.load(":/i18n/banapig_zh_CN.qm"))return false;
    if(!language_.isEmpty())QCoreApplication::removeTranslator(&translator_);
    language_=next;
    if(next=="zh_CN")QCoreApplication::installTranslator(&translator_);
    return true;
}
}
