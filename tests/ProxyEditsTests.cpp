#include "TestPorts.h"
#include "common/Translation.h"
#include "UiTestHelpers.h"
#include <QScopeGuard>
#include <QTabWidget>
#include "domain/Validation.h"
#include <QTcpServer>
#include "app/AppController.h"
#include "domain/ProxyEdits.h"
#include "profile/ProxyImpact.h"
#include "profile/ProfileStore.h"
#include "common/AtomicFile.h"
#include "ui/ProxyEditorDialog.h"
#include "ui/NodeLinksEditor.h"
#include "ui/NodeLinksImportDialog.h"
#include "ui/ProxyRemovalDialog.h"
#include <QTableWidget>
#include "ui/WidgetStyle.h"
#include "ui/UiTheme.h"
#include <QDialogButtonBox>
#include <QJsonDocument>
#include <QtTest>
#include <QAction>
#include <QMenu>
#include <QTemporaryDir>
#include <QListWidget>
#include <QScrollBar>
#include <QPlainTextEdit>
#include <QLineEdit>
#include <QPushButton>
#include <QLabel>
#include "platform/GlobalHotkeys.h"
#include "profile/WebDavClient.h"
#include "profile/SubscriptionDownloader.h"
using namespace banapig;
class EditPlatform final:public PlatformServices {
public:
    bool failSeal=false; int writes=0;
    Result readProxy() override { return {true,{},{{"flags",1},{"server",""},{"bypass",""},{"pac",""}}}; }
    Result writeProxy(const QJsonObject&) override { ++writes; return Result::fail("prohibited"); }
    QJsonObject proxyTarget(int) const override { return {}; } bool proxyEnabled(const QJsonObject&) const override { return false; }
    Result autoStart(bool,const QString&) override { ++writes; return Result::fail("prohibited"); } Result readAutoStart(const QString&) override { return {true,{},{{"enabled",false}}}; }
    Result seal(const QByteArray& in,QByteArray& out) override { if (failSeal) return Result::fail("injected index failure"); out=in; return {}; } Result open(const QByteArray& in,QByteArray& out) override { out=in; return {}; }
    Result secureDirectory(const QString& path) override { return QDir().mkpath(path)?Result{}:Result::fail("mkdir"); } Result attachChild(qint64) override { return {}; } Result ownsTcpPort(qint64,int) override { return {true,{},{{"owned",true}}}; }
};
class ProxyEditsTests final:public QObject {
    Q_OBJECT
    const QByteArray source="proxies: [{name: Leaf, type: http, server: 127.0.0.1, port: 9}]\nproxy-groups: [{name: Test, type: select, proxies: [Leaf, DIRECT]}]\nrules: [\"MATCH,Test\"]\n";
    Settings settings() const { static const int isolatedPort=isolatedListenerPort(); Settings s; s.mixedPort=isolatedPort; s.startCore=false; s.corePath=QString(BANAPIG_SOURCE_DIR)+"/cores/mihomo.exe"; return s; }
    QJsonObject edits() const { return {{"nodes",QJsonObject{{"New","name: New\ntype: socks5\nserver: 127.0.0.1\nport: 9"}}},{"groups",QJsonObject{{"Test","name: Test\ntype: select\nproxies: [New, DIRECT]"}}},{"remove_nodes",QJsonArray{"Leaf"}}}; }
private slots:
    void styledFrameworkMenusHaveOneLanguageOwner(){
        const auto restore=qScopeGuard([]{Translation::instance().setLanguage("zh_CN");});
        auto& languages=Translation::instance();QVERIFY(languages.setLanguage("en"));
        WidgetStyle::install();UiTheme::install();QLineEdit input;input.setText("unchanged-%1 中文");input.selectAll();QSignalSpy edits(&input,&QLineEdit::textChanged);
        const auto output=qEnvironmentVariable("BANAPIG_UI_SCREENSHOTS");
        for(const auto& code:QStringList{"zh_CN","en","zh_CN","en"}){
            QVERIFY(languages.setLanguage(code));WidgetStyle::install();
            std::unique_ptr<QMenu> menu(input.createStandardContextMenu());QStringList labels;
            for(auto* action:menu->actions())labels.append(action->text());
            const auto text=labels.join(' ');QVERIFY(code=="en"?text.contains("Copy"):text.contains(QString::fromUtf8("复制")));
            if(code=="en")QVERIFY(!text.contains(QString::fromUtf8("复制")));
            QDialogButtonBox buttons(QDialogButtonBox::Save|QDialogButtonBox::Cancel);
            QCOMPARE(buttons.button(QDialogButtonBox::Save)->text(),code=="en"?QString("Save"):QString::fromUtf8("保存"));
            if(!output.isEmpty()){QDir().mkpath(output);input.show();menu->popup(QPoint(100,100));QCoreApplication::processEvents();QVERIFY(menu->grab().save(output+"/styled-edit-menu-"+code+".png"));menu->hide();}
        }
        QCOMPARE(input.text(),QString::fromUtf8("unchanged-%1 中文"));QVERIFY(input.hasSelectedText());QCOMPARE(edits.size(),0);
    }

