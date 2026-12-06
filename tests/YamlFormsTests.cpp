#include <QScreen>
#include "common/Translation.h"
#include <QScopeGuard>
#include "UiTestHelpers.h"
#include "app/AppController.h"
#include "domain/Validation.h"
#include "TestPorts.h"
#include "profile/YamlFields.h"
#include "profile/ProfileStore.h"
#include "common/AtomicFile.h"
#include "ui/YamlFormEditor.h"
#include "ui/ProxyEditorDialog.h"
#include "ui/ProxyDefinitionDialog.h"
#include <QToolButton>
#include "ui/DnsDialog.h"
#include "ui/UiTheme.h"
#include "ui/WidgetStyle.h"
#include <QtTest>
#include <QTemporaryDir>
#include <QTcpServer>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QComboBox>
#include <QListWidget>
#include <QPushButton>
#include <QCheckBox>
#include <QLabel>
#include <QTabWidget>
#include <QJsonDocument>
#include <QLayout>
#include <yaml-cpp/yaml.h>
#include "platform/GlobalHotkeys.h"
#include "profile/WebDavClient.h"
#include "profile/SubscriptionDownloader.h"
using namespace banapig;
class FormsPlatform final : public PlatformServices {
public:
    int writes=0; bool failSeal=false;
    Result readProxy() override { return {true,{},{{"flags",1},{"server",""},{"bypass",""},{"pac",""}}}; }
    Result writeProxy(const QJsonObject&) override { ++writes; return Result::fail("proxy write prohibited"); }
    QJsonObject proxyTarget(int) const override { return {}; }
    bool proxyEnabled(const QJsonObject&) const override { return false; }
    Result autoStart(bool,const QString&) override { ++writes; return Result::fail("Run write prohibited"); }
    Result readAutoStart(const QString&) override { return {true,{},{{"enabled",false}}}; }
    Result seal(const QByteArray& bytes,QByteArray& out) override { if (failSeal) return Result::fail("injected save failure"); out="sealed:"+bytes.toBase64(); return {}; }
    Result open(const QByteArray& bytes,QByteArray& out) override { if (!bytes.startsWith("sealed:")) return Result::fail("bad index"); out=QByteArray::fromBase64(bytes.mid(7)); return {}; }
    Result secureDirectory(const QString& path) override { return QDir().mkpath(path)?Result{}:Result::fail("mkdir"); }
    Result attachChild(qint64) override { return {}; }
    Result ownsTcpPort(qint64,int) override { return {true,{},{{"owned",true}}}; }
};

