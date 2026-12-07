#include "common/Translation.h"
#include "common/TranslationScope.h"
#include "domain/LocalizedText.h"
#include "domain/RuleDraft.h"
#include <QCoreApplication>
#include <QtTest>
#include <atomic>
#include <thread>
using namespace banapig;
class TranslationTests final:public QObject {
    Q_OBJECT
private slots:
    void workerRenderingSurvivesTranslatorReplacement() {
        auto& languages=Translation::instance();QVERIFY(languages.setLanguage("en"));
        std::atomic<int> invalid=0,rendered=0;
        const auto value=localized("QPlatformTheme","Save");
        std::jthread worker([&](std::stop_token stop){
            while(!stop.stop_requested()){
                const auto label=value.render();if(label!="Save"&&label!=QString::fromUtf8("保存"))++invalid;
                ++rendered;
            }
        });
        QTRY_VERIFY(rendered.load()>100);
        for(int i=0;i<100;++i)QVERIFY(languages.setLanguage(i%2?"en":"zh_CN"));
        worker.request_stop();worker.join();QCOMPARE(invalid.load(),0);QVERIFY(rendered.load()>100);
    }
    void ownedMessagesKeepSourcesAndArgumentsAcrossLanguages() {
        auto& languages=Translation::instance();QVERIFY(languages.setLanguage("en"));
        QString raw="user-%2";
        const auto message=localized("RuleDraft","%1: %2. %3").arg(raw).arg(localized("QPlatformTheme","Save")).arg(QString("%1"));
        raw.clear();QCOMPARE(message.render(),QString("user-%2: Save. %1"));
        QVERIFY(languages.setLanguage("zh_CN"));QCOMPARE(message.render(),QString::fromUtf8("user-%2：保存。%1"));
        QVERIFY(languages.setLanguage("en"));QCOMPARE(message.render(),QString("user-%2: Save. %1"));
        QCOMPARE(LocalizedText::literal("user-%1").render(),QString("user-%1"));
    }
    void resultSourceSurvivesCopiesButNeverBypassesSanitization() {
        auto& languages=Translation::instance();QVERIFY(languages.setLanguage("en"));
        const auto original=Result::fail(localized("RuntimeSettings","Could not save: %1").arg(QString("private-value")));
        auto copy=original;QVERIFY(languages.setLanguage("zh_CN"));
        QCOMPARE(copy.errorMessage().render(),QString::fromUtf8("未能保存：private-value"));
        copy.error="[redacted]";QCOMPARE(copy.errorMessage().render(),QString("[redacted]"));
        QVERIFY(languages.setLanguage("en"));QCOMPARE(copy.errorMessage().render(),QString("[redacted]"));
        QCOMPARE(original.errorMessage().render(),QString("Could not save: private-value"));
    }
    void containerRefreshCoalescesAndHonorsLifetime() {
        QObject owner,first;auto* second=new QObject;TranslationScope scope(&owner);QString order;
        scope.bind(&first,[&]{order+='a';});scope.bind(second,[&]{order+='b';});
        QEvent event(QEvent::LanguageChange);QCoreApplication::sendEvent(&owner,&event);QCoreApplication::sendEvent(&owner,&event);
        QVERIFY(order.isEmpty());QCoreApplication::processEvents();QCOMPARE(order,QString("ab"));
        QCoreApplication::sendEvent(&owner,&event);delete second;QCoreApplication::processEvents();QCOMPARE(order,QString("aba"));
        int cancelled=0;auto* temporary=new QObject;auto* pending=new TranslationScope(temporary);pending->bind(&first,[&]{++cancelled;});
        QCoreApplication::sendEvent(temporary,&event);delete temporary;QCoreApplication::processEvents();QCOMPARE(cancelled,0);
    }
    void localeSelectionUsesStableCodes() {
        QCOMPARE(Translation::resolve("system",QLocale("zh_CN")),QString("zh_CN"));
        QCOMPARE(Translation::resolve("system",QLocale("de_DE")),QString("en"));
        QCOMPARE(Translation::resolve("en",QLocale("zh_CN")),QString("en"));
        QVERIFY(!Translation::validPreference("../external.qm"));
    }
    void frameworkCatalogAndProductOverridesRoundTrip() {
        auto& languages=Translation::instance();QVERIFY(languages.setLanguage("en"));
        QCOMPARE(QCoreApplication::translate("QLineEdit","&Copy"),QString("&Copy"));
        QVERIFY(languages.setLanguage("zh_CN"));
        QVERIFY(QCoreApplication::translate("QLineEdit","&Copy").contains(QString::fromUtf8("复制")));
        QVERIFY(QCoreApplication::translate("QAbstractSocket","Connection refused").contains(QString::fromUtf8("拒绝")));
        QCOMPARE(QCoreApplication::translate("QPlatformTheme","Save"),QString::fromUtf8("保存"));
        QVERIFY(languages.setLanguage("en"));QCOMPARE(QCoreApplication::translate("QLineEdit","&Copy"),QString("&Copy"));
        QCOMPARE(QCoreApplication::translate("QAbstractSocket","Connection refused"),QString("Connection refused"));
        QCOMPARE(QCoreApplication::translate("QPlatformTheme","Save"),QString("Save"));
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