    void initTestCase() { QVERIFY(Translation::instance().setLanguage("zh_CN"));WidgetStyle::install();UiTheme::install(); }
    void directoryLanguagePreservesModelSearchSelectionAndReceipts() {
        const auto restore=qScopeGuard([]{Translation::instance().setLanguage("zh_CN");UiTheme::setPreferences("system",100);});
        QTemporaryDir root;auto platform=std::make_shared<EditPlatform>();ProfileStore store(root.path(),platform);QVERIFY(store.load().result.ok);Profile profile;profile.id=newId();profile.name="用户配置";profile.sourceType="file";profile.proxyEdits=edits();profile.proxyEdits["dialers"]=QJsonObject{{"New","DIRECT"}};
        auto yaml=YAML::Load(source.toStdString());for(int i=0;i<40;++i)yaml["proxies"].push_back(YAML::Load(QString("{name: N%1, type: http, server: 127.0.0.1, port: 9}").arg(i,2,10,QChar('0')).toStdString()));
        const auto prepared=store.prepare(profile,QByteArray::fromStdString(YAML::Dump(yaml)),settings(),19090,QString(64,'a'));QVERIFY(prepared.result.ok);QVERIFY(store.save(settings(),{prepared.profile}).ok);
        AppController c(root.path(),true,nullptr,platform);QSignalSpy init(&c,&AppController::initialized),finished(&c,&AppController::operationFinished);c.initialize();QTRY_COMPARE(init.size(),1);
        ProxyEditorDialog dialog(&c,profile.id);dialog.setAttribute(Qt::WA_DeleteOnClose,false);dialog.resize(800,580);dialog.show();auto* nodes=banapig::test::requireChild<QListWidget>(&dialog,"editableNodes");QVERIFY(nodes);QTRY_COMPARE(nodes->count(),42);
        auto* search=banapig::test::requireChild<QLineEdit>(&dialog,"proxyEntrySearch");QVERIFY(search);search->setText("N");QListWidgetItem *edited=nullptr,*removed=nullptr;for(int i=0;i<nodes->count();++i){auto* item=nodes->item(i);if(item->data(Qt::UserRole).toString()=="New")edited=item;if(item->data(Qt::UserRole).toString()=="Leaf")removed=item;}QVERIFY(edited&&removed);nodes->setCurrentItem(edited);nodes->scrollToBottom();QCoreApplication::processEvents();const int scroll=nodes->verticalScrollBar()->value();QVERIFY(scroll>0);
        QSignalSpy resets(nodes->model(),&QAbstractItemModel::modelReset),selection(nodes,&QListWidget::currentRowChanged);auto* save=banapig::test::requireChild<QPushButton>(&dialog,"saveProxyEdits");QVERIFY(save);
        QVERIFY(Translation::instance().setLanguage("en"));QTRY_COMPARE(save->text(),QString("Save and validate"));QTRY_COMPARE(removed->data(Qt::AccessibleDescriptionRole).toString(),QString("Removed"));QCOMPARE(edited->data(Qt::AccessibleDescriptionRole).toString(),QString("Edited"));QCOMPARE(edited->data(Qt::UserRole+1).toInt(),1);QCOMPARE(removed->data(Qt::UserRole+1).toInt(),2);QCOMPARE(nodes->currentItem(),edited);QCOMPARE(search->text(),QString("N"));QCOMPARE(nodes->verticalScrollBar()->value(),scroll);QCOMPARE(resets.size(),0);QCOMPARE(selection.size(),0);QCOMPARE(finished.size(),0);QCOMPARE(platform->writes,0);QCOMPARE(c.profiles().first().proxyEdits,profile.proxyEdits);QVERIFY(dialog.windowTitle().contains(profile.name));
        const auto output=qEnvironmentVariable("BANAPIG_UI_SCREENSHOTS");if(!output.isEmpty()){QDir().mkpath(output);QVERIFY(dialog.grab().save(output+"/proxy-directory-en.png"));}
        auto* tabs=banapig::test::requireChild<QTabWidget>(&dialog,"proxyEditorTabs");QVERIFY(tabs);tabs->setCurrentIndex(1);search->clear();auto* groups=banapig::test::requireChild<QListWidget>(&dialog,"editableGroups");QVERIFY(groups);groups->setCurrentRow(0);auto* group=groups->currentItem();QVERIFY(group);
        QVERIFY(Translation::instance().setLanguage("zh_CN"));QTRY_COMPARE(tabs->tabText(1),QString("策略组"));QCOMPARE(tabs->currentIndex(),1);QCOMPARE(groups->currentItem(),group);QCOMPARE(resets.size(),0);
        auto* reset=banapig::test::requireChild<QAction>(&dialog,"resetProxyEdits");QVERIFY(reset);reset->trigger();auto* hint=banapig::test::requireChild<QLabel>(&dialog,"proxyEditorHint");QVERIFY(hint);QVERIFY(hint->text().contains("拨号链"));const auto chinese=hint->text();
        QVERIFY(Translation::instance().setLanguage("en"));QTRY_VERIFY(hint->text().contains("dialer overrides: 1"));QVERIFY(save->isEnabled());UiTheme::setPreferences("dark",120);dialog.resize(640,480);QCoreApplication::processEvents();QVERIFY(dialog.rect().contains(QRect(save->mapTo(&dialog,QPoint()),save->size())));if(!output.isEmpty())QVERIFY(dialog.grab().save(output+"/proxy-directory-en-dark-narrow.png"));
        platform->failSeal=true;save->click();QTRY_COMPARE_WITH_TIMEOUT(finished.size(),1,15000);QVERIFY(!finished.first()[0].toBool());const auto failure=hint->text();QVERIFY(!failure.isEmpty());QCOMPARE(c.profiles().first().proxyEdits,profile.proxyEdits);
        QVERIFY(Translation::instance().setLanguage("zh_CN"));QTRY_COMPARE(save->text(),QString("保存并校验"));QCOMPARE(hint->text(),failure);QVERIFY(save->isEnabled());QCOMPARE(platform->writes,0);
    }
    void linkImportLanguageKeepsPreviewAndRejectsStaleOrChangedInput(){
        const auto restore=qScopeGuard([]{Translation::instance().setLanguage("zh_CN");UiTheme::setPreferences("system",100);});
        QTemporaryDir root;auto platform=std::make_shared<EditPlatform>();AppController c(root.path(),true,nullptr,platform);QSignalSpy init(&c,&AppController::initialized),finished(&c,&AppController::operationFinished);c.initialize();QTRY_COMPARE(init.size(),1);
        const auto link=[](const QString& name){return "ss://"+QString::fromLatin1(QByteArray("aes-128-gcm:fixture-secret").toBase64())+"@127.0.0.1:19001#"+name;};
        bool current=true,available=true;int staged=0;QJsonObject imported;auto* editor=new NodeLinksEditor(&c);
        NodeLinksImportDialog dialog(editor,[&]{return current;},[&]{return available;},[&](const QJsonObject& definitions){++staged;imported=definitions;});dialog.setAttribute(Qt::WA_DeleteOnClose,false);dialog.show();dialog.resize(design::ShadowrocketStyle::textEditorWindow.minimumWidth,500);
        auto* check=banapig::test::requireChild<QPushButton>(editor,"checkNodeLinks");QVERIFY(check);auto* table=banapig::test::requireChild<QTableWidget>(editor,"nodeLinksPreview");QVERIFY(table);auto* stage=banapig::test::requireChild<QPushButton>(&dialog,"stageNodeLinks");QVERIFY(stage);auto* hint=banapig::test::requireChild<QLabel>(editor,"nodeLinksHint");QVERIFY(hint);
        editor->setText(link("Original"));check->click();QVERIFY(editor->checking());QVERIFY(Translation::instance().setLanguage("en"));QTRY_VERIFY(editor->ready());QTRY_COMPARE(stage->text(),QString("Add to draft"));QCOMPARE(table->rowCount(),1);table->selectRow(0);auto* item=table->item(0,0);QVERIFY(item);const auto definitions=editor->definitions();QSignalSpy changes(editor,&NodeLinksEditor::changed),resets(table->model(),&QAbstractItemModel::modelReset);
        QVERIFY(Translation::instance().setLanguage("zh_CN"));QTRY_COMPARE(check->text(),QString("检查链接"));QCOMPARE(editor->text(),link("Original"));QCOMPARE(editor->definitions(),definitions);QCOMPARE(table->item(0,0),item);QCOMPARE(table->currentRow(),0);QCOMPARE(changes.size(),0);QCOMPARE(resets.size(),0);
        QVERIFY(Translation::instance().setLanguage("en"));QTRY_COMPARE(table->horizontalHeaderItem(0)->text(),QString("Name"));QCOMPARE(changes.size(),0);QVERIFY(stage->isEnabled());
        const auto output=qEnvironmentVariable("BANAPIG_UI_SCREENSHOTS");if(!output.isEmpty()){QDir().mkpath(output);QVERIFY(dialog.grab().save(output+"/node-import-en.png"));}
        current=false;dialog.updateAvailability();QVERIFY(!stage->isEnabled());auto* feedback=banapig::test::requireChild<QLabel>(&dialog,"stageNodeLinksHint");QVERIFY(feedback);QVERIFY(feedback->text().startsWith("The source"));stage->click();QCOMPARE(staged,0);
        current=true;available=false;dialog.updateAvailability();QVERIFY(!stage->isEnabled());available=true;dialog.updateAvailability();
        editor->setText(link("Before"));check->click();editor->setText(link("After"));QVERIFY(Translation::instance().setLanguage("zh_CN"));QTRY_VERIFY(!editor->checking());QVERIFY(!editor->ready());QCOMPARE(table->rowCount(),0);QTRY_VERIFY(hint->text().contains("重新检查"));check->click();QTRY_VERIFY(editor->ready());QVERIFY(editor->definitions().contains("After"));
        UiTheme::setPreferences("dark",120);QVERIFY(Translation::instance().setLanguage("en"));QTRY_COMPARE(check->text(),QString("Check links"));QCOMPARE(dialog.width(),design::ShadowrocketStyle::textEditorWindow.minimumWidth);QVERIFY(dialog.rect().contains(QRect(stage->mapTo(&dialog,QPoint()),stage->size())));QVERIFY(table->height()>UiTheme::controlHeight()*3);if(!output.isEmpty())QVERIFY(dialog.grab().save(output+"/node-import-en-dark.png"));
        stage->click();QCOMPARE(staged,1);QVERIFY(imported.contains("After"));QVERIFY(c.profiles().isEmpty());QCOMPARE(finished.size(),0);QCOMPARE(platform->writes,0);
        NodeLinksEditor failed(&c);failed.setText("vless://fixture-secret@bad.invalid");auto* failedCheck=banapig::test::requireChild<QPushButton>(&failed,"checkNodeLinks");QVERIFY(failedCheck);failedCheck->click();QTRY_VERIFY(!failed.checking());QVERIFY(!failed.ready());auto* failedHint=banapig::test::requireChild<QLabel>(&failed,"nodeLinksHint");QVERIFY(failedHint);const auto reason=failedHint->text();QVERIFY(!reason.contains("fixture-secret"));QVERIFY(Translation::instance().setLanguage("zh_CN"));QTRY_COMPARE(failedCheck->text(),QString("检查链接"));QTRY_VERIFY(failedHint->text()!=reason);QVERIFY(!failedHint->text().contains("fixture-secret"));QVERIFY(Translation::instance().setLanguage("en"));QTRY_COMPARE(failedHint->text(),reason);QVERIFY(!failed.checking());QCOMPARE(failed.text(),QString("vless://fixture-secret@bad.invalid"));QCOMPARE(finished.size(),0);QCOMPARE(platform->writes,0);
    }
    void removalLanguageKeepsCachedReferencesAndFreshness(){
        const auto restore=qScopeGuard([]{Translation::instance().setLanguage("zh_CN");UiTheme::setPreferences("system",100);});
        bool current=true,available=true;int staged=0,currentReads=0,availableReads=0;
        ProxyRemovalDialog dialog("用户节点",true,[&]{++currentReads;return current;},[&]{++availableReads;return available;},[&]{++staged;});dialog.setAttribute(Qt::WA_DeleteOnClose,false);dialog.show();dialog.resize(design::ShadowrocketStyle::listEditorWindow.minimumWidth,500);
        QJsonArray references;for(int i=0;i<101;++i)references.append(QJsonObject{{"kind",i%3==0?"group":i%3==1?"dialer":"rule"},{"name",QString("Reference %1").arg(i)}});dialog.setImpact({true,{},{{"total",103},{"incomplete",true},{"references",references}}});
        auto* list=banapig::test::requireChild<QListWidget>(&dialog,"proxyRemovalReferences");QVERIFY(list);QCOMPARE(list->count(),100);list->setCurrentRow(99);list->scrollToBottom();QCoreApplication::processEvents();const int scroll=list->verticalScrollBar()->value(),beforeCurrent=currentReads,beforeAvailable=availableReads;auto* selected=list->currentItem();QVERIFY(selected);QSignalSpy resets(list->model(),&QAbstractItemModel::modelReset);
        auto* summary=banapig::test::requireChild<QLabel>(&dialog,"proxyRemovalSummary");QVERIFY(summary);auto* stage=banapig::test::requireChild<QPushButton>(&dialog,"stageProxyRemoval");QVERIFY(stage);QVERIFY(Translation::instance().setLanguage("en"));QTRY_COMPARE(stage->text(),QString("Add removal to draft"));QTRY_VERIFY(list->item(0)->text().startsWith("Group · "));QCOMPARE(list->currentItem(),selected);QCOMPARE(list->verticalScrollBar()->value(),scroll);QCOMPARE(currentReads,beforeCurrent);QCOMPARE(availableReads,beforeAvailable);QCOMPARE(resets.size(),0);QVERIFY(summary->text().contains("103"));QVERIFY(summary->text().contains("100"));QVERIFY(dialog.windowTitle().contains("用户节点"));
        const auto output=qEnvironmentVariable("BANAPIG_UI_SCREENSHOTS");if(!output.isEmpty()){QDir().mkpath(output);QVERIFY(dialog.grab().save(output+"/removal-en.png"));}UiTheme::setPreferences("dark",120);QCoreApplication::processEvents();QVERIFY(dialog.rect().contains(QRect(stage->mapTo(&dialog,QPoint()),stage->size())));list->scrollToBottom();QCoreApplication::processEvents();if(!output.isEmpty())QVERIFY(dialog.grab().save(output+"/removal-en-dark.png"));
        current=false;dialog.updateAvailability();QVERIFY(!stage->isEnabled());stage->click();QCOMPARE(staged,0);QVERIFY(Translation::instance().setLanguage("zh_CN"));QTRY_VERIFY(summary->text().contains("变化"));QCOMPARE(list->currentItem(),selected);
        current=true;available=false;dialog.updateAvailability();QVERIFY(!stage->isEnabled());available=true;dialog.updateAvailability();QVERIFY(stage->isEnabled());stage->click();QCOMPARE(staged,1);
        ProxyRemovalDialog failure("Node",false,[]{return true;},[]{return true;},[&]{++staged;});failure.setAttribute(Qt::WA_DeleteOnClose,false);failure.setImpact(Result::fail("fixture inspection failure"));auto* failedStage=banapig::test::requireChild<QPushButton>(&failure,"stageProxyRemoval");QVERIFY(failedStage);QVERIFY(!failedStage->isEnabled());QVERIFY(Translation::instance().setLanguage("en"));auto* failedSummary=banapig::test::requireChild<QLabel>(&failure,"proxyRemovalSummary");QVERIFY(failedSummary);QTRY_COMPARE(failedSummary->text(),QString("fixture inspection failure"));QCOMPARE(staged,1);
    }
    void impactsUseCurrentDraftAndBoundUncertainty() {
        const auto original=YAML::Load("proxies: [{name: Leaf, type: http, server: example.test, port: 80}, {name: Hop, type: http, server: example.test, port: 80, dialer-proxy: Leaf}]\nproxy-groups: [{name: Test, type: select, proxies: [Leaf, Leaf]}, {name: Outer, type: select, proxies: [Test]}]\n");
        const auto effective=YAML::Load("rules: ['MATCH,Leaf', 'DOMAIN,private.example,Test']");
        auto impact=inspectProxyReferences(original,effective,{},"Leaf"); QVERIFY(impact.ok); QCOMPARE(impact.data.value("total").toInt(),3); QVERIFY(!impact.data.value("incomplete").toBool());
        QJsonObject draft{{"groups",QJsonObject{{"Test","name: Test\ntype: select\nproxies: [DIRECT]"}}},{"dialers",QJsonObject{{"Hop",""}}}};
        impact=inspectProxyReferences(original,effective,draft,"Leaf"); QVERIFY(impact.ok); QCOMPARE(impact.data.value("total").toInt(),1);
        draft["nodes"]=QJsonObject{{"Leaf","password: private-fixture ["},{"Bad","password: [private-fixture"}};
        impact=inspectProxyReferences(original,effective,draft,"Leaf"); QVERIFY(impact.ok); QCOMPARE(impact.data.value("total").toInt(),1); QVERIFY(impact.data.value("incomplete").toBool()); QVERIFY(!QJsonDocument(impact.data).toJson().contains("private-fixture"));
        impact=inspectProxyReferences(original,effective,{},"Test"); QVERIFY(impact.ok); QCOMPARE(impact.data.value("total").toInt(),2); QVERIFY(!QJsonDocument(impact.data).toJson().contains("private.example"));
        auto withDynamic=YAML::Clone(original); withDynamic["proxy-providers"]["Remote"]["type"]="http";
        impact=inspectProxyReferences(withDynamic,YAML::Load("rules: ['AND,((NETWORK,TCP),(DST-PORT,443)),Leaf']"),{},"Leaf"); QVERIFY(impact.ok); QVERIFY(impact.data.value("incomplete").toBool());
        QJsonObject many; for (int i=0;i<130;++i) { const auto name="G"+QString::number(i); many[name]="name: "+name+"\ntype: select\nproxies: [Leaf]"; }
        impact=inspectProxyReferences(original,effective,{{"groups",many}},"Leaf"); QVERIFY(impact.ok); QCOMPARE(impact.data.value("total").toInt(),133); QCOMPARE(impact.data.value("references").toArray().size(),100);
        impact=inspectProxyReferences(original,effective,{{"dialers",QJsonObject{{"MissingOwner","Leaf"}}}},"Leaf"); QVERIFY(impact.ok); QVERIFY(impact.data.value("incomplete").toBool()); QCOMPARE(impact.data.value("total").toInt(),4);
        auto implicit=YAML::Clone(original); implicit["proxy-groups"][0]["include-all-proxies"]=true; impact=inspectProxyReferences(implicit,effective,{},"Leaf"); QVERIFY(impact.ok); QVERIFY(impact.data.value("incomplete").toBool());
        QVERIFY(!inspectProxyReferences(original,effective,{},"Missing").ok);
    }
    void removalCancellationFreshnessAndOutgoingOverride() {
        QTemporaryDir data; auto platform=std::make_shared<EditPlatform>(); ProfileStore store(data.path(),platform); QVERIFY(store.load().result.ok);
        Profile p; p.id=newId(); p.name="Impact"; p.sourceType="file"; p.proxyEdits={{"dialers",QJsonObject{{"Solo","DIRECT"}}}};
        const auto withSolo=source+"# isolated fixture\n"; auto yaml=YAML::Load(withSolo.toStdString()); yaml["proxies"].push_back(YAML::Load("{name: Solo, type: http, server: 127.0.0.1, port: 9}")); const auto input=QByteArray::fromStdString(YAML::Dump(yaml));
        const auto prepared=store.prepare(p,input,settings(),19090,QString(64,'a')); QVERIFY(prepared.result.ok); QVERIFY(store.save(settings(),{prepared.profile}).ok);
        AppController c(data.path(),true,nullptr,platform); QSignalSpy init(&c,&AppController::initialized),finished(&c,&AppController::operationFinished); c.initialize(); QTRY_COMPARE(init.size(),1);
        QPointer<ProxyEditorDialog> parent=new ProxyEditorDialog(&c,p.id); parent->show(); auto* nodes=parent->findChild<QListWidget*>("editableNodes"); QTRY_COMPARE(nodes->count(),2);
        const auto select=[nodes](const QString& name) { for (int i=0;i<nodes->count();++i) if (nodes->item(i)->data(Qt::UserRole).toString()==name) nodes->setCurrentRow(i); };
        select("Solo"); parent->findChild<QAction*>("removeProxyEntry")->trigger(); QPointer<QDialog> removal=parent->findChild<QDialog*>("proxyRemovalDialog"); QVERIFY(removal); QTRY_VERIFY(removal->findChild<QPushButton*>("stageProxyRemoval")->isEnabled()); QCOMPARE(removal->findChild<QListWidget*>("proxyRemovalReferences")->count(),0); QVERIFY(removal->findChild<QLabel*>("proxyRemovalBoundary")->text().contains("自身")); QTest::keyClick(removal,Qt::Key_Escape); QTRY_VERIFY(removal.isNull()); QVERIFY(!parent->findChild<QPushButton*>("saveProxyEdits")->isEnabled()); QCOMPARE(c.profiles()[0].proxyEdits,p.proxyEdits);
        parent->findChild<QAction*>("removeProxyEntry")->trigger(); removal=parent->findChild<QDialog*>("proxyRemovalDialog"); QTRY_VERIFY(removal->findChild<QPushButton*>("stageProxyRemoval")->isEnabled()); removal->findChild<QPushButton*>("stageProxyRemoval")->click(); QTRY_VERIFY(removal.isNull()); parent->findChild<QPushButton*>("saveProxyEdits")->click(); QTRY_COMPARE_WITH_TIMEOUT(finished.size(),1,15000); QVERIFY2(finished[0][0].toBool(),qUtf8Printable(finished[0][1].toString())); QTRY_VERIFY(parent.isNull()); QVERIFY(c.profiles()[0].proxyEdits.value("dialers").toObject().isEmpty()); QCOMPARE(c.profiles()[0].proxyEdits.value("remove_nodes").toArray(),QJsonArray{"Solo"});
        parent=new ProxyEditorDialog(&c,p.id); parent->show(); nodes=parent->findChild<QListWidget*>("editableNodes"); QTRY_COMPARE(nodes->count(),2); for (int i=0;i<nodes->count();++i) if (nodes->item(i)->data(Qt::UserRole).toString()=="Leaf") nodes->setCurrentRow(i);
        parent->findChild<QAction*>("removeProxyEntry")->trigger(); removal=parent->findChild<QDialog*>("proxyRemovalDialog"); QTRY_VERIFY(removal->findChild<QPushButton*>("stageProxyRemoval")->isEnabled()); c.updateProxyEdits(p.id,{}); QTRY_COMPARE_WITH_TIMEOUT(finished.size(),2,15000); QVERIFY(finished[1][0].toBool()); removal->findChild<QPushButton*>("stageProxyRemoval")->click(); QVERIFY(removal); QVERIFY(!removal->findChild<QPushButton*>("stageProxyRemoval")->isEnabled()); QVERIFY(removal->findChild<QLabel*>("proxyRemovalSummary")->text().contains("变化")); removal->reject(); QTRY_VERIFY(removal.isNull()); parent->reject(); QTRY_VERIFY(parent.isNull()); QVERIFY(c.profiles()[0].proxyEdits.isEmpty());
        const auto current=c.profiles()[0]; bool inspected=false; Result inspection; c.inspectProxyImpact(p.id,{},"Leaf",{{"candidate",current.candidate},{"active",current.active}},[&](Result result) { inspection=std::move(result); inspected=true; }); c.updateProxyEdits(p.id,{{"dialers",QJsonObject{{"Leaf","DIRECT"}}}}); QTRY_VERIFY(inspected); QVERIFY(!inspection.ok); QVERIFY(inspection.error.contains("变化")); QTRY_COMPARE_WITH_TIMEOUT(finished.size(),3,15000); QVERIFY(finished[2][0].toBool());
        bool done=false; c.inspectProxyImpact(p.id,{},"Leaf",{},[&](Result result) { QVERIFY(!result.ok); QVERIFY(result.error.contains("变化")); done=true; }); QVERIFY(done); QCOMPARE(platform->writes,0);
    }
    void finalGraphAndPersistence() {
        Profile p; p.proxyEdits=edits(); auto build=[&] { return ConfigBuilder::buildProfile(source,settings(),19090,QString(64,'a'),p); }; auto b=build(); QVERIFY2(b.result.ok,qUtf8Printable(b.result.error)); const auto yaml=YAML::Load(b.yaml.toStdString()); QCOMPARE(yaml["proxies"].size(),size_t(1)); QCOMPARE(yaml["proxies"][0]["name"].as<std::string>(),std::string("New"));
        p.proxyEdits={{"remove_nodes",QJsonArray{"Leaf"}}}; QVERIFY(!build().result.ok); p.proxyEdits={{"groups",QJsonObject{{"Test","name: Test\ntype: select\nproxies: [Other]"},{"Other","name: Other\ntype: select\nproxies: [Test]"}}}}; QVERIFY(build().result.error.contains("循环")); p.proxyEdits={{"groups",QJsonObject{{"Test","name: Test\ntype: select\nuse: [missing]"}}}}; QVERIFY(!build().result.ok);
        p.proxyEdits={{"nodes",QJsonObject{{"New","name: Other\ntype: http"}}}}; QVERIFY(!build().result.ok); p.proxyEdits={{"nodes",QJsonObject{{"New","name: New\ntype: http\nserver: example.test\nport: 80\nca-file: private-path"}}}}; b=build(); QVERIFY(!b.result.ok); QVERIFY(!b.result.error.contains("private-path")); p.proxyEdits={{"nodes",QJsonObject{{"New","name: New\ntype: http\nserver: secret-server\nport: [invalid"}}}}; b=build(); QVERIFY(!b.result.ok); QVERIFY(!b.result.error.contains("secret-server"));
        QVERIFY(!validateProxyEdits({{"nodes",QJsonObject{{"DIRECT","test"}}}}).ok); QVERIFY(!validateProxyEdits({{"nodes",QJsonObject{{"A","test"}}},{"remove_nodes",QJsonArray{"A"}}}).ok); QVERIFY(!validateProxyEdits({{"nodes",QJsonArray{}}}).ok);
        QTemporaryDir data; auto platform=std::make_shared<EditPlatform>(); ProfileStore store(data.path(),platform); QVERIFY(store.load().result.ok); p.id=newId(); p.sourceType="file"; p.name="Edit"; p.proxyEdits=edits(); const auto prepared=store.prepare(p,source,settings(),19090,QString(64,'a')); QVERIFY(prepared.result.ok); QVERIFY(store.save(settings(),{prepared.profile}).ok); const auto loaded=store.load(); QVERIFY(loaded.result.ok); QCOMPARE(loaded.profiles[0].proxyEdits,p.proxyEdits); QByteArray original; QVERIFY(readFile(store.versionRoot(p.id,prepared.version)+"/source.yaml",original).ok); QCOMPARE(original,source); auto old=p.toJson(); old.remove("proxy_edits"); QVERIFY(Profile::fromJson(old).proxyEdits.isEmpty());
    }
    void realCoreCandidateAndFailureRollback() {
        QTemporaryDir data; auto platform=std::make_shared<EditPlatform>(); ProfileStore store(data.path(),platform); QVERIFY(store.load().result.ok); Profile p; p.id=newId(); p.name="Live"; p.sourceType="file"; auto prepared=store.prepare(p,source,settings(),19090,QString(64,'a')); QVERIFY(prepared.result.ok); QVERIFY(store.save(settings(),{prepared.profile}).ok);
        AppController c(data.path(),true,nullptr,platform); QSignalSpy init(&c,&AppController::initialized),finished(&c,&AppController::operationFinished); c.initialize(); QTRY_COMPARE(init.size(),1); c.activateProfile(p.id); QTRY_COMPARE_WITH_TIMEOUT(finished.size(),1,15000); QVERIFY(finished[0][0].toBool()); const auto file=data.path()+"/next.yaml"; QVERIFY(writeAtomic(file,source+"# independent candidate\n").ok); c.importFile("",file,p.id); QTRY_COMPARE_WITH_TIMEOUT(finished.size(),2,15000); QVERIFY(finished[1][0].toBool()); const auto pending=c.profiles()[0].candidate;
        c.updateProxyEdits(p.id,edits()); QTRY_COMPARE_WITH_TIMEOUT(finished.size(),3,15000); QVERIFY2(finished[2][0].toBool(),qUtf8Printable(finished[2][1].toString())); QTRY_VERIFY(c.proxies().contains("New")); QVERIFY(!c.proxies().contains("Leaf")); QCOMPARE(c.proxies().value("Test").toObject().value("all").toArray(),QJsonArray({"New","DIRECT"})); QCOMPARE(c.profiles()[0].candidate,pending);
        QByteArray before; QVERIFY(readFile(data.path()+"/state.dat",before).ok); const auto pid=c.coreProcessId(); c.updateProxyEdits(p.id,{{"remove_nodes",QJsonArray{"Leaf"}}}); QTRY_COMPARE_WITH_TIMEOUT(finished.size(),4,15000); QVERIFY(!finished[3][0].toBool()); QCOMPARE(c.coreProcessId(),pid);
        platform->failSeal=true; c.updateProxyEdits(p.id,{}); QTRY_COMPARE_WITH_TIMEOUT(finished.size(),5,15000); QVERIFY(!finished[4][0].toBool()); QTRY_VERIFY(c.state().ready); QTRY_VERIFY(c.proxies().contains("New")); QVERIFY(!c.proxies().contains("Leaf")); QCOMPARE(c.profiles()[0].proxyEdits,edits()); QByteArray after; QVERIFY(readFile(data.path()+"/state.dat",after).ok); QCOMPARE(after,before); platform->failSeal=false;
        c.updateProxyEdits(p.id,{}); QTRY_COMPARE_WITH_TIMEOUT(finished.size(),6,15000); QVERIFY(finished[5][0].toBool()); QTRY_VERIFY(c.proxies().contains("Leaf")); QVERIFY(!c.proxies().contains("New")); QCOMPARE(c.profiles()[0].candidate,pending); QSignalSpy exit(&c,&AppController::exitReady); c.requestExit(); QTRY_COMPARE_WITH_TIMEOUT(exit.size(),1,10000); QCOMPARE(platform->writes,0);
    }
    void staleEditorDoesNotReplaceNewerEdits() {
        QTemporaryDir data; auto platform=std::make_shared<EditPlatform>(); ProfileStore store(data.path(),platform); QVERIFY(store.load().result.ok); Profile p; p.id=newId(); p.name="Stale"; p.sourceType="file"; p.proxyEdits=edits(); const auto prepared=store.prepare(p,source,settings(),19090,QString(64,'a')); QVERIFY(prepared.result.ok); QVERIFY(store.save(settings(),{prepared.profile}).ok); AppController c(data.path(),true,nullptr,platform); QSignalSpy init(&c,&AppController::initialized),finished(&c,&AppController::operationFinished); c.initialize(); QTRY_COMPARE(init.size(),1); QByteArray before,after; QVERIFY(readFile(data.path()+"/state.dat",before).ok); c.updateProxyEdits(p.id,{},QJsonObject{}); QCOMPARE(finished.size(),1); QVERIFY(!finished[0][0].toBool()); QVERIFY(finished[0][1].toString().contains("其他窗口")); QVERIFY(readFile(data.path()+"/state.dat",after).ok); QCOMPARE(after,before); QCOMPARE(c.profiles()[0].proxyEdits,p.proxyEdits);
    }
    // M2：搜索无匹配时不能谎称"此配置没有节点"。
    // M5：长列表必须逐像素滚动并固定行高（刷新时才不会跳顶、不必逐行重算）。
    void longListsUsePixelScrolling() {
        QTemporaryDir data; auto platform=std::make_shared<EditPlatform>(); ProfileStore store(data.path(),platform);
        QVERIFY(store.load().result.ok);
        Profile p; p.id=newId(); p.name="Scroll"; p.sourceType="file";
        QByteArray manyNodes="proxies: [";
        for (int i=0;i<120;++i) {
            if (i) manyNodes+=", ";
            manyNodes+=QStringLiteral("{name: N%1, type: http, server: 127.0.0.1, port: 9}").arg(i).toUtf8();
        }
        manyNodes+="]\nproxy-groups: [{name: Test, type: select, proxies: [DIRECT]}]\nrules: ['MATCH,DIRECT']\n";
        const auto prepared=store.prepare(p,manyNodes,settings(),19090,QString(64,'a'));
        QVERIFY(prepared.result.ok); QVERIFY(store.save(settings(),{prepared.profile}).ok); p=prepared.profile;
        AppController c(data.path(),true,nullptr,platform);
        QSignalSpy init(&c,&AppController::initialized); c.initialize(); QTRY_COMPARE(init.size(),1);
        QPointer<ProxyEditorDialog> d=new ProxyEditorDialog(&c,p.id); d->show();
        auto* nodes=d->findChild<QListWidget*>("editableNodes");
        auto* groups=d->findChild<QListWidget*>("editableGroups");
        QVERIFY(nodes && groups);
        for (auto* view : {nodes, groups}) {
            QCOMPARE(view->verticalScrollMode(), QAbstractItemView::ScrollPerPixel);
            QVERIFY(view->uniformItemSizes());
        }
        QTRY_VERIFY(nodes->count() >= 100);
        QVERIFY(nodes->verticalScrollBar()->maximum() > 0);
    }

