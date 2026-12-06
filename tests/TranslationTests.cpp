#include "common/Translation.h"
#include "domain/RuleDraft.h"
#include <QCoreApplication>
#include <QtTest>
using namespace banapig;
class TranslationTests final:public QObject {
    Q_OBJECT
private slots:
    void localeSelectionUsesStableCodes() {
        QCOMPARE(Translation::resolve("system",QLocale("zh_CN")),QString("zh_CN"));
        QCOMPARE(Translation::resolve("system",QLocale("de_DE")),QString("en"));
        QCOMPARE(Translation::resolve("en",QLocale("zh_CN")),QString("en"));
        QVERIFY(!Translation::validPreference("../external.qm"));
    }
    void bundledChinesePreservesProtocolCodes() {
        auto& languages=Translation::instance();QVERIFY(languages.setLanguage("en"));
        QCOMPARE(RuleDraft::label("PROCESS-NAME-REGEX"),QString("Process name (regex) · PROCESS-NAME-REGEX"));
        QVERIFY(languages.setLanguage("zh_CN"));
        QCOMPARE(RuleDraft::label("PROCESS-NAME-REGEX"),QString("进程名称（正则表达式） · PROCESS-NAME-REGEX"));
        QCOMPARE(QCoreApplication::translate("banapig::RuleBuilderPanel","Prepend"),QString("添加前置"));
        QCOMPARE(QCoreApplication::translate("QPlatformTheme","Save"),QString("保存"));
        QVERIFY(!languages.setLanguage("invalid"));QCOMPARE(languages.language(),QString("zh_CN"));
        QVERIFY(languages.setLanguage("en"));QCOMPARE(QCoreApplication::translate("banapig::RuleBuilderPanel","Prepend"),QString("Prepend"));
        QCOMPARE(QCoreApplication::translate("QPlatformTheme","Save"),QString("Save"));
    }
    void persistedLanguageDefaultsAndRoundTrips() {
        QCOMPARE(Settings::fromJson({}).language,QString("system"));
        QCOMPARE(Settings::fromJson({{"language","unsupported"}}).language,QString("system"));
        for(const auto code:QStringList{"system","en","zh_CN"}){Settings settings;settings.language=code;QCOMPARE(Settings::fromJson(settings.toJson()).language,code);}
    }
};
QTEST_GUILESS_MAIN(TranslationTests)
#include "TranslationTests.moc"
