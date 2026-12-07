#include "UiTestHelpers.h"
#include <QMessageBox>
#include <QTimer>
#include "domain/BackupPlanValue.h"
#include "app/AppController.h"
#include "domain/Validation.h"
#include "profile/BackupArchive.h"
#include "platform/PortableCrypto.h"
#include "common/AtomicFile.h"
#include "common/Translation.h"
#include <QComboBox>
#include "ui/BackupDialog.h"
#include "ui/ProfileTaskWindow.h"
#include "ui/TaskWorkspace.h"
#include "ui/TaskColumns.h"
#include "ui/FormLayout.h"
#include <QScrollArea>
#include <QScreen>
#include <QtTest>
#include <QTemporaryDir>
#include <QJsonDocument>
#include <QLineEdit>
#include <QPushButton>
#include <QPlainTextEdit>
#include <QFileInfo>
#include <QListWidget>
#include <QCheckBox>
#include <QDialog>
#include <QLabel>
#include <QScrollBar>
#include "ui/WidgetStyle.h"
#include "ui/UiTheme.h"
#include "ui/LocalBackupDialog.h"
#include "ui/BackupPlanEditor.h"
#include "ui/InlineTaskSection.h"
#include "ui/DialogDraftGuard.h"
#include "ui/SettingsDisclosure.h"
#include "ui/RemoteBackupDialog.h"
#include "profile/LocalBackup.h"
#include <QSpinBox>
#include <QTableWidget>
#include <QLayout>
#include <QHeaderView>
#include "platform/GlobalHotkeys.h"
#include "profile/WebDavClient.h"
#include "profile/SubscriptionDownloader.h"