    void filteredEmptyHintDistinguishesNoMatch() {
        QTemporaryDir data; auto platform=std::make_shared<EditPlatform>(); ProfileStore store(data.path(),platform);
        QVERIFY(store.load().result.ok);
        Profile p; p.id=newId(); p.name="Hint"; p.sourceType="file";
        const auto prepared=store.prepare(p,source,settings(),19090,QString(64,'a'));
        QVERIFY(prepared.result.ok); QVERIFY(store.save(settings(),{prepared.profile}).ok); p=prepared.profile;
        AppController c(data.path(),true,nullptr,platform);
        QSignalSpy init(&c,&AppController::initialized); c.initialize(); QTRY_COMPARE(init.size(),1);
        QPointer<ProxyEditorDialog> d=new ProxyEditorDialog(&c,p.id); d->show();
        auto* nodes=d->findChild<QListWidget*>("editableNodes"); QVERIFY(nodes);
        QTRY_VERIFY(nodes->count()>0);
        auto* search=d->findChild<QLineEdit*>("proxyEntrySearch"); QVERIFY(search);
        const auto baseline=nodes->property("emptyHint").toString();
        QVERIFY2(!baseline.contains(QStringLiteral("没有匹配")), "初始不应显示无匹配提示");
        search->setText(QStringLiteral("zzz-no-such-node"));
        QCoreApplication::processEvents();
        const auto noMatch=nodes->property("emptyHint").toString();
        QVERIFY2(noMatch.contains(QStringLiteral("没有匹配")), qPrintable(noMatch));
        QVERIFY2(!noMatch.contains(QStringLiteral("此配置没有节点")), "无匹配被说成了没有节点");
        search->clear();
        QCoreApplication::processEvents();
        QVERIFY(nodes->property("emptyHint").toString().isEmpty());
    }

