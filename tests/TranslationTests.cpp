#include "common/Translation.h"
#include "common/TranslationScope.h"
#include "domain/LocalizedText.h"
#include "domain/RuleDraft.h"
#include "domain/ConfigBuilder.h"
#include "domain/ProxyEdits.h"
#include "domain/ProviderEdits.h"
#include "domain/MrsSnapshot.h"
#include "domain/TunPolicy.h"
#include "domain/WireGuardConfig.h"
#include "domain/Validation.h"
#include "domain/ConnectionViewPrefs.h"
#include "domain/TrafficLedger.h"
#include <QJsonDocument>
#include <QTimeZone>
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
        const auto english=message.renderEnglish();QCOMPARE(english,QString("user-%2: Save. %1"));
        QVERIFY(languages.setLanguage("zh_CN"));QCOMPARE(message.renderEnglish(),english);QVERIFY(message.render().contains(QString::fromUtf8("保存")));
        QCOMPARE(LocalizedText::literal("[redacted] %1").renderEnglish(),QString("[redacted] %1"));
    }
    void resultSourceSurvivesCopiesButNeverBypassesSanitization() {
        auto& languages=Translation::instance();QVERIFY(languages.setLanguage("en"));
        const auto original=Result::fail(localized("RuntimeSettings","Could not save: %1").arg(QString("private-value")));
        auto copy=original;QVERIFY(languages.setLanguage("zh_CN"));
        QCOMPARE(copy.errorMessage().render(),QString::fromUtf8("未能保存：private-value"));
        copy.error="[redacted]";QCOMPARE(copy.errorMessage().render(),QString("[redacted]"));QCOMPARE(copy.errorMessage().renderEnglish(),QString("[redacted]"));
        QVERIFY(languages.setLanguage("en"));QCOMPARE(copy.errorMessage().render(),QString("[redacted]"));
        QCOMPARE(original.errorMessage().render(),QString("Could not save: private-value"));
    }
    void configurationErrorsKeepSourceAndMetadata() {
        auto& languages=Translation::instance();QVERIFY(languages.setLanguage("en"));
        const auto secret=QString(64,'a');
        const QByteArray valid="proxies: []\nproxy-groups: []\nrules: [\"MATCH,DIRECT\"]\n";
        const QList<Result> failures{
            ConfigBuilder::build(valid+"unknown-option: private-token\n",Settings{},19090,secret).result,
            ConfigBuilder::build("dns: [private-token\n",Settings{},19090,secret).result,
            ConfigBuilder::build("[]",Settings{},19090,secret).result,
            ConfigBuilder::checkProvider("proxies: [{type: invalid, password: private-token}]","proxy-providers","yaml").result,
            ConfigBuilder::build(valid,Settings{},19090,secret,{"DOMAIN,example.com,missing"}).result};
        QStringList english;QList<QJsonObject> metadata;
        for(const auto& failure:failures){QVERIFY(!failure.ok);english.append(failure.errorMessage().render());metadata.append(failure.data);QVERIFY(!english.last().contains("private-token"));}
        QCOMPARE(failures[0].data.value("code").toString(),QString("UNSUPPORTED_FIELD"));
        QCOMPARE(failures[1].data.value("code").toString(),QString("YAML_SYNTAX"));
        QCOMPARE(failures[4].data.value("code").toString(),QString("CUSTOM_RULE"));
        QVERIFY(!failures[4].data.contains("row"));QVERIFY(!failures[4].data.contains("column"));
        QVERIFY(!failures[3].data.contains("reason"));QVERIFY(!failures[3].data.contains("suggestion"));
        QVERIFY(languages.setLanguage("zh_CN"));
        for(int i=0;i<failures.size();++i){const auto rendered=failures[i].errorMessage().render();QVERIFY(rendered!=english[i]);QVERIFY(!rendered.contains("private-token"));QCOMPARE(failures[i].data,metadata[i]);}
        QVERIFY(languages.setLanguage("en"));
        for(int i=0;i<failures.size();++i)QCOMPARE(failures[i].errorMessage().render(),english[i]);
        const auto rule=RuleDraft::check({"DOMAIN,example.com,missing"},{"DIRECT"},{},true,"custom_rules");
        QVERIFY(!rule.ok);QCOMPARE(rule.data.value("row").toInt(),1);QCOMPARE(rule.data.value("column").toInt(),2);
        QVERIFY(languages.setLanguage("zh_CN"));QVERIFY(rule.errorMessage().render().contains(QString::fromUtf8("目标策略")));
        QVERIFY(languages.setLanguage("en"));QVERIFY(rule.errorMessage().render().contains("Invalid target policy"));
    }
    void domainRejectionsKeepSourcesWithoutChangingInput() {
        auto& languages=Translation::instance();QVERIFY(languages.setLanguage("en"));
        WireGuardConfig config;QByteArray output="old";QStringList files{"old"};
        const QJsonObject edits{{"unknown",true}};const auto original=edits;
        const QList<Result> failures{
            validateProxyEdits(edits),validateRuleProviderEdits({{"set",false}}),
            inspectMrs("private-token"),validateNodePreferences(edits),
            normalizeProxyBypass("https://private-token"),
            prepareTunRuntime({},output,files),
            checkTunProvider({},"private-token",{}),
            parseWireGuard("[Interface]\nUnsupported = private-token\n",config)};
        QVERIFY(output.isEmpty());QVERIFY(files.isEmpty());QCOMPARE(edits,original);
        QStringList english;for(const auto& failure:failures){QVERIFY(!failure.ok);english.append(failure.errorMessage().render());QVERIFY(!english.last().contains("private-token"));}
        QVERIFY(english.last().startsWith("WireGuard line 2:"));
        QVERIFY(languages.setLanguage("zh_CN"));
        for(int i=0;i<failures.size();++i){const auto label=failures[i].errorMessage().render();QVERIFY(label!=english[i]);QVERIFY(!label.contains("private-token"));}
        QVERIFY(languages.setLanguage("en"));
        for(int i=0;i<failures.size();++i)QCOMPARE(failures[i].errorMessage().render(),english[i]);
    }
    void cachedParsingErrorsSurviveLanguageAndLiteralReplacement() {
        auto& languages=Translation::instance();QVERIFY(languages.setLanguage("en"));
        auto preferences=ConnectionViewPrefs::fromJson({{"unknown",true}});
        auto ledger=TrafficLedger::fromJson({{"unknown",true}});
        const auto view=preferences.valid();const auto traffic=ledger.valid();
        QVERIFY(!view.ok);QVERIFY(!traffic.ok);const auto english=ledger.parseError();
        const auto json=ledger.toJson();const auto columns=preferences.toJson();
        QVERIFY(languages.setLanguage("zh_CN"));
        QVERIFY(ledger.parseError()!=english);QCOMPARE(ledger.valid().errorMessage().render(),ledger.parseError());
        QCOMPARE(traffic.errorMessage().render(),ledger.parseError());
        QCOMPARE(preferences.valid().errorMessage().render(),view.errorMessage().render());
        QVERIFY(view.errorMessage().render()!=view.error);QCOMPARE(ledger.toJson(),json);QCOMPARE(preferences.toJson(),columns);
        preferences.parseError="[redacted]";QCOMPARE(preferences.valid().errorMessage().render(),QString("[redacted]"));
        QVERIFY(languages.setLanguage("en"));QCOMPARE(ledger.parseError(),english);
        QCOMPARE(preferences.valid().errorMessage().render(),QString("[redacted]"));QCOMPARE(preferences.valid().errorMessage().renderEnglish(),QString("[redacted]"));
        QVERIFY(ledger.rollover(QDateTime(QDate(2026,12,7),QTime(12,0),QTimeZone::UTC)).ok);
        QVERIFY(ledger.valid().ok);QVERIFY(ledger.parseError().isEmpty());
    }
    void successNoticesKeepSourcesAndRespectRedaction() {
        auto& languages=Translation::instance();QVERIFY(languages.setLanguage("en"));
        const auto original=Result::notice(localized("QPlatformTheme","Save"));QVERIFY(original.ok);QVERIFY(original.error.isEmpty());QCOMPARE(original.messageText().render(),QString("Save"));
        auto changed=original;changed.data.insert("notice","[redacted]");
        QVERIFY(languages.setLanguage("zh_CN"));QCOMPARE(original.messageText().render(),QString::fromUtf8("保存"));QCOMPARE(changed.messageText().render(),QString("[redacted]"));QVERIFY(original.errorMessage().render().isEmpty());
        QVERIFY(languages.setLanguage("en"));QCOMPARE(original.messageText().render(),QString("Save"));QCOMPARE(changed.messageText().render(),QString("[redacted]"));
        QCOMPARE(Result::notice(QString("user-%1")).messageText().render(),QString("user-%1"));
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