using namespace banapig;
class BackupPlatform final : public PlatformServices {
public:
    int writes = 0, seals = 0, failSealAt = -1;
    Result readProxy() override { return {true, {}, {{"flags", 1}, {"server", ""}, {"bypass", ""}, {"pac", ""}}}; }
    Result writeProxy(const QJsonObject&) override { ++writes; return Result::fail("test must not write proxy"); }
    QJsonObject proxyTarget(int) const override { return {}; }
    bool proxyEnabled(const QJsonObject&) const override { return false; }
    Result autoStart(bool, const QString&) override { ++writes; return Result::fail("test must not write Run"); }
    Result readAutoStart(const QString&) override { return {true, {}, {{"enabled",false}}}; }
    Result seal(const QByteArray& plain, QByteArray& encrypted) override { if (++seals == failSealAt) return Result::fail("injected state commit failure"); encrypted = "sealed:" + plain.toBase64(); return {}; }
    Result open(const QByteArray& encrypted, QByteArray& plain) override { if (!encrypted.startsWith("sealed:")) return Result::fail("invalid index"); plain = QByteArray::fromBase64(encrypted.mid(7)); return {}; }
    Result secureDirectory(const QString& path) override { return QDir().mkpath(path) ? Result{} : Result::fail("mkdir"); }
    Result attachChild(qint64) override { return {}; }
    Result ownsTcpPort(qint64, int) override { return {true, {}, {{"owned",true}}}; }
};
class BackupTests : public QObject {
    Q_OBJECT
    const QString password = "controlled-backup-password";
    const QByteArray yaml = "proxies: [{name: Sample, type: ss, server: example.test, port: 443, cipher: aes-128-gcm, password: node-private-secret}]\nproxy-groups: [{name: Test, type: select, proxies: [Sample]}]\nrules: [\"MATCH,Test\"]\n";
    Profile seed(ProfileStore& store) {
        Profile profile; profile.id = newId(); profile.name = "Backup sample"; profile.sourceType = "url"; profile.source = "https://example.invalid/sub?token=subscription-private-token"; profile.customRules = {"DOMAIN-SUFFIX,example.test,DIRECT"}; profile.autoUpdate = true;
        profile.proxyEdits={{"nodes",QJsonObject{{"Extra","name: Extra\ntype: http\nserver: example.test\nport: 443\npassword: edited-private-secret"}}}};
        auto prepared = store.prepare(profile, yaml, Settings{}, 19090, QString(64,'a')); if (!prepared.result.ok) return {};
        profile = prepared.profile; profile.active = profile.candidate;
        auto next = store.prepare(profile, yaml + "# candidate\n", Settings{}, 19091, QString(64,'b')); return next.profile;
    }
private slots:
    void init(){QVERIFY(Translation::instance().setLanguage("zh_CN"));}
    void planLanguageRetainsCredentialsAndConfirmationDraft() {
        QTemporaryDir data;auto platform=std::make_shared<BackupPlatform>();AppController c(data.path(),true,nullptr,platform);
        QSignalSpy initialized(&c,&AppController::initialized);c.initialize();QTRY_COMPARE(initialized.size(),1);
        QSignalSpy operations(&c,&AppController::operationFinished);
        for(auto kind:{BackupPlanEditor::Kind::Local,BackupPlanEditor::Kind::Remote}){
            const bool remote=kind==BackupPlanEditor::Kind::Remote;
            auto* editor=new BackupPlanEditor(&c,kind);editor->useConfirmationWindow();editor->show();editor->resize(editor->minimumWidth(),editor->sizeHint().height());
            auto* secret=editor->findChild<QLineEdit*>(remote?"remoteBackupPassword":"localBackupPassword");
            auto* confirm=editor->findChild<QLineEdit*>(remote?"remoteBackupConfirm":"localBackupConfirm");
            secret->setText(password);confirm->setText(password);
            auto* hours=editor->findChild<QSpinBox*>(remote?"remoteBackupHours":"localBackupHours");hours->setValue(17);
            auto* route=editor->findChild<QComboBox*>("webDavRoute");if(route)route->setCurrentIndex(route->findData("core"));
            QSignalSpy edits(secret,&QLineEdit::textChanged),period(hours,&QSpinBox::valueChanged);
            const int seals=platform->seals;
            QVERIFY(Translation::instance().setLanguage("en"));QCoreApplication::processEvents();
            QCOMPARE(editor->windowTitle(),remote?QString("WebDAV backup plan"):QString("Local backup plan"));
            QCOMPARE(hours->suffix(),QString(" hours"));QCOMPARE(hours->value(),17);QCOMPARE(secret->text(),password);QCOMPARE(confirm->text(),password);
            QCOMPARE(edits.count(),0);QCOMPARE(period.count(),0);if(route)QCOMPARE(route->currentData().toString(),QString("core"));
            UiTheme::setPreferences(remote?"dark":"light",remote?120:100);
            const auto labelsFit=[editor]{
                for(auto* form:editor->findChildren<QFormLayout*>())for(int row=0;row<form->rowCount();++row){
                    auto* item=form->itemAt(row,QFormLayout::LabelRole);auto* label=item?qobject_cast<QLabel*>(item->widget()):nullptr;
                    if(!label||!label->isVisibleTo(editor))continue;
                    if(label->height()<label->heightForWidth(label->width()))return false;
                    for(auto* ancestor=label->parentWidget();ancestor&&ancestor!=editor;ancestor=ancestor->parentWidget())
                        if(!ancestor->rect().contains(QRect(label->mapTo(ancestor,QPoint()),label->size())))return false;
                    if(auto* next=form->itemAt(row+1,QFormLayout::LabelRole);next&&next->widget()&&next->widget()->isVisibleTo(editor))
                        if(label->geometry().bottom()>=next->widget()->geometry().top())return false;
                }
                for(auto* field:editor->findChildren<QLineEdit*>())if(field->isVisibleTo(editor))
                    for(auto* ancestor=field->parentWidget();ancestor;ancestor=ancestor->parentWidget()){
                        if(!ancestor->rect().contains(QRect(field->mapTo(ancestor,QPoint()),field->size())))return false;
                        if(ancestor==editor)break;
                    }
                return true;
            };
            QTest::qWait(200);
            if(!labelsFit()){
                for(auto* widget:editor->findChildren<QWidget*>())if(widget->objectName()=="taskColumns"||widget->objectName()=="taskSection")
                    qWarning()<<widget->objectName()<<widget->geometry()<<widget->minimumSizeHint()<<widget->sizeHint()<<widget->heightForWidth(widget->width())<<"layout"<<widget->layout()->totalHeightForWidth(widget->width());
                for(auto* form:editor->findChildren<QFormLayout*>())for(int row=0;row<form->rowCount();++row){
                    auto* item=form->itemAt(row,QFormLayout::LabelRole);auto* label=item?qobject_cast<QLabel*>(item->widget()):nullptr;
                    if(label&&label->isVisibleTo(editor))qWarning()<<label->text()<<label->geometry()<<label->heightForWidth(label->width())<<"form"<<form->geometry()<<form->heightForWidth(form->geometry().width());
                }
                if(const auto out=qEnvironmentVariable("BANAPIG_UI_SCREENSHOTS");!out.isEmpty()){QDir().mkpath(out);editor->grab().save(out+"/failed-plan.png");}
            }
            QTRY_VERIFY(labelsFit());
            if(const auto out=qEnvironmentVariable("BANAPIG_UI_SCREENSHOTS");!out.isEmpty()){
                QDir().mkpath(out);QCoreApplication::processEvents();
                QVERIFY(editor->grab().save(out+(remote?"/remote-plan-en-dark.png":"/local-plan-en.png")));
            }
            QVERIFY(Translation::instance().setLanguage("zh_CN"));QCoreApplication::processEvents();
            QCOMPARE(hours->suffix(),QString::fromUtf8(" 小时"));QCOMPARE(secret->text(),password);QCOMPARE(edits.count(),0);QCOMPARE(period.count(),0);
            QCOMPARE(platform->seals,seals);QCOMPARE(operations.count(),0);QCOMPARE(platform->writes,0);
            editor->resize(editor->width(),qMax(editor->minimumHeight(),editor->height()-UiTheme::Spacing6));
            const auto manualSize=editor->size();QTest::qWait(30);QCOMPARE(editor->size(),manualSize);
            delete editor;UiTheme::setPreferences("light",100);
        }
    }
    void typedPlanPreservesExpectedFieldsAndCredentialSlots() {
        using Kind=BackupPlanValue::Kind;
        const QJsonObject local{{"interval_hours",24},{"retain",7},{"password","local-backup-secret"}};
        auto value=BackupPlanValue::fromJson(Kind::Local,local);
        QCOMPARE(value.toJson(),local);QVERIFY(!value.present.contains("enabled"));
        QVERIFY(value.accountPassword.isEmpty());QCOMPARE(value.backupPassword,QString("local-backup-secret"));
        auto scheduled=local;scheduled["last_success_utc"]="2026-12-01T00:00:00Z";scheduled["next_due_utc"]="2026-12-02T00:00:00Z";
        QVERIFY(value==BackupPlanValue::fromJson(Kind::Local,scheduled));
        QCOMPARE(BackupPlanValue::fromJson(Kind::Local,scheduled).toJson(),local);
        value.complete=true;value.enabled=true;QVERIFY(value.toJson().contains("before_changes"));
        QVERIFY(value.toJson().value("enabled").toBool());QVERIFY(validateLocalBackup(value.toJson()).ok);
        const QJsonObject remote{{"enabled",true},{"interval_hours",24},{"url","https://backup.example.test/store/"},{"username","operator"},{"password","account-secret"},{"backup_password","archive-secret"},{"route","direct"},{"allow_private",false}};
        const auto remoteValue=BackupPlanValue::fromJson(Kind::Remote,remote);
        QCOMPARE(remoteValue.toJson(),remote);QCOMPARE(remoteValue.accountPassword,QString("account-secret"));QCOMPARE(remoteValue.backupPassword,QString("archive-secret"));
        QVERIFY(!(value==remoteValue));QVERIFY(!remoteValue.toJson().contains("retain"));
        auto changed=remoteValue;changed.backupPassword="different-archive-secret";QVERIFY(!(changed==remoteValue));
        BackupPlanValue clear;QVERIFY(clear.toJson().isEmpty());QVERIFY(BackupPlanValue::fromJson(Kind::Remote,{}).toJson().isEmpty());
    }
    void automaticPlanRunsWithoutGuiAndBacksOffOnFailure() {
        QTemporaryDir data; auto platform=std::make_shared<BackupPlatform>(); ProfileStore store(data.path(),platform); QVERIFY(store.load().result.ok);
        Settings settings; settings.startCore=false;
        settings.localBackup={{"enabled",true},{"before_changes",false},{"interval_hours",1},{"retain",2},{"password",password},{"next_due_utc",QDateTime::currentDateTimeUtc().addSecs(-60).toString(Qt::ISODate)}};
        QVERIFY(store.save(settings,{}).ok);
        AppController c(data.path(),false,nullptr,platform); QSignalSpy init(&c,&AppController::initialized); c.initialize(); QTRY_COMPARE(init.size(),1);
        auto* timer=c.findChild<QTimer*>("localBackupTimer"); QVERIFY(timer); QVERIFY(timer->isActive());
        QVERIFY(writeAtomic(data.path()+"/backups",QByteArray("block-directory")).ok);
        QVERIFY(QMetaObject::invokeMethod(timer,"timeout",Qt::DirectConnection)); QTRY_VERIFY(!c.state().busy);
        QVERIFY(!c.state().lastError.isEmpty()); const auto count=c.diagnostics()->lines().size(); QVERIFY(count>0);
        QVERIFY(QMetaObject::invokeMethod(timer,"timeout",Qt::DirectConnection)); QTest::qWait(60); QCOMPARE(c.diagnostics()->lines().size(),count);
        QVERIFY(QFile::remove(data.path()+"/backups")); c.startLocalBackup(); QTRY_VERIFY_WITH_TIMEOUT(!c.state().busy,10000);
        QVERIFY(c.settings().localBackup.contains("last_success_utc")); QVERIFY(!LocalBackup::due(c.settings().localBackup,QDateTime::currentDateTimeUtc()));
        QCOMPARE(LocalBackup::list(store).data.value("rows").toArray().size(),1);
        // A successful archive with a failed index commit must keep the archive and back off too.
        platform->failSealAt=platform->seals+1; c.startLocalBackup(); QTRY_VERIFY_WITH_TIMEOUT(!c.state().busy,10000);
        QVERIFY(c.state().lastError.contains("计划状态保存失败")); QCOMPARE(LocalBackup::list(store).data.value("rows").toArray().size(),2);
        auto& dueSettings=const_cast<Settings&>(c.settings()); dueSettings.localBackup["next_due_utc"]=QDateTime::currentDateTimeUtc().addSecs(-60).toString(Qt::ISODate);
        const auto failedSeals=platform->seals; QVERIFY(QMetaObject::invokeMethod(timer,"timeout",Qt::DirectConnection)); QTest::qWait(60); QCOMPARE(platform->seals,failedSeals);
        platform->failSealAt=-1; c.startLocalBackup(); QTRY_VERIFY_WITH_TIMEOUT(!c.state().busy,10000); QVERIFY(c.state().lastError.isEmpty());
        QCOMPARE(LocalBackup::list(store).data.value("rows").toArray().size(),2); QCOMPARE(platform->writes,0); QVERIFY(c.findChildren<QWidget*>().isEmpty());
    }
    void localPlanValidationAndOwnedRetention() {
        QTemporaryDir data; auto platform=std::make_shared<BackupPlatform>(); ProfileStore store(data.path(),platform);
        QVERIFY(store.load().result.ok); const auto profile=seed(store);
        Settings settings; settings.localBackup={{"enabled",true},{"before_changes",true},{"interval_hours",24},{"retain",2},{"password",password}};
        QVERIFY(validateLocalBackup(settings.localBackup).ok);
        const auto now=QDateTime::currentDateTimeUtc(); QVERIFY(LocalBackup::due(settings.localBackup,now));
        auto future=settings.localBackup; future["next_due_utc"]=now.addSecs(100).toString(Qt::ISODate); QVERIFY(!LocalBackup::due(future,now));
        auto invalid=settings.localBackup; invalid["retain"]=1.5; QVERIFY(!validateLocalBackup(invalid).ok);
        invalid=settings.localBackup; invalid["interval_hours"]="24"; QVERIFY(!validateLocalBackup(invalid).ok);
        invalid=settings.localBackup; invalid["enabled"]=1; QVERIFY(!validateLocalBackup(invalid).ok);
        invalid=settings.localBackup; invalid["password"]="short"; QVERIFY(!validateLocalBackup(invalid).ok);
        QStringList created; for (int i=0;i<3;++i) { const auto result=LocalBackup::create(store,settings,{profile},"manual"); QVERIFY(result.ok); created.append(result.data.value("path").toString()); QTest::qWait(2); }
        auto listed=LocalBackup::list(store); QVERIFY(listed.ok); QCOMPARE(listed.data.value("rows").toArray().size(),2); QCOMPARE(listed.data.value("rows").toArray().first().toObject().value("path").toString(),created.last()); QVERIFY(!QFileInfo::exists(created.first()));
        const auto corrupt=listed.data.value("rows").toArray().first().toObject().value("path").toString();
        QVERIFY(writeAtomic(corrupt,"damaged").ok);
        const auto foreign=data.path()+"/backups/local/unrelated.banapigbackup"; QVERIFY(writeAtomic(foreign,"keep-foreign").ok);
        settings.localBackup["retain"]=1;
        const auto fresh=LocalBackup::create(store,settings,{profile},"before-change"); QVERIFY(fresh.ok);
        QVERIFY(QFileInfo::exists(corrupt)); QByteArray foreignBytes; QVERIFY(readFile(foreign,foreignBytes).ok); QCOMPARE(foreignBytes,QByteArray("keep-foreign"));
        listed=LocalBackup::list(store); int valid=0,broken=0;
        for (const auto& item:listed.data.value("rows").toArray()) item.toObject().value("valid").toBool()?++valid:++broken;
        QCOMPARE(valid,1); QCOMPARE(broken,1);
        QByteArray encrypted,plain; QVERIFY(readFile(fresh.data.value("path").toString(),encrypted).ok); QVERIFY(openPortable(encrypted,password,plain).ok);
        QVERIFY(QJsonDocument::fromJson(plain).object().value("settings").toObject().value("local_backup").toObject().isEmpty());
        QVERIFY(QFile::remove(store.versionRoot(profile.id,profile.candidate)+"/source.yaml"));
        QVERIFY(!LocalBackup::create(store,settings,{profile},"manual").ok);
        QCOMPARE(LocalBackup::list(store).data.value("rows").toArray().size(),2); QCOMPARE(platform->writes,0);
    }
    void changeProtectionFailureStopsDeleteAndRestoreKeepsPlan() {
        QTemporaryDir data; auto platform=std::make_shared<BackupPlatform>(); ProfileStore store(data.path(),platform);
        QVERIFY(store.load().result.ok); const auto profile=seed(store);
        Settings settings; settings.startCore=false; settings.localBackup={{"enabled",true},{"before_changes",true},{"interval_hours",24},{"retain",7},{"password",password}};
        QVERIFY(store.save(settings,{profile}).ok);
        AppController c(data.path(),true,nullptr,platform); QSignalSpy init(&c,&AppController::initialized),finished(&c,&AppController::operationFinished);
        c.initialize(); QTRY_COMPARE(init.size(),1);
        QByteArray before,source; QVERIFY(readFile(data.path()+"/state.dat",before).ok);
        const auto sourcePath=store.versionRoot(profile.id,profile.candidate)+"/source.yaml"; QVERIFY(readFile(sourcePath,source).ok); QVERIFY(QFile::remove(sourcePath));
        c.deleteProfile(profile.id); QTRY_COMPARE_WITH_TIMEOUT(finished.size(),1,15000); QVERIFY(!finished.last()[0].toBool()); QCOMPARE(c.profiles().size(),1);
        QByteArray after; QVERIFY(readFile(data.path()+"/state.dat",after).ok); QCOMPARE(after,before);
        QVERIFY(writeAtomic(sourcePath,source).ok); c.deleteProfile(profile.id); QTRY_COMPARE_WITH_TIMEOUT(finished.size(),2,15000); QVERIFY(finished.last()[0].toBool()); QVERIFY(c.profiles().isEmpty());
        const auto row=LocalBackup::list(store).data.value("rows").toArray().first().toObject();
        const auto preview=BackupArchive::inspect(row.value("path").toString(),password); QVERIFY(preview.ok);
        const auto restored=BackupArchive::prepareRestore(store,platform,c.settings(),{},row.value("path").toString(),password,preview.data.value("sha256").toString(),true);
        QVERIFY(restored.snapshot.result.ok); QCOMPARE(restored.snapshot.settings.localBackup,c.settings().localBackup); QCOMPARE(platform->writes,0);
    }
    void planDraftObservationAndReceiptOwnership() {
        QTemporaryDir data;auto platform=std::make_shared<BackupPlatform>();AppController c(data.path(),true,nullptr,platform);
        QSignalSpy init(&c,&AppController::initialized);c.initialize();QTRY_COMPARE(init.size(),1);
        InlineTaskSection host("本地快照","local-backup-plan",[&]{return new BackupPlanEditor(&c,BackupPlanEditor::Kind::Local);});host.show();
        auto* editor=qobject_cast<BackupPlanEditor*>(host.revealEditor());QVERIFY(editor);
        auto* secret=editor->findChild<QLineEdit*>("localBackupPassword");auto* confirm=editor->findChild<QLineEdit*>("localBackupConfirm");
        auto* save=editor->findChild<QPushButton*>("saveLocalBackupSettings");auto* discard=editor->findChild<QPushButton*>("discardBackupPlan");
        auto* hours=editor->findChild<QSpinBox*>("localBackupHours");auto* disclosure=editor->findChild<SettingsDisclosure*>();
        secret->setText(password);confirm->setText(password);disclosure->setExpanded(true);QVERIFY(save->isEnabled());save->click();
        QVERIFY(DialogDraftGuard::hasPending(editor));QVERIFY(!disclosure->setExpanded(false));QVERIFY(disclosure->isExpanded());banapig::test::deliverReceiptFixture(c,true,"unrelated",OperationId::SettingsApply);
        QVERIFY(DialogDraftGuard::hasPending(editor));QTRY_COMPARE(c.settings().localBackup.value("password").toString(),password);
        QTRY_VERIFY(!DialogDraftGuard::hasPending(editor));QCOMPARE(host.revealEditor(),editor);
        auto current=c.settings().localBackup;current["interval_hours"]=12;c.updateLocalBackupConfig(current,c.settings().localBackup);
        QTRY_COMPARE(hours->value(),12);
        hours->setValue(13);current=c.settings().localBackup;current["interval_hours"]=14;c.updateLocalBackupConfig(current,c.settings().localBackup);
        QTRY_COMPARE(c.settings().localBackup.value("interval_hours").toInt(),14);QCOMPARE(hours->value(),13);QVERIFY(!save->isEnabled());
        QCOMPARE(discard->text(),QString("载入新值"));discard->click();QCOMPARE(hours->value(),14);QVERIFY(!QApplication::activeModalWidget());
        disclosure->setExpanded(true);confirm->setText("different-confirmation");QVERIFY(DialogDraftGuard::hasDrafts(editor));
        disclosure->setExpanded(false);QCOMPARE(confirm->text(),QString("different-confirmation"));
        discard->click();QCOMPARE(confirm->text(),password);QVERIFY(!DialogDraftGuard::hasDrafts(editor));
        QVERIFY(!c.diagnostics()->lines().join('\n').contains(password));QCOMPARE(platform->writes,0);
    }
    void localBackupEditorFailureRetryAndManualRun() {
        QTemporaryDir data; auto platform=std::make_shared<BackupPlatform>(); ProfileStore store(data.path(),platform); QVERIFY(store.load().result.ok);
        Settings settings; settings.startCore=false; QVERIFY(store.save(settings,{}).ok);
        AppController c(data.path(),true,nullptr,platform); QSignalSpy init(&c,&AppController::initialized),finished(&c,&AppController::operationFinished); c.initialize(); QTRY_COMPARE(init.size(),1);
        QPointer<BackupPlanEditor> dialog=new BackupPlanEditor(&c,BackupPlanEditor::Kind::Local); dialog->show();
        auto* save=dialog->findChild<QPushButton*>("saveLocalBackupSettings"); auto* edit=dialog->findChild<QLineEdit*>("localBackupPassword");
        QCOMPARE(edit->echoMode(),QLineEdit::Password); edit->setText(password); dialog->findChild<QLineEdit*>("localBackupConfirm")->setText(password);
        QTRY_VERIFY(save->isEnabled()); platform->failSealAt=platform->seals+1; save->click(); QTRY_COMPARE(finished.size(),1); QVERIFY(!finished.last()[0].toBool()); QVERIFY(dialog); QCOMPARE(edit->text(),password); QVERIFY(c.settings().localBackup.isEmpty());
        platform->failSealAt=-1; save->click(); QTRY_COMPARE(finished.size(),2); QVERIFY(finished.last()[0].toBool()); QVERIFY(!c.settings().localBackup.isEmpty());
        auto* run=dialog->findChild<QPushButton*>("runLocalBackup"); QTRY_VERIFY(run->isEnabled()); run->click(); QTRY_COMPARE_WITH_TIMEOUT(finished.size(),3,15000); QVERIFY(finished.last()[0].toBool());
        QPointer<LocalBackupDialog> history=new LocalBackupDialog(&c);history->show();
        QVERIFY(!history->findChild<QLineEdit*>());
        QTRY_COMPARE(history->findChild<QTableWidget*>("localBackupFiles")->rowCount(),1);
        auto* historyTable=history->findChild<QTableWidget*>("localBackupFiles");historyTable->selectRow(0);
        const QPersistentModelIndex selected(historyTable->model()->index(0,0));QSignalSpy reset(historyTable->model(),&QAbstractItemModel::modelReset);
        const auto path=historyTable->item(0,0)->data(Qt::UserRole);
        QVERIFY(Translation::instance().setLanguage("en"));QCoreApplication::processEvents();
        QCOMPARE(history->windowTitle(),QString("Local snapshot history"));QTRY_COMPARE(historyTable->item(0,1)->text(),QString("Manual"));
        QCOMPARE(historyTable->item(0,3)->text(),QString("Verified"));QCOMPARE(historyTable->currentRow(),0);QVERIFY(selected.isValid());QCOMPARE(reset.count(),0);QCOMPARE(historyTable->item(0,0)->data(Qt::UserRole),path);
        QVERIFY(Translation::instance().setLanguage("zh_CN"));QCoreApplication::processEvents();QCOMPARE(reset.count(),0);
        const auto historyOutput=qEnvironmentVariable("BANAPIG_UI_SCREENSHOTS");
        if(!historyOutput.isEmpty()){QVERIFY(QDir().mkpath(historyOutput));QVERIFY(history->grab().save(historyOutput+"/local-backup-history-populated.png"));}
        history->close();QTRY_VERIFY(history.isNull());
        const auto output=qEnvironmentVariable("BANAPIG_UI_SCREENSHOTS"); if (!output.isEmpty()) { QVERIFY(QDir().mkpath(output)); QVERIFY(dialog->grab().save(output+"/local-backups.png")); }
        QVERIFY(!c.diagnostics()->lines().join('\n').contains(password)); dialog->close(); QTRY_VERIFY(dialog.isNull()); QCOMPARE(platform->writes,0);
    }
    void initTestCase() { WidgetStyle::install(); UiTheme::install(); }
    void restoreSelectionFitsActualTaskWindow() {
        const auto reset=qScopeGuard([]{UiTheme::setPreferences("system",100);});
        QTemporaryDir sourceData,target;auto platform=std::make_shared<BackupPlatform>();ProfileStore source(sourceData.path(),platform);
        QVERIFY(source.load().result.ok);const auto first=seed(source),second=seed(source);Settings settings;settings.startCore=false;
        const auto small=sourceData.filePath("small.banapigbackup"),large=sourceData.filePath("large.banapigbackup");
        QVERIFY(BackupArchive::create(source,settings,{first,second},small,password).ok);
        QList<Profile> many{first,second};for(int i=0;i<12;++i)many.append(seed(source));
        QVERIFY(BackupArchive::create(source,settings,many,large,password).ok);
        AppController controller(target.path(),true,nullptr,platform);QSignalSpy initialized(&controller,&AppController::initialized);controller.initialize();QTRY_COMPARE(initialized.size(),1);
        const auto output=qEnvironmentVariable("BANAPIG_UI_SCREENSHOTS");if(!output.isEmpty())QVERIFY(QDir().mkpath(output));
        for(const auto& theme:QStringList{"light","dark"})for(int scale:{100,120})for(int width:{800,560}){
            UiTheme::setPreferences(theme,scale);auto* editor=new BackupDialog(&controller,true);
            auto host=std::make_unique<ProfileTaskWindow>(nullptr,editor->taskWindowKind());host->setAttribute(Qt::WA_DeleteOnClose,false);
            host->workspace()->configure("restore","恢复备份",{},[]{});host->workspace()->mount(editor,"restore","恢复备份");host->show();QTest::qWait(30);
            if(width==560)host->resize(width,taskWindowSize(TaskWindowKind::Selection,host->screen()->availableGeometry().size(),host->fontMetrics().lineSpacing()).preferred.height());
            auto* list=editor->findChild<QListWidget*>("backupSelection");auto* outer=editor->findChild<QScrollArea*>("backupScroll");auto* preview=editor->findChild<QPushButton*>("previewBackup");
            editor->findChild<QLineEdit*>("backupPath")->setText(small);editor->findChild<QLineEdit*>("backupPassword")->setText(password);preview->click();QTRY_COMPARE_WITH_TIMEOUT(list->count(),2,15000);QTest::qWait(80);
            QTRY_VERIFY(!outer->verticalScrollBar()->isVisible());QTRY_COMPARE(outer->verticalScrollBar()->maximum(),0);
            for(int i=0;i<2;++i)QTRY_VERIFY(list->viewport()->rect().contains(list->visualItemRect(list->item(i))));
            for(auto* ancestor=list->parentWidget();ancestor;ancestor=ancestor->parentWidget()){QTRY_VERIFY(ancestor->rect().contains(QRect(list->mapTo(ancestor,QPoint()),list->size())));if(ancestor==host.get())break;}
            QCOMPARE(editor->findChild<TaskColumns*>()->sideBySide(),width==800);
            if(!output.isEmpty())QVERIFY(host->grab().save(output+QString("/restore-%1-%2-%3-small.png").arg(theme).arg(scale).arg(width)));
            editor->findChild<QLineEdit*>("backupPath")->setText(large);preview->click();QTRY_COMPARE_WITH_TIMEOUT(list->count(),many.size(),15000);QTest::qWait(80);
            QTRY_VERIFY(!outer->verticalScrollBar()->isVisible());QTRY_COMPARE(outer->verticalScrollBar()->maximum(),0);QTRY_VERIFY(list->verticalScrollBar()->maximum()>0);
            if(!output.isEmpty())QVERIFY(host->grab().save(output+QString("/restore-%1-%2-%3-many.png").arg(theme).arg(scale).arg(width)));
        }
        QCOMPARE(platform->writes,0);
    }
    void selectedRestoreNamesValidationAndDialog() {
        QTemporaryDir data,target; auto platform=std::make_shared<BackupPlatform>(); ProfileStore source(data.path(),platform),destination(target.path(),platform); QVERIFY(source.load().result.ok); QVERIFY(destination.load().result.ok); const auto first=seed(source),second=seed(source); auto existing=seed(destination); existing.name="BACKUP SAMPLE"; Settings settings; settings.startCore=false; QVERIFY(destination.save(settings,{existing}).ok); const auto path=data.path()+"/selected.banapigbackup"; QVERIFY(BackupArchive::create(source,settings,{first,second},path,password).ok); const auto preview=BackupArchive::inspect(path,password); QVERIFY(preview.ok); const auto hash=preview.data.value("sha256").toString(); QByteArray before; QVERIFY(readFile(target.path()+"/state.dat",before).ok);
        for (const auto& invalid:QList<QJsonValue>{QJsonValue(),true,QJsonArray{0,0},QJsonArray{-1},QJsonArray{2},QJsonArray{0.5},QJsonArray{"0"},QJsonArray{}}) { const auto result=BackupArchive::prepareRestore(destination,platform,settings,{existing},path,password,hash,false,invalid); QVERIFY(!result.snapshot.result.ok); QVERIFY(result.createdProfiles.isEmpty()); QCOMPARE(QDir(target.path()+"/profiles").entryList(QDir::Dirs|QDir::NoDotAndDotDot).size(),1); } QByteArray after; QVERIFY(readFile(target.path()+"/state.dat",after).ok); QCOMPARE(after,before);
        const auto preferences=BackupArchive::prepareRestore(destination,platform,settings,{existing},path,password,hash,true,QJsonArray{}); QVERIFY(preferences.snapshot.result.ok); QCOMPARE(preferences.snapshot.profiles.size(),1); QVERIFY(preferences.createdProfiles.isEmpty());
        const auto names=restoreProfileNames({first.name,second.name},{existing}); QCOMPARE(names,QStringList({"Backup sample (restored 2)","Backup sample (restored 3)"})); const auto longNames=restoreProfileNames({QString(120,'x'),QString(120,'x')},{}); QCOMPARE(longNames[1].size(),120); QVERIFY(longNames[0]!=longNames[1]);
        AppController controller(target.path(),true,nullptr,platform); QSignalSpy initialized(&controller,&AppController::initialized),finished(&controller,&AppController::operationFinished); controller.initialize(); QTRY_COMPARE(initialized.size(),1); QPointer<BackupDialog> dialog=new BackupDialog(&controller,true); dialog->resize(560,500); dialog->show(); dialog->findChild<QLineEdit*>("backupPath")->setText(path); dialog->findChild<QLineEdit*>("backupPassword")->setText(password); dialog->findChild<QPushButton*>("previewBackup")->click(); auto* submit=dialog->findChild<QPushButton*>("submitBackup"); QTRY_VERIFY_WITH_TIMEOUT(submit->isEnabled(),15000); auto* list=dialog->findChild<QListWidget*>("backupSelection"); QCOMPARE(list->count(),2); QVERIFY(list->item(0)->text().contains(names[0])); QVERIFY(list->item(1)->text().contains(names[1])); dialog->findChild<QCheckBox*>("backupRestoreSettings")->setChecked(false); list->item(0)->setCheckState(Qt::Unchecked); list->item(1)->setCheckState(Qt::Unchecked); QVERIFY(!submit->isEnabled()); list->item(1)->setCheckState(Qt::Checked); QVERIFY(submit->isEnabled()); QVERIFY(list->item(1)->text().contains(names[0]));
        const QPersistentModelIndex selectedRestore(list->model()->index(1,0));QSignalSpy selectionReset(list->model(),&QAbstractItemModel::modelReset);QSignalSpy passwordEdits(dialog->findChild<QLineEdit*>("backupPassword"),&QLineEdit::textChanged);
        QVERIFY(Translation::instance().setLanguage("en"));QCoreApplication::processEvents();
        QTRY_VERIFY(list->item(0)->text().contains("skip restore"));
        QCOMPARE(dialog->windowTitle(),QString("Restore local backup"));QCOMPARE(list->count(),2);QVERIFY(selectedRestore.isValid());QCOMPARE(selectionReset.count(),0);QCOMPARE(passwordEdits.count(),0);QCOMPARE(list->item(1)->checkState(),Qt::Checked);QCOMPARE(finished.size(),0);
        QVERIFY(Translation::instance().setLanguage("zh_CN"));QCoreApplication::processEvents();QTRY_VERIFY(list->item(0)->text().contains(QString::fromUtf8("不恢复")));QCOMPARE(selectionReset.count(),0);

        QVERIFY(dialog->findChild<QLabel*>("backupHint")->isHidden());
        // A single recovery decision belongs to Restore, never a separate process command.
        auto& state=const_cast<AppState&>(controller.state());state.proxy=ProxyState::Owned;emit controller.stateChanged();QVERIFY(submit->isEnabled());
        QVERIFY(!dialog->findChild<QPushButton*>("backupStopCore"));
        const auto decide=[](QMessageBox::StandardButton answer){QTimer::singleShot(0,qApp,[answer]{for(auto* top:QApplication::topLevelWidgets())if(auto* box=qobject_cast<QMessageBox*>(top))if(auto* button=box->button(answer))button->click();});};
        decide(QMessageBox::No);submit->click();QCOMPARE(finished.size(),0);QCOMPARE(controller.state().proxy,ProxyState::Owned);QCOMPARE(list->item(1)->checkState(),Qt::Checked);
        QVERIFY(readFile(target.path()+"/state.dat",before).ok);
        const auto output=qEnvironmentVariable("BANAPIG_UI_SCREENSHOTS"); if (!output.isEmpty()) { QVERIFY(QDir().mkpath(output)); QVERIFY(dialog->grab().save(output+"/selected-restore.png")); }
        platform->failSealAt=platform->seals+2; decide(QMessageBox::Yes);submit->click(); QTRY_COMPARE_WITH_TIMEOUT(finished.size(),1,15000); QVERIFY(!finished.last()[0].toBool()); QVERIFY(dialog); QCOMPARE(list->item(1)->checkState(),Qt::Checked); QCOMPARE(controller.profiles().size(),1); QCOMPARE(QDir(target.path()+"/profiles").entryList(QDir::Dirs|QDir::NoDotAndDotDot).size(),1); QVERIFY(readFile(target.path()+"/state.dat",after).ok); QCOMPARE(after,before); platform->failSealAt=-1;decide(QMessageBox::Yes);submit->click(); QTRY_VERIFY_WITH_TIMEOUT(dialog.isNull(),15000); QCOMPARE(controller.profiles().size(),2); QCOMPARE(controller.profiles()[0].id,existing.id); QCOMPARE(controller.profiles()[1].name,names[0]); QVERIFY(controller.profiles()[1].id!=first.id&&controller.profiles()[1].id!=second.id); QCOMPARE(QDir(target.path()+"/profiles").entryList(QDir::Dirs|QDir::NoDotAndDotDot).size(),2); QCOMPARE(platform->writes,0);
    }
    void authenticatedPortableEncryption() {
#ifndef Q_OS_WIN
        QSKIP("Windows CNG implementation only");
#else
        QByteArray first, second, plain("old"), encrypted;
        QVERIFY(sealPortable("private payload",password,first).ok); QVERIFY(sealPortable("private payload",password,second).ok); QVERIFY(first != second); QCOMPARE(first.left(10),QByteArray("BANAPIGB01")); QCOMPARE(first.size(),qsizetype(54+QByteArray("private payload").size())); QVERIFY(!openPortable(first.left(54),password,plain).ok); QVERIFY(plain.isEmpty()); QVERIFY(!first.contains("private payload"));
        QVERIFY(openPortable(first,password,plain).ok); QCOMPARE(plain,QByteArray("private payload"));
        QVERIFY(!openPortable(first,"incorrect password",plain).ok); QVERIFY(plain.isEmpty());
        auto damaged = first; damaged[damaged.size()-1] = damaged.back() ^ 1; QVERIFY(!openPortable(damaged,password,plain).ok); QVERIFY(plain.isEmpty());
        damaged = first; damaged[24] = damaged[24] ^ 1; QVERIFY(!openPortable(damaged,password,plain).ok);
        QVERIFY(!sealPortable("payload","short",encrypted).ok); QVERIFY(encrypted.isEmpty()); QVERIFY(!openPortable("bad",password,plain).ok);
#endif
    }
    void roundTripAndNoSystemIntent() {
        QTemporaryDir data, target; auto platform = std::make_shared<BackupPlatform>(); ProfileStore source(data.path(),platform), destination(target.path(),platform); QVERIFY(source.load().result.ok); QVERIFY(destination.load().result.ok);
        const auto profile = seed(source); QVERIFY(isId(profile.id)); Settings original; original.homeProbeSeconds=60; original.mixedPort = 19001; original.desiredProxy = true; original.autoStart = true; QVERIFY(source.save(original,{profile}).ok);
        const auto archive = data.path()+"/snapshot.banapigbackup"; auto result = BackupArchive::create(source,original,{profile},archive,password); QVERIFY2(result.ok,qUtf8Printable(result.error)); QByteArray bytes; QVERIFY(readFile(archive,bytes).ok); QVERIFY(!bytes.contains("node-private-secret")); QVERIFY(!bytes.contains("subscription-private-token"));
        const auto preview = BackupArchive::inspect(archive,password); QVERIFY(preview.ok); QCOMPARE(preview.data.value("profiles").toArray().size(),1); QVERIFY(!QJsonDocument(preview.data).toJson().contains("private-token"));
        Settings current; current.autoStart = false; current.corePath = QString(BANAPIG_SOURCE_DIR)+"/cores/mihomo.exe"; current.hotkeys={{"show-proxy","Ctrl+Alt+P"}}; current.previousCorePath="local-machine-previous.exe";
        auto restored = BackupArchive::prepareRestore(destination,platform,current,{},archive,password,preview.data.value("sha256").toString(),true); QVERIFY2(restored.snapshot.result.ok,qUtf8Printable(restored.snapshot.result.error)); QCOMPARE(restored.snapshot.profiles.size(),1); const auto copy = restored.snapshot.profiles[0];
        QVERIFY(copy.id != profile.id); QVERIFY(copy.candidate != profile.candidate); QVERIFY(copy.active != profile.active); QCOMPARE(copy.source,profile.source); QCOMPARE(copy.customRules,profile.customRules); QCOMPARE(copy.proxyEdits,profile.proxyEdits); QVERIFY(!copy.autoUpdate);
        QCOMPARE(restored.snapshot.settings.homeProbeSeconds,60); QCOMPARE(restored.snapshot.settings.mixedPort,19001); QVERIFY(!restored.snapshot.settings.startCore); QVERIFY(!restored.snapshot.settings.desiredProxy); QVERIFY(!restored.snapshot.settings.restoreProxy); QVERIFY(!restored.snapshot.settings.autoStart); QVERIFY(restored.snapshot.settings.activeProfile.isEmpty()); QCOMPARE(restored.snapshot.settings.corePath,current.corePath);
        QCOMPARE(restored.snapshot.settings.hotkeys,current.hotkeys);
        QCOMPARE(restored.snapshot.settings.previousCorePath,current.previousCorePath);
        QVERIFY(destination.save(restored.snapshot.settings,restored.snapshot.profiles).ok); QVERIFY(destination.load().result.ok);
        QByteArray candidate, active; QVERIFY(readFile(destination.versionRoot(copy.id,copy.candidate)+"/source.yaml",candidate).ok); QVERIFY(readFile(destination.versionRoot(copy.id,copy.active)+"/source.yaml",active).ok); QCOMPARE(candidate,yaml+"# candidate\n"); QCOMPARE(active,yaml);
        const auto prepared = destination.prepareExisting(copy,copy.candidate,restored.snapshot.settings,19090,QString(64,'c')); QVERIFY(prepared.result.ok);
        MihomoClient api; CoreManager core(&api,platform); bool checked = false; core.validate(current.corePath,prepared.configPath,prepared.workPath,[&](Result validation) { QVERIFY2(validation.ok,qUtf8Printable(validation.error)); checked = true; }); QTRY_VERIFY_WITH_TIMEOUT(checked,10000); QCOMPARE(platform->writes,0);
    }
    void providerAndLocalFileMigration() {
        QTemporaryDir data, target; auto platform = std::make_shared<BackupPlatform>(); ProfileStore source(data.path(),platform), destination(target.path(),platform); QVERIFY(source.load().result.ok); QVERIFY(destination.load().result.ok);
        Profile profile; profile.id = newId(); profile.name = "Local"; profile.sourceType = "file"; profile.source = "C:/unavailable-on-other-account/config.yaml";
        const QByteArray config = "proxy-providers: {nodes: {type: http, url: 'https://example.invalid/nodes'}}\nproxy-groups: [{name: Test, type: select, use: [nodes]}]\nrules: [\"MATCH,Test\"]\n";
        const QByteArray payload = "proxies: [{name: Sample, type: http, server: example.test, port: 443}]\n";
        auto prepared = source.prepare(profile,config,Settings{},19090,QString(64,'a')); QVERIFY(prepared.result.ok); const auto provider = prepared.result.data.value("providers").toArray()[0].toObject(); QVERIFY(writeAtomic(prepared.workPath+'/'+provider.value("path").toString(),payload).ok); QVERIFY(source.recordProviderSnapshot(prepared.workPath,provider,payload).ok);
        const auto before = source.inspectProviders(prepared.profile,prepared.version,Settings{}); QVERIFY(before.ok);
        const auto path = data.path()+"/local.banapigbackup"; QVERIFY(BackupArchive::create(source,Settings{},{prepared.profile},path,password).ok); auto preview = BackupArchive::inspect(path,password); QVERIFY(preview.ok);
        auto restored = BackupArchive::prepareRestore(destination,platform,Settings{},{},path,password,preview.data.value("sha256").toString(),false); QVERIFY2(restored.snapshot.result.ok,qUtf8Printable(restored.snapshot.result.error)); const auto copy = restored.snapshot.profiles[0]; QByteArray bytes; QVERIFY(readFile(copy.source,bytes).ok); QCOMPARE(bytes,config); QVERIFY(copy.source.startsWith(target.path()));
        const auto after = destination.inspectProviders(copy,copy.candidate,Settings{}); QVERIFY(after.ok); QCOMPARE(after.data.value("providers").toArray()[0].toObject().value("updated_utc"),before.data.value("providers").toArray()[0].toObject().value("updated_utc")); QVERIFY(readFile(destination.versionRoot(copy.id,copy.candidate)+"/work/"+provider.value("path").toString(),bytes).ok); QCOMPARE(bytes,payload);
        QVERIFY(writeAtomic(prepared.workPath+'/'+provider.value("path").toString(),payload+"# changed\n").ok); QVERIFY(!BackupArchive::create(source,Settings{},{prepared.profile},data.path()+"/damaged.banapigbackup",password).ok); QVERIFY(!QFileInfo::exists(data.path()+"/damaged.banapigbackup"));
    }
    void invalidArchiveNeverChangesIndex() {
        QTemporaryDir data, target; auto platform = std::make_shared<BackupPlatform>(); ProfileStore source(data.path(),platform), destination(target.path(),platform); QVERIFY(source.load().result.ok); QVERIFY(destination.load().result.ok); QVERIFY(destination.save(Settings{},{}).ok);
        const auto profile = seed(source); const auto path = data.path()+"/snapshot.banapigbackup"; QVERIFY(BackupArchive::create(source,Settings{},{profile},path,password).ok); const auto preview = BackupArchive::inspect(path,password); QVERIFY(preview.ok); QByteArray before; QVERIFY(readFile(target.path()+"/state.dat",before).ok);
        auto restored = BackupArchive::prepareRestore(destination,platform,Settings{},{},path,"incorrect password",preview.data.value("sha256").toString(),true); QVERIFY(!restored.snapshot.result.ok);
        restored = BackupArchive::prepareRestore(destination,platform,Settings{},{},path,password,"changed",true); QVERIFY(!restored.snapshot.result.ok);
        QByteArray encrypted, plain; QVERIFY(readFile(path,encrypted).ok); QVERIFY(openPortable(encrypted,password,plain).ok); auto archive = QJsonDocument::fromJson(plain).object(); auto bundles = archive.value("profiles").toArray(); auto bundle = bundles[0].toObject(); auto versions = bundle.value("versions").toArray(); auto version = versions[0].toObject(); version["providers"] = QJsonObject{{"../../outside",QString::fromLatin1(QByteArray("hidden").toBase64())}}; versions[0] = version; bundle["versions"] = versions; bundles[0] = bundle; archive["profiles"] = bundles;
        QVERIFY(sealPortable(QJsonDocument(archive).toJson(),password,encrypted).ok); QVERIFY(writeAtomic(path,encrypted).ok); const auto badPreview = BackupArchive::inspect(path,password); QVERIFY(badPreview.ok);
        restored = BackupArchive::prepareRestore(destination,platform,Settings{},{},path,password,badPreview.data.value("sha256").toString(),true); QVERIFY(!restored.snapshot.result.ok); QVERIFY(restored.createdProfiles.isEmpty()); QByteArray after; QVERIFY(readFile(target.path()+"/state.dat",after).ok); QCOMPARE(after,before); QVERIFY(QDir(target.path()+"/profiles").entryList(QDir::Dirs|QDir::NoDotAndDotDot).isEmpty()); QVERIFY(!QFileInfo::exists(target.path()+"/outside")); QCOMPARE(platform->writes,0);
    }
    void controllerCommitFailureAndDialogPreview() {
        QTemporaryDir data, target; auto platform = std::make_shared<BackupPlatform>(); ProfileStore source(data.path(),platform), destination(target.path(),platform); QVERIFY(source.load().result.ok); QVERIFY(destination.load().result.ok); QVERIFY(destination.save(Settings{},{}).ok); const auto profile = seed(source); const auto path = data.path()+"/snapshot.banapigbackup"; QVERIFY(BackupArchive::create(source,Settings{},{profile},path,password).ok); const auto preview = BackupArchive::inspect(path,password); QVERIFY(preview.ok);
        AppController controller(target.path(),true,nullptr,platform); QSignalSpy initialized(&controller,&AppController::initialized), finished(&controller,&AppController::operationFinished); controller.initialize(); QTRY_COMPARE(initialized.size(),1); QByteArray before; QVERIFY(readFile(target.path()+"/state.dat",before).ok);
        platform->failSealAt = platform->seals+2; controller.restoreBackup(path,password,preview.data.value("sha256").toString(),true); QTRY_COMPARE_WITH_TIMEOUT(finished.size(),1,15000); QVERIFY(!finished[0][0].toBool()); QVERIFY(controller.profiles().isEmpty()); QByteArray after; QVERIFY(readFile(target.path()+"/state.dat",after).ok); QCOMPARE(after,before); QVERIFY(QDir(target.path()+"/profiles").entryList(QDir::Dirs|QDir::NoDotAndDotDot).isEmpty());
        platform->failSealAt = -1; QPointer<BackupDialog> dialog = new BackupDialog(&controller,true); dialog->show(); dialog->findChild<QLineEdit*>("backupPath")->setText(path); dialog->findChild<QLineEdit*>("backupPassword")->setText(password); QVERIFY(!dialog->findChild<QPushButton*>("submitBackup")->isEnabled()); dialog->findChild<QPushButton*>("previewBackup")->click(); QTRY_VERIFY_WITH_TIMEOUT(dialog->findChild<QPushButton*>("submitBackup")->isEnabled(),15000); QVERIFY(dialog->findChild<QListWidget*>("backupSelection")->item(0)->text().contains(profile.name)); dialog->findChild<QLineEdit*>("backupPassword")->setText("changed password"); QVERIFY(!dialog->findChild<QPushButton*>("submitBackup")->isEnabled());
        dialog->findChild<QLineEdit*>("backupPassword")->setText(password); dialog->findChild<QPushButton*>("previewBackup")->click(); QTRY_VERIFY_WITH_TIMEOUT(dialog->findChild<QPushButton*>("submitBackup")->isEnabled(),15000); dialog->findChild<QPushButton*>("submitBackup")->click(); QTRY_VERIFY_WITH_TIMEOUT(dialog.isNull(),15000); QCOMPARE(controller.profiles().size(),1); QVERIFY(!controller.state().ready); QVERIFY(!controller.settings().desiredProxy); QCOMPARE(platform->writes,0);
    }
    void closingTheWindowDoesNotAbortTheTask() {
        // 长流程契约（分层设计 4「生命周期契约」）：关闭窗口只隐藏，不中止已开始的任务。
        QTemporaryDir data, target; auto platform = std::make_shared<BackupPlatform>();
        ProfileStore source(data.path(), platform), destination(target.path(), platform);
        QVERIFY(source.load().result.ok); QVERIFY(destination.load().result.ok);
        AppController controller(target.path(), true, nullptr, platform);
        QSignalSpy initialized(&controller, &AppController::initialized), finished(&controller, &AppController::operationFinished);
        controller.initialize(); QTRY_COMPARE(initialized.size(), 1);
        QPointer<BackupDialog> dialog = new BackupDialog(&controller, false);
        dialog->show(); dialog->findChild<QLineEdit*>("backupPath")->setText(target.path() + "/closing.banapigbackup");
        dialog->findChild<QLineEdit*>("backupPassword")->setText("fixture-password");
        dialog->findChild<QLineEdit*>("backupPasswordConfirm")->setText("fixture-password");
        QTRY_VERIFY(dialog->findChild<QPushButton*>("submitBackup")->isEnabled());
        dialog->findChild<QPushButton*>("submitBackup")->click();
        QVERIFY(controller.state().busy);
        dialog->close();
        QTRY_VERIFY(dialog.isNull());                 // 关窗销毁窗口
        QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 15000);
        QVERIFY(finished.last()[0].toBool());          // 任务照常完成，未被中止
        QVERIFY(QFile::exists(target.path() + "/closing.banapigbackup"));
    }
    // P1.1b：无关操作结束不认领本次备份创建。
    void dialogClaimIgnoresUnrelatedOperationFinished() {
        QTemporaryDir data, target; auto platform = std::make_shared<BackupPlatform>(); ProfileStore source(data.path(), platform); QVERIFY(source.load().result.ok);
        AppController controller(target.path(), true, nullptr, platform); QSignalSpy initialized(&controller, &AppController::initialized), finished(&controller, &AppController::operationFinished); controller.initialize(); QTRY_COMPARE(initialized.size(), 1);
        const auto path = target.path() + "/claim.banapigbackup"; QPointer<BackupDialog> dialog = new BackupDialog(&controller, false); dialog->show();
        dialog->findChild<QLineEdit*>("backupPath")->setText(path); dialog->findChild<QLineEdit*>("backupPassword")->setText("fixture-password"); dialog->findChild<QLineEdit*>("backupPasswordConfirm")->setText("fixture-password");
        QTRY_VERIFY(dialog->findChild<QPushButton*>("submitBackup")->isEnabled()); dialog->findChild<QPushButton*>("submitBackup")->click();
        banapig::test::deliverReceiptFixture(controller,true, "无关操作", OperationId::CoreUpdate);
        QVERIFY(dialog);                                   // 无关结果不关闭对话框
        QVERIFY(!dialog->findChild<QPushButton*>("submitBackup")->isEnabled());
        QTRY_VERIFY(dialog.isNull());                      // 真正的导出结果才被认领
        QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 2, 15000); QVERIFY(finished[1][0].toBool()); QVERIFY(QFile::exists(path)); QCOMPARE(platform->writes, 0);
    }