    void draftErrorsCancelAndSave() {
        QTemporaryDir data; auto platform=std::make_shared<EditPlatform>(); ProfileStore store(data.path(),platform); QVERIFY(store.load().result.ok); Profile p; p.id=newId(); p.name="Draft"; p.sourceType="file"; auto prepared=store.prepare(p,source,settings(),19090,QString(64,'a')); QVERIFY(prepared.result.ok); QVERIFY(store.save(settings(),{prepared.profile}).ok); AppController c(data.path(),true,nullptr,platform); QSignalSpy init(&c,&AppController::initialized),finished(&c,&AppController::operationFinished); c.initialize(); QTRY_COMPARE(init.size(),1);
        QPointer<ProxyEditorDialog> d=new ProxyEditorDialog(&c,p.id); d->show(); auto* nodes=d->findChild<QListWidget*>("editableNodes"); QTRY_COMPARE(nodes->count(),1); const auto output=qEnvironmentVariable("BANAPIG_UI_SCREENSHOTS"); if (!output.isEmpty()) { QVERIFY(QDir().mkpath(output)); QVERIFY(d->grab().save(output+"/proxy-editor-with-nodes.png")); } auto* search=d->findChild<QLineEdit*>("proxyEntrySearch"); QVERIFY(search); search->setText("absent"); QVERIFY(nodes->item(0)->isHidden()); search->clear(); QVERIFY(!nodes->item(0)->isHidden()); auto* save=d->findChild<QPushButton*>("saveProxyEdits"); QVERIFY(!save->isEnabled()); nodes->setCurrentRow(0); d->findChild<QAction*>("removeProxyEntry")->trigger(); auto* removal=d->findChild<QDialog*>("proxyRemovalDialog"); QVERIFY(removal); auto* stageRemoval=removal->findChild<QPushButton*>("stageProxyRemoval"); QTRY_VERIFY(stageRemoval->isEnabled()); QVERIFY(!save->isEnabled()); QCOMPARE(removal->findChild<QListWidget*>("proxyRemovalReferences")->count(),1); QVERIFY(removal->findChild<QListWidget*>("proxyRemovalReferences")->item(0)->text().contains("Test")); if (!output.isEmpty()) { QVERIFY(QDir().mkpath(output)); QVERIFY(removal->grab().save(output+"/node-removal-impact.png")); } stageRemoval->click(); QTRY_VERIFY(d->findChild<QDialog*>("proxyRemovalDialog")==nullptr); QVERIFY(save->isEnabled()); save->click(); QTRY_COMPARE(finished.size(),1); QVERIFY(!finished[0][0].toBool()); QVERIFY(d); QVERIFY(d->findChild<QLabel*>("proxyEditorHint")->text().contains("引用")); d->findChild<QAction*>("resetProxyEdits")->trigger(); QVERIFY(!save->isEnabled());
        nodes->setCurrentRow(0); d->findChild<QPushButton*>("editProxyEntry")->click(); auto* editor=d->findChild<QDialog*>("proxyEntryDialog"); QVERIFY(editor); editor->findChild<QPlainTextEdit*>("proxyEntryYaml")->setPlainText("name: Leaf\ntype: socks5\nserver: 127.0.0.1\nport: 9"); QTRY_VERIFY(editor->findChild<QPushButton*>("acceptProxyEntry")->isEnabled()); editor->findChild<QPushButton*>("acceptProxyEntry")->click(); save->click(); QTRY_VERIFY_WITH_TIMEOUT(d.isNull(),15000); QVERIFY(finished.last()[0].toBool()); QVERIFY(!c.profiles()[0].proxyEdits.isEmpty()); d=new ProxyEditorDialog(&c,p.id); d->show(); QTRY_COMPARE(d->findChild<QListWidget*>("editableNodes")->count(),1); d->findChild<QAction*>("resetProxyEdits")->trigger(); d->reject(); QTRY_VERIFY(d.isNull()); QVERIFY(!c.profiles()[0].proxyEdits.isEmpty()); QCOMPARE(platform->writes,0);
    }