class YamlFormsTests final : public QObject {
    Q_OBJECT
    Settings settings() const { static const int port=isolatedListenerPort(); Settings s; s.mixedPort=port; s.startCore=false; s.corePath=QString(BANAPIG_SOURCE_DIR)+"/cores/mihomo.exe"; return s; }
    void screenshot(QWidget* widget,const QString& name) { const auto output=qEnvironmentVariable("BANAPIG_UI_SCREENSHOTS"); if (output.isEmpty()) return; QVERIFY(QDir().mkpath(output)); QCoreApplication::processEvents(); QVERIFY(widget->grab().save(output+'/'+name+".png")); QJsonArray geometry; const auto add=[&](QWidget* item) { geometry.append(QJsonObject{{"hfw",item->heightForWidth(item->width())},{"layout_hfw",item->layout()?item->layout()->totalHeightForWidth(item->width()):-1},{"class",item->metaObject()->className()},{"name",item->objectName()},{"height",item->height()},{"min_height",item->minimumHeight()},{"min_hint",item->minimumSizeHint().height()},{"hint",item->sizeHint().height()},{"layout_min",item->layout()?item->layout()->minimumSize().height():0}}); }; add(widget); for (auto* child:widget->findChildren<QWidget*>()) add(child); QVERIFY(writeAtomic(output+'/'+name+"-layout.json",QJsonDocument(geometry).toJson()).ok); }
private slots:
    void initTestCase() { QVERIFY(Translation::instance().setLanguage("zh_CN"));WidgetStyle::install(); UiTheme::install(); }
    void languageChangePreservesUnsyncedEditsReferencesAndSecrets() {
        const auto restore=qScopeGuard([]{Translation::instance().setLanguage("zh_CN");});
        auto* raw=new QPlainTextEdit("name: Group\ntype: fallback\nproxies: [A]\n");YamlFormEditor group("groups",raw);group.resize(640,500);group.setReferenceOptions({"A","Custom member"},{"Provider"});group.show();QTRY_VERIFY(group.valid());
        auto* selector=banapig::test::requireChild<QComboBox>(&group,"yamlReference_proxies");QVERIFY(selector);selector->setCurrentIndex(selector->findData("Custom member"));
        auto* type=banapig::test::requireChild<QComboBox>(&group,"yamlField_type");QVERIFY(type);const auto groupYaml=raw->toPlainText();QSignalSpy groupActivity(&group,&YamlFormEditor::activityChanged);
        auto* privateRaw=new QPlainTextEdit("name: Node\ntype: http\nserver: fixture.test\nport: 80\npassword: private-fixture\n");YamlFormEditor node("nodes",privateRaw);node.resize(640,500);node.show();QTRY_VERIFY(node.valid());
        auto* secret=banapig::test::requireChild<QLineEdit>(&node,"yamlField_password");QVERIFY(secret);
        auto* dnsRaw=new QPlainTextEdit("nameserver: {complex: kept}\nipv6: false\n");YamlFormEditor dns("dns",dnsRaw);dns.resize(640,500);dns.show();QTRY_VERIFY(dns.valid());
        auto* complex=banapig::test::requireChild<QPlainTextEdit>(&dns,"yamlField_nameserver");QVERIFY(complex);const auto dnsYaml=dnsRaw->toPlainText();
        QVERIFY(Translation::instance().setLanguage("en"));QTRY_COMPARE(secret->accessibleName(),QString("Password"));QTRY_COMPARE(type->currentText(),QString("Failover · fallback"));QTRY_VERIFY(complex->toolTip().startsWith("Edit this complex"));
        QCOMPARE(selector->currentData().toString(),QString("Custom member"));QCOMPARE(selector->itemText(0),QString("Choose a member"));QCOMPARE(raw->toPlainText(),groupYaml);QCOMPARE(dnsRaw->toPlainText(),dnsYaml);QCOMPARE(groupActivity.size(),0);QVERIFY(!complex->isEnabled());QCOMPARE(secret->text(),QString("private-fixture"));QCOMPARE(secret->echoMode(),QLineEdit::Password);
        screenshot(&group,"group-en");screenshot(&dns,"dns-fields-en");
        const auto large=QString("name: Large\ntype: http\nblob: '")+QString(64000,'x')+"'\n";privateRaw->setPlainText(large);QTRY_VERIFY(node.valid());auto* server=banapig::test::requireChild<QLineEdit>(&node,"yamlField_server");QVERIFY(server);server->setText(QString(3000,'y'));
        auto* undo=banapig::test::requireChild<QPushButton>(&node,"undoUnappliedYamlFields");QVERIFY(undo);QTRY_VERIFY(undo->isVisible());QVERIFY(node.unapplied());QSignalSpy failedActivity(&node,&YamlFormEditor::activityChanged);
        QVERIFY(Translation::instance().setLanguage("zh_CN"));QTRY_COMPARE(undo->text(),QString("撤销未同步修改"));QCOMPARE(privateRaw->toPlainText(),large);QCOMPARE(server->text(),QString(3000,'y'));QVERIFY(node.unapplied());QCOMPARE(failedActivity.size(),0);QCOMPARE(selector->currentData().toString(),QString("Custom member"));
    }
    void dnsLanguageChangeKeepsViewsDraftAndFailedSave() {
        const auto restore=qScopeGuard([]{Translation::instance().setLanguage("zh_CN");UiTheme::setPreferences("system",100);});
        QTemporaryDir root;auto platform=std::make_shared<FormsPlatform>();ProfileStore store(root.path(),platform);QVERIFY(store.load().result.ok);
        Profile profile;profile.id=newId();profile.name="DNS 用户名称";profile.sourceType="file";profile.dnsOverrideEnabled=true;profile.dnsOverride="ipv6: false\n";
        const auto prepared=store.prepare(profile,"dns: {enable: true, nameserver: ['https://dns.example.test/query']}\nrules: ['MATCH,DIRECT']\n",settings(),19090,QString(64,'a'));QVERIFY(prepared.result.ok);QVERIFY(store.save(settings(),{prepared.profile}).ok);
        AppController controller(root.path(),true,nullptr,platform);QSignalSpy init(&controller,&AppController::initialized),finished(&controller,&AppController::operationFinished);controller.initialize();QTRY_COMPARE(init.size(),1);
        DnsDialog dialog(&controller,profile.id);dialog.setAttribute(Qt::WA_DeleteOnClose,false);dialog.resize(720,600);dialog.show();auto* form=dialog.findChild<YamlFormEditor*>();QVERIFY(form);QTRY_VERIFY(form->valid());
        auto* raw=banapig::test::requireChild<QPlainTextEdit>(&dialog,"dnsOverrideEditor");QVERIFY(raw);auto* upstream=banapig::test::requireChild<QPlainTextEdit>(&dialog,"yamlField_nameserver");QVERIFY(upstream);upstream->setPlainText("https://custom.example.test/query");QTRY_VERIFY(form->valid());const auto draft=raw->toPlainText();
        auto* source=banapig::test::requireChild<QPlainTextEdit>(&dialog,"sourceDnsPreview");QVERIFY(source);QTRY_VERIFY(!source->toPlainText().isEmpty());const auto sourceText=source->toPlainText();
        auto* tabs=banapig::test::requireChild<QTabWidget>(&dialog,"dnsTabs");QVERIFY(tabs);tabs->setCurrentIndex(1);
        auto* save=banapig::test::requireChild<QPushButton>(&dialog,"saveDnsOverride");QVERIFY(save);
        QVERIFY(Translation::instance().setLanguage("en"));QTRY_COMPARE(save->text(),QString("Save DNS"));QTRY_COMPARE(upstream->accessibleName(),QString("DNS servers"));QCOMPARE(tabs->currentIndex(),1);QCOMPARE(source->toPlainText(),sourceText);QCOMPARE(raw->toPlainText(),draft);QVERIFY(dialog.windowTitle().contains(profile.name));QCOMPARE(finished.size(),0);QCOMPARE(platform->writes,0);
        tabs->setCurrentIndex(0);screenshot(&dialog,"dns-editor-en");UiTheme::setPreferences("dark",120);dialog.resize(640,500);QCoreApplication::processEvents();QVERIFY(dialog.rect().contains(QRect(save->mapTo(&dialog,QPoint()),save->size())));screenshot(&dialog,"dns-editor-en-dark-narrow");
        platform->failSeal=true;QTRY_VERIFY(save->isEnabled());save->click();QTRY_COMPARE_WITH_TIMEOUT(finished.size(),1,15000);QVERIFY(!finished.first()[0].toBool());
        auto* hint=banapig::test::requireChild<QLabel>(&dialog,"dnsHint");QVERIFY(hint);QVERIFY(hint->text().startsWith("Could not save DNS: "));
        QVERIFY(Translation::instance().setLanguage("zh_CN"));QTRY_VERIFY(hint->text().startsWith("保存 DNS 失败："));QCOMPARE(raw->toPlainText(),draft);QCOMPARE(platform->writes,0);QCOMPARE(finished.size(),1);
    }
    void definitionLanguageKeepsIdentityErrorsAndStagesOnlyFreshDrafts(){
        const auto restore=qScopeGuard([]{Translation::instance().setLanguage("zh_CN");UiTheme::setPreferences("system",100);});
        ProxyDefinitionDraft spec;spec.kind="nodes";spec.name="Node";spec.yaml="name: Node\ntype: http\nserver: fixture.test\nport: 80\npassword: private-fixture\n";
        bool fresh=false;int staged=0;QString stagedName,stagedYaml;
        const auto stage=[&](const QString& name,const QString& yaml){++staged;stagedName=name;stagedYaml=yaml;};
        ProxyDefinitionDialog dialog(spec,[&]{return fresh;},stage);dialog.setAttribute(Qt::WA_DeleteOnClose,false);dialog.resize(700,560);dialog.show();
        auto* fields=dialog.findChild<YamlFormEditor*>();QVERIFY(fields);QTRY_VERIFY(fields->valid());auto* keep=banapig::test::requireChild<QPushButton>(&dialog,"acceptProxyEntry");QVERIFY(keep);auto* raw=banapig::test::requireChild<QPlainTextEdit>(&dialog,"proxyEntryYaml");QVERIFY(raw);auto* name=banapig::test::requireChild<QLineEdit>(&dialog,"proxyEntryName");QVERIFY(name);QVERIFY(name->isReadOnly());
        keep->click();QCOMPARE(staged,0);auto* issue=banapig::test::requireChild<QLabel>(&dialog,"proxyEntryFeedback");QVERIFY(issue);QVERIFY(!issue->text().isEmpty());auto* help=banapig::test::requireChild<QToolButton>(&dialog,"contextHelp");QVERIFY(help);help->setChecked(true);
        QVERIFY(Translation::instance().setLanguage("en"));QTRY_COMPARE(dialog.windowTitle(),QString("Edit definition"));QTRY_VERIFY(issue->text().startsWith("The running state"));QCOMPARE(raw->toPlainText(),spec.yaml);QCOMPARE(name->text(),spec.name);QCOMPARE(staged,0);QTRY_COMPARE(help->toolTip(),QString("Usage notes"));QVERIFY(help->isChecked());
        auto* details=banapig::test::requireChild<QLabel>(&dialog,"contextExplanation");QVERIFY(details);QVERIFY(details->isVisible());screenshot(&dialog,"definition-en-stale");
        fresh=true;raw->setPlainText("name: Other\ntype: http\nserver: fixture.test\nport: 80\n");QTRY_VERIFY(fields->valid());keep->click();QCOMPARE(staged,0);QVERIFY(issue->text().startsWith("The YAML name"));
        QVERIFY(Translation::instance().setLanguage("zh_CN"));QTRY_VERIFY(issue->text().contains("name"));QCOMPARE(raw->toPlainText(),QString("name: Other\ntype: http\nserver: fixture.test\nport: 80\n"));QVERIFY(help->isChecked());
        raw->setPlainText(spec.yaml);QTRY_VERIFY(fields->valid());keep->click();QCOMPARE(staged,1);QCOMPARE(stagedName,spec.name);QCOMPARE(stagedYaml,spec.yaml);
        ProxyDefinitionDraft duplicate=spec;duplicate.creating=true;duplicate.existingNames.insert(spec.name);ProxyDefinitionDialog add(duplicate,[]{return true;},stage);add.setAttribute(Qt::WA_DeleteOnClose,false);add.show();const int narrowWidth=design::ShadowrocketStyle::textEditorWindow.minimumWidth;add.resize(narrowWidth,480);auto* addFields=add.findChild<YamlFormEditor*>();QVERIFY(addFields);QTRY_VERIFY(addFields->valid());auto* addKeep=banapig::test::requireChild<QPushButton>(&add,"acceptProxyEntry");QVERIFY(addKeep);addKeep->click();QCOMPARE(staged,1);
        auto* addIssue=banapig::test::requireChild<QLabel>(&add,"proxyEntryFeedback");QVERIFY(addIssue);QVERIFY(!addIssue->text().isEmpty());QVERIFY(Translation::instance().setLanguage("en"));QTRY_VERIFY(addIssue->text().startsWith("Use a unique"));UiTheme::setPreferences("dark",120);QCoreApplication::processEvents();QCOMPARE(add.width(),narrowWidth);QVERIFY(add.rect().contains(QRect(addKeep->mapTo(&add,QPoint()),addKeep->size())));screenshot(&add,"definition-en-dark-duplicate");
        auto* newName=banapig::test::requireChild<QLineEdit>(&add,"proxyEntryName");QVERIFY(newName);newName->setText("Unique");QTRY_VERIFY(addFields->valid());addKeep->click();QCOMPARE(staged,2);QCOMPARE(stagedName,QString("Unique"));QVERIFY(stagedYaml.contains("private-fixture"));
    }
    void typedPatchesPreserveUntouchedValuesAndRejectDamagedInput() {
        const QString source="name: Test\ntype: vless\nserver: old.test\nport: 443\nuuid: private-fixture\ntls: false\nreality-opts: {public-key: preserve-me, short-id: abc}\n";
        auto result=patchYamlFields(source,"nodes",{{"server","new.test"},{"port","0"},{"udp","false"}}); QVERIFY2(result.ok,qUtf8Printable(result.error)); auto parsed=YAML::Load(result.data["yaml"].toString().toStdString()); QCOMPARE(parsed["server"].as<std::string>(),std::string("new.test")); QCOMPARE(parsed["port"].as<int>(),0); QVERIFY(!parsed["tls"].as<bool>()); QVERIFY(!parsed["udp"].as<bool>()); QCOMPARE(parsed["uuid"].as<std::string>(),std::string("private-fixture")); QCOMPARE(parsed["reality-opts"]["public-key"].as<std::string>(),std::string("preserve-me"));
        result=patchYamlFields(result.data["yaml"].toString(),"nodes",{{"tls",QJsonValue(QJsonValue::Null)}}); QVERIFY(result.ok); QVERIFY(!YAML::Load(result.data["yaml"].toString().toStdString())["tls"]);
        result=patchYamlFields("name: Test\ntype: select\nproxies: [A, B]\nuse: [Remote]\nstrategy: round-robin\n","groups",{{"proxies","B\nA"}}); QVERIFY(result.ok); parsed=YAML::Load(result.data["yaml"].toString().toStdString()); QCOMPARE(parsed["proxies"][0].as<std::string>(),std::string("B")); QCOMPARE(parsed["use"][0].as<std::string>(),std::string("Remote")); QCOMPARE(parsed["strategy"].as<std::string>(),std::string("round-robin"));
        for (const auto& input:QStringList{"server: [PRIVATE_FIXTURE", "server: one\nserver: two", "x: 1\n---\nx: 2", "x: &loop [*loop]", "x: !custom PRIVATE_FIXTURE", "<<: {x: one}"}) { result=inspectYamlFields(input,"nodes"); QVERIFY(!result.ok); QVERIFY(!result.error.contains("PRIVATE_FIXTURE")); }
        result=inspectYamlFields("nameserver: {unexpected: kept}\nnameserver-policy: {example.test: https://dns.example/query}\n","dns"); QVERIFY(result.ok); QVERIFY(result.data["unsupported"].toArray().contains("nameserver")); result=patchYamlFields("nameserver: {unexpected: kept}\nnameserver-policy: {example.test: https://dns.example/query}\n","dns",{{"ipv6","false"}}); QVERIFY(result.ok); parsed=YAML::Load(result.data["yaml"].toString().toStdString()); QVERIFY(parsed["nameserver"].IsMap()); QVERIFY(parsed["nameserver-policy"].IsMap());
    }
    void sharedDraftQueuesEditsAndKeepsUnparseableAdvancedText() {
        auto* raw=new QPlainTextEdit; raw->setPlainText("name: Test\ntype: http\nserver: old.test\nport: 80\npassword: private-fixture\nnested: {keep: true}\n"); YamlFormEditor form("nodes",raw); form.resize(620,460); form.show(); QTRY_VERIFY(form.valid()); auto* server=form.findChild<QLineEdit*>("yamlField_server"); auto* port=form.findChild<QLineEdit*>("yamlField_port"); QCOMPARE(banapig::test::requireChild<QLineEdit>(&form,"yamlField_password")->echoMode(),QLineEdit::Password); server->setText("new.test"); port->setText("1080"); QTRY_VERIFY(form.valid()); auto parsed=YAML::Load(raw->toPlainText().toStdString()); QCOMPARE(parsed["server"].as<std::string>(),std::string("new.test")); QCOMPARE(parsed["port"].as<int>(),1080); QVERIFY(parsed["nested"]["keep"].as<bool>()); QCOMPARE(parsed["password"].as<std::string>(),std::string("private-fixture"));
        banapig::test::requireChild<QTabWidget>(&form,"yamlFormTabs")->setCurrentIndex(1); raw->setPlainText("server: [PRIVATE_FIXTURE"); QTRY_VERIFY(!form.busy()); QVERIFY(!form.valid()); QCOMPARE(raw->toPlainText(),QString("server: [PRIVATE_FIXTURE")); QVERIFY(!banapig::test::requireChild<QLabel>(&form,"yamlFormHint")->text().contains("PRIVATE_FIXTURE")); QCOMPARE(banapig::test::requireChild<QTabWidget>(&form,"yamlFormTabs")->currentIndex(),1);
        raw->setPlainText("name: Fixed\ntype: http\nserver: corrected.test\nport: 443"); QTRY_VERIFY(form.valid()); QCOMPARE(server->text(),QString("corrected.test"));
        const auto large=QString("name: Large\ntype: http\nblob: '")+QString(64000,'x')+"'\n"; raw->setPlainText(large); QTRY_VERIFY(form.valid()); banapig::test::requireChild<QTabWidget>(&form,"yamlFormTabs")->setCurrentIndex(0); server->setText(QString(3000,'y')); QTRY_VERIFY(banapig::test::requireChild<QPushButton>(&form,"undoUnappliedYamlFields")->isVisible()); QCOMPARE(raw->toPlainText(),large); QCOMPARE(server->text().size(),3000); QVERIFY(!form.valid()); banapig::test::requireChild<QPushButton>(&form,"undoUnappliedYamlFields")->click(); QTRY_VERIFY(form.valid()); QCOMPARE(raw->toPlainText(),large); QVERIFY(server->text().isEmpty());
    }
    void groupReferencesComplexOriginsAndLongSecretsRemainIntact() {
        auto* raw=new QPlainTextEdit; raw->setPlainText("name: Test\ntype: select\nproxies: [B, A]\nuse: [Remote]\nstrategy: round-robin\n"); YamlFormEditor group("groups",raw); group.resize(620,480); group.setReferenceOptions({"A","B","DIRECT"},{"Remote"}); group.show(); QTRY_VERIFY(group.valid()); auto* choices=group.findChild<QComboBox*>("yamlReference_proxies"); choices->setCurrentIndex(choices->findData("DIRECT")); banapig::test::requireChild<QPushButton>(&group,"addYamlReference_proxies")->click(); QTRY_VERIFY(group.valid()); auto parsed=YAML::Load(raw->toPlainText().toStdString()); QCOMPARE(parsed["proxies"].size(),size_t(3)); QCOMPARE(parsed["proxies"][2].as<std::string>(),std::string("DIRECT")); banapig::test::requireChild<QPushButton>(&group,"addYamlReference_proxies")->click(); QTest::qWait(200); parsed=YAML::Load(raw->toPlainText().toStdString()); QCOMPARE(parsed["proxies"].size(),size_t(3)); screenshot(&group,"group-common-fields");
        auto* dnsRaw=new QPlainTextEdit; dnsRaw->setPlainText("nameserver: {complex: kept}\nipv6: false\n"); YamlFormEditor dns("dns",dnsRaw); dns.setSourceFields({"nameserver"}); dns.show(); QTRY_VERIFY(dns.valid()); QCOMPARE(banapig::test::requireChild<QLabel>(&dns,"yamlOrigin_nameserver")->text(),QString("草稿覆盖")); QVERIFY(!banapig::test::requireChild<QPlainTextEdit>(&dns,"yamlField_nameserver")->isEnabled()); dns.setOverrideEnabled(false); QCOMPARE(banapig::test::requireChild<QLabel>(&dns,"yamlOrigin_nameserver")->text(),QString("草稿已填 · 覆盖关闭"));
        auto* privateRaw=new QPlainTextEdit; const auto secret=QString(9000,'p'); privateRaw->setPlainText("name: Private\ntype: http\nserver: old.test\nport: 443\npassword: '"+secret+"'\n"); YamlFormEditor node("nodes",privateRaw); node.show(); QTRY_VERIFY(node.valid()); auto* password=node.findChild<QLineEdit*>("yamlField_password"); QCOMPARE(password->text().size(),secret.size()); QVERIFY(password->isReadOnly()); QVERIFY(banapig::test::requireChild<QLineEdit>(&node,"yamlField_sni")->isVisible()); QVERIFY(!banapig::test::requireChild<QLineEdit>(&node,"yamlField_servername")->isVisible()); banapig::test::requireChild<QLineEdit>(&node,"yamlField_server")->setText("new.test"); QTRY_VERIFY(node.valid()); QCOMPARE(YAML::Load(privateRaw->toPlainText().toStdString())["password"].as<std::string>().size(),size_t(9000));
        auto* cancelledRaw=new QPlainTextEdit("name: Cancel\ntype: http\nserver: test\nport: 80"); QPointer<YamlFormEditor> cancelled=new YamlFormEditor("nodes",cancelledRaw); cancelledRaw->setPlainText("name: Changed\ntype: http"); delete cancelled; QVERIFY(cancelled.isNull()); QTest::qWait(200);
    }
    void formsStageOnceSaveFailureAndDnsOriginsStaleProtection() {
        QTemporaryDir data; auto platform=std::make_shared<FormsPlatform>(); ProfileStore store(data.path(),platform); QVERIFY(store.load().result.ok); Profile p; p.id=newId(); p.name="Forms"; p.sourceType="file"; p.dnsOverride="ipv6: false\nnameserver-policy: {example.test: https://dns.example/query}\n"; p.dnsOverrideEnabled=true;
        const QByteArray source="proxies: [{name: Leaf, type: http, server: 127.0.0.1, port: 9, username: fixture, password: fixture-private}]\nproxy-groups: [{name: Test, type: select, proxies: [Leaf, DIRECT]}]\ndns: {enable: true, nameserver: ['https://1.1.1.1/dns-query']}\nrules: ['MATCH,Test']\n"; const auto prepared=store.prepare(p,source,settings(),19090,QString(64,'a')); QVERIFY2(prepared.result.ok,qUtf8Printable(prepared.result.error)); QVERIFY(store.save(settings(),{prepared.profile}).ok); AppController controller(data.path(),true,nullptr,platform); QSignalSpy init(&controller,&AppController::initialized),finished(&controller,&AppController::operationFinished); controller.initialize(); QTRY_COMPARE(init.size(),1);
        QPointer<ProxyEditorDialog> parent=new ProxyEditorDialog(&controller,p.id); parent->show(); auto* nodes=parent->findChild<QListWidget*>("editableNodes"); QTRY_COMPARE(nodes->count(),1); nodes->setCurrentRow(0); parent->findChild<QPushButton*>("editProxyEntry")->click(); QPointer<QDialog> entry=parent->findChild<QDialog*>("proxyEntryDialog"); QVERIFY(entry); auto* form=entry->findChild<YamlFormEditor*>(); QTRY_VERIFY(form->valid()); form->findChild<QComboBox*>("yamlField_type")->setCurrentIndex(form->findChild<QComboBox*>("yamlField_type")->findData("socks5")); form->findChild<QLineEdit*>("yamlField_port")->setText("1080"); QTRY_VERIFY(form->valid()); screenshot(entry,"node-common-fields"); entry->findChild<QPushButton*>("acceptProxyEntry")->click(); QTRY_VERIFY(entry.isNull()); QVERIFY(controller.profiles()[0].proxyEdits.isEmpty()); auto* save=parent->findChild<QPushButton*>("saveProxyEdits"); QVERIFY(save->isEnabled()); platform->failSeal=true; save->click(); QTRY_COMPARE_WITH_TIMEOUT(finished.size(),1,15000); QVERIFY(!finished.last()[0].toBool()); QVERIFY(parent); platform->failSeal=false; save->click(); QTRY_COMPARE_WITH_TIMEOUT(finished.size(),2,15000); QVERIFY2(finished.last()[0].toBool(),qUtf8Printable(finished.last()[1].toString())); QTRY_VERIFY(parent.isNull()); const auto edited=YAML::Load(controller.profiles()[0].proxyEdits["nodes"].toObject()["Leaf"].toString().toStdString()); QCOMPARE(edited["password"].as<std::string>(),std::string("fixture-private")); QCOMPARE(edited["port"].as<int>(),1080);
        QPointer<DnsDialog> dns=new DnsDialog(&controller,p.id); dns->show(); auto* dnsForm=dns->findChild<YamlFormEditor*>(); QTRY_VERIFY(dnsForm->valid()); QTRY_COMPARE(dns->findChild<QLabel*>("yamlOrigin_nameserver")->text(),QString("沿用订阅")); QCOMPARE(dns->findChild<QLabel*>("yamlOrigin_ipv6")->text(),QString("草稿覆盖")); auto* upstream=dnsForm->findChild<QPlainTextEdit*>("yamlField_nameserver"); upstream->setPlainText("https://1.1.1.1/dns-query\nhttps://dns.google/dns-query"); QTRY_VERIFY(dnsForm->valid()); QTRY_COMPARE(dns->findChild<QLabel*>("yamlOrigin_nameserver")->text(),QString("草稿覆盖")); screenshot(dns,"dns-common-fields"); QVERIFY(dns->width()<=QGuiApplication::primaryScreen()->availableGeometry().width()); dns->resize(dns->minimumWidth(),400); QTest::qWait(50); QCOMPARE(dns->size(),QSize(dns->minimumWidth(),400)); auto* dnsSave=dns->findChild<QPushButton*>("saveDnsOverride"); QVERIFY(dns->rect().contains(QRect(dnsSave->mapTo(dns,QPoint()),dnsSave->size()))); screenshot(dns,"dns-compact"); dns->resize(640,500);
        QPointer<DnsDialog> stale=new DnsDialog(&controller,p.id); stale->show(); auto* staleForm=stale->findChild<YamlFormEditor*>(); QTRY_VERIFY(staleForm->valid()); auto* staleRaw=stale->findChild<QPlainTextEdit*>("dnsOverrideEditor"); staleRaw->setPlainText("ipv6: true"); QTRY_VERIFY(staleForm->valid()); dns->findChild<QPushButton*>("saveDnsOverride")->click(); QTRY_COMPARE_WITH_TIMEOUT(finished.size(),3,15000); QVERIFY2(finished.last()[0].toBool(),qUtf8Printable(finished.last()[1].toString())); QTRY_VERIFY(dns.isNull()); stale->findChild<QPushButton*>("saveDnsOverride")->click(); QTRY_COMPARE(finished.size(),4); QVERIFY(!finished.last()[0].toBool()); QVERIFY(stale); QCOMPARE(staleRaw->toPlainText(),QString("ipv6: true")); QVERIFY(stale->findChild<QLabel*>("dnsHint")->text().contains("已变化")); screenshot(stale,"dns-stale-draft"); stale->reject(); QCOMPARE(platform->writes,0);
        const auto final=YAML::Load(controller.profiles()[0].dnsOverride.toStdString()); QCOMPARE(final["nameserver"].size(),size_t(2)); QVERIFY(final["nameserver-policy"].IsMap()); QVERIFY(!controller.state().ready);
    }
};
QTEST_MAIN(YamlFormsTests)
#include "YamlFormsTests.moc"