// P4.3：备份三件套（创建/恢复、本地计划、远端）统一空态、列宽与操作按钮行：
    // 空表的空态必须可见并有下一步，首列吸收宽度、其余按内容收紧、横向不滚动，
    // 操作按钮按自然宽度排布（不被行布局拉宽）。
    void backupFamilyEmptyStatesColumnsAndActionRows() {
        QTemporaryDir data; auto platform=std::make_shared<BackupPlatform>();
        AppController controller(data.path(),true,nullptr,platform);
        QSignalSpy initialized(&controller,&AppController::initialized);
        controller.initialize(); QTRY_COMPARE(initialized.size(),1);
        const auto actionRows=[](QDialog* dialog) {
            QList<QLayout*> found;
            for (auto* layout:dialog->findChildren<QLayout*>())
                if (layout->property("backupActionRow").toBool()) found.append(layout);
            return found;
        };
        const auto checkActionRows=[&](QDialog* dialog,const QString& face) {
            const auto rows=actionRows(dialog);
            QVERIFY2(!rows.isEmpty(),qPrintable(face+" 没有登记操作按钮行"));
            for (auto* row:rows) {
                auto* host=row->parentWidget(); QVERIFY(host);
                for (auto* button:host->findChildren<QPushButton*>()) {
                    if (!button->isVisible()) continue;
                    QVERIFY2(button->height()>=UiTheme::ControlHeight,qPrintable(face+"/"+button->text()));
                    QVERIFY2(button->width()<=button->sizeHint().width()+UiTheme::Spacing6,
                             qPrintable(QStringLiteral("%1/%2 被行布局拉宽：%3 > %4").arg(face,button->text()).arg(button->width()).arg(button->sizeHint().width())));
                }
            }
        };
        {
            QPointer<LocalBackupDialog> dialog=new LocalBackupDialog(&controller); dialog->show(); QCoreApplication::processEvents();
            auto* table=dialog->findChild<QTableWidget*>("localBackupFiles"); auto* empty=dialog->findChild<QLabel*>("localBackupEmpty");
            QVERIFY(table&&empty);
            QTRY_VERIFY_WITH_TIMEOUT(empty->isVisible(),10000);
            QVERIFY(table->isHidden());
            QVERIFY(empty->text().contains(QStringLiteral("快照")));
            QCOMPARE(table->horizontalHeader()->sectionResizeMode(0),QHeaderView::Stretch);
            for (int column=1;column<table->columnCount();++column)
                QCOMPARE(table->horizontalHeader()->sectionResizeMode(column),QHeaderView::ResizeToContents);
            QCOMPARE(table->horizontalScrollBar()->maximum(),0);
            checkActionRows(dialog,"localBackup");
            dialog->reject(); QTRY_VERIFY(dialog.isNull());
        }
        {
            QPointer<RemoteBackupDialog> dialog=new RemoteBackupDialog(&controller); dialog->show(); QCoreApplication::processEvents();
            auto* table=dialog->findChild<QTableWidget*>("remoteBackupFiles"); auto* empty=dialog->findChild<QLabel*>("remoteBackupEmpty");
            QVERIFY(table&&empty);
            QVERIFY(empty->isVisible()); QVERIFY(table->isHidden());
            QVERIFY(empty->text().contains(QStringLiteral("读取")));
            QCOMPARE(table->horizontalHeader()->sectionResizeMode(0),QHeaderView::Stretch);
            for (int column=1;column<table->columnCount();++column)
                QCOMPARE(table->horizontalHeader()->sectionResizeMode(column),QHeaderView::ResizeToContents);
            QCOMPARE(table->horizontalScrollBar()->maximum(),0);
            checkActionRows(dialog,"remoteBackup");
            dialog->reject(); QTRY_VERIFY(dialog.isNull());
        }
        {
            QPointer<BackupDialog> dialog=new BackupDialog(&controller,true); dialog->show(); QCoreApplication::processEvents();
            auto* empty=dialog->findChild<QLabel*>("backupEmptyState");
            QVERIFY(empty&&empty->isVisible());
            QVERIFY(empty->text().contains(QStringLiteral("预览")));
            checkActionRows(dialog,"backupRestore");
            // 填写路径/密码不会吞掉空态；只有预览成功才换成预览结果。
            dialog->findChild<QLineEdit*>("backupPath")->setText(QStringLiteral("missing.banapigbackup"));
            dialog->findChild<QLineEdit*>("backupPassword")->setText(password);
            QCoreApplication::processEvents();
            QVERIFY(empty->isVisible());
            dialog->reject(); QTRY_VERIFY(dialog.isNull());
        }
        QCOMPARE(platform->writes,0);
    }
};
QTEST_MAIN(BackupTests)
#include "BackupTests.moc"
