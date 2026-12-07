#include "core/CoreDtos.h"
#include "common/Translation.h"
#include "common/AtomicFile.h"
#include "domain/LocalizedText.h"
#include "profile/YamlFields.h"
#include "profile/ProxyImpact.h"
#include <QTemporaryDir>
#include <QtTest>

class CoreDtoTests final : public QObject {
    Q_OBJECT
private slots:
    void leafFailuresRetainSourcesAndOriginalData() {
        using namespace banapig;
        auto& languages=Translation::instance();QVERIFY(languages.setLanguage("en"));
        QTemporaryDir directory;QVERIFY(directory.isValid());
        const auto path=directory.path()+"/bounded.txt";QVERIFY(writeAtomic(path,"private-token").ok);
        QByteArray bytes="unchanged";
        const QString invalidYaml="name: [\nprivate-token";
        const QList<Result> failures{
            parseMihomoVersion({}).result,parseMihomoConfig({}).result,parseMihomoProxies({}).result,
            readFile(path,bytes,2),inspectYamlFields(invalidYaml,"nodes"),
            inspectYamlFields("{}","unknown"),patchYamlFields("name: fixture","nodes",{{"server",QString(8193,'x')}}),
            inspectProxyReferences(YAML::Node(YAML::NodeType::Map),YAML::Node(YAML::NodeType::Map),{},QString{})
        };
        QStringList english;QList<QJsonObject> metadata;
        for(const auto& failure:failures){QVERIFY(!failure.ok);english.append(failure.errorMessage().render());metadata.append(failure.data);QVERIFY(!english.last().contains("private-token"));}
        QCOMPARE(bytes,QByteArray("unchanged"));QCOMPARE(invalidYaml,QString("name: [\nprivate-token"));
        QVERIFY(english[4].contains("line 2"));
        const auto external=parseMihomoProxies(Result::fail("transport-%1-private-token")).result;
        QVERIFY(languages.setLanguage("zh_CN"));
        for(int i=0;i<failures.size();++i){QVERIFY(failures[i].errorMessage().render()!=english[i]);QCOMPARE(failures[i].error,english[i]);QCOMPARE(failures[i].data,metadata[i]);}
        QVERIFY(failures[4].errorMessage().render().contains(QString::fromUtf8("第2行")));
        QCOMPARE(external.errorMessage().render(),QString("transport-%1-private-token"));
        QVERIFY(languages.setLanguage("en"));
        for(int i=0;i<failures.size();++i)QCOMPARE(failures[i].errorMessage().render(),english[i]);
    }
    void versionRequiresAString() {
        using namespace banapig;
        QVERIFY(!parseMihomoVersion({true, {}, {}}).ok());
        QVERIFY(!parseMihomoVersion({true, {}, {{"version", 123}}}).ok());
        const auto observed = parseMihomoVersion({true, {}, {{"version", "v1.19.32"}}});
        QVERIFY(observed.ok());
        QCOMPARE(observed.value.version, QString("v1.19.32"));
    }
    void configRejectsMissingAndMalformedObservations() {
        using namespace banapig;
        QVERIFY(!parseMihomoConfig({true, {}, {{"mode", "rule"}}}).ok());
        QVERIFY(!parseMihomoConfig({true, {}, {{"mixed-port", 17890.5}, {"mode", "rule"}}}).ok());
        QVERIFY(!parseMihomoConfig({true, {}, {{"mixed-port", 17890}, {"mode", "rule"}, {"tun", QJsonObject{{"enable", "yes"}}}}}).ok());
        const auto observed = parseMihomoConfig({true, {}, {{"mixed-port", 17890}, {"mode", "Rule"}, {"tun", QJsonObject{{"enable", true}}}}});
        QVERIFY(observed.ok());
        QCOMPARE(observed.value.mixedPort, 17890);
        QCOMPARE(observed.value.mode, QString("rule"));
        QVERIFY(observed.value.tunEnabled);
    }
    void proxyGroupsRejectMissingButPreserveTransportError() {
        using namespace banapig;
        QVERIFY(!parseMihomoProxies({true, {}, {}}).ok());
        const auto failed = parseMihomoProxies(Result::fail("read failed"));
        QVERIFY(!failed.ok());
        QCOMPARE(failed.result.error, QString("read failed"));
        const auto observed = parseMihomoProxies({true, {}, {{"proxies", QJsonObject{{"GLOBAL", QJsonObject{{"now", "DIRECT"}}}}}}});
        QVERIFY(observed.ok());
        QCOMPARE(observed.value.groups.value("GLOBAL").toObject().value("now").toString(), QString("DIRECT"));
    }
};

QTEST_GUILESS_MAIN(CoreDtoTests)
#include "CoreDtoTests.moc"