    // P3-B：「全部沿用订阅」不能把草稿里的拨号链覆盖静默清掉；提示必须点明拨号链，
    // 且重置后的草稿仍能保存（清空已保存的覆盖是合法且可落地的编辑）。
    void resetExplainsDialerOverridesAndStillSaves() {
        QTemporaryDir data; auto platform=std::make_shared<EditPlatform>(); ProfileStore store(data.path(),platform); QVERIFY(store.load().result.ok);
        Profile p; p.id=newId(); p.name="Reset"; p.sourceType="file"; p.proxyEdits={{"dialers",QJsonObject{{"Leaf","DIRECT"}}}};
        const auto prepared=store.prepare(p,source,settings(),19090,QString(64,'a')); QVERIFY(prepared.result.ok); QVERIFY(store.save(settings(),{prepared.profile}).ok);
        AppController c(data.path(),true,nullptr,platform); QSignalSpy init(&c,&AppController::initialized),finished(&c,&AppController::operationFinished); c.initialize(); QTRY_COMPARE(init.size(),1);
        QPointer<ProxyEditorDialog> d=new ProxyEditorDialog(&c,p.id); d->show();
        auto* nodes=d->findChild<QListWidget*>("editableNodes"); QVERIFY(nodes); QTRY_COMPARE(nodes->count(),1);
        auto* reset=d->findChild<QAction*>("resetProxyEdits"); QVERIFY(reset&&reset->isEnabled());
        auto* save=d->findChild<QPushButton*>("saveProxyEdits"); QVERIFY(save&&!save->isEnabled());
        reset->trigger();
        auto* hint=d->findChild<QLabel*>("proxyEditorHint"); QVERIFY(hint);
        QVERIFY2(hint->text().contains(QStringLiteral("拨号链")),qUtf8Printable(hint->text()));
        QVERIFY2(save->isEnabled(),"清空已保存的拨号链覆盖后必须允许保存");
        save->click(); QTRY_COMPARE_WITH_TIMEOUT(finished.size(),1,15000); QVERIFY2(finished[0][0].toBool(),qUtf8Printable(finished[0][1].toString()));
        QTRY_VERIFY(d.isNull()); QVERIFY(c.profiles()[0].proxyEdits.isEmpty()); QCOMPARE(platform->writes,0);
    }

