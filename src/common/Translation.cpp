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

// Extraction anchors for Qt framework messages, whose call sites live outside this repository.
[[maybe_unused]] static constexpr const char* qtStandardTexts[] = {
    QT_TRANSLATE_NOOP("QPlatformTheme","OK"),
    QT_TRANSLATE_NOOP("QPlatformTheme","&No"),
    QT_TRANSLATE_NOOP("QPlatformTheme","&Yes"),
    QT_TRANSLATE_NOOP("QPlatformTheme","Help"),
    QT_TRANSLATE_NOOP("QPlatformTheme","Open"),
    QT_TRANSLATE_NOOP("QPlatformTheme","Save"),
    QT_TRANSLATE_NOOP("QPlatformTheme","Abort"),
    QT_TRANSLATE_NOOP("QPlatformTheme","Apply"),
    QT_TRANSLATE_NOOP("QPlatformTheme","Close"),
    QT_TRANSLATE_NOOP("QPlatformTheme","Reset"),
    QT_TRANSLATE_NOOP("QPlatformTheme","Retry"),
    QT_TRANSLATE_NOOP("QPlatformTheme","Restore Defaults"),
    QT_TRANSLATE_NOOP("QPlatformTheme","Cancel"),
    QT_TRANSLATE_NOOP("QPlatformTheme","Ignore"),
    QT_TRANSLATE_NOOP("QPlatformTheme","N&o to All"),
    QT_TRANSLATE_NOOP("QPlatformTheme","Save All"),
    QT_TRANSLATE_NOOP("QPlatformTheme","Discard"),
    QT_TRANSLATE_NOOP("QPlatformTheme","Yes to &All"),
    QT_TRANSLATE_NOOP("QDialogButtonBox","OK"),
    QT_TRANSLATE_NOOP("QMessageBox","Show Details..."),
    QT_TRANSLATE_NOOP("QMessageBox","Hide Details..."),
};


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
    // Workers may render failure snapshots: never reload an installed translator in place.
    auto candidate=std::make_unique<QTranslator>();
    if(!candidate->load(next=="zh_CN"?":/i18n/banapig_zh_CN.qm":":/i18n/banapig_en.qm"))return false;
    auto previous=std::move(translator_);
    if(previous)QCoreApplication::removeTranslator(previous.get());
    translator_=std::move(candidate);
    language_=next;
    QCoreApplication::installTranslator(translator_.get());
    emit languageChanged();
    return true;
}
}