    // P3-B：删除节点时，指向它的拨号链覆盖也要一起裁剪——否则保存会被内核校验拒绝
    // （"拨号链只能配置当前静态节点"），用户只看到一句难懂的失败。
    void removingANodeAlsoPrunesDialersPointingAtIt() {
        QTemporaryDir data; auto platform=std::make_shared<EditPlatform>(); ProfileStore store(data.path(),platform); QVERIFY(store.load().result.ok);
        const QByteArray graph="proxies: [{name: Leaf, type: http, server: 127.0.0.1, port: 9}, {name: Hop, type: http, server: 127.0.0.1, port: 9}]\nproxy-groups: [{name: Test, type: select, proxies: [Hop, DIRECT]}]\nrules: [\"MATCH,Test\"]\n";
        Profile p; p.id=newId(); p.name="Prune"; p.sourceType="file"; p.proxyEdits={{"dialers",QJsonObject{{"Hop","Leaf"}}}};
        const auto prepared=store.prepare(p,graph,settings(),19090,QString(64,'a')); QVERIFY(prepared.result.ok); QVERIFY(store.save(settings(),{prepared.profile}).ok);
        AppController c(data.path(),true,nullptr,platform); QSignalSpy init(&c,&AppController::initialized),finished(&c,&AppController::operationFinished); c.initialize(); QTRY_COMPARE(init.size(),1);
        QPointer<ProxyEditorDialog> d=new ProxyEditorDialog(&c,p.id); d->show();
        auto* nodes=d->findChild<QListWidget*>("editableNodes"); QVERIFY(nodes); QTRY_COMPARE(nodes->count(),2);
        for (int index=0;index<nodes->count();++index) if (nodes->item(index)->data(Qt::UserRole).toString()=="Leaf") nodes->setCurrentRow(index);
        d->findChild<QAction*>("removeProxyEntry")->trigger();
        auto* removal=d->findChild<QDialog*>("proxyRemovalDialog"); QVERIFY(removal);
        auto* stageRemoval=removal->findChild<QPushButton*>("stageProxyRemoval"); QTRY_VERIFY(stageRemoval->isEnabled());
        stageRemoval->click(); QTRY_VERIFY(d->findChild<QDialog*>("proxyRemovalDialog")==nullptr);
        auto* hint=d->findChild<QLabel*>("proxyEditorHint"); QVERIFY(hint);
        QVERIFY2(hint->text().contains(QStringLiteral("拨号链")),qUtf8Printable(hint->text()));
        auto* save=d->findChild<QPushButton*>("saveProxyEdits"); QVERIFY(save&&save->isEnabled());
        save->click(); QTRY_COMPARE_WITH_TIMEOUT(finished.size(),1,15000); QVERIFY2(finished[0][0].toBool(),qUtf8Printable(finished[0][1].toString()));
        QTRY_VERIFY(d.isNull());
        QCOMPARE(c.profiles()[0].proxyEdits.value("remove_nodes").toArray(),QJsonArray{"Leaf"});
        QVERIFY2(!c.profiles()[0].proxyEdits.contains("dialers"),"指向已移除节点的拨号链覆盖必须被裁剪");
        QCOMPARE(platform->writes,0);
    }
};
QTEST_MAIN(ProxyEditsTests)
#include "ProxyEditsTests.moc"
