#include "app/OperationReceipts.h"
#include "common/Translation.h"
#include "ui/WindowControls.h"
#include "ui/UiDialogs.h"
#include "ui/ProviderActionsToolbar.h"
#include "ui/AlarmDialog.h"
#include "ui/LogPanel.h"
#include "core/MihomoClient.h"
#include "ui/ConnectionSearchPopup.h"
#include "ui/MenuToggleItem.h"
#include "ui/TaskWindowSpec.h"
#include "SettingsTestActions.h"
#include <QDoubleSpinBox>
#include <QDateTimeEdit>
#include <QSlider>
#include <QStyleOptionMenuItem>
#include "ui/SettingsDisclosure.h"
#include "ui/SettingRow.h"
#include "ui/FormLayout.h"
#include "ui/TaskFooter.h"
#include "ui/ProxySwitch.h"
#include "ui/WrapLayout.h"
#include "ui/FormField.h"
#include "ui/ProxyTakeoverDecision.h"
#include "ui/AppUpdateDialog.h"
#include "TestPorts.h"
#include "domain/Validation.h"
#include "UiTestHelpers.h"
#include "domain/TunnelMetrics.h"
#include "domain/LinkProjection.h"
#include "app/AppController.h"
#include "app/AccessCheckBatch.h"
#include "ui/ContainerBinding.h"
#include "ui/ContainerIds.h"
#include "ui/MainWindow.h"
#include "ui/RuleOverlayDialog.h"
#include "domain/RuleDraft.h"
#include "ui/MenuPushButton.h"
#include "ui/YamlFormEditor.h"
#include "ui/TunDialog.h"
#include "ui/OperationClaim.h"
#include "ui/ElidedLabel.h"
#include "ui/ImportDialog.h"
#include "ui/DialogDraftGuard.h"
#include "ui/NodePresentation.h"
#include "ui/NodeCardDelegate.h"
#include "ui/NodeRowDelegate.h"
#include "ui/NodeRowModel.h"
#include "ui/NodeRowView.h"
#include "ui/GroupPickerPopup.h"
#include "ui/NodeFilterPopup.h"
#include "ui/ConnectionColumnsPopup.h"
#include "ui/PopupShell.h"
#include "ui/CompactComboBox.h"
#include "ui/PrototypeUi.h"
#include "ui/ProfileRowModel.h"
#include "profile/SubscriptionInfo.h"
#include "ui/ProfileCardWidget.h"
#include "ui/ProfileChangesDialog.h"
#include "ui/ProfileCardList.h"
#include "ui/ProxyProfilesPage.h"
#include "ui/TunnelProfilesPage.h"
#include "ui/TaskWorkspace.h"
#include "ui/SettingsSearch.h"
#include "ui/ViewIds.h"
#include <QListView>
#include <QStandardItemModel>
#include <QtTest>
#include <cmath>
#include <algorithm>
#include <QToolButton>
#include <QListWidget>
#include <QTabBar>
#include <QStackedWidget>
#include <QStatusBar>
#include <QStyleOption>
#include <QScrollArea>
#include <QScrollBar>
#include <QContextMenuEvent>
#include <QMouseEvent>
#include <QHelpEvent>
#include <QToolTip>
#include <QInputDialog>
#include <QTemporaryDir>
#include <QLineEdit>
#include <QClipboard>
#include <QMenu>
#include <QPushButton>
#include <QCheckBox>
#include <QLabel>
#include <QTableWidget>
#include <QTableView>
#include <QComboBox>
#include <QFormLayout>
#include <QAction>
#include <QDir>
#include <QTcpServer>
#include <QRandomGenerator>
#include <QPlainTextEdit>
#include <QTextEdit>
#include <QMimeData>
#include <QUrl>
#include <QTcpSocket>
#include "ui/GuiHost.h"
#include "ui/StatusSentence.h"
#include "ui/FeedbackSync.h"
#include "ui/PageLifecycle.h"
#include "ui/ToolWindowRegistry.h"
#include "ui/ProfileTaskWindow.h"
#include "ui/TaskDialog.h"
#include "ui/StatusShape.h"
#include "ui/OverviewProjection.h"
#include "ui/LinkHelpers.h"
#include "ui/SkeletonBlock.h"
#include "ui/TrayController.h"
#include <QScopeGuard>
#include <QSpinBox>
#include <functional>
#include <QMessageBox>
#include <QDialogButtonBox>
#include <QTabWidget>
#include <QJsonDocument>
#include <QPointer>
#include "profile/ProfileStore.h"
#include "common/AtomicFile.h"
#include "MockHttp.h"
#include "ui/WindowChrome.h"
#include "ui/WidgetStyle.h"
#include "ui/WindowUiFactories.h"
#include "ui/UiIcons.h"
#include "ui/UiDpi.h"
#include "ui/WebsiteTestsPage.h"
#include "ui/LogPanel.h"
#include "core/MihomoClient.h"
#include "ui/ProxyConnectionsPage.h"
#include "ui/ProxyLogsPage.h"
#include "ui/ProxyTestsPage.h"
#include "ui/TunnelLogsPage.h"
#include <QFile>
#include <QImage>
#include <QPainter>
#include <QElapsedTimer>
#include <QLayout>
#include <QHBoxLayout>
#include <QAbstractItemView>
#include "ui/UiTheme.h"
#include <QScreen>
#include <QVBoxLayout>
#include <QCryptographicHash>
#include "platform/GlobalHotkeys.h"
#include "profile/WebDavClient.h"
#include "profile/SubscriptionDownloader.h"
#include <QRegularExpression>

using namespace banapig;
class ConsentPlatform final:public PlatformServices {
    std::shared_ptr<PlatformServices> codec_=createPlatformServices();
public:
    int writes=0;
    Result readProxy() override{return {true,{},{{"flags",3},{"server","external.test:8899"},{"pac",""},{"bypass",""}}};}
    Result writeProxy(const QJsonObject&) override{++writes;return Result::fail("OS writes forbidden in consent UI fixture");}
    QJsonObject proxyTarget(int port)const override{return codec_->proxyTarget(port);}
    bool proxyEnabled(const QJsonObject& value)const override{return codec_->proxyEnabled(value);}
    Result autoStart(bool,const QString&)override{return Result::fail("OS writes forbidden");}
    Result readAutoStart(const QString&)override{return {true,{},{{"enabled",false}}};}
    Result seal(const QByteArray& plain,QByteArray& bytes)override{return codec_->seal(plain,bytes);}
    Result open(const QByteArray& bytes,QByteArray& plain)override{return codec_->open(bytes,plain);}
    Result secureDirectory(const QString& path)override{return codec_->secureDirectory(path);}
    Result attachChild(qint64)override{return Result::fail("Processes forbidden in consent UI fixture");}
    Result ownsTcpPort(qint64,int)override{return Result::fail("Processes forbidden in consent UI fixture");}
};
static TaskWorkspace* visibleProfileWorkspace(MainWindow& window) {
    for(auto* host:window.findChildren<ProfileTaskWindow*>())if(host->isVisible())return host->workspace();
    return nullptr;
}
static bool seedDashboardFixture(const QString& root) {
    auto platform=createPlatformServices(); ProfileStore store(root,platform); if (!store.load().result.ok) return false;
    Settings settings; settings.startCore=false;
    Profile profile; profile.id=newId(); profile.name="Dashboard fixture"; profile.sourceType="file";
    auto prepared=store.prepare(profile,"proxies: []\nrules: ['MATCH,DIRECT']\n",settings,19090,QString(64,'a'));
    if (!prepared.result.ok) return false;
    profile=prepared.profile; profile.active=profile.candidate; settings.activeProfile=profile.id;
    return store.save(settings,{profile}).ok;
}
namespace {
// 命中区白名单：文字链接与状态栏密集动作按 @ControlMinimum 处理，登记理由后豁免。
bool allowlistedHitTarget(const QString& name) {
    static const QSet<QString> allow{
        QStringLiteral("backLink"), QStringLiteral("statusDetails"), QStringLiteral("statusResolve"),
        QStringLiteral("drawerClose"), QStringLiteral("nodeDetailsClose")};
    return allow.contains(name);
}
// 离屏进程无法真实换屏：用 test-only 覆盖制造 DPR 过渡；析构时复位，
// 保证断言失败提前返回也不会把覆盖泄漏给后续用例。
struct DpiTestingGuard {
    DpiTestingGuard() { UiIcons::Testing::clear(); }
    ~DpiTestingGuard() { UiIcons::Testing::clear(); }
    DpiTestingGuard(const DpiTestingGuard&) = delete;
    DpiTestingGuard& operator=(const DpiTestingGuard&) = delete;
};
// 统计一个页面子树上真正发生的布局重排（Qt 6 用 LayoutRequest 事件，没有 QLayout::layoutRequested 信号）。
class LayoutRequestCounter final : public QObject {
public:
    int count = 0;
protected:
    bool eventFilter(QObject*, QEvent* event) override {
        if (event->type() == QEvent::LayoutRequest) ++count;
        return false;
    }
};
} // namespace

class UiTests : public QObject {
    Q_OBJECT
private slots:
    void subscriptionUpdateTimeUsesLastSuccessfulTimestamp() {
        const auto now=QDateTime::fromString("2026-12-02T12:00:00Z",Qt::ISODate);
        QCOMPARE(relativeUpdateTime("2026-12-01T12:00:00Z",now),QString("1天前更新"));
        QCOMPARE(relativeUpdateTime("2026-12-02T11:55:00Z",now),QString("5分钟前更新"));
        QCOMPARE(relativeUpdateTime("2026-12-03T12:00:00Z",now),QString("刚刚更新"));
        QCOMPARE(relativeUpdateTime({},now),QString("尚未更新"));
        Profile profile; profile.id=newId(); profile.updated="2026-12-01T12:00:00Z";
        profile.lastUpdateAttempt="2026-12-02T12:00:00Z"; profile.updateError="failed";
        ProfileRowModel model; model.setProfiles({profile});
        QCOMPARE(model.index(0,0).data(ProfileRowModel::UpdatedAt).toString(),profile.updated);
    }

    void trayBaseDoesNotNeedOptionalImagePlugins(){
        const auto paths=QCoreApplication::libraryPaths();const auto restore=qScopeGuard([paths]{QCoreApplication::setLibraryPaths(paths);});
        QTemporaryDir empty;QCoreApplication::setLibraryPaths({empty.path()});
        const auto icon=TrayController::icon();for(int size:{16,24,32}){auto image=icon.pixmap(size,size).toImage();QVERIFY(!image.isNull());int count=0;for(int y=0;y<image.height();++y)for(int x=0;x<image.width();++x)if(image.pixelColor(x,y).alpha()>0)++count;QVERIFY(count>=size*size/2);}
    }
    void profileSelectionKeepsWhiteSurface(){
        UiTheme::setPreferences("light",100);
        for(bool tunnel:{false,true}){ProfileCardWidget card;card.setProperty("wireGuardCard",tunnel);card.resize(360,180);card.setSelected(true);card.show();QCoreApplication::processEvents();auto image=card.grab().toImage();auto d=image.devicePixelRatio();QCOMPARE(image.pixelColor(qRound(320*d),qRound(80*d)),QColor(UiTheme::Surface));QVERIFY(image.pixelColor(qRound(UiTheme::Spacing2*d),qRound(card.height()/2*d))!=QColor(UiTheme::Primary));card.setSelected(false);QCoreApplication::processEvents();image=card.grab().toImage();QVERIFY(image.pixelColor(qRound(UiTheme::Spacing2*d),qRound(card.height()/2*d))!=QColor(UiTheme::Primary));}
        UiTheme::setPreferences("system",100);
    }

    void settingsReceiptTimerPreservesLaterFailure() {
        QTemporaryDir data; AppController controller(data.path(),true);
        QSignalSpy initialized(&controller,&AppController::initialized);
        controller.initialize(); QTRY_COMPARE(initialized.size(),1);
        MainWindow window(&controller); window.resize(940,700); window.show(); window.setPage(6);
        auto* message=window.findChild<QLabel*>("operationMessage"); QVERIFY(message);
        auto* alarm=window.findChild<QLabel*>("operationAlarm"); QVERIFY(alarm);
        banapig::test::deliverReceiptFixture(controller,true,"timer-success",OperationId::SettingsApply);
        QVERIFY(message->text().isEmpty());
        banapig::test::deliverReceiptFixture(controller,false,"new-failure",OperationId::SettingsApply);
        window.setPage(0); QTest::qWait(3300); window.setPage(6);
        QVERIFY(alarm->toolTip().contains("new-failure"));
        QVERIFY(!window.findChild<QLabel*>("settingsDraftHint"));

    }

    // 隧道运行中必须显示"分流已启用"：这条用例专门拦"读错观测源"导致恒为未连接的错误。
    // Peer 编号是 one-based：缺 peer_id 时也必须从 1 开始，不能显示 Peer 0。
    // 有配置但未运行的隧道必须投影成"已配置"，而不是"未配置"。
    // 合并视图的每个注入键都必须真的被读取：只注入一个键，其余仍来自真实状态。
    void observationKeysReachTheProjection() {
        QTemporaryDir data; QVERIFY(seedDashboardFixture(data.path()));
        AppController controller(data.path(),true);
        controller.configureWireGuardObservationForTests(
            QJsonObject{{"phase","connecting"},{"error","boom"},{"connect_block","需先安装服务"}});
        QSignalSpy initialized(&controller,&AppController::initialized);
        controller.initialize(); QTRY_COMPARE(initialized.size(),1);
        // phase 生效：正在连接
        QVERIFY(controller.tunnelLink().has_value());
        QCOMPARE(controller.tunnelLink()->session, LinkSession::Starting);
        QCOMPARE(controller.tunnelDetail().phase, QStringLiteral("connecting"));
        // error / connect_block 也真的进了详情，而不是被丢掉
        QCOMPARE(controller.tunnelDetail().error, QStringLiteral("boom"));
        QCOMPARE(controller.tunnelDetail().blockedReason, QStringLiteral("需先安装服务"));
        // 未注入的键仍取自真实状态（此处无配置 → 空）
        QVERIFY(controller.tunnelDetail().profileId.isEmpty());
    }

    void configuredButIdleTunnelProjectsAsConfigured() {
        QTemporaryDir data; QVERIFY(data.isValid());
        const QByteArray source =
            "[Interface]\nPrivateKey = " + QByteArray(32,'a').toBase64() +
            "\nAddress = 10.42.0.11/16\n\n[Peer]\nPublicKey = " + QByteArray(32,'b').toBase64() +
            "\nAllowedIPs = 0.0.0.0/0\nEndpoint = 203.0.113.9:51820\n";
        const auto path = data.filePath("office.conf");
        QVERIFY(writeAtomic(path, source).ok);
        AppController controller(data.path(),true);
        QSignalSpy initialized(&controller,&AppController::initialized);
        QSignalSpy finished(&controller,&AppController::operationFinished);
        controller.initialize(); QTRY_COMPARE(initialized.size(),1);
        controller.importFile("office", path);
        QTRY_VERIFY(finished.size() >= 1);
        QCOMPARE(controller.wireGuardProfiles().size(), 1);
        // 未运行：session 必须是 Configured（不是 Unconfigured）
        QVERIFY2(controller.tunnelLink().has_value(), "投影应给出隧道链路");
        QCOMPARE(controller.tunnelLink()->session, LinkSession::Configured);
    }

    void peerNumberingStartsAtOne() {
        QTemporaryDir data; QVERIFY(seedDashboardFixture(data.path()));
        AppController controller(data.path(),true);
        QJsonObject observation{{"active",true},{"cleanup_pending",false},{"phase",""},
                                {"error",""},{"connect_block",""},{"profile_id","tunnel-1"},
                                {"dns_configured",false},{"mtu",1420},
                                {"routes",QJsonArray{}},
                                {"observation",QJsonObject{{"peers",QJsonArray{QJsonObject{
                                    {"peer_id",0},{"last_handshake","2026-11-25T00:00:00Z"},
                                    {"rx_bytes","0"},{"tx_bytes","0"}}}}}}};
        controller.configureWireGuardObservationForTests(observation);
        QSignalSpy initialized(&controller,&AppController::initialized);
        controller.initialize(); QTRY_COMPARE(initialized.size(),1);
        MainWindow window(&controller); window.resize(900,600); window.show();
        window.navigate(Route{ViewIds::Tunnel,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Tunnel});
        QCoreApplication::processEvents();
        bool sawPeerRow = false;
        const auto tables = window.findChildren<QTableWidget*>();
        QVERIFY2(!tables.isEmpty(), "隧道页应有 peer 表格");
        for (auto* table : tables) {
            for (int row = 0; row < table->rowCount(); ++row) {
                for (int column = 0; column < table->columnCount(); ++column) {
                    auto* item = table->item(row, column);
                    if (!item) continue;
                    QVERIFY2(!item->text().contains(QStringLiteral("Peer 0")),
                             qPrintable(QStringLiteral("Peer 编号必须 one-based：") + item->text()));
                    if (item->text().startsWith(QStringLiteral("Peer ")))
                        sawPeerRow = true;
                }
            }
        }
        QVERIFY2(sawPeerRow, "peer 表格应有数据行，否则本用例什么也没验");
    }

    void runningTunnelShowsConnectedState() {
        QTemporaryDir data; QVERIFY(seedDashboardFixture(data.path()));
        AppController controller(data.path(),true);
        QJsonObject observation{{"active",true},{"cleanup_pending",false},{"phase",""},
                                {"error",""},{"connect_block",""},{"profile_id","tunnel-1"},
                                {"dns_configured",true},{"mtu",1420},
                                {"routes",QJsonArray{"10.0.0.0/24"}},
                                {"sampled_at","2026-11-25T00:00:00Z"},
                                {"observation",QJsonObject{{"peers",QJsonArray{QJsonObject{
                                    {"peer_id",7},{"last_handshake","2026-11-25T00:00:00Z"},
                                    {"rx_bytes","1024"},{"tx_bytes","2048"}}}}}}};
        controller.configureWireGuardObservationForTests(observation);
        QSignalSpy initialized(&controller,&AppController::initialized);
        controller.initialize(); QTRY_COMPARE(initialized.size(),1);
        MainWindow window(&controller); window.resize(900,600); window.show();
        window.navigate(Route{ViewIds::Tunnel,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Tunnel});
        QCoreApplication::processEvents();
        QVERIFY2(controller.tunnelLink().has_value(),"投影必须给出隧道链路");
        QCOMPARE(controller.tunnelLink()->session,LinkSession::Running);
        QCOMPARE(controller.tunnelDetail().active,true);
        QCOMPARE(controller.tunnelDetail().profileId,QStringLiteral("tunnel-1"));
        QCOMPARE(controller.tunnelDetail().mtu,1420);
        QCOMPARE(controller.tunnelMetrics().peers.size(),1);
        QCOMPARE(controller.tunnelMetrics().peers.first().peerId,7);
    }

    void wireGuardCardAndTrafficUseTypedDetails() {
        QTemporaryDir data;
        QVERIFY(data.isValid());
        QVERIFY(seedDashboardFixture(data.path()));
        const auto source=QByteArray("[Interface]\nAddress=10.42.0.2/32\nPrivateKey=")+QByteArray(32,'a').toBase64()+
            "\n[Peer]\nPublicKey="+QByteArray(32,'b').toBase64()+"\nEndpoint=192.0.2.1:51820\nAllowedIPs=10.42.0.0/16\n";
        const auto config=data.filePath("Office.conf");
        QVERIFY(writeAtomic(config,source).ok);
        AppController controller(data.path(),true);
        QSignalSpy ready(&controller,&AppController::initialized);
        controller.initialize(); QTRY_COMPARE(ready.size(),1);
        MainWindow window(&controller); window.resize(1040,720); window.show();
        window.setPage(1);
        window.findChild<ProxyProfilesPage*>()->focusImport(); QCoreApplication::processEvents();
        auto* input=window.findChild<QLineEdit*>("proxyProfileImportInput");
        auto* list=window.findChild<QListView*>("proxyProfileList");
        QVERIFY(input); QVERIFY(list);
        QCOMPARE(list->model()->rowCount(),1);
        QCOMPARE(window.currentRoute().view,int(ViewIds::ProxyProfiles));
        auto* advanced=window.findChild<QPushButton*>("importSubscription");
        QVERIFY(advanced);
        advanced->click();
        auto* proxyForm=window.findChild<ImportDialog*>();QVERIFY(proxyForm);QVERIFY(!proxyForm->findChild<QToolButton*>("importTypeWireGuard"));proxyForm->reject();
        window.navigate(Route{ViewIds::TunnelProfiles,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Tunnel});
        banapig::test::requireChild<QPushButton>(&window,"tunnelProfilePaste")->click();
        auto* pasteForm=window.findChild<QDialog*>("wireGuardPaste");QVERIFY(pasteForm);
        auto* draft=pasteForm->findChild<QPlainTextEdit*>();QVERIFY(draft);
        const QString invalid="[Interface]\nPrivateKey=invalid";
        draft->setPlainText(invalid);
        pasteForm->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok)->click();
        QTRY_VERIFY(window.findChild<QDialog*>("wireGuardImportPreview"));
        auto* failed=window.findChild<QDialog*>("wireGuardImportPreview");
        QTRY_VERIFY(failed->isVisible());
        auto* failedButtons=failed->findChild<QDialogButtonBox*>();
        QVERIFY(!failedButtons->button(QDialogButtonBox::Save)->isEnabled());
        failedButtons->button(QDialogButtonBox::Cancel)->click();
        draft->clear();
        pasteForm->reject();
        QTRY_VERIFY(!window.findChild<QDialog*>("wireGuardImportPreview"));
        QTRY_VERIFY(!window.findChild<QDialog*>("wireGuardPaste"));
        window.navigate(Route{ViewIds::ProxyProfiles,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Proxy});
        QTRY_VERIFY(input->isVisible());
        // P2.4：拖入 .conf 属于隧道上下文 → 落隧道配置页并走既有 WireGuard 预览；
        // 代理配置页只显示 mihomo 卡片，不再混合两类数据。
        {
            QMimeData mime; mime.setUrls({QUrl::fromLocalFile(config)});
            QDragEnterEvent enter(QPoint(20,20),Qt::CopyAction,&mime,Qt::LeftButton,Qt::NoModifier);
            QApplication::sendEvent(&window,&enter); QVERIFY(enter.isAccepted());
            QDropEvent drop(QPointF(20,20),Qt::CopyAction,&mime,Qt::LeftButton,Qt::NoModifier);
            QApplication::sendEvent(&window,&drop);
        }
        QTRY_VERIFY(window.findChild<QDialog*>("wireGuardImportPreview"));
        auto* preview=window.findChild<QDialog*>("wireGuardImportPreview");
        auto* save=preview->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Save);
        QTRY_VERIFY(save && save->isEnabled());
        save->click();
        QTRY_COMPARE(controller.wireGuardProfiles().size(),1);
        // P5：宿主回执现在带结论——保存成功用成功色（不是仅靠文字差异）。
        QVERIFY(!window.findChild<QLabel*>("tunnelProfileImportHint"));
        QTRY_VERIFY(banapig::test::requireChild<QLabel>( &window,"operationMessage")->text().contains("已保存"));
        QCOMPARE(window.currentRoute().view,int(ViewIds::TunnelProfiles));
        auto* tunnelList=window.findChild<QListView*>("tunnelProfileList");
        QVERIFY(tunnelList);
        QTRY_COMPARE(tunnelList->model()->rowCount(),1);
        const auto tunnelIndex=tunnelList->model()->index(0,0);
        QCOMPARE(tunnelIndex.data(ProfileRowModel::Kind).toString(),QString("wireguard"));
        auto* card=tunnelList->indexWidget(tunnelIndex);
        QVERIFY(card);
        QCOMPARE(banapig::test::requireChild<QLabel>( card,"profileCardSource")->text(),QString("WireGuard"));
        QTRY_VERIFY(banapig::test::requireChild<QAbstractButton>( card,"openProfileCardDetails")->isVisible());
        // 回到代理配置页再断言 mihomo 卡片的状态行（页面隐藏时 visibleRegion 为空，不能算几何成功）。
        window.navigate(Route{ViewIds::ProxyProfiles,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Proxy});
        QCoreApplication::processEvents();
        QCOMPARE(list->model()->rowCount(),1);
        QVERIFY(list->indexWidget(list->model()->index(0,0))->property("currentSubscription").toBool());
        QVERIFY(!list->model()->index(0,0).data(ProfileRowModel::IsRunning).toBool());
        for (int row:{0}) {
            auto* state=list->indexWidget(list->model()->index(row,0))->findChild<QLabel*>("profileCardCurrent");
            QVERIFY(state);
            QTRY_VERIFY(state->width()>=state->fontMetrics().horizontalAdvance(state->text()));
            QTRY_VERIFY(state->parentWidget()->width()>=state->width()+24);
            QTRY_VERIFY(state->visibleRegion().boundingRect().width()>=state->fontMetrics().horizontalAdvance(state->text()));
        }
        QVERIFY(tunnelIndex.isValid());
        const auto output=qEnvironmentVariable("BANAPIG_UI_SCREENSHOTS");
        const auto capture=[&](const QString& name) {
            if (output.isEmpty()) return true;
            QCoreApplication::processEvents();
            return QDir().mkpath(output)&&window.grab().save(output+"/"+name+".png");
        };
        QVERIFY(capture("dual-profiles"));
        auto* workMembers=window.findChild<QToolButton*>("workspaceMembers");
        auto* fold=window.findChild<QToolButton*>("toggleSidebar");
        auto* workPeers=window.findChild<QTableWidget*>("workspaceTunnelPeers");
        QVERIFY(workMembers&&fold&&workPeers);
        QSignalSpy navigatedWithoutOperations(&controller,&AppController::operationStarted);
        auto& observed=const_cast<AppState&>(controller.state());
        const auto originalCore=observed.core;
        const auto originalReady=observed.ready;
        const auto originalProxy=observed.proxy;
        auto& runningGroups=const_cast<QJsonObject&>(controller.proxies());
        const auto originalGroups=runningGroups;
        runningGroups.insert("日常选择",QJsonObject{{"type","Selector"},{"all",QJsonArray{"东京 01","香港 01"}},{"now","东京 01"}});
        runningGroups.insert("东京 01",QJsonObject{{"type","Shadowsocks"}});
        runningGroups.insert("香港 01",QJsonObject{{"type","VLESS"}});
        observed.core=CoreState::Running;
        observed.ready=true;
        // Keep this ready-but-not-owned fixture independent of the host's observed proxy.
        observed.proxy=ProxyState::Disabled;
        emit controller.stateChanged();
        emit controller.proxiesChanged();
        window.navigate(Route{ViewIds::Overview});
        QVERIFY(banapig::test::requireChild<QWidget>(&window,"workspaceOverview")->isVisible());
        QCOMPARE(banapig::test::requireChild<QLabel>(&window,"overviewProxyProfile")->text(),QString("Dashboard fixture"));
        QCOMPARE(banapig::test::requireChild<QLabel>(&window,"overviewProxyEndpoint")->text(),QString("监听状态待确认"));
        QCOMPARE(banapig::test::requireChild<QLabel>(&window,"overviewTunnelProfile")->text(),QString("Office"));
        QCOMPARE(banapig::test::requireChild<QLabel>(&window,"overviewTunnelRoutes")->text(),QString("连接后生效"));
        QCOMPARE(banapig::test::requireChild<QLabel>(&window,"overviewTunnelHandshake")->text(),QString("—"));
        QVERIFY(capture("workspace-overview"));
        window.navigate(workspaceRoute(WorkspaceArea::Proxy,WorkspacePage::Run));
        auto* contentSurface=window.findChild<QWidget*>("contentSurface");
        const auto edge=contentSurface->x();
        window.navigate(workspaceRoute(WorkspaceArea::Tunnel,WorkspacePage::Run));
        QCOMPARE(window.currentRoute(),workspaceRoute(WorkspaceArea::Tunnel,WorkspacePage::Run));
        QCOMPARE(contentSurface->x(),edge);
        QVERIFY(banapig::test::requireChild<QLabel>(&window,"workspaceTunnelPrefixes")->text().contains("配置值"));
        QVERIFY(!workPeers->isVisible());
        QVERIFY(banapig::test::requireChild<QPushButton>(&window,"workspaceTunnelInspectPeers")->isVisible());
        QVERIFY(capture("workspace-tunnel"));
        QVERIFY(!workMembers->isVisible());
        banapig::test::requireChild<QPushButton>(&window,"workspaceTunnelInspectPeers")->click();
        QVERIFY(workPeers->isVisible()&&!workPeers->isColumnHidden(2));
        QCOMPARE(workMembers->text(),QString("Peer"));
        window.navigate(workspaceRoute(WorkspaceArea::Tunnel,WorkspacePage::Run));
        window.navigate(workspaceRoute(WorkspaceArea::Proxy,WorkspacePage::Run));
        QCOMPARE(window.currentRoute(),workspaceRoute(WorkspaceArea::Proxy,WorkspacePage::Run));
        auto* localToggle=window.findChild<QCheckBox*>("proxyWorkspaceToggle");
        auto* localRow=window.findChild<QWidget*>("mihomoHomeSection");
        auto* localStatus=window.findChild<QLabel*>("localProxyStatus");
        QVERIFY(localToggle->isVisible());QVERIFY(!localToggle->isChecked()); // 本地运行不等于系统接管
        // 行内只有一行文字；状态是独立标签，且不改变行高。
        QVERIFY(localRow&&localStatus);
        QCOMPARE(localRow->height(),UiTheme::MinimumTarget);
        QVERIFY(!localRow->isAncestorOf(localStatus));
        QVERIFY(!localStatus->isVisible()); QVERIFY(!localStatus->text().isEmpty());
        QVERIFY(localToggle->accessibleDescription().contains("运行中"));  // 含端口，保持与状态行一致
        auto* systemProxy=window.findChild<QCheckBox*>("systemProxy");
        auto* takeoverMenu=window.findChild<QAction*>("systemTakeoverInMenu");
        QVERIFY(systemProxy&&!systemProxy->isVisible());
        QVERIFY(takeoverMenu&&takeoverMenu->isVisible()&&takeoverMenu->isCheckable());
        QCOMPARE(takeoverMenu->isChecked(),systemProxy->isChecked());
        QCOMPARE(takeoverMenu->isEnabled(),systemProxy->isEnabled());
        QCOMPARE(takeoverMenu->text(),QString("系统代理"));
        QVERIFY(!takeoverMenu->toolTip().isEmpty());
        auto* nodeList=window.findChild<QListView*>("nodeList");
        QVERIFY(nodeList->model()->rowCount()>=3);
        QVERIFY(!banapig::test::requireChild<QPushButton>(&window,"wireGuardHomeToggle")->isVisible());
        QVERIFY(capture("workspace-proxy"));
        auto* nodeSearch=window.findChild<QLineEdit*>("nodeSearch");
        // A running core can be browsed before system proxy takeover.
        QVERIFY(nodeSearch->isVisible()&&nodeList->isVisible());
        observed.proxy=ProxyState::Owned;
        emit controller.stateChanged();
        const int unfilteredCount=nodeList->model()->rowCount();
        QVERIFY(nodeSearch->isVisible());
        nodeSearch->setText("东京");
        QTRY_VERIFY(nodeList->model()->rowCount()>0&&nodeList->model()->rowCount()<unfilteredCount);
        const int filteredCount=nodeList->model()->rowCount();
        const auto selected=nodeList->model()->index(0,0);
        nodeList->setCurrentIndex(selected);
        // 2026-11-30：节点信息回到运行页——同一页同时有控制卡与可操作的节点区，
        // 不再有独立节点页；搜索、筛选、选择与测速都在这里。
        QVERIFY(!window.findChild<QWidget*>("proxyNodesPage"));
        QVERIFY(banapig::test::requireChild<QWidget>(&window,"homeControlCard")->isVisible());
        QVERIFY(banapig::test::requireChild<QScrollArea>(&window,"homeScroll")->isAncestorOf(nodeList));
        QVERIFY(nodeList->isVisible());
        QCOMPARE(nodeSearch->text(),QString("东京"));
        QCOMPARE(nodeList->model()->rowCount(),filteredCount);
        QCOMPARE(nodeList->currentIndex(),selected);
        QVERIFY(capture("workspace-proxy-nodes"));
        // 旧侧栏成员入口已删除：切到运行页仍保持同一份节点区与筛选状态。
        banapig::test::requireChild<QToolButton>(&window,"workspaceRun")->click();
        QVERIFY(!banapig::test::requireChild<QToolButton>(&window,"workspaceMembers")->isVisible());
        QVERIFY(nodeList->isVisible());
        QCOMPARE(nodeSearch->text(),QString("东京"));
        nodeSearch->clear();
        observed.proxy=ProxyState::Disabled;
        emit controller.stateChanged();
        // W4：流量页已并入总览；代理/隧道两个旧入口都落到只读流量面板，旧分栏控件退役。
        window.navigate(workspaceRoute(WorkspaceArea::Proxy,WorkspacePage::Traffic));
        QCOMPARE(window.currentRoute(),Route{ViewIds::Overview});
        auto* trafficPanel=window.findChild<QWidget*>("overviewTrafficPanel");
        QVERIFY(trafficPanel&&trafficPanel->isVisible());
        auto* proxyRate=window.findChild<QLabel*>("trafficProxyRate");
        auto* tunnelRate=window.findChild<QLabel*>("trafficTunnelRate");
        QVERIFY(proxyRate&&tunnelRate);
        QCOMPARE(banapig::test::requireChild<QLabel>(&window,"trafficProxyLegend")->text(),QString("本地代理"));
        QCOMPARE(banapig::test::requireChild<QLabel>(&window,"trafficTunnelLegend")->text(),QString("分流隧道"));
        // 只有本地代理在运行：两条速率序列独立，直连明确不计入。
        QCOMPARE(proxyRate->text(),QString("—"));
        QCOMPARE(tunnelRate->text(),QString("—"));
        QVERIFY(banapig::test::requireChild<QFrame>(&window,"overviewTrafficPanel")->toolTip().contains("直连"));
        window.navigate(workspaceRoute(WorkspaceArea::Tunnel,WorkspacePage::Traffic));
        // 隧道工作区的流量入口同样归到总览：两条序列都保留，不是二选一。
        QCOMPARE(window.currentRoute(),Route{ViewIds::Overview});
        QVERIFY(trafficPanel->isVisible());
        QVERIFY(banapig::test::requireChild<QLabel>(&window,"trafficProxyLegend")->isVisible());
        QVERIFY(banapig::test::requireChild<QLabel>(&window,"trafficTunnelLegend")->isVisible());
        controller.diagnostics()->append("wireguard","tunnel work area fixture");
        controller.diagnostics()->append("core","proxy work area fixture");
        // W3：两个工作区各有独立日志页：隧道页是 tunnelLogView，代理页才是 logView。
        window.navigate(workspaceRoute(WorkspaceArea::Tunnel,WorkspacePage::Logs));
        QCOMPARE(window.currentRoute(),workspaceRoute(WorkspaceArea::Tunnel,WorkspacePage::Logs));
        auto* tunnelLog=banapig::test::requireChild<QPlainTextEdit>(&window,"tunnelLogView");
        QTRY_VERIFY(tunnelLog->toPlainText().contains("tunnel work area fixture"));
        QVERIFY(!tunnelLog->toPlainText().contains("proxy work area fixture"));
        window.navigate(workspaceRoute(WorkspaceArea::Proxy,WorkspacePage::Logs));
        auto* proxyLog=banapig::test::requireChild<QPlainTextEdit>(&window,"logView");
        QTRY_VERIFY(proxyLog->toPlainText().contains("proxy work area fixture"));
        QVERIFY(!proxyLog->toPlainText().contains("tunnel work area fixture"));
        QCOMPARE(navigatedWithoutOperations.size(),0);
        window.navigate(workspaceRoute(WorkspaceArea::Proxy,WorkspacePage::Run));
        fold->click();
        QVERIFY(capture("workspace-folded"));
        window.navigate(workspaceRoute(WorkspaceArea::Tunnel,WorkspacePage::Run));
        QCOMPARE(window.currentRoute(),workspaceRoute(WorkspaceArea::Tunnel,WorkspacePage::Run));
        fold->click();
        QCOMPARE(contentSurface->x(),edge);
        if (!output.isEmpty()) {
            UiTheme::setPreferences("dark",120);
            window.resize(840,560);
            observed.proxy=ProxyState::Owned;
            emit controller.stateChanged();
            window.navigate(workspaceRoute(WorkspaceArea::Proxy,WorkspacePage::Run));
            const auto* runCard=window.findChild<QWidget*>("homeControlCard");
            const auto* groupPicker=window.findChild<QToolButton*>("browseGroup");
            QTRY_VERIFY(groupPicker->mapTo(&window,QPoint()).y() >= runCard->mapTo(&window,QPoint(0,runCard->height())).y());
            QVERIFY(capture("workspace-proxy-compact"));
            observed.proxy=ProxyState::Disabled;
            emit controller.stateChanged();
            window.navigate(workspaceRoute(WorkspaceArea::Tunnel,WorkspacePage::Run));
            QVERIFY(capture("workspace-tunnel-compact"));
            UiTheme::setPreferences("system",100);
            window.resize(1040,720);
        }
        window.navigate(workspaceRoute(WorkspaceArea::Proxy,WorkspacePage::Run));
        observed.ready=false;
        const int steadyRowHeight=localRow->height();
        const int steadyStatusY=localStatus->mapTo(&window,QPoint(0,0)).y();
        for (const auto& [phase,message]:QList<QPair<CoreState,QString>>{
                 {CoreState::Starting,"正在启动"},{CoreState::Stopping,"正在停止"},{CoreState::Failed,"启动或运行失败"}}) {
            observed.core=phase;
            emit controller.stateChanged();
            QCoreApplication::processEvents();
            QVERIFY(!localStatus->isVisible());
            // 状态行必须是单行：高度不超过一行字体，且文本无换行。
            QVERIFY(!localStatus->text().contains('\n'));
            QVERIFY2(localStatus->text().contains(message), qUtf8Printable(localStatus->text()));
            // 行高与状态行位置在状态切换中保持不变（单行规则）。
            QCOMPARE(localRow->height(),steadyRowHeight);
            QCOMPARE(localStatus->mapTo(&window,QPoint(0,0)).y(),steadyStatusY);
        }
        observed.core=CoreState::Stopped;
        emit controller.stateChanged();
        QVERIFY(!localStatus->isVisible()); QVERIFY(localStatus->text().startsWith("未启动")); QVERIFY(localStatus->text().contains("监听状态待确认")); QVERIFY(!localToggle->isChecked());
        observed.core=originalCore;
        observed.ready=originalReady;
        observed.proxy=originalProxy;
        runningGroups=originalGroups;
        emit controller.stateChanged();
        emit controller.proxiesChanged();
        auto& workspaceSettings=const_cast<Settings&>(controller.settings());
        const bool originalTun=workspaceSettings.tunEnabled;
        workspaceSettings.tunEnabled=true;
        window.navigate(workspaceRoute(WorkspaceArea::Proxy,WorkspacePage::Run));
        emit controller.stateChanged();
        const auto emptyActions=banapig::test::requireChild<QWidget>(&window,"nodeSection")->findChildren<QPushButton*>("emptyStateAction");
        for(const auto* action:emptyActions)QVERIFY(!action->isVisible()||action->text()!="开启接管"); // 保存目录浏览不要求接管
        workspaceSettings.tunEnabled=originalTun;
        emit controller.stateChanged();
        if (!originalTun) {
            // The legacy route still lands on the connection page and follows the observed state.
            QVERIFY(!banapig::test::requireChild<QToolButton>(&window,"workspaceMembers")->isVisible());
            window.navigate(workspaceRoute(WorkspaceArea::Proxy,WorkspacePage::Run));
            QCoreApplication::processEvents();
            QCOMPARE(window.currentRoute().view,int(ViewIds::Home));
            QTRY_VERIFY(controller.nodeDirectory().available);
            QTRY_VERIFY(banapig::test::requireChild<QListView>(&window,"nodeList")->isVisible());
            QCOMPARE(controller.state().proxy,originalProxy);
        }
        window.navigate(Route{ViewIds::TunnelProfiles,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Tunnel});
        QCoreApplication::processEvents();
        QApplication::setActiveWindow(&window);
        tunnelList->setCurrentIndex(tunnelIndex);
        tunnelList->setFocus();
        QTest::keyClick(tunnelList,Qt::Key_Return);
        QCOMPARE(controller.selectedWireGuardProfile(),tunnelIndex.data(ProfileRowModel::ProfileId).toString());
        QVERIFY(!window.findChild<QDialog*>("wireGuardProfileDetail"));
        QTest::mouseClick(qobject_cast<ProfileCardWidget*>(tunnelList->indexWidget(tunnelIndex))->button(ProfileCardWidget::Action::Open),Qt::LeftButton);
        QTRY_VERIFY(window.findChild<QDialog*>("wireGuardProfileDetail"));
        auto* detail=window.findChild<QDialog*>("wireGuardProfileDetail");
        QCOMPARE(banapig::test::requireChild<QLabel>( detail,"wireGuardRoutes")->text(),QString("10.42.0.0/16"));
        auto* ip=detail->findChild<QLineEdit*>("wireGuardTarget");
        auto* hit=detail->findChild<QLabel*>("wireGuardTargetResult");
        QVERIFY(ip&&hit);
        ip->setText("10.42.3.7");
        QVERIFY(hit->text().contains("包含 10.42.0.0/16"));
        ip->setText("192.0.2.33");
        QVERIFY(hit->text().contains("未覆盖"));
        ip->setText("bad");
        QVERIFY(hit->text().contains("有效"));
        auto* back=detail->parentWidget()->parentWidget();
        while (back&&!qobject_cast<TaskWorkspace*>(back)) back=back->parentWidget();
        QVERIFY(back);
        banapig::test::requireChild<QPushButton>( back,"taskBack")->click();
        QTRY_VERIFY(tunnelList->isVisible());
        QCOMPARE(tunnelList->currentIndex().data(ProfileRowModel::Kind).toString(),QString("wireguard"));
        QTRY_VERIFY(window.focusWidget()==tunnelList||tunnelList->isAncestorOf(window.focusWidget()));
        // 工作区模型：Home = 代理运行（只含本地代理），隧道卡片在隧道工作区。
        window.navigate(Route{ViewIds::Home});
        QTRY_VERIFY(banapig::test::requireChild<QCheckBox>(&window,"proxyWorkspaceToggle")->isVisible());
        QVERIFY(!banapig::test::requireChild<QWidget>(&window,"tunnelWorkspaceToggle")->isVisible());
        window.navigate(Route{ViewIds::Tunnel,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Tunnel});
        QTRY_VERIFY(banapig::test::requireChild<QWidget>(&window,"tunnelWorkspaceToggle")->isVisible());
        QVERIFY(!banapig::test::requireChild<QCheckBox>(&window,"proxyWorkspaceToggle")->isVisible());
        auto* tunnelPage=window.findChild<QWidget*>("workspaceTunnelPage");
        QVERIFY(tunnelPage&&tunnelPage->isVisible());
        QVERIFY(capture("tunnel-home"));
        window.navigate(Route{ViewIds::Home});
        QVERIFY(capture("proxy-home"));
        // W3：数据页流量面板退役，双序列流量视图由总览（W4）接管。
        // 线缆卡片与详情页的断言以上已覆盖；这里不再对已删除的面板做断言。
    }
    void wireGuardVersionsServiceAndLayout() {
        QTemporaryDir data;
        QVERIFY(data.isValid());
        auto platform=createPlatformServices();
        WireGuardStore store(data.path(),platform);
        const auto source=QByteArray("[Interface]\nAddress=10.42.0.2/32\nPrivateKey=")+QByteArray(32,'a').toBase64()+
            "\n[Peer]\nPublicKey="+QByteArray(32,'b').toBase64()+"\nEndpoint=192.0.2.1:51820\nAllowedIPs=10.42.0.0/16\n";
        const auto added=store.saveCandidate("工作隧道 · IPv4 与 IPv6 配置",source);
        QVERIFY(added.result.ok&&added.profiles.size()==1);
        const auto profile=added.profiles.first();
        QVERIFY(store.markStarted(profile.id,profile.candidate).result.ok);
        auto next=source;
        next.replace("10.42.0.0/16","10.52.0.0/16, fd52::/48");
        next.replace(QByteArray(32,'a').toBase64(),QByteArray(32,'c').toBase64());
        QVERIFY(store.saveCandidate(profile.name,next,profile.id,profile.candidate).result.ok);
        AppController controller(data.path(),true,nullptr,platform);
        QSignalSpy ready(&controller,&AppController::initialized);
        controller.initialize(); QTRY_COMPARE(ready.size(),1);
        MainWindow window(&controller); window.resize(1040,720); window.show(); window.setPage(0);
        auto* setup=window.findChild<QPushButton*>("mihomoLocalHomeToggle");
        QVERIFY(setup&&setup->isVisible());
        QCOMPARE(setup->text(),QString("导入代理"));
        QVERIFY(banapig::test::requireChild<QWidget>(&window,"prototypeHomeEmpty")->isHidden());
        // P2.4：WireGuard 配置只在隧道配置页出现；详情任务也从该页打开。
        window.navigate(Route{ViewIds::TunnelProfiles,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Tunnel});
        QCoreApplication::processEvents();
        auto* list=window.findChild<QListView*>("tunnelProfileList");
        QVERIFY(list&&list->model()->rowCount()==1);
        const auto index=list->model()->index(0,0);
        auto* card=qobject_cast<ProfileCardWidget*>(list->indexWidget(index));
        QVERIFY(card);
        card->button(ProfileCardWidget::Action::ReviewUpdate)->click();
        QTRY_VERIFY(window.findChild<QTabWidget*>("wireGuardDetailTabs"));
        auto* tabs=window.findChild<QTabWidget*>("wireGuardDetailTabs");
        QCOMPARE(tabs->currentIndex(),2);
        auto* candidate=window.findChild<QPushButton*>("wireGuardConnectCandidate");
        auto* previous=window.findChild<QPushButton*>("wireGuardPreviousVersion");
        auto* topAction=window.findChild<QPushButton*>("wireGuardProfileConnect");
        QVERIFY(candidate&&candidate->isVisible()&&previous&&previous->isVisible());
        QVERIFY(topAction&&topAction->isHidden());
        QVERIFY(banapig::test::requireChild<QLabel>(&window,"wireGuardProfileStatus")->text().contains("候选待启用"));
        tabs->setCurrentIndex(0);
        QVERIFY(topAction->isVisible()&&!candidate->isVisible());
        tabs->setCurrentIndex(2);
        auto* changes=window.findChild<QLabel*>("wireGuardDifferences");
        QTRY_VERIFY(changes->text().contains("10.42.0.0/16")&&changes->text().contains("fd52::/48"));
        QVERIFY(changes->text().contains("密钥已变更"));
        QVERIFY(!changes->text().contains(QString::fromLatin1(QByteArray(32,'c').toBase64())));
        auto* replace=window.findChild<QPushButton*>("wireGuardReplacePaste");
        QVERIFY(replace); replace->click();
        auto* editor=window.findChild<QDialog*>("wireGuardPaste");
        QVERIFY(editor);
        auto* draft=editor->findChild<QPlainTextEdit*>();
        auto updated=next;
        updated.replace("fd52::/48","fd53::/48");
        draft->setPlainText(QString::fromUtf8(updated));
        editor->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok)->click();
        QTRY_VERIFY(window.findChild<QDialog*>("wireGuardImportPreview"));
        auto* save=banapig::test::requireChild<QDialog>(&window,"wireGuardImportPreview")->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Save);
        QTRY_VERIFY(save->isEnabled());
        save->click();
        QTRY_VERIFY(changes->text().contains("fd53::/48"));
        QCOMPARE(controller.wireGuardProfiles().size(),1);
        QCOMPARE(controller.wireGuardProfiles().first().active,profile.candidate);
        QVERIFY(!controller.wireGuardObservation().value("active").toBool());
        const auto output=qEnvironmentVariable("BANAPIG_UI_SCREENSHOTS");
        for (const auto& theme:QStringList{"light","dark","contrast"}) {
            const int scale=theme=="light"?100:120;
            const QSize size=theme=="light"?QSize(1040,720):QSize(840,560);
            UiTheme::setPreferences(theme=="contrast"?QString("system"):theme,scale);
            if (theme=="contrast") UiTheme::applyAppearance(Qt::ColorScheme::Dark,true);
            window.resize(size);
            tabs->setCurrentIndex(2);
            QCoreApplication::processEvents();
            QCOMPARE(window.size(),size);
            QVERIFY(changes->isVisible());
            QTRY_VERIFY(changes->height()>=changes->heightForWidth(changes->width()));
            const int requiredHeight=changes->heightForWidth(changes->width());
            QVERIFY(requiredHeight>changes->fontMetrics().lineSpacing());
            QVERIFY(changes->visibleRegion().boundingRect().height()>=requiredHeight);
            for (int tab:{2,0,1}) {
                tabs->setCurrentIndex(tab);
                QCoreApplication::processEvents();
                if (!output.isEmpty()) {
                    QVERIFY(QDir().mkpath(output));
                    QVERIFY(window.grab().save(output+QString("/wireguard-%1-%2-tab%3.png").arg(theme).arg(scale).arg(tab)));
                }
            }
        }
        UiTheme::setPreferences("system",100);
        const auto beforeService=window.currentRoute();
        banapig::test::requireChild<QPushButton>(&window,"wireGuardOpenService")->click();
        QVERIFY(!window.findChild<QDialog*>("networkServiceDialog"));
        auto* servicePage=window.findChild<QWidget*>("settingsNetworkServiceSection");QVERIFY(servicePage&&servicePage->isVisible());
        QCOMPARE(window.currentRoute(),beforeService);
        auto* settingsWindow=banapig::test::requireChild<QDialog>(&window,"settingsWindow");
        QVERIFY(settingsWindow->isAncestorOf(servicePage));
        QVERIFY(!servicePage->findChild<QCheckBox*>("tunEnabledDraft"));
        auto* capability=servicePage->findChild<QLabel*>("tunServiceStatus");QVERIFY(capability);
        QTRY_VERIFY(!capability->text().isEmpty()&&!capability->text().contains("正在检查"));
        QVERIFY(!banapig::test::requireChild<QPushButton>( servicePage,"retryWireGuardCleanup")->isVisible());
        if (!output.isEmpty()) QVERIFY(settingsWindow->grab().save(output+"/wireguard-service.png"));
        settingsWindow->reject();
        window.navigate(workspaceRoute(WorkspaceArea::Tunnel,WorkspacePage::Logs));
        auto* levels=banapig::test::requireChild<QComboBox>(&window,"tunnelLogLevelFilter");
        auto* logs=banapig::test::requireChild<QPlainTextEdit>(&window,"tunnelLogView");
        // 隧道日志页只显示 WireGuard 来源，级别默认「全部」；应用来源的无关行不得混入。
        QCOMPARE(levels->currentData().toString(),QString("all"));
        controller.diagnostics()->append("app","unrelated fixture");
        controller.diagnostics()->append("wireguard","tunnel fixture");
        QTRY_VERIFY(logs->toPlainText().contains("tunnel fixture"));
        QVERIFY(!logs->toPlainText().contains("unrelated fixture"));
        // Workspace-specific import: proxy form has no tunnel mode; tunnel paste owns WG.
        window.navigate(Route{ViewIds::ProxyProfiles,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Proxy});
        banapig::test::requireChild<QPushButton>(&window,"importSubscription")->click();
        QPointer<ImportDialog> advanced=window.findChild<ImportDialog*>();
        QTRY_VERIFY(advanced&&advanced->isVisible());
        QVERIFY(advanced->isWindow());QVERIFY(!advanced->findChild<QToolButton*>("importTypeWireGuard"));
        advanced->reject();QTRY_VERIFY(advanced.isNull());
        window.navigate(Route{ViewIds::TunnelProfiles,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Tunnel});
        banapig::test::requireChild<QPushButton>(&window,"tunnelProfilePaste")->click();
        auto* extraDraft=window.findChild<QDialog*>("wireGuardPaste");QVERIFY(extraDraft);
        auto* advancedPaste=extraDraft->findChild<QPlainTextEdit*>();QVERIFY(advancedPaste);
        const auto extra=QByteArray("[Interface]\nAddress=10.60.0.2/32\nPrivateKey=")+QByteArray(32,'d').toBase64()+
            "\n[Peer]\nPublicKey="+QByteArray(32,'e').toBase64()+"\nEndpoint=192.0.2.9:51820\nAllowedIPs=10.60.0.0/16\n";
        advancedPaste->setPlainText(QString::fromUtf8(extra));
        extraDraft->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok)->click();
        QTRY_VERIFY(window.findChild<QDialog*>("wireGuardImportPreview"));
        auto* advancedPreview=window.findChild<QDialog*>("wireGuardImportPreview");
        auto* advancedSave=advancedPreview->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Save);
        QTRY_VERIFY(advancedSave->isEnabled());
        advancedSave->click();
        QTRY_COMPARE(controller.wireGuardProfiles().size(),2);
        QTRY_COMPARE(int(window.currentRoute().view),int(ViewIds::TunnelProfiles));
        auto* tunnelProfiles=banapig::test::requireChild<TunnelProfilesPage>(&window,"tunnelProfilesPage");
        QTRY_COMPARE(tunnelProfiles->currentId(),controller.wireGuardProfiles().last().id);
        // P2 复核②：回执按 area 分流——隧道导入的保存结果落在隧道配置页，不能写到代理页的导入提示。
        QVERIFY(!window.findChild<QLabel*>("tunnelProfileImportHint"));
        auto* tunnelReceipt=banapig::test::requireChild<QLabel>(&window,"operationMessage");
        QTRY_VERIFY(tunnelReceipt->text().contains(QStringLiteral("已保存")));
        QVERIFY(!window.findChild<QLabel*>("proxyProfileImportHint"));
        // 隧道上下文导入同理：从隧道配置页粘贴新配置，保存后仍停在隧道配置页并选中新配置。
        banapig::test::requireChild<QPushButton>(&window,"tunnelProfilePaste")->click();
        QPointer<QDialog> pasteEditor=window.findChild<QDialog*>("wireGuardPaste");
        QTRY_VERIFY(pasteEditor);
        auto* tunnelDraft=pasteEditor->findChild<QPlainTextEdit*>();
        QVERIFY(tunnelDraft);
        const auto third=QByteArray("[Interface]\nAddress=10.70.0.2/32\nPrivateKey=")+QByteArray(32,'f').toBase64()+
            "\n[Peer]\nPublicKey="+QByteArray(32,'1').toBase64()+"\nEndpoint=192.0.2.10:51820\nAllowedIPs=10.70.0.0/16\n";
        tunnelDraft->setPlainText(QString::fromUtf8(third));
        pasteEditor->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok)->click();
        QTRY_VERIFY(window.findChild<QDialog*>("wireGuardImportPreview"));
        auto* tunnelPreview=window.findChild<QDialog*>("wireGuardImportPreview");
        auto* tunnelSave=tunnelPreview->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Save);
        QTRY_VERIFY(tunnelSave->isEnabled());
        tunnelSave->click();
        QTRY_COMPARE(controller.wireGuardProfiles().size(),3);
        QTRY_COMPARE(int(window.currentRoute().view),int(ViewIds::TunnelProfiles));
        QTRY_COMPARE(tunnelProfiles->currentId(),controller.wireGuardProfiles().last().id);
    }
    void quickImportCreatesProfileAndOffersAdvancedWindow() {
        QTemporaryDir data; ProfileStore store(data.path(),createPlatformServices());
        QVERIFY(store.load().result.ok);
        Settings settings; settings.startCore=false;
        settings.corePath=QString(BANAPIG_SOURCE_DIR)+"/cores/mihomo.exe";
        settings.mixedPort=isolatedListenerPort(); QVERIFY(settings.mixedPort>0);
        QVERIFY(store.save(settings,{}).ok);
        const auto source=data.path()+"/new.yaml";
        QVERIFY(writeAtomic(source,"proxies: []\nrules: ['MATCH,DIRECT']\n").ok);
        auto downloader=std::make_unique<SubscriptionDownloader>(nullptr,true);
        AppController controller(data.path(),true,nullptr,{},WebsiteTests::defaults(),{},{},{},std::move(downloader));
        QSignalSpy initialized(&controller,&AppController::initialized);
        controller.initialize(); QTRY_COMPARE(initialized.size(),1);
        MainWindow window(&controller); window.resize(1400,720); window.show(); window.navigate(Route{ViewIds::Home});
        auto* add=window.findChild<QPushButton*>("importSubscription"); QVERIFY(add);
        auto* input=window.findChild<QLineEdit*>("proxyProfileImportInput"); QVERIFY(input);
        auto* submit=window.findChild<QPushButton*>("proxyProfileQuickSubmit"); QVERIFY(submit);
        auto* setup=window.findChild<QPushButton*>("homeSetupAction"); QVERIFY(setup && setup->isVisible());
        QCOMPARE(setup->text(),QString("导入配置"));
        QVERIFY(setup->menu());
        setup->menu()->actions().first()->trigger(); QTRY_VERIFY(input->isVisible());
        QVERIFY(!window.findChild<ImportDialog*>());
        QVERIFY(!window.findChild<QWidget*>("quickImportDownload"));
        QCOMPARE(submit->height(),input->parentWidget()->height());
        QVERIFY(submit->height()<=design::ShadowrocketStyle::navigationRowHeight);
        QVERIFY(!submit->isEnabled());

        QSignalSpy imported(&controller,&AppController::operationFinished);
        input->setText("http://127.0.0.1:1/subscription?token=fixture-secret");
        QCOMPARE(input->echoMode(),QLineEdit::Normal);  // URL 明文可见
        QTest::keyClick(input,Qt::Key_Return);
        QTRY_COMPARE(imported.size(),1);
        QCOMPARE(qvariant_cast<OperationId>(imported.first()[2]),OperationId::ProfileImport);
        QVERIFY(!imported.first()[0].toBool());
        QVERIFY(!window.findChild<ImportDialog*>());
        QVERIFY(!input->text().isEmpty());

        input->setText(QUrl::fromLocalFile(source).toString());
        QCOMPARE(input->echoMode(),QLineEdit::Normal);
        add->click();
        QPointer<ImportDialog> dialog=window.findChild<ImportDialog*>();
        QTRY_VERIFY(dialog && dialog->isVisible() && dialog->isWindow());
        QCOMPARE(dialog->windowModality(),Qt::WindowModal);
        QVERIFY(!dialog->isUrl());
        QCOMPARE(dialog->source(),source);
        dialog->reject();
        QTRY_VERIFY(dialog.isNull());
        QCOMPARE(input->text(),QUrl::fromLocalFile(source).toString());
        QTest::keyClick(input,Qt::Key_Return);
        auto* cards=window.findChild<QListView*>("proxyProfileList"); QVERIFY(cards);
        QTRY_COMPARE_WITH_TIMEOUT(cards->model()->rowCount(),1,15000);
        QTRY_VERIFY(input->text().isEmpty());
        QVERIFY(input->isVisible());
        QCOMPARE(imported.size(),2);
        QCOMPARE(controller.state().activeProfile,controller.profiles().first().id);
        QCOMPARE(controller.state().core,CoreState::Stopped);
        QVERIFY(!window.findChild<QLabel*>("proxyProfileImportHint"));
        QTRY_VERIFY(cards->viewport()->mapTo(&window,QPoint()).y()<=180);
        QCOMPARE(cards->model()->index(0,0).data(Qt::DisplayRole).toString(),QString("new"));
        QCOMPARE(cards->model()->index(0,0).data(ProfileRowModel::SourceLabel).toString(),QString("new.yaml"));
        const auto cardRect=cards->visualRect(cards->model()->index(0,0));
        QVERIFY(cardRect.left()<=12);
        QCOMPARE(cardRect.width(),cards->gridSize().width()); QVERIFY(cards->property("columns").toInt()>=1);
        const auto shots=qEnvironmentVariable("BANAPIG_UI_SCREENSHOTS");
        if (!shots.isEmpty()) { QVERIFY(QDir().mkpath(shots)); QVERIFY(window.grab().save(shots+"/single-subscription-card.png")); }
        // The offscreen backend does not reactivate the owner after closing the advanced window.
        if (QGuiApplication::platformName()=="offscreen") QApplication::setActiveWindow(&window);
        window.navigate(Route{ViewIds::Home});
        QVERIFY(!setup->isVisible());
        QCOMPARE(controller.state().activeProfile,controller.profiles().first().id);
        QSignalSpy finished(&controller,&AppController::operationFinished);
        controller.startCore(false);
        QTRY_COMPARE_WITH_TIMEOUT(finished.size(),1,8000);
        QVERIFY2(finished.first()[0].toBool(),qUtf8Printable(finished.first()[1].toString()));
        QVERIFY(!controller.state().activeProfile.isEmpty());
        QVERIFY(!window.findChild<QPushButton*>("profileConnectNext"));
        window.setPage(0); QCOMPARE(window.currentRoute().view,int(ViewIds::Home));
        auto* proxy=window.findChild<QCheckBox*>("systemProxy"); QVERIFY(proxy && proxy->isEnabled());
        QVERIFY(!proxy->isChecked());
        auto* update=window.findChild<QToolButton*>("nodeUpdateProfile");
        QVERIFY(update&&update->isEnabled()); QCOMPARE(update->text(),QString("同步文件"));
        const auto active=controller.profiles().first().active;
        const auto config=QByteArray("proxies: []\nrules: ['DOMAIN,example.test,DIRECT','MATCH,DIRECT']\n");
        QVERIFY(writeAtomic(source,config).ok);
        finished.clear();
        update->click();
        QTRY_COMPARE_WITH_TIMEOUT(finished.size(),1,12000);
        QVERIFY2(finished.first()[0].toBool(),qUtf8Printable(finished.first()[1].toString()));
        QCOMPARE(controller.profiles().first().active,active);
        QVERIFY(controller.profiles().first().candidate!=active);
        QVERIFY(banapig::test::requireChild<QLabel>(&window,"operationMessage")->text().contains("更新待应用"));

        MockHttp subscription;
        QVERIFY(listenIsolated(subscription));
        subscription.handler=[config](const QByteArray&) { return HttpResponse{200,config}; };
        window.setPage(1);
        input->setText(QString("http://127.0.0.1:%1/subscription").arg(subscription.serverPort()));
        finished.clear();
        submit->click();
        QTRY_COMPARE_WITH_TIMEOUT(finished.size(),1,12000);
        QVERIFY2(finished.first()[0].toBool(),qUtf8Printable(finished.first()[1].toString()));
        QCOMPARE(cards->model()->rowCount(),2);
        QVERIFY(input->text().isEmpty());
        QCOMPARE(cards->currentIndex().data(ProfileRowModel::Kind).toString(),QString("remote"));
        QCOMPARE(controller.profiles().first().active,active);
        QCOMPARE(controller.state().activeProfile,controller.profiles().first().id);
        // 主体切换当前；详情、程序选中、Ctrl多选不能触发切换。
        const auto secondId=controller.profiles().last().id;
        auto* collection=banapig::test::requireChild<ProxyProfilesPage>(&window,"proxyProfilesPage");
        auto* grid=collection->cards(); QVERIFY(grid); QCOMPARE(grid->view(),cards);
        QSignalSpy use(grid,&ProfileCardList::currentRequested);
        grid->select(secondId); QCOMPARE(use.size(),0);
        const auto secondIndex=cards->model()->index(1,0);
        cards->activated(secondIndex); QCOMPARE(use.size(),0); // 鼠标activated不重复提交
        QTest::mouseClick(cards->viewport(),Qt::LeftButton,Qt::ControlModifier,cards->visualRect(secondIndex).center());
        QCOMPARE(use.size(),0);
        finished.clear();
        QTest::mouseClick(cards->viewport(),Qt::LeftButton,Qt::NoModifier,cards->visualRect(secondIndex).center());
        QTRY_COMPARE_WITH_TIMEOUT(finished.size(),1,15000);
        QVERIFY2(finished.first()[0].toBool(),qUtf8Printable(finished.first()[1].toString()));
        QCOMPARE(controller.state().activeProfile,secondId);
        QCOMPARE(controller.state().core,CoreState::Running);
        auto* currentCard=qobject_cast<ProfileCardWidget*>(cards->indexWidget(secondIndex)); QVERIFY(currentCard);
        QVERIFY(currentCard->property("currentSubscription").toBool());
        if(!shots.isEmpty()) {
            for(const auto& appearance:QStringList{"light","dark"}) {
                UiTheme::setPreferences(appearance,100);
                QTRY_VERIFY(banapig::test::requireChild<QLabel>( currentCard,"profileCardCurrent")->isVisible());
                QVERIFY(window.grab().save(shots+"/current-subscription-"+appearance+".png"));
            }
            UiTheme::setPreferences("light",100);
        }
        window.setPage(0);
        QTRY_VERIFY(banapig::test::requireChild<QCheckBox>( &window,"proxyWorkspaceToggle")->isVisible());
        QVERIFY(!setup->isVisible());
        if(!shots.isEmpty())QVERIFY(window.grab().save(shots+"/current-run-page.png"));
        window.setPage(1); grid->select(controller.profiles().first().id);
        const auto pendingCandidate=controller.profiles().first().candidate;
        finished.clear(); cards->setFocus(); QTest::keyClick(cards,Qt::Key_Return);
        QTRY_COMPARE_WITH_TIMEOUT(finished.size(),1,15000); QVERIFY(finished.first()[0].toBool());
        QCOMPARE(controller.state().activeProfile,controller.profiles().first().id);
        QCOMPARE(controller.profiles().first().candidate,pendingCandidate);
        QVERIFY(controller.profiles().first().candidate!=controller.profiles().first().active); // 回车选择不暗中应用更新

        auto* local=window.findChild<QPushButton*>("mihomoLocalHomeToggle");
        if(local)QVERIFY(local->text()!=QString("选择配置"));
    }
    void collectionToolsRespectScopeAndBatchSelection() {
        QTemporaryDir root;QVERIFY(seedDashboardFixture(root.path()));AppController controller(root.path(),true);
        QSignalSpy initialized(&controller,&AppController::initialized);controller.initialize(false);QTRY_COMPARE(initialized.size(),1);
        auto remote=controller.profiles().first();remote.id=newId();remote.name="Other";remote.sourceType="url";remote.source="https://example.test/private?token=secret";
        const_cast<QVector<Profile>&>(controller.profiles()).append(remote);
        MainWindow window(&controller);window.resize(1040,720);window.show();window.setPage(1);
        auto* cards=window.findChild<ProxyProfilesPage*>()->cards();auto* list=cards->view();QTRY_COMPARE(list->model()->rowCount(),2);
        auto* batch=window.findChild<QToolButton*>("manageProfileSelection");auto* preview=window.findChild<QToolButton*>("previewCurrentProfile");
        QVERIFY(batch&&preview);QTRY_VERIFY(batch->isVisible());
        for(const auto& name:QStringList{"manageProfileSelection","updateAllProfiles","previewCurrentProfile","reapplyCurrentProfile"}) {
            auto* button=window.findChild<QToolButton*>(name);QVERIFY(button);QCOMPARE(button->size(),QSize(32,32));QVERIFY(!button->accessibleName().isEmpty());
        }
        const auto current=controller.state().activeProfile;QTest::mouseClick(batch,Qt::LeftButton);QVERIFY(cards->batchMode());QVERIFY(cards->selectedIds().isEmpty());
        const auto first=list->model()->index(0,0),second=list->model()->index(1,0);
        QTest::mouseClick(list->viewport(),Qt::LeftButton,Qt::NoModifier,list->visualRect(first).center());
        QTest::mouseClick(list->viewport(),Qt::LeftButton,Qt::NoModifier,list->visualRect(second).center());
        QCOMPARE(cards->selectedIds().size(),2);QCOMPARE(controller.state().activeProfile,current);
        auto* grip=qobject_cast<ProfileCardWidget*>(list->indexWidget(second))->button(ProfileCardWidget::Action::Menu);
        QTest::mouseClick(grip,Qt::LeftButton);QCOMPARE(cards->selectedIds(),QStringList{current});QCOMPARE(controller.state().activeProfile,current);
        QTest::mouseClick(window.findChild<QPushButton*>("finishProfileSelection"),Qt::LeftButton);QVERIFY(!cards->batchMode());
        QVERIFY(preview->isEnabled());QTest::mouseClick(preview,Qt::LeftButton);
        TaskWorkspace* workspace=nullptr;QTRY_VERIFY((workspace=window.findChild<TaskWorkspace*>("taskWorkspace")));QTRY_VERIFY(workspace->isVisible());
        auto* text=window.findChild<QDialog*>("configPreview");QVERIFY(text);QVERIFY(text->findChild<QPlainTextEdit*>()->isReadOnly());
        QCOMPARE(controller.state().activeProfile,current);QVERIFY(!batch->isVisible());
        banapig::test::requireChild<QPushButton>( workspace,"taskBack")->click();QTRY_VERIFY(batch->isVisible());QCOMPARE(controller.state().activeProfile,current);
        const auto shots=qEnvironmentVariable("BANAPIG_UI_SCREENSHOTS");if(!shots.isEmpty()) {QVERIFY(QDir().mkpath(shots));QVERIFY(window.grab().save(shots+"/profile-collection-tools.png"));}
        if(qEnvironmentVariableIsSet("BANAPIG_UI_INTERACTIVE")) {
            window.setWindowTitle("Banapig · isolated drag verification");QTest::qWait(qBound(120000,qEnvironmentVariableIntValue("BANAPIG_UI_INTERACTIVE_MS"),600000));
            QCOMPARE(controller.state().activeProfile,current);QVERIFY(!controller.state().ready);
            if(!shots.isEmpty())QVERIFY(window.grab().save(shots+"/profile-drag-result.png"));
        }
    }
    void cardRenameUsesInlineDraftAndPreservesCurrent() {
        QTemporaryDir root;QVERIFY(seedDashboardFixture(root.path()));AppController controller(root.path(),true);
        QSignalSpy init(&controller,&AppController::initialized);controller.initialize(false);QTRY_COMPARE(init.size(),1);
        MainWindow window(&controller);window.resize(1040,720);window.show();window.setPage(1);
        auto* list=window.findChild<QListView*>("proxyProfileList");QVERIFY(list);const auto index=list->model()->index(0,0);
        const auto id=controller.state().activeProfile;auto* card=qobject_cast<ProfileCardWidget*>(list->indexWidget(index));QVERIFY(card);
        QTest::mouseClick(card->button(ProfileCardWidget::Action::Menu),Qt::LeftButton);
        auto* menu=window.findChild<QMenu*>("profileContextMenu");QVERIFY(menu);auto* rename=menu->findChild<QAction*>("proxyProfileRenameAction");QVERIFY(rename);
        menu->hide();rename->trigger();auto* input=card->findChild<QLineEdit*>("profileInlineName");QVERIFY(input);QTRY_VERIFY(input->isVisible());
        const auto shots=qEnvironmentVariable("BANAPIG_UI_SCREENSHOTS");if(!shots.isEmpty()){QDir().mkpath(shots);QVERIFY(window.grab().save(shots+"/card-inline-rename.png"));}
        QSignalSpy finished(&controller,&AppController::operationFinished);input->setText("Renamed inline");QTest::keyClick(input,Qt::Key_Return);
        QTRY_COMPARE(finished.size(),1);QVERIFY(finished.last()[0].toBool());QCOMPARE(controller.profiles().first().name,QString("Renamed inline"));
        QCOMPARE(controller.state().activeProfile,id);QVERIFY(!input->isVisible());
        card->beginRename();input->setText("Discarded");QTest::keyClick(input,Qt::Key_Escape);QVERIFY(!input->isVisible());
        QCOMPARE(finished.size(),1);QCOMPARE(controller.profiles().first().name,QString("Renamed inline"));QVERIFY(!window.findChild<QInputDialog*>());
    }
    void tunnelCardSelectsWithoutConnectingOrOpeningEditor() {
        QTemporaryDir root;QVERIFY(seedDashboardFixture(root.path()));AppController controller(root.path(),true);
        QSignalSpy initialized(&controller,&AppController::initialized);controller.initialize(false);QTRY_COMPARE(initialized.size(),1);
        WireGuardProfile a;a.id=newId();a.name="First tunnel";a.candidate=newId();auto b=a;b.id=newId();b.name="Second tunnel";
        const_cast<QVector<WireGuardProfile>&>(controller.wireGuardProfiles())={a,b};
        controller.configureWireGuardObservationForTests({{"active",true},{"profile_id",a.id}});
        MainWindow window(&controller);window.resize(1040,720);window.show();window.navigate(Route{ViewIds::TunnelProfiles,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Tunnel});
        auto* list=window.findChild<QListView*>("tunnelProfileList");QVERIFY(list);QTRY_COMPARE(list->model()->rowCount(),2);
        const auto second=list->model()->index(1,0);QTest::mouseClick(list->viewport(),Qt::LeftButton,Qt::NoModifier,list->visualRect(second).center());
        QTRY_COMPARE(controller.selectedWireGuardProfile(),b.id);QCOMPARE(controller.tunnelDetail().profileId,a.id);
        QTRY_VERIFY(second.data(ProfileRowModel::IsCurrent).toBool());QVERIFY(!second.data(ProfileRowModel::IsRunning).toBool());
        QVERIFY(!window.findChild<TaskWorkspace*>("taskWorkspace"));QVERIFY(controller.runningWireGuardProfile().isEmpty());
        const auto shots=qEnvironmentVariable("BANAPIG_UI_SCREENSHOTS");if(!shots.isEmpty()){QDir().mkpath(shots);QVERIFY(window.grab().save(shots+"/tunnel-selection.png"));}
    }
    void savedNodesRemainBrowsableWithoutRuntime() {
        QTemporaryDir root;QVERIFY(seedDashboardFixture(root.path()));
        AppController controller(root.path(),true);QSignalSpy initialized(&controller,&AppController::initialized);
        controller.initialize(false);QTRY_COMPARE(initialized.size(),1);QTRY_VERIFY(controller.nodeDirectory().available);
        MainWindow window(&controller);window.resize(1040,720);window.show();window.setPage(0);
        auto* nodes=window.findChild<QListView*>("nodeList");QVERIFY(nodes);QTRY_VERIFY(nodes->model()->rowCount()>0);
        QTRY_VERIFY(nodes->isVisible());
        QVERIFY(nodes->model()->rowCount()>1);
        const auto item=nodes->model()->index(1,0);
        QTest::mouseClick(nodes->viewport(),Qt::LeftButton,Qt::NoModifier,nodes->visualRect(item).center());
        auto* intent=banapig::test::requireChild<QLabel>(&window,"nodeActionHint");
        QTRY_VERIFY(intent->isVisible()&&intent->text().contains(item.data().toString()));
        for(int i=0;i<nodes->model()->rowCount();++i)QVERIFY(!nodes->model()->index(i,0).data(NodeRowModel::IsCurrent).toBool());
        QVERIFY(!controller.state().ready);QVERIFY(controller.proxies().isEmpty());QCOMPARE(controller.state().core,CoreState::Stopped);
        window.navigate(Route{ViewIds::ProxyTests,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Proxy});
        auto* picker=window.findChild<QComboBox*>("websiteNode");auto* start=window.findChild<QPushButton*>("startWebsiteTests");
        QVERIFY(picker&&start);QTRY_VERIFY(picker->isVisible());QVERIFY(picker->findData("DIRECT")>=0);
        QVERIFY(start->isEnabled());QVERIFY(!window.findChild<QPushButton*>("websiteStartCore"));
        QTRY_VERIFY(!banapig::test::requireChild<QWidget>( &window,"websiteSetup")->isVisible());
        QVERIFY(!controller.state().ready);QCOMPARE(controller.state().core,CoreState::Stopped);
        const auto choice=item.data().toString();
        const auto alternate=choice=="DIRECT"?QString("REJECT"):QString("DIRECT");
        MockHttp api; QVERIFY(listenIsolated(api));
        int writes=0;
        QJsonObject group{{"type","Selector"},{"all",QJsonArray{choice,alternate}},{"now",alternate}};
        api.handler=[&](const QByteArray& request) {
            if (request.startsWith("PUT /proxies/GLOBAL")) {
                ++writes;
                group["now"]=choice;
                return HttpResponse{204,{}};
            }
            return HttpResponse{200,QJsonDocument(group).toJson()};
        };
        controller.configureApiForTests(api.serverPort(),"secret");
        auto& state=const_cast<AppState&>(controller.state());
        state.ready=true;state.core=CoreState::Running;
        const_cast<QJsonObject&>(controller.proxies())={{"GLOBAL",group}};
        emit controller.proxiesChanged();
        emit controller.stateChanged();
        QTRY_COMPARE(writes,1);
        QTRY_COMPARE(controller.proxies().value("GLOBAL").toObject().value("now").toString(),choice);
        QTRY_VERIFY(!controller.state().busy);
        QCOMPARE(writes,1);
    }
    void subscriptionCardsRouteActionsWithoutChangingUse() {
        QTemporaryDir data; QVERIFY(seedDashboardFixture(data.path()));
        AppController controller(data.path(), true);
        QSignalSpy initialized(&controller, &AppController::initialized);
        controller.initialize(); QTRY_COMPARE(initialized.size(), 1);
        Profile remote = controller.profiles().first();
        remote.id = newId(); remote.name = "远程示例 · 备用"; remote.sourceType = "url";
        remote.source = "http://127.0.0.1:1/private-route?token=private";
        remote.updated = "2026-11-18T08:09:00Z";
        const auto localTime = relativeUpdateTime(remote.updated);
        remote.active=newId();
        MainWindow window(&controller); window.resize(1440, 650); window.show(); window.setPage(1);
        auto* list = window.findChild<QListView*>("proxyProfileList"); QVERIFY(list);
        const auto shots = qEnvironmentVariable("BANAPIG_UI_SCREENSHOTS");
        if (!shots.isEmpty()) {
            auto& profiles=const_cast<QVector<Profile>&>(controller.profiles());
            const auto original=profiles;
            for (const auto& name:QStringList{"Office 网络","Home 备用","Test 实验"}) {
                auto sample=remote;
                sample.id=newId();
                sample.name=name;
                sample.candidate=sample.active;
                sample.sourceType=name=="Home 备用"?"file":"url";
                sample.source=sample.sourceType=="file"?"backup.yaml":"https://example.test/sub";
                profiles.append(sample);
            }
            emit controller.profilesChanged();
            UiTheme::setPreferences("light",100);
            window.resize(1040,720);
            QTRY_COMPARE(list->model()->rowCount(),4);
            const auto tile=[list](int row) { return list->visualRect(list->model()->index(row,0)); };
            QTRY_VERIFY(tile(0).isValid() && tile(0).bottom()<tile(1).top()
                && tile(2).top()>tile(1).bottom() && tile(2).bottom()<tile(3).top());
            QVERIFY(QDir().mkpath(shots));
            QVERIFY(window.grab().save(shots+"/profile-reference.png"));
            profiles=original;
            emit controller.profilesChanged();
            UiTheme::setPreferences(controller.settings().appearance,controller.settings().textScale);
            window.resize(1440,650);
        }
        QTRY_VERIFY(list->visualRect(list->model()->index(0,0)).width()>=288);
        QVERIFY(list->property("columns").toInt()==1);
        const auto firstWidth=list->visualRect(list->model()->index(0,0)).width();
        const_cast<QVector<Profile>&>(controller.profiles()).append(remote);
        emit controller.profilesChanged();
        QCOMPARE(list->model()->rowCount(), 2);
        const auto localIndex = list->model()->index(0, 0);
        const auto remoteIndex = list->model()->index(1, 0);
        auto* card=qobject_cast<ProfileCardWidget*>(list->indexWidget(remoteIndex));
        QVERIFY(card);
        QVERIFY(card->property("summaryCard").toBool());
        auto* titleLabel=card->findChild<QLabel*>("profileCardTitle");
        auto* sourceLabel=card->findChild<QLabel*>("profileCardSource");
        auto* timeLabel=card->findChild<QLabel*>("profileCardTime");
        QVERIFY(titleLabel&&sourceLabel&&timeLabel);
        QVERIFY(titleLabel->property("summaryTitle").toBool());
        const auto cardRect=[card](const QWidget* widget) { return QRect(widget->mapTo(card,QPoint()),widget->size()); };
        QTRY_COMPARE(titleLabel->x(),cardRect(sourceLabel).x());
        QTRY_VERIFY(titleLabel->height()>=titleLabel->heightForWidth(titleLabel->width()));
        QTRY_VERIFY(cardRect(sourceLabel).top()>titleLabel->geometry().bottom());
        QTRY_VERIFY(cardRect(timeLabel).top()>=cardRect(sourceLabel).top());
        if (!shots.isEmpty()) { QVERIFY(QDir().mkpath(shots)); QVERIFY(window.grab().save(shots + "/subscription-list.png")); }
        QCOMPARE(localIndex.data(ProfileRowModel::SourceLabel).toString(), QString("本地快照"));
        QCOMPARE(remoteIndex.data(ProfileRowModel::SourceLabel).toString(), QString("http://127.0.0.1:1"));
        QVERIFY(!remoteIndex.data(ProfileRowModel::SourceLabel).toString().contains("private"));
        QVERIFY(!localIndex.data(ProfileRowModel::CanRefresh).toBool());
        QVERIFY(remoteIndex.data(ProfileRowModel::CanRefresh).toBool());
        QCOMPARE(list->viewMode(), QListView::IconMode);
        QVERIFY(list->itemDelegate()->sizeHint({}, remoteIndex).height()>=ProfileCardWidget::CellHeight);
        QVERIFY(list->visualRect(localIndex).bottom() < list->visualRect(remoteIndex).top());
        QCOMPARE(list->visualRect(localIndex).width(),firstWidth);
        QCOMPARE(list->visualRect(remoteIndex).width(),firstWidth);
        window.resize(840, 650);
        QTRY_COMPARE(list->visualRect(localIndex).width(),list->viewport()->width());
        QTRY_VERIFY(list->visualRect(localIndex).bottom()<list->visualRect(remoteIndex).top());
        {
            QVERIFY2(list->visualRect(localIndex).width()<=list->viewport()->width() &&
                     list->visualRect(remoteIndex).width()<=list->viewport()->width(),
                     qPrintable(QString("window=%1, viewport=%2, cells=%3 and %4")
                                    .arg(window.width()).arg(list->viewport()->width())
                                    .arg(list->visualRect(localIndex).width()).arg(list->visualRect(remoteIndex).width())));
        }
        ProfileRowModel idleModel;
        auto idle=remote;
        idle.candidate=idle.active;
        idle.updateError.clear();
        idleModel.setProfiles({idle});
        card->setProfile(idleModel.index(0,0));
        QVERIFY(!card->findChild<QLabel*>("profileCardStatus"));
        QVERIFY(!card->button(ProfileCardWidget::Action::ReviewUpdate)->isVisible());
        card->setProfile(remoteIndex);
        UiTheme::setPreferences("light",120);
        QCoreApplication::processEvents();
        const auto reviewButton=card->button(ProfileCardWidget::Action::ReviewUpdate);
        QVERIFY(reviewButton->isVisible());QCOMPARE(reviewButton->accessibleName(),QString("查看待应用更新"));
        QCOMPARE(reviewButton->size(),QSize(32,32));
        const auto slotRect=[card](const QWidget* w){return QRect(w->mapTo(card,QPoint()),w->size());};
        const auto surface=ProfileCardWidget::surfaceRect(card->rect());
        QVERIFY(surface.contains(slotRect(reviewButton)));
        QCOMPARE(slotRect(reviewButton).right(),surface.right()-design::ShadowrocketStyle::profileCard.rightInset-design::ShadowrocketStyle::profileCard.actionSize);
        QCOMPARE(sourceLabel->x(),titleLabel->x());
        QCOMPARE(sourceLabel->y()+sourceLabel->fontMetrics().ascent(),timeLabel->y()+timeLabel->fontMetrics().ascent());
        QVERIFY(!titleLabel->geometry().intersects(slotRect(reviewButton)));
        QCOMPARE(titleLabel->text(),remote.name);
        QCOMPARE(sourceLabel->text(),QString("订阅 · 待审更新"));
        QCOMPARE(sourceLabel->toolTip(),QString("http://127.0.0.1:1"));
        QCOMPARE(timeLabel->text(),localTime);QVERIFY(!timeLabel->toolTip().isEmpty());
        QVERIFY(!card->findChild<QLabel*>("profileCardUsage"));
        list->setCurrentIndex(remoteIndex);QVERIFY(card->property("selected").toBool());
        if (!shots.isEmpty()) QVERIFY(window.grab().save(shots+"/subscription-grid-840.png"));
        UiTheme::setPreferences("dark",120);QCoreApplication::processEvents();
        QCOMPARE(sourceLabel->y()+sourceLabel->fontMetrics().ascent(),timeLabel->y()+timeLabel->fontMetrics().ascent());
        if (!shots.isEmpty()) QVERIFY(window.grab().save(shots+"/subscription-grid-dark-840.png"));
        auto* localCard=qobject_cast<ProfileCardWidget*>(list->indexWidget(localIndex));
        QVERIFY(localCard->button(ProfileCardWidget::Action::Open)->isVisible());
        QVERIFY(!localCard->button(ProfileCardWidget::Action::Refresh)->isVisible());
        Profile preview=controller.profiles().first();preview.candidate=newId();preview.updateError="fixture update failure";
        ProfileRowModel previewModel;previewModel.setProfiles({preview});previewModel.setState(preview.id,true);
        localCard->setProfile(previewModel.index(0,0));
        QVERIFY(banapig::test::requireChild<QLabel>( localCard,"profileCardCurrent")->isVisible());
        QVERIFY(localCard->button(ProfileCardWidget::Action::ReviewUpdate)->isVisible());
        localCard->setWritable(false);QVERIFY(localCard->button(ProfileCardWidget::Action::ReviewUpdate)->isEnabled());
        localCard->setWritable(true);
        localCard->setProfile(localIndex);
        UiTheme::setPreferences(controller.settings().appearance,controller.settings().textScale);
        window.resize(1440, 650);
        QTRY_VERIFY(list->visualRect(localIndex).bottom() < list->visualRect(remoteIndex).top());
        const auto currentId = controller.state().activeProfile;
        QTest::mouseClick(qobject_cast<ProfileCardWidget*>(list->indexWidget(remoteIndex))->button(ProfileCardWidget::Action::Refresh),Qt::LeftButton);
        QCOMPARE(controller.state().activeProfile, currentId);
        QTRY_VERIFY(!controller.state().busy);
        QTest::mouseClick(qobject_cast<ProfileCardWidget*>(list->indexWidget(remoteIndex))->button(ProfileCardWidget::Action::Menu),Qt::LeftButton);
        auto* menu = window.findChild<QMenu*>("profileContextMenu"); QVERIFY(menu);
        QCOMPARE(menu->property("profileKind").toString(), QString("remote"));
        QVERIFY(menu->findChild<QAction*>("profileCandidateAction"));QVERIFY(menu->findChild<QAction*>("profileUseAction"));
        QVERIFY(menu->findChild<QAction*>("profileDnsAction"));
        menu->hide();
        menu->actions().first()->trigger();
        auto* workspace = window.findChild<TaskWorkspace*>("taskWorkspace"); QVERIFY(workspace);
        QTRY_VERIFY(workspace->isVisible());
        QVERIFY(workspace->context().endsWith(":nodes"));
        QVERIFY(!workspace->findChild<QLabel*>("taskContextSummary"));
        QVERIFY(workspace->editor("nodes"));
        QVERIFY(!banapig::test::requireChild<QTabBar>( workspace,"taskTabs")->isVisible());
        auto* retry=window.findChild<QPushButton*>("retryProxyEntries"); QVERIFY(retry);
        QTRY_VERIFY(retry->isVisible());
        auto* failure=window.findChild<QLabel*>("proxyReadFeedback"); QVERIFY(failure);
        QVERIFY(failure->isVisible());
        QVERIFY(failure->text().contains("配置内容读取失败"));
        QCOMPARE(retry->parentWidget(),failure->parentWidget());
        retry->click();
        QTRY_VERIFY(retry->isVisible());
        auto* entrySearch=workspace->findChild<QLineEdit*>("proxyEntrySearch"); QVERIFY(entrySearch);
        auto* entryList=workspace->findChild<QListWidget*>("editableNodes"); QVERIFY(entryList);
        QVERIFY(!entryList->isVisible());
        entrySearch->setText("没有这个节点");
        if (entryList->count()) QVERIFY(entryList->item(0)->isHidden());
        entrySearch->clear();
        if (entryList->count()) QVERIFY(!entryList->item(0)->isHidden());
        if (!shots.isEmpty()) QVERIFY(window.grab().save(shots + "/subscription-content.png"));
        banapig::test::requireChild<QPushButton>( workspace,"taskBack")->click();
        QTRY_VERIFY(list->isVisible());
        QCOMPARE(list->currentIndex().data(ProfileRowModel::ProfileId).toString(), remote.id);
        auto* reviewControl=qobject_cast<ProfileCardWidget*>(list->indexWidget(remoteIndex))->button(ProfileCardWidget::Action::ReviewUpdate);
        banapig::test::keyboardFocus(reviewControl);
        QTest::keyClick(reviewControl,Qt::Key_Space);
        QTRY_VERIFY((workspace=visibleProfileWorkspace(window))&&workspace->context().endsWith(":candidate"));
        QVERIFY(workspace->editor("candidate"));
        QVERIFY(ui::containerWidget(&window,ContainerIds::ProfileVersions)!=nullptr);
        QCOMPARE(controller.state().activeProfile, currentId);
        banapig::test::requireChild<QPushButton>( workspace,"taskBack")->click();
        QTest::mouseClick(reviewControl,Qt::LeftButton);
        QTRY_VERIFY((workspace=visibleProfileWorkspace(window))&&workspace->context().endsWith(":candidate"));
        QCOMPARE(controller.state().activeProfile, currentId);
        banapig::test::requireChild<QPushButton>( workspace,"taskBack")->click();
        QTest::mouseClick(qobject_cast<ProfileCardWidget*>(list->indexWidget(localIndex))->button(ProfileCardWidget::Action::Menu),Qt::LeftButton);
        QCOMPARE(menu->property("profileKind").toString(), QString("local"));
        QVERIFY(menu->findChild<QAction*>("profileSourceAction"));QVERIFY(menu->findChild<QAction*>("profileChainAction"));
        menu->hide();
        menu->actions().at(1)->trigger();
        QTRY_VERIFY((workspace=visibleProfileWorkspace(window))&&workspace->context().endsWith(":source"));
        auto* sourceEditor = window.findChild<QDialog*>("profilePolicyDialog"); QVERIFY(sourceEditor);
        QVERIFY(sourceEditor->findChild<QLineEdit*>("profileEditName"));
        QCOMPARE(controller.state().activeProfile, currentId);
        banapig::test::requireChild<QPushButton>( workspace,"taskBack")->click();
        QTRY_VERIFY(list->isVisible());
        auto& longProfile=const_cast<Profile&>(controller.profiles().at(1));
        longProfile.name=QString(56,QChar(0x8ba2))+QString(60,u'W')+QStringLiteral("终点");
        const QString host=QString(58,u'w')+QStringLiteral(".")+QString(58,u'm')+QStringLiteral(".example.test");
        longProfile.source="https://"+host+"/config?token=private";
        longProfile.updated=remote.updated;longProfile.updateError.clear();
        const auto longName=longProfile.name;
        emit controller.profilesChanged();
        window.resize(840,650);
        for (const auto& mode : {QString("light"),QString("dark")}) {
            UiTheme::setPreferences(mode,120);
            const auto row=list->model()->index(1,0);
            list->scrollTo(row);
            QTRY_VERIFY(list->visualRect(row).width()>500);
            QTRY_COMPARE(list->visualRect(row).height(),list->gridSize().height());
            auto* fullCard=qobject_cast<ProfileCardWidget*>(list->indexWidget(row)); QVERIFY(fullCard);
            auto* fullTitle=fullCard->findChild<QLabel*>("profileCardTitle");
            auto* fullSource=fullCard->findChild<QLabel*>("profileCardSource");
            auto* fullTime=fullCard->findChild<QLabel*>("profileCardTime");
            QVERIFY(fullTitle&&fullSource&&fullTime);
            QCOMPARE(fullTitle->text(),longName);
            QVERIFY(fullSource->text().contains(QString("待审更新")));
            QCOMPARE(fullSource->toolTip(),"https://"+host);
            QCOMPARE(fullTime->text(),localTime);
            QVERIFY(!fullTitle->wordWrap());
            QTRY_COMPARE(fullTitle->height(),fullTitle->fontMetrics().height());
            QTRY_VERIFY(fullSource->mapTo(fullCard,QPoint()).y()>fullTitle->geometry().bottom());
            const auto* action=fullCard->button(ProfileCardWidget::Action::ReviewUpdate);
            const auto buttonRect=QRect(action->mapTo(fullCard,QPoint()),action->size());
            QVERIFY(fullCard->rect().contains(buttonRect));
            const QRect timeRect(fullTime->mapTo(fullCard,QPoint()),fullTime->size());
            QVERIFY(fullCard->rect().contains(timeRect));
            QVERIFY(timeRect.right()<buttonRect.left());
            QVERIFY(fullSource->geometry().right()<timeRect.left());
            if (!shots.isEmpty()) QVERIFY(window.grab().save(shots+"/subscription-full-text-"+mode+".png"));
        }
        UiTheme::setPreferences(controller.settings().appearance,controller.settings().textScale);
    }
    void subscriptionCardEditingAndReturnPreserveObject() {
        QTemporaryDir data; QVERIFY(seedDashboardFixture(data.path()));
        AppController controller(data.path(),true);
        QSignalSpy initialized(&controller,&AppController::initialized),finished(&controller,&AppController::operationFinished);
        controller.initialize(); QTRY_COMPARE(initialized.size(),1);
        const auto id=controller.profiles().first().id;
        MainWindow window(&controller); window.resize(900,600); window.show(); window.setPage(1);
        auto* list=window.findChild<QListView*>("proxyProfileList"); QVERIFY(list);
        QCOMPARE(list->model()->rowCount(),1);
        QVERIFY(!window.findChild<QToolButton*>("profileOrder"));
        const auto index=list->model()->index(0,0);
        QTest::mouseClick(qobject_cast<ProfileCardWidget*>(list->indexWidget(index))->button(ProfileCardWidget::Action::Menu),Qt::LeftButton);
        auto* menu=window.findChild<QMenu*>("profileContextMenu"); QVERIFY(menu);
        QCOMPARE(menu->property("contextProfileId").toString(),id);
        menu->hide(); menu->actions().at(1)->trigger();
        auto* workspace=window.findChild<TaskWorkspace*>("taskWorkspace"); QVERIFY(workspace);
        QTRY_VERIFY((workspace=visibleProfileWorkspace(window))&&workspace->context().endsWith(":source"));
        auto* editor=window.findChild<QDialog*>("profilePolicyDialog"); QVERIFY(editor);
        auto* name=editor->findChild<QLineEdit*>("profileEditName"); QVERIFY(name);
        const auto original=name->text(); name->setText("尚未保存");
        QTimer::singleShot(0,&window,[&window] { if (auto* box=window.findChild<QMessageBox*>()) box->button(QMessageBox::No)->click(); });
        banapig::test::requireChild<QPushButton>( workspace,"taskBack")->click();
        QVERIFY(workspace->isVisible()); QCOMPARE(name->text(),QString("尚未保存"));
        name->setText(original);
        banapig::test::requireChild<QPushButton>( workspace,"taskBack")->click();
        QTRY_VERIFY(list->isVisible()); QCOMPARE(finished.size(),0);
        QTest::mouseClick(qobject_cast<ProfileCardWidget*>(list->indexWidget(index))->button(ProfileCardWidget::Action::Menu),Qt::LeftButton);
        menu->hide(); menu->actions().at(1)->trigger();
        QTRY_VERIFY((workspace=visibleProfileWorkspace(window))&&workspace->context().endsWith(":source"));
        editor=window.findChild<QDialog*>("profilePolicyDialog"); QVERIFY(editor);
        name=editor->findChild<QLineEdit*>("profileEditName"); QVERIFY(name);
        name->setText("新的配置名称");
        editor->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Save)->click();
        QTRY_COMPARE(finished.size(),1); QVERIFY2(finished.last()[0].toBool(),qUtf8Printable(finished.last()[1].toString()));
        QCOMPARE(controller.profiles().first().id,id);
        QCOMPARE(controller.profiles().first().name,QString("新的配置名称"));
        QCOMPARE(list->model()->index(0,0).data(Qt::DisplayRole).toString(),QString("新的配置名称"));
    }
    void subscriptionCardReturnRestoresGridPosition() {
        QTemporaryDir data; QVERIFY(seedDashboardFixture(data.path()));
        AppController controller(data.path(),true); QSignalSpy initialized(&controller,&AppController::initialized);
        controller.initialize(); QTRY_COMPARE(initialized.size(),1);
        for (int i=0;i<18;++i) {
            Profile extra=controller.profiles().first(); extra.id=newId(); extra.name=QString("配置 %1").arg(i);
            const_cast<QVector<Profile>&>(controller.profiles()).append(extra);
        }
        MainWindow window(&controller); window.resize(900,570); window.show(); window.setPage(1);
        auto* list=window.findChild<QListView*>("proxyProfileList"); QVERIFY(list);
        QCOMPARE(list->model()->rowCount(),19);
        auto* directory=window.findChild<QScrollArea*>("combinedProfilesScroll"); QVERIFY(directory);
        auto* scroll=directory->verticalScrollBar();
        QTRY_VERIFY(scroll->maximum()>0);
        scroll->setValue(scroll->maximum()/2);
        const int position=scroll->value();
        const QPoint point=directory->viewport()->mapToGlobal(QPoint(20,directory->viewport()->height()/2));
        const auto index=list->indexAt(list->viewport()->mapFromGlobal(point)); QVERIFY(index.isValid());
        const auto id=index.data(ProfileRowModel::ProfileId).toString();
        QTest::mouseClick(qobject_cast<ProfileCardWidget*>(list->indexWidget(index))->button(ProfileCardWidget::Action::Menu),Qt::LeftButton);
        auto* menu=window.findChild<QMenu*>("profileContextMenu"); QVERIFY(menu);
        QCOMPARE(menu->property("contextProfileId").toString(),id);
        menu->hide(); list->setCurrentIndex(list->model()->index(0,0));
        menu->actions().first()->trigger();
        auto* workspace=window.findChild<TaskWorkspace*>("taskWorkspace"); QVERIFY(workspace);
        QTRY_VERIFY(workspace->context().endsWith(":nodes"));
        QVERIFY(workspace->context().contains(id));
        QVERIFY(workspace->editor("nodes"));
        banapig::test::requireChild<QPushButton>( workspace,"taskBack")->click();
        QTRY_VERIFY(list->isVisible());
        QTRY_COMPARE(scroll->value(),position);
        QCOMPARE(list->currentIndex().data(ProfileRowModel::ProfileId).toString(),id);
    }
    void subscriptionOrderKeepsSelectedObject() {
        QTemporaryDir data; QVERIFY(seedDashboardFixture(data.path()));
        auto platform=createPlatformServices(); ProfileStore store(data.path(),platform);
        auto loaded=store.load(); QVERIFY(loaded.result.ok);
        Profile second=loaded.profiles.first(); second.id=newId(); second.name="第二个配置";
        const auto secondId=second.id;
        loaded.profiles.append(second);
        QVERIFY(store.save(loaded.settings,loaded.profiles).ok);
        AppController controller(data.path(),true);
        QSignalSpy initialized(&controller,&AppController::initialized),finished(&controller,&AppController::operationFinished);
        controller.initialize(); QTRY_COMPARE(initialized.size(),1);
        MainWindow window(&controller); window.resize(900,600); window.show(); window.setPage(1);
        auto* cards=window.findChild<QListView*>("proxyProfileList"); QVERIFY(cards);
        QTRY_COMPARE(cards->model()->rowCount(),2);
        cards->setCurrentIndex(cards->model()->index(1,0));
        auto* card=qobject_cast<ProfileCardWidget*>(cards->indexWidget(cards->model()->index(1,0)));
        QTest::mouseClick(card->button(ProfileCardWidget::Action::Menu),Qt::LeftButton);
        auto* menu=window.findChild<QMenu*>("profileContextMenu");QVERIFY(menu);QTRY_VERIFY(menu->isVisible());
        auto* up=menu->findChild<QAction*>("profileMoveUp");QVERIFY(up&&up->isEnabled());menu->hide();up->trigger();
        QTRY_COMPARE(finished.size(),1); QVERIFY(finished.last()[0].toBool());
        QCOMPARE(controller.profiles().first().id,secondId);
        QCOMPARE(cards->currentIndex().data(ProfileRowModel::ProfileId).toString(),secondId);
    }
    void subscriptionRollbackRequiresExplicitConfirmation() {
        QTemporaryDir data; QVERIFY(seedDashboardFixture(data.path()));
        AppController controller(data.path(),true);
        QSignalSpy initialized(&controller,&AppController::initialized),finished(&controller,&AppController::operationFinished);
        controller.initialize(); QTRY_COMPARE(initialized.size(),1);
        auto& profile=const_cast<Profile&>(controller.profiles().first());
        profile.lastGood="previous-verified-version";
        const auto active=profile.active;
        MainWindow window(&controller); window.resize(900,600); window.show(); window.setPage(1);
        auto* cards=window.findChild<QListView*>("proxyProfileList"); QVERIFY(cards);
        QTest::mouseClick(qobject_cast<ProfileCardWidget*>(cards->indexWidget(cards->model()->index(0,0)))->button(ProfileCardWidget::Action::Menu),Qt::LeftButton);
        auto* menu=window.findChild<QMenu*>("profileContextMenu"); QVERIFY(menu);
        menu->hide(); menu->actions().at(1)->trigger();
        auto* editor=window.findChild<QDialog*>("profilePolicyDialog"); QVERIFY(editor);
        auto* rollback=editor->findChild<QAction*>("rollbackProfile"); QVERIFY(rollback);
        rollback->trigger();
        QPointer<QMessageBox> prompt=editor->findChild<QMessageBox*>("profileVersionConfirmation"); QVERIFY(prompt);
        QVERIFY(prompt->text().contains(profile.lastGood));
        QCOMPARE(prompt->defaultButton(),prompt->button(QMessageBox::No));
        prompt->button(QMessageBox::No)->click();
        QCOMPARE(finished.size(),0);
        QCOMPARE(controller.profiles().first().active,active);
        QVERIFY(editor->isVisible());

        // The catalog points at a missing prior payload. Confirmation must fail without losing the editor or active version.
        QTRY_VERIFY(prompt.isNull());
        rollback->trigger();
        QTRY_VERIFY((prompt=editor->findChild<QMessageBox*>("profileVersionConfirmation"))&&prompt->isVisible());
        prompt->button(QMessageBox::Yes)->click();
        QTRY_COMPARE(finished.size(),1);
        QVERIFY(!finished.first().first().toBool());
        QCOMPARE(controller.profiles().first().active,active);
        QVERIFY(editor->isVisible());
        QVERIFY(rollback->isEnabled());
    }
    void groupPickerSearchKeepsStablePopupAndSelection() {
        QWidget anchor; anchor.resize(36, 32); anchor.move(100, 100); anchor.show();
        auto* picker = new GroupPickerPopup(&anchor);
        QPointer<GroupPickerPopup> guard = picker;
        picker->addChoice("HK", false);
        picker->addChoice("JP", true);
        picker->addChoice("SG", false);
        QString chosen;
        picker->chosen = [&chosen](const QString& group) { chosen = group; };
        picker->openBelow(&anchor);
        QTRY_VERIFY(picker->isVisible());
        const QRect firstGeometry = picker->geometry();
        QCOMPARE(picker->grab().toImage().pixelColor(0, 0).alpha(), 0);
        const auto output = qEnvironmentVariable("BANAPIG_UI_SCREENSHOTS");
        if (!output.isEmpty()) { QVERIFY(QDir().mkpath(output)); QVERIFY(picker->grab().save(output + "/group-picker.png")); }
        auto* search = picker->findChild<QLineEdit*>("groupSearch");
        auto* choices = picker->findChild<QListWidget*>("groupChoices");
        QVERIFY(search && choices);
        QCOMPARE(choices->count(), 3);
        QCOMPARE(choices->currentItem()->data(Qt::UserRole).toString(), QString("JP"));
        QTest::keyClicks(search, "SG");
        QCOMPARE(picker->geometry(), firstGeometry);
        QVERIFY(choices->item(0)->isHidden());
        QVERIFY(choices->item(1)->isHidden());
        QCOMPARE(choices->currentItem()->text(), QString("SG"));
        QTest::keyClick(search, Qt::Key_Return);
        QCOMPARE(chosen, QString("SG"));
        QTRY_VERIFY(guard.isNull());
    }
    void initTestCase() {
        QVERIFY(banapig::Translation::instance().setLanguage("zh_CN"));
        // Match the production QApplication font, including item delegate fallback.
        QApplication::setFont(QFont("Microsoft YaHei UI",9));
        WidgetStyle::install();
    }
    void groupedRowHoverCoversWholeInterior() {
        QWidget canvas; auto* column=new QVBoxLayout(&canvas); auto* rows=PrototypeUi::group(column);
        auto* first=PrototypeUi::row(rows,"first","第一行",UiIcons::Glyph::Globe);
        auto* middle=PrototypeUi::row(rows,"middle","中间行",UiIcons::Glyph::Globe);
        auto* last=PrototypeUi::row(rows,"last","末行",UiIcons::Glyph::Globe);
        canvas.resize(360,200); canvas.show(); QCoreApplication::processEvents();
        for (auto* item:{first,middle,last}) {
            item->setFocusPolicy(Qt::NoFocus);
            item->setAttribute(Qt::WA_UnderMouse,true); item->update();
            const auto image=item->grab().toImage();
            const int x=image.width()/2, dpr=qMax(1.0,image.devicePixelRatio());
            const int y=qMin(image.height()-2,int((item->height()-4)*dpr));
            QCOMPARE(image.pixelColor(x,y),QColor(UiTheme::Hover));
            // Every row has the same inset interaction surface; the outer edge stays unpainted.
            const qreal scale=image.devicePixelRatio();
            QVERIFY(image.pixelColor(0,qRound(item->height()/2*scale))!=QColor(UiTheme::Hover));
            QCOMPARE(image.pixelColor(image.width()/2,qRound(item->height()/2*scale)),QColor(UiTheme::Hover));
            item->setAttribute(Qt::WA_UnderMouse,false);
        }
    }
    void changingSectionRestoresNetworkSettingsDraft() {
        QTemporaryDir data; AppController controller(data.path(),true);
        QSignalSpy initialized(&controller,&AppController::initialized);
        controller.initialize(); QTRY_COMPARE(initialized.size(),1);
        MainWindow window(&controller); window.resize(940,700); window.show(); window.setPage(6);
        auto* editor=banapig::test::openRuntimeSettings(window); QVERIFY(editor);
        auto* port=editor->findChild<QSpinBox*>("mixedPort"); QVERIFY(port);
        const auto original=port->value();port->setValue(original+1);
        window.navigate(Route{ViewIds::Home});window.setPage(6);
        QCOMPARE(port->value(),original+1);QCOMPARE(controller.settings().mixedPort,original);
        auto* same=banapig::test::openRuntimeSettings(window);QCOMPARE(same,editor);
        port->setValue(original);editor->reject();QCoreApplication::processEvents();
        QVERIFY(!window.findChild<QPushButton*>("applySettings"));
        QVERIFY(!window.findChild<QPushButton*>("discardNetworkSettings"));

    }
    void settingsDirectoryOwnsNetworkAndCoreTasks() {
        QTemporaryDir data; AppController controller(data.path(),true);
        QSignalSpy initialized(&controller,&AppController::initialized);
        controller.initialize(); QTRY_COMPARE(initialized.size(),1);
        MainWindow window(&controller); window.resize(940,700); window.show(); window.setPage(6);
        auto* directory=window.findChild<QScrollArea*>("settingsDirectoryScroll");QVERIFY(directory);
        QVERIFY(!window.findChild<QSpinBox*>("mixedPort"));
        QVERIFY(window.findChild<QPushButton*>("settingsRuntimeRow"));
        QVERIFY(window.findChild<QPushButton*>("manageCoreUpdate"));
        auto* editor=banapig::test::openRuntimeSettings(window);QVERIFY(editor&&editor->isVisible());
        QVERIFY(!directory->isAncestorOf(editor));
        for(const auto& name:{"mixedPort","coreLogLevel","customCorePath","ipv6Mode","unifiedDelayMode"})QVERIFY(editor->findChild<QWidget*>(name));
        QVERIFY(!window.findChild<QPushButton*>("applySettings"));editor->reject();
        QSignalSpy finished(&controller,&AppController::operationFinished);
        controller.updateAppearance("neon",100);QCOMPARE(finished.size(),1);QVERIFY(!finished.last()[0].toBool());
        QVERIFY(banapig::test::requireChild<QLabel>( &window,"operationAlarm")->toolTip().contains(finished.last()[1].toString()));

    }
    void settingsSearchDoesNotRearrangeDirtyNetworkTask() {
        QTemporaryDir data; AppController controller(data.path(),true);
        QSignalSpy initialized(&controller,&AppController::initialized);
        controller.initialize(); QTRY_COMPARE(initialized.size(),1);
        MainWindow window(&controller); window.resize(940,700); window.show(); window.setPage(6);
        auto* editor=banapig::test::openRuntimeSettings(window);QVERIFY(editor);
        auto* port=editor->findChild<QSpinBox*>("mixedPort");const auto saved=port->value();port->setValue(saved+1);
        auto* stack=window.findChild<QScrollArea*>("settingsDirectoryScroll");const auto geometry=stack->geometry();
        auto* search=window.findChild<SettingsSearch*>();QVERIFY(search);
        emit search->anchorRequested(window.findChild<QPushButton*>("settingsRuntimeRow"));
        QCOMPARE(stack->geometry(),geometry);QCOMPARE(port->value(),saved+1);QVERIFY(editor->isVisible());
        port->setValue(saved);editor->reject();

    }
    void changingSectionRestoresEmbeddedTaskDraft() {
        QTemporaryDir data; QVERIFY(seedDashboardFixture(data.path())); AppController controller(data.path(),true);
        QSignalSpy initialized(&controller,&AppController::initialized); controller.initialize(); QTRY_COMPARE(initialized.size(),1);
        MainWindow window(&controller); window.resize(900,600); window.show(); window.navigate(Route{ViewIds::Settings});
        auto* editor=new QDialog(&window); editor->setObjectName("navigationDraftFixture");
        auto* input=new QLineEdit(editor); input->setText("unsaved");
        DialogDraftGuard::protect(editor,[input] { return !input->text().isEmpty(); });
        window.presentTask(editor,"navigation-draft"); QTRY_VERIFY(editor->isVisible());
        window.navigate(Route{ViewIds::Home});
        QCOMPARE(window.currentRoute().view,int(ViewIds::Home));
        QCOMPARE(input->text(),QString("unsaved"));
        window.navigate(Route{ViewIds::Settings});
        QCOMPARE(window.currentRoute().view,int(ViewIds::Settings));
        QVERIFY(editor->isVisible()); QCOMPARE(input->text(),QString("unsaved"));
    }
    void rulesNextStepOnlyNavigatesWithoutOpeningTheEditor() {
        QTemporaryDir data; QVERIFY(seedDashboardFixture(data.path())); AppController controller(data.path(),true);
        QSignalSpy initialized(&controller,&AppController::initialized); controller.initialize(); QTRY_COMPARE(initialized.size(),1);
        MainWindow window(&controller); window.resize(900,600); window.show();
        window.navigate(Route{ViewIds::Rules}); QCoreApplication::processEvents();
        auto* tabs=window.findChild<QTabWidget*>("rulesTabs");
        auto* next=window.findChild<QPushButton*>("rulesNextStep");
        QVERIFY(tabs); QVERIFY(next);
        QCOMPARE(tabs->currentIndex(),1);
        // 未就绪时下一步只导航到启动位置，不打开规则覆盖层。
        QVERIFY(next->isVisible()); QCOMPARE(next->text(),QString("前往运行"));
        next->click();
        QCOMPARE(window.currentRoute().view,int(ViewIds::Home));
        QVERIFY(!window.findChild<RuleOverlayDialog*>());
        // 来源页签同样没有编辑/提交入口。
        window.navigate(Route{ViewIds::Rules}); QCoreApplication::processEvents();
        tabs->setCurrentIndex(0); QCoreApplication::processEvents();
        QVERIFY(!next->isVisible());
        QVERIFY(!window.findChild<QPushButton*>("saveCustomRules"));
        QVERIFY(!window.findChild<QPushButton*>("addCustomRule"));
    }
    void settingsSearchKeepsDirtyTaskVisible() {
        QTemporaryDir data; QVERIFY(seedDashboardFixture(data.path())); AppController controller(data.path(),true);
        QSignalSpy initialized(&controller,&AppController::initialized); controller.initialize(); QTRY_COMPARE(initialized.size(),1);
        MainWindow window(&controller); window.resize(900,600); window.show(); window.navigate(Route{ViewIds::Settings});
        auto* stack=window.findChild<QScrollArea*>("settingsDirectoryScroll");
        QCOMPARE(window.findChild<QScrollArea*>("settingsDirectoryScroll"),stack);
        auto* strip=window.findChild<QWidget*>("settingsSearchStrip");
        QVERIFY(strip && strip->isVisible());
        QVERIFY(strip->height()<72);
        auto* search=window.findChild<QLineEdit*>("settingsSearch");
        QVERIFY(search && search->isVisible());
        auto* directory=window.findChild<QWidget*>("settingsDirectory");
        QVERIFY(directory && directory->isVisible());
        search->setText("外观");
        QTest::keyClick(search,Qt::Key_Return);
        QCOMPARE(window.findChild<QScrollArea*>("settingsDirectoryScroll"),stack);
        QVERIFY(directory->isVisible());
        auto* appearanceRow=window.findChild<QWidget*>("settingsAppearanceRow");
        QVERIFY(appearanceRow->isVisible());
        QVERIFY(appearanceRow->property("located").toBool());
        window.navigate(Route{ViewIds::Home});
        window.navigate(Route{ViewIds::Settings});
        QCOMPARE(window.findChild<QScrollArea*>("settingsDirectoryScroll"),stack);
        QVERIFY(directory->isVisible());
        QVERIFY(search->isVisible());
        QVERIFY(appearanceRow->isVisible());
        search->clear();
        window.navigate(Route{ViewIds::Settings,1});
        auto* runtimeEditor=banapig::test::openRuntimeSettings(window); QVERIFY(runtimeEditor); auto* port=runtimeEditor->findChild<QSpinBox*>("mixedPort");
        QVERIFY(stack); QVERIFY(port); QVERIFY(search);
        QVERIFY(search->isVisible());
        const int changed=port->value()+1; port->setValue(changed);
        auto* locator=window.findChild<SettingsSearch*>();
        QVERIFY(locator);
        emit locator->anchorRequested(window.findChild<QCheckBox*>("autoStart"));
        QCOMPARE(window.findChild<QScrollArea*>("settingsDirectoryScroll"),stack);
        QCOMPARE(port->value(),changed);
        QVERIFY(port->isVisible());
        for (auto* row:window.findChildren<QWidget*>("settingRow"))
            if (row->property("settingSearchName").toString()=="登录启动") QVERIFY(!row->property("located").toBool());
    }
    void nodeViewSwitchAndBookmarkUseVisibleSelection() {
        QTemporaryDir data; QVERIFY(seedDashboardFixture(data.path())); AppController controller(data.path(),true);
        QSignalSpy initialized(&controller,&AppController::initialized); controller.initialize(); QTRY_COMPARE(initialized.size(),1);
        auto& state=const_cast<AppState&>(controller.state()); state.ready=true; state.core=CoreState::Running; state.proxy=ProxyState::Owned;
        auto& proxies=const_cast<QJsonObject&>(controller.proxies());
        proxies={{"A",QJsonObject{{"type","Direct"}}},{"C",QJsonObject{{"type","Direct"}}},
                 {"B",QJsonObject{{"type","Selector"},{"now","C"},{"all",QJsonArray{"C"}}}},
                 {"G",QJsonObject{{"type","Selector"},{"now","A"},{"all",QJsonArray{"A","B"}}}}};
        MainWindow window(&controller); window.resize(900,600); window.show();
        controller.proxiesChanged();
        window.restoreNodeBookmark({{"profile",state.activeProfile},{"group","G"},{"view",0}});
        auto* rows=window.findChild<QListView*>("nodeList");
        auto* cards=window.findChild<QListView*>("nodeCards");
        QVERIFY(rows); QVERIFY(cards);
        QModelIndex a;
        for (int i=0;i<rows->model()->rowCount();++i) if (rows->model()->index(i,0).data(Qt::DisplayRole).toString()=="A") a=rows->model()->index(i,0);
        QVERIFY(a.isValid());
        QCOMPARE(a.data(Qt::DisplayRole).toString(),QString("A"));
        rows->setCurrentIndex(a);
        window.setMemberView(1);
        QCOMPARE(cards->currentIndex().data(Qt::UserRole).toString(),QString("A"));
        if (const auto output=qEnvironmentVariable("BANAPIG_UI_SCREENSHOTS"); !output.isEmpty()) {
            QVERIFY(QDir().mkpath(output)); QVERIFY(window.grab().save(output+"/node-card-details-affordance.png"));
        }
        const auto currentCard=cards->currentIndex();
        const auto detailsPoint=WindowParts::NodeCardDelegate::infoRect(cards->visualRect(currentCard).adjusted(3,3,-5,-5)).center();
        QTest::mouseClick(cards->viewport(),Qt::LeftButton,{},detailsPoint);
        auto* nodeDetails=window.findChild<QFrame*>("nodeDetailsDrawer"); QTRY_VERIFY(nodeDetails && nodeDetails->isVisible());
        QCOMPARE(banapig::test::requireChild<QLabel>(&window,"drawerTitle")->text(),QString("A"));
        QCOMPARE(cards->currentIndex(),currentCard);
        banapig::test::requireChild<QToolButton>( nodeDetails,"drawerClose")->click();
        for (int i=0;i<cards->model()->rowCount();++i) if (cards->model()->index(i,0).data(Qt::UserRole).toString()=="B") cards->setCurrentIndex(cards->model()->index(i,0));
        QCOMPARE(window.nodeBookmark().value("member").toString(),QString("B"));
        window.setMemberView(0);
        QCOMPARE(rows->currentIndex().data(Qt::DisplayRole).toString(),QString("B"));
        const auto point=rows->visualRect(rows->currentIndex()).center();
        QContextMenuEvent context(QContextMenuEvent::Mouse,point,rows->viewport()->mapToGlobal(point));
        QApplication::sendEvent(rows->viewport(),&context);
        auto* favorite=rows->findChild<QMenu*>("nodeFavoriteMenu");
        QVERIFY(favorite); QTRY_VERIFY(favorite->isVisible());
        QCOMPARE(favorite->actions().first()->text(),QString("收藏此成员"));
        favorite->hide();
        window.setMemberView(1);
        banapig::test::requireChild<QAction>(&window,"enterGroup")->trigger();
        QCOMPARE(window.nodeBookmark().value("group").toString(),QString("B"));
    }
    // H2：独立图标按钮（无文字或单符号）的可点击尺寸不得低于 32 DIP。
    // 口径：只约束"图标型"按钮；文字链接与状态栏密集动作按 @ControlMinimum 走白名单。
    // M4：禁用态必须真的变灰（用 Disabled token），而不是沿用正文/次级色。
    // M4：禁用态必须真的用 Disabled token 着色（而不是沿用正文/次级色）。
    // M4：禁用态的文本主色必须是 Disabled token（而不是沿用正文/次级色）。
    void switchKnobKeepsContrastAcrossThemes() {
        const auto restore=qScopeGuard([]{UiTheme::setPreferences("system",100);});
        for(const auto& theme:QStringList{"light","dark"})for(int scale:{100,120}) {
            UiTheme::setPreferences(theme,scale);WindowParts::ProxySwitch control;control.resize(80,40);control.show();
            for(bool enabled:{false,true})for(bool checked:{false,true}) {
                control.setEnabled(enabled);control.setChecked(checked);QCoreApplication::processEvents();
                const auto image=control.grab().toImage();const auto dpr=image.devicePixelRatio();
                const int x=control.width()-WindowParts::ProxySwitch::TrackWidth+(checked?WindowParts::ProxySwitch::TrackWidth-WindowParts::ProxySwitch::Inset-WindowParts::ProxySwitch::Knob/2:WindowParts::ProxySwitch::Inset+WindowParts::ProxySwitch::Knob/2);
                QCOMPARE(image.pixelColor(qRound(x*dpr),qRound(control.height()/2*dpr)),QColor(design::ShadowrocketStyle::switchKnob));
            }
        }
    }
    void disabledControlsUseDisabledColour() {
        // 取"深色像素里出现次数最多的颜色"，即文字主体色（忽略高亮背景与抗锯齿边缘）。
        const auto textColour = [](const QImage& image, const QRect& area) {
            QHash<QString,int> counts;
            const auto rect = area.isNull() ? image.rect() : area.intersected(image.rect());
            for (int y = rect.top(); y <= rect.bottom(); ++y)
                for (int x = rect.left(); x <= rect.right(); ++x) {
                    const QColor pixel = image.pixelColor(x, y);
                    if (pixel.alpha() < 200) continue;
                    if (pixel.lightness() > 170) continue;
                    counts[pixel.name()] += 1;
                }
            QString best; int bestCount = 0;
            for (auto it = counts.begin(); it != counts.end(); ++it)
                if (it.value() > bestCount) { best = it.key(); bestCount = it.value(); }
            return best;
        };
        const auto ink = QColor(UiTheme::Ink).name();
        const auto disabled = QColor(UiTheme::Disabled).name();

        // 大字号：确保字形核心有实色像素，断言不依赖字体 hinting/字体目录（test.ps1 会注入 QT_QPA_FONTDIR）。
        const auto enlarge=[ ](QWidget* widget) { QFont font=widget->font(); font.setPointSizeF(20); widget->setFont(font); };
        ElidedLabel label(QStringLiteral("禁用态文案样本"));
        enlarge(&label);
        label.resize(240, 40);
        label.show();
        QCoreApplication::processEvents();
        QCOMPARE(textColour(label.grab().toImage(), QRect()), ink);
        label.setEnabled(false);
        QCoreApplication::processEvents();
        QCOMPARE(textColour(label.grab().toImage(), QRect()), disabled);

        WindowParts::MenuPushButton button(QStringLiteral("菜单项"));
        enlarge(&button);
        button.setMenu(new QMenu(&button));
        button.resize(200, 40);
        button.show();
        QCoreApplication::processEvents();
        QCOMPARE(textColour(button.grab().toImage(), QRect(12,4,82,20)), ink);
        button.setEnabled(false);
        QCoreApplication::processEvents();
        QCOMPARE(textColour(button.grab().toImage(), QRect(12,4,82,20)), disabled);
    }

    // M6：多行控件高度必须随字号缩放，而不是写死像素。
    // M6：多行控件高度必须随字号缩放，而不是写死像素。
    // M6：多行控件的高度由 UiTheme::linesHeight 计算，必须跟随字号缩放。
    // 四处使用点（YAML 列表编辑、TUN 排除路由、网站测试详情、流量图）都接在 AppearanceNotifier 上。
    // M6：多行控件高度必须由 UiTheme::linesHeight 计算并跟随字号，不允许写死像素。
    // M2：策略组选择器过滤无结果时必须给提示，而不是留一块空白。
    // M3：规则行的键盘顺序必须与视觉顺序一致。
    // 颜色审计 P1：浅色下 hover/pressed/selection 必须与静止态有可感知差异。
    void stateFillStepsArePerceptible() {
        const auto channel=[](double v) { v/=255.0; return v<=0.03928 ? v/12.92 : std::pow((v+0.055)/1.055, 2.4); };
        const auto luminance=[&channel](const QColor& color) {
            return 0.2126*channel(color.red())+0.7152*channel(color.green())+0.0722*channel(color.blue());
        };
        const auto lighten25=[](double y) { return y>0.008856 ? std::pow(y,1.0/3.0)*116.0-16.0 : y*903.3; };
        const auto contrast=[&luminance](const QColor& a, const QColor& b) {
            const auto la=luminance(a)+0.05, lb=luminance(b)+0.05;
            return la>lb ? la/lb : lb/la;
        };
        const auto lstar25=[&luminance,&lighten25](const QColor& color) { return lighten25(luminance(color)); };

        const QColor control(UiTheme::Control), hover(UiTheme::Hover), pressed(UiTheme::Pressed),
                     selection(UiTheme::Selection), window(UiTheme::Window);
        QVERIFY2(lstar25(control)-lstar25(hover) >= 2.0,
                 qPrintable(QStringLiteral("hover 与 control 明度差过小: %1").arg(lstar25(control)-lstar25(hover))));
        QVERIFY2(lstar25(control)-lstar25(pressed) >= 5.0,
                 qPrintable(QStringLiteral("pressed 与 control 明度差过小: %1").arg(lstar25(control)-lstar25(pressed))));
        QVERIFY2(contrast(selection, window) >= 1.18,
                 qPrintable(QStringLiteral("selection 与 window 对比不足: %1").arg(contrast(selection, window))));
    }

    void rulesReadOnlyPageHasSingleSurface() {
        QTemporaryDir data; QVERIFY(seedDashboardFixture(data.path()));
        AppController controller(data.path(), true);
        QSignalSpy initialized(&controller, &AppController::initialized);
        controller.initialize(); QTRY_COMPARE(initialized.size(), 1);
        MainWindow window(&controller); window.resize(1200, 800); window.show();
        window.navigate(Route{ViewIds::Rules});
        QCoreApplication::processEvents();
        auto* tabs=window.findChild<QTabWidget*>("rulesTabs"); QVERIFY(tabs);
        QCOMPARE(tabs->count(),2); QCOMPARE(tabs->tabText(1),QString("内核实际规则"));
        QVERIFY2(!window.findChild<QPushButton*>("advancedRules"),"规则页不应再有「完整规则编辑」入口");
        QVERIFY(!window.findChild<QPushButton*>("addCustomRule"));
        QVERIFY(!window.findChild<QPushButton*>("resetCustomRules"));
        QVERIFY(!window.findChild<QPushButton*>("saveCustomRules"));
        QVERIFY(!window.findChild<QLabel*>("rulesEditHint"));
        tabs->setCurrentIndex(0); QCoreApplication::processEvents();
        auto* combo=window.findChild<QComboBox*>("rulesProfiles"); QVERIFY(combo&&combo->isVisible());
        auto* providers=window.findChild<QPushButton*>("ruleProviders"); QVERIFY(providers&&providers->isVisible());
    }

    // 规范 §5.1：对话框底部按钮与内容区按钮同高（32），不能一方 30 一方 32。
    // 字体统一：所有字重（Normal/600/Bold）都必须解析到同一个内置字体族，
    // 不能因为缺字重而回退到 Microsoft YaHei / Segoe UI（会与正文混排成两种字形）。
    // 诊断：普查真实窗口中所有可见控件的有效字体（族/字号/字重），识破"看起来不统一"的来源。
    // 字体统一门禁：可见控件的族必须与正文一致（等宽控件除外），字号只能是 5 档 + 品牌 16，字重只能 Normal/DemiBold。
    void emphasisFontProducesHeavierGlyphs() {
        auto normal=UiTheme::bodyFont();auto emphasized=normal;emphasized.setWeight(UiTheme::EmphasisWeight);
        const auto ink=[](const QFont& font) {QImage image(640,64,QImage::Format_ARGB32_Premultiplied);image.fill(Qt::white);QPainter painter(&image);painter.setFont(font);painter.setPen(Qt::black);painter.drawText(0,40,QString::fromUtf8("Banapig 代理配置 123.45"));painter.end();qint64 total=0;for(int y=0;y<image.height();++y)for(int x=0;x<image.width();++x)total+=255-qGray(image.pixel(x,y));return total;};
        QVERIFY(ink(normal)>0);QVERIFY2(ink(emphasized)>ink(normal)*1.1,"Emphasis must change rendered glyphs, not only the requested weight enum");
    }
    void fontTiersAreUnified() {
        QTemporaryDir data; QVERIFY(seedDashboardFixture(data.path()));
        AppController controller(data.path(), true);
        QSignalSpy initialized(&controller, &AppController::initialized);
        controller.initialize(); QTRY_COMPARE(initialized.size(), 1);
        MainWindow window(&controller); window.resize(1200, 800); window.show();
        QCoreApplication::processEvents();
        const auto bodyFamily = QFontInfo(UiTheme::bodyFont()).family();
        const auto allowedPointSize = [](qreal points) {
            for (const qreal allowed : {UiTheme::CaptionPoints, UiTheme::BodyPoints, UiTheme::SectionPoints,
                    UiTheme::DialogPoints, UiTheme::ValuePoints, UiTheme::TitlePoints, 18.0})
                if (qAbs(points - allowed) < 0.01) return true;
            return false;
        };
        QStringList offenders;
        for (const auto route : {Route{ViewIds::Home}, Route{ViewIds::Profiles}, Route{ViewIds::Rules},
                                 Route{ViewIds::ProxyConnections,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Proxy},
                                 Route{ViewIds::Settings}, Route{ViewIds::Tunnel}}) {
            window.navigate(route);
            QCoreApplication::processEvents(); QTest::qWait(15);
            for (auto* widget : window.findChildren<QWidget*>()) {
                if (!widget->isVisible()) continue;
                const auto info = QFontInfo(widget->font());
                if (!info.fixedPitch() && info.family() != bodyFamily)
                    offenders << QStringLiteral("%1 族=%2").arg(widget->metaObject()->className(), info.family());
                const qreal points = widget->font().pointSizeF();
                if (points > 0 && !allowedPointSize(points))
                    offenders << QStringLiteral("%1 字号=%2pt").arg(widget->metaObject()->className()).arg(points);
                const int weight = int(widget->font().weight());
                if (weight != int(QFont::Normal) && weight != int(UiTheme::EmphasisWeight))
                    offenders << QStringLiteral("%1 字重=%2").arg(widget->metaObject()->className()).arg(weight);
            }
        }
        offenders.removeDuplicates();
        QVERIFY2(offenders.isEmpty(), qPrintable(QStringLiteral("字体不统一: ") + offenders.join(QStringLiteral("; "))));
    }

    // 一级导航的层级与选中态：字号回到正文档、未选中不画画布、每个路由只点亮一个维度。
    void navigationVisualHierarchyAndSelection() {
        QTemporaryDir data; QVERIFY(seedDashboardFixture(data.path()));
        AppController controller(data.path(),true);
        QSignalSpy initialized(&controller,&AppController::initialized);
        controller.initialize(); QTRY_COMPARE(initialized.size(),1);
        MainWindow window(&controller); window.resize(840,560); window.show();
        auto* sidebar=banapig::test::requireChild<QWidget>(&window,"sidebar");
        auto* settings=banapig::test::requireChild<QToolButton>(&window,"sidebarSettings");
        const std::array names{"workspaceRun","workspaceProfiles","workspaceData"};
        for (const auto area:{WorkspaceArea::Proxy,WorkspaceArea::Tunnel}) {
            window.navigate(workspaceRoute(area,WorkspacePage::Run));
            QCoreApplication::processEvents();
            int priorY=-1;
            for (const auto* name:names) {
                auto* button=banapig::test::requireChild<QToolButton>(&window,name);
                QVERIFY(button->isVisible());
                const int y=button->mapTo(sidebar,QPoint()).y();
                QVERIFY(y>priorY);
                priorY=y;
                QCOMPARE(button->isChecked(),name==names.front());
            }
        }
        banapig::test::requireChild<QToolButton>(&window,"toggleSidebar")->click();
        QCOMPARE(sidebar->width(),design::ShadowrocketStyle::collapsedSidebarWidth);
        QVERIFY(settings->isVisible());
        QVERIFY(settings->geometry().bottom()<=sidebar->height());
        settings->click();
        QTRY_VERIFY(banapig::test::requireChild<QDialog>(&window,"settingsWindow")->isVisible());
        QVERIFY(!settings->isChecked());
    }

    void navigationEntryPointsReachEveryView() {
        QTemporaryDir data; QVERIFY(seedDashboardFixture(data.path()));
        auto platform=createPlatformServices();
        WireGuardStore tunnels(data.path(),platform);
        const auto source=QByteArray("[Interface]\nAddress=10.42.0.2/32\nPrivateKey=")+QByteArray(32,'a').toBase64()+
            "\n[Peer]\nPublicKey="+QByteArray(32,'b').toBase64()+"\nEndpoint=192.0.2.1:51820\nAllowedIPs=10.42.0.0/16\n";
        QVERIFY(tunnels.saveCandidate("Office tunnel",source).result.ok);
        AppController controller(data.path(),true,nullptr,platform);
        QSignalSpy initialized(&controller,&AppController::initialized);
        controller.initialize(); QTRY_COMPARE(initialized.size(),1);
        MainWindow window(&controller); window.resize(1040,720); window.show();
        const auto visit=[&](const char* button,int view) {
            auto* control=banapig::test::requireChild<QToolButton>(&window,button);
            QVERIFY(control->isVisible());
            control->click();
            QCoreApplication::processEvents();
            QCOMPARE(window.currentRoute().view,view);
        };
        const auto capture=[&](const QString& name) {
            const auto path=qEnvironmentVariable("BANAPIG_UI_SCREENSHOTS");
            if (!path.isEmpty()) {
                QDir().mkpath(path);
                QVERIFY(window.grab().save(path+"/"+name+".png"));
            }
        };
        visit("workspaceRun",ViewIds::Home);
        auto* title=banapig::test::requireChild<QLabel>(&window,"topbarTitle");
        QVERIFY(title->contentsRect().width()>=title->fontMetrics().horizontalAdvance(title->text()));
        capture("merged-home-proxy");
        window.navigate(workspaceRoute(WorkspaceArea::Tunnel,WorkspacePage::Run));
        capture("merged-home-tunnel");
        visit("workspaceProfiles",ViewIds::ProxyProfiles);
        capture("merged-profiles-proxy");
        window.navigate(Route{ViewIds::TunnelProfiles,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Tunnel});
        QCoreApplication::processEvents();
        auto* tunnelCards=banapig::test::requireChild<QListView>(&window,"tunnelProfileList");
        QTRY_COMPARE(tunnelCards->model()->rowCount(),1);
        auto* tunnelCard=tunnelCards->indexWidget(tunnelCards->model()->index(0,0));
        QVERIFY(tunnelCard);
        QVERIFY(banapig::test::requireChild<QLabel>(tunnelCard,"profileCardSource")->text().startsWith("WireGuard"));
        capture("merged-profiles-tunnel");
        window.navigate(Route{ViewIds::ProxyLogs,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Proxy});
        QCoreApplication::processEvents();
        QVERIFY(!window.findChild<QWidget*>("workspaceCategories"));
        QVERIFY(window.findChild<QComboBox*>("logProxyTypeFilter")->isVisible());
        capture("data-logs");
        window.navigate(workspaceRoute(WorkspaceArea::Tunnel,WorkspacePage::Logs));
        QCOMPARE(window.currentRoute().view,int(ViewIds::TunnelLogs));
        banapig::test::requireChild<QToolButton>(&window,"workspaceData")->click();
        visit("workspaceConnections",ViewIds::ProxyConnections);
        capture("data-connections");
        visit("workspaceTests",ViewIds::ProxyTests);
        capture("data-websites");
        banapig::test::requireChild<QPushButton>(&window,"websiteAccessChecks")->click();
        auto* access=banapig::test::requireChild<QDialog>(&window,"websiteAccessChecksDialog");
        QVERIFY(access->isVisible());
        QVERIFY(access->findChild<QWidget*>("overviewAccessCheck"));
        access->reject();
        QTRY_VERIFY(!window.findChild<QDialog*>("websiteAccessChecksDialog"));
        auto* chart=banapig::test::requireChild<QWidget>(&window,"overviewTrafficPanel");
        auto* chartOwner=chart->parentWidget();
        banapig::test::requireChild<QToolButton>(&window,"sidebarTrafficDetails")->click();
        auto* traffic=banapig::test::requireChild<QDialog>(&window,"trafficDetailsDialog");
        QVERIFY(traffic->isVisible());
        QVERIFY(traffic->isAncestorOf(chart));
        const auto folder=qEnvironmentVariable("BANAPIG_UI_SCREENSHOTS");
        if (!folder.isEmpty()) QVERIFY(traffic->grab().save(folder+"/data-traffic.png"));
        traffic->reject();
        QCOMPARE(chart->parentWidget(),chartOwner);
        visit("workspaceRun",ViewIds::Home);
        window.navigate(workspaceRoute(WorkspaceArea::Tunnel,WorkspacePage::Run));
        window.navigate(workspaceRoute(WorkspaceArea::Proxy,WorkspacePage::Run));
        window.navigate(Route{ViewIds::TunnelLogs,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Tunnel});
        QCoreApplication::processEvents();
        visit("workspaceProfiles",ViewIds::ProxyProfiles);
        banapig::test::requireChild<QToolButton>(&window,"sidebarSettings")->click();
        QTRY_VERIFY(banapig::test::requireChild<QDialog>(&window,"settingsWindow")->isVisible());
        QCOMPARE(window.currentRoute().view,int(ViewIds::ProxyProfiles));
        QCOMPARE(fromLegacyPage(4).view,int(ViewIds::ProxyConnections));
        QCOMPARE(fromLegacyPage(1).view,int(ViewIds::ProxyProfiles));
    }

    void unifiedConnectionKeepsBothLinksAndProfileCollections() {
        QTemporaryDir data; QVERIFY(seedDashboardFixture(data.path()));
        AppController controller(data.path(),true);
        QSignalSpy initialized(&controller,&AppController::initialized);
        controller.initialize(); QTRY_COMPARE(initialized.size(),1);
        WireGuardProfile tunnel;
        tunnel.id=newId();
        tunnel.name="Office";
        tunnel.active=QString(64,'a');
        tunnel.candidate=tunnel.active;
        const_cast<QVector<WireGuardProfile>&>(controller.wireGuardProfiles()).append(tunnel);
        const QJsonObject runningTunnel{{"active",true},{"profile_id",tunnel.id},{"routes",QJsonArray{"10.20.0.0/16","172.16.64.0/24"}},
            {"observation",QJsonObject{{"peers",QJsonArray{QJsonObject{{"peer_id",0},{"last_handshake","2026-12-13T06:32:08Z"}}}}}}};
        controller.configureWireGuardObservationForTests(runningTunnel);
        auto& observed=const_cast<AppState&>(controller.state());
        observed.core=CoreState::Running;
        observed.ready=true;
        observed.mode="rule";
        observed.proxy=ProxyState::Owned;
        auto& groups=const_cast<QJsonObject&>(controller.proxies());
        groups={{"GLOBAL",QJsonObject{{"type","Selector"},{"all",QJsonArray{"日本 01","香港 02","新加坡 01"}},{"now","日本 01"}}},
            {"日本 01",QJsonObject{{"type","Vless"}}},{"香港 02",QJsonObject{{"type","Trojan"}}},{"新加坡 01",QJsonObject{{"type","Vless"}}}};
        MainWindow window(&controller);
        window.show();
        window.navigate(workspaceRoute(WorkspaceArea::Proxy,WorkspacePage::Run));
        auto* proxy=window.findChild<QCheckBox*>("proxyWorkspaceToggle");
        auto* wireGuard=window.findChild<QCheckBox*>("connectionTunnelToggle");
        auto* summary=window.findChild<QWidget*>("connectionTunnelSummary");
        auto* peerTable=window.findChild<QTableWidget*>("workspaceTunnelPeers");
        auto* peerHost=window.findChild<QWidget*>("connectionPeerHost");
        auto* off=window.findChild<QLabel*>("connectionDisconnected");
        auto* routing=window.findChild<QWidget*>("homeRouteRow");
        auto* nodes=window.findChild<QListView*>("nodeList");
        QVERIFY(proxy&&wireGuard&&summary&&peerTable&&peerHost&&off&&routing&&nodes);
        auto* bar=window.findChild<QWidget*>("connectionRuntimeBar");
        QVERIFY(bar&&bar->isAncestorOf(proxy)&&bar->isAncestorOf(wireGuard));
        auto* card=window.findChild<QWidget*>("homeControlCard");
        QVERIFY(card&&card->isAncestorOf(routing)&&!card->isAncestorOf(summary));
        auto* workspace=window.findChild<QWidget*>("connectionWorkspace");
        auto* nodesCard=window.findChild<QFrame*>("connectionNodesCard");
        QVERIFY(workspace&&nodesCard);
        QCOMPARE(card->parentWidget(),workspace);
        QCOMPARE(nodesCard->parentWidget(),workspace);
        QCOMPARE(summary->parentWidget(),workspace);
        QVERIFY(nodesCard->isAncestorOf(window.findChild<QWidget*>("nodeHeading")));
        QVERIFY(card->isAncestorOf(off));
        QCOMPARE(peerTable->parentWidget(),peerHost);
        const auto capture=[&window](const QString& name) {
            const auto output=qEnvironmentVariable("BANAPIG_UI_SCREENSHOTS");
            if (output.isEmpty()) return;
            QTest::qWait(100); // Let deferred native layout and theme updates settle before capture.
            QVERIFY(QDir().mkpath(output));
            QVERIFY(window.grab().save(output+"/"+name+".png"));
        };
        QTRY_VERIFY(proxy->isVisible()&&wireGuard->isVisible()&&proxy->isChecked()&&wireGuard->isChecked());
        QTRY_VERIFY(nodes->isVisible()&&summary->isVisible()&&routing->isVisible()&&!off->isVisible());
        QTRY_VERIFY(peerTable->isVisible()&&peerTable->rowCount()==1);
        QVERIFY(routing->mapTo(card,QPoint()).y()>bar->mapTo(card,QPoint()).y());
        QVERIFY(card->geometry().bottom()<nodesCard->geometry().top());
        QVERIFY(nodesCard->geometry().bottom()<summary->geometry().top());
        auto* nodeViews=window.findChild<QStackedWidget*>("nodeViews");
        QVERIFY(nodeViews);
        QTRY_VERIFY(nodeViews->height()<=nodes->model()->rowCount()*UiTheme::twoLineRowHeight(nodes->font())+UiTheme::Spacing1);
        capture("connection-both");
        for (const auto level:{-1,1}) {
            UiTheme::setPreferences(controller.settings().appearance,controller.settings().textScale,level);
            QTRY_COMPARE(workspace->layout()->spacing(),UiTheme::densitySpacing().sections);
            QTRY_VERIFY(proxy->height()>=UiTheme::MinimumTarget&&wireGuard->height()>=UiTheme::MinimumTarget);
            capture(level<0?"connection-density-compact":"connection-density-spacious");
        }
        UiTheme::setPreferences(controller.settings().appearance,controller.settings().textScale,controller.settings().uiDensity);
        auto* disclosure=summary->findChild<QPushButton*>("connectionTunnelDisclosure");
        QVERIFY(disclosure&&!disclosure->isChecked());
        disclosure->click();
        QVERIFY(disclosure->isChecked());
        capture("connection-both-expanded");
        disclosure->click();
        window.navigate(Route{ViewIds::TunnelPeers});
        QCOMPARE(peerTable->parentWidget(),window.findChild<QWidget*>("tunnelPeersPage"));
        window.navigate(workspaceRoute(WorkspaceArea::Proxy,WorkspacePage::Run));
        QCOMPARE(peerTable->parentWidget(),peerHost);
        window.resize(840,560);
        QCoreApplication::processEvents();
        auto* scroll=window.findChild<QScrollArea*>("homeScroll");
        QVERIFY(scroll);
        QCOMPARE(scroll->horizontalScrollBar()->maximum(),0);
        capture("connection-both-narrow");
        window.resize(960,660);
        MockHttp delayApi;
        QVERIFY(listenIsolated(delayApi));
        delayApi.handler=[](const QByteArray&) { return HttpResponse{200,"{\"delay\":72}",1200}; };
        controller.configureApiForTests(delayApi.serverPort(),"secret");
        auto* more=window.findChild<QToolButton*>("nodeToolsButton");
        auto* test=window.findChild<QToolButton*>("nodeTestButton");
        QVERIFY(more&&more->menu()&&test);
        auto* groupTest=more->menu()->findChild<QAction*>("homeConnectivityTest");
        QVERIFY(groupTest&&groupTest->isEnabled());
        groupTest->trigger();
        QVERIFY(controller.homeGroupTestStatus().value("running").toBool());
        QVERIFY(test->isEnabled());
        test->click();
        QVERIFY(controller.homeGroupTestStatus().value("cancelled").toBool());
        auto* allTests=banapig::test::requireChild<QToolButton>(&window,"testAllNodes");
        auto* nodeSearch=banapig::test::requireChild<QLineEdit>(&window,"nodeSearch");
        groups.insert("Outside selected group",QJsonObject{{"type","Trojan"}});
        nodeSearch->setText("hidden by search");
        QVERIFY(allTests->isVisible()&&allTests->isEnabled());
        allTests->click();
        QVERIFY(controller.homeGroupTestStatus().value("running").toBool());
        QCOMPARE(controller.homeGroupTestStatus().value("total").toInt(),4);
        allTests->click();
        QVERIFY(controller.homeGroupTestStatus().value("cancelled").toBool());
        nodeSearch->clear();
        observed.proxy=ProxyState::Disabled;
        emit controller.stateChanged();
        QTRY_VERIFY(summary->isVisible()&&peerTable->isVisible()&&!nodes->isVisible()&&!routing->isVisible()&&!off->isVisible());
        QVERIFY(!proxy->isChecked()&&wireGuard->isChecked());
        capture("connection-tunnel");
        observed.proxy=ProxyState::Owned;
        controller.configureWireGuardObservationForTests({{"active",false}});
        emit controller.stateChanged();
        emit controller.wireGuardChanged();
        QTRY_VERIFY(nodes->isVisible()&&!summary->isVisible()&&routing->isVisible()&&!off->isVisible());
        QVERIFY(proxy->isChecked()&&!wireGuard->isChecked());
        qInfo()<<"Control panel height"<<card->height();
        QVERIFY(card->height()<=3*UiTheme::controlHeight()+UiTheme::Spacing4);
        capture("connection-proxy");
        const auto priorGroups=groups;
        QJsonArray members;
        for (int i=1;i<=24;++i) {
            const auto name=QString("日本 %1").arg(i,2,10,QChar('0'));
            groups.insert(name,QJsonObject{{"type",i%2?"Vless":"Trojan"}});
            members.append(name);
        }
        groups["GLOBAL"]=QJsonObject{{"type","Selector"},{"all",members},{"now","日本 01"}};
        emit controller.proxiesChanged();
        QTRY_COMPARE(nodes->model()->rowCount(),25);
        QTest::qWait(100);
        scroll->verticalScrollBar()->setValue(0);
        int complete=0;
        for(int i=1;i<=24;++i) {
            const auto rect=nodes->visualRect(nodes->model()->index(i,0));
            if(nodes->viewport()->rect().contains(rect)&&scroll->viewport()->rect().contains(
                QRect(nodes->viewport()->mapTo(scroll->viewport(),rect.topLeft()),rect.size()))) ++complete;
        }
        qInfo()<<"Visible members"<<complete<<"row height"<<nodes->sizeHintForRow(1);
        QVERIFY(complete>=12);
        QCOMPARE(scroll->horizontalScrollBar()->maximum(),0);
        capture("home-density");
        groups=priorGroups;
        emit controller.proxiesChanged();
        auto* proxyRecovery=bar->findChild<QPushButton*>("mihomoLocalHomeToggle");
        QVERIFY(proxyRecovery);
        observed.core=CoreState::Failed;
        observed.ready=false;
        emit controller.stateChanged();
        QTRY_VERIFY(proxyRecovery->isVisible()&&!proxy->isVisible());
        QCOMPARE(proxyRecovery->text(),QCoreApplication::translate("Home","Turn off proxy"));
        observed.core=CoreState::Running;
        observed.ready=true;
        emit controller.stateChanged();
        QTRY_VERIFY(proxy->isVisible());
        controller.configureWireGuardObservationForTests({{"active",false},{"error","Test tunnel connection failed"}});
        emit controller.wireGuardChanged();
        auto* tunnelIssue=window.findChild<QLabel*>("connectionTunnelIssue");
        auto* proxyIssue=window.findChild<QLabel*>("connectionProxyIssue");
        QVERIFY(tunnelIssue&&proxyIssue);
        QTRY_VERIFY(tunnelIssue->isVisible()&&nodes->isVisible()&&!summary->isVisible()&&!proxyIssue->isVisible());
        controller.configureWireGuardObservationForTests({{"active",false},{"phase","connecting"}});
        emit controller.wireGuardChanged();
        QTRY_VERIFY(!summary->isVisible()&&nodes->isVisible()&&!off->isVisible());
        controller.configureWireGuardObservationForTests({{"active",false}});
        observed.proxy=ProxyState::Disabled;
        emit controller.stateChanged();
        emit controller.wireGuardChanged();
        QTRY_VERIFY(!off->isVisible()&&nodes->isVisible()&&!summary->isVisible()&&!routing->isVisible());
        QVERIFY(proxy->isVisible()&&wireGuard->isVisible()&&!proxy->isChecked()&&!wireGuard->isChecked());
        capture("connection-off");
        window.navigate(Route{ViewIds::ProxyProfiles});
        auto* proxyList=window.findChild<QListView*>("proxyProfileList");
        auto* tunnelList=window.findChild<QListView*>("tunnelProfileList");
        auto* import=window.findChild<QPushButton*>("combinedProfileImport");
        QVERIFY(proxyList&&tunnelList&&import&&import->menu());
        QTRY_VERIFY(proxyList->isVisible()&&tunnelList->isVisible());
        QTRY_VERIFY(proxyList->gridSize().width()>=design::ShadowrocketStyle::profileCard.minimumWidth);
        QTRY_VERIFY(tunnelList->gridSize().width()>=design::ShadowrocketStyle::profileCard.minimumWidth);
        QCOMPARE(import->menu()->actions().size(),3);
        capture("connection-profiles");
        window.navigate(Route{ViewIds::TunnelProfiles});
        QVERIFY(proxyList->isVisible()&&tunnelList->isVisible());
        QVERIFY(!controller.tunnelDetail().active);
        auto* directory=window.findChild<QScrollArea*>("combinedProfilesScroll");
        QVERIFY(directory);
        QTRY_COMPARE(proxyList->viewport()->height(),proxyList->gridSize().height());
        QTRY_COMPARE(tunnelList->viewport()->height(),tunnelList->gridSize().height());
        QCOMPARE(directory->verticalScrollBar()->maximum(),0);
        auto& proxyProfiles=const_cast<QVector<Profile>&>(controller.profiles());
        const auto originalProfiles=proxyProfiles;
        for (int i=0;i<15;++i) {
            auto profile=originalProfiles.constFirst();
            profile.id=newId();
            profile.name=QString("Example profile %1").arg(i+2);
            proxyProfiles.append(profile);
        }
        emit controller.profilesChanged();
        QTRY_VERIFY(proxyList->height()>proxyList->gridSize().height());
        QTRY_VERIFY(directory->verticalScrollBar()->maximum()>0);
        QCOMPARE(proxyList->verticalScrollBar()->maximum(),0);
        QCOMPARE(tunnelList->viewport()->height(),tunnelList->gridSize().height());
        capture("connection-profiles-many");
        window.resize(840,560);
        auto* lastCard=proxyList->indexWidget(proxyList->model()->index(proxyList->model()->rowCount()-1,0));
        QVERIFY(lastCard);
        proxyList->setFocus();
        QTest::keyClick(proxyList,Qt::Key_End);
        QTRY_VERIFY(directory->viewport()->rect().contains(lastCard->mapTo(directory->viewport(),lastCard->rect().center())));
        QCOMPARE(directory->horizontalScrollBar()->maximum(),0);
        proxyProfiles=originalProfiles;
        const_cast<QVector<WireGuardProfile>&>(controller.wireGuardProfiles()).clear();
        emit controller.profilesChanged();
        emit controller.wireGuardChanged();
        QTRY_COMPARE(tunnelList->model()->rowCount(),0);
        QTRY_COMPARE(directory->verticalScrollBar()->maximum(),0);
        capture("connection-profiles-empty-tunnel");
        window.navigate(workspaceRoute(WorkspaceArea::Proxy,WorkspacePage::Run));
        auto* sharedImport=bar->findChild<QPushButton*>("homeSetupAction");
        auto* tunnelImport=bar->findChild<QPushButton*>("wireGuardHomeToggle");
        auto* proxyImport=bar->findChild<QPushButton*>("mihomoLocalHomeToggle");
        QVERIFY(sharedImport&&sharedImport->menu()&&tunnelImport&&proxyImport);
        QTRY_VERIFY(proxy->isVisible()&&tunnelImport->isVisible()&&!sharedImport->isVisible());
        capture("connection-missing-tunnel");
        observed.activeProfile.clear();
        proxyProfiles.clear();
        emit controller.profilesChanged();
        emit controller.stateChanged();
        QTRY_VERIFY(sharedImport->isVisible()&&!tunnelImport->isVisible()&&!proxyImport->isVisible());
        QVERIFY(!proxy->isVisible()&&!wireGuard->isVisible()&&!summary->isVisible());
        QCOMPARE(sharedImport->menu()->actions().size(),3);
        capture("connection-no-profiles");
    }

    void settingsWindowRetainsWorkspaceAndDirectory() {
        QTemporaryDir data; QVERIFY(seedDashboardFixture(data.path()));
        AppController controller(data.path(),true);
        QSignalSpy initialized(&controller,&AppController::initialized);
        controller.initialize(); QTRY_COMPARE(initialized.size(),1);
        MainWindow window(&controller); window.show();
        window.navigate(Route{ViewIds::ProxyConnections});
        const auto before=window.currentRoute();
        QVERIFY(!window.findChild<QWidget*>("settingsDirectory"));
        auto* profile=banapig::test::requireChild<QComboBox>(&window,"nodeProfile");
        QSignalSpy removed(profile->model(),&QAbstractItemModel::rowsRemoved);
        auto* gear=banapig::test::requireChild<QToolButton>(&window,"sidebarSettings");
        gear->click();
        QCOMPARE(removed.size(),0);
        auto* panel=banapig::test::requireChild<QDialog>(&window,"settingsWindow");
        QTRY_VERIFY(panel->isVisible());
        auto* directory=banapig::test::requireChild<QWidget>(&window,"settingsDirectory");
        QVERIFY(!panel->isModal());
        QVERIFY(panel->isAncestorOf(directory));
        namespace style=design::ShadowrocketStyle;
        QCOMPARE(panel->size(),QSize(style::settingsWindowWidth,style::settingsWindowHeight));
        QCOMPARE(window.currentRoute(),before);
        gear->click();
        QCOMPARE(window.findChildren<QDialog*>("settingsWindow").size(),1);
        auto* categories=banapig::test::requireChild<QListWidget>(panel,"settingsWindowCategories");
        QVERIFY(categories->count()==6);
        const auto capture=[&](const QString& name) {
            const auto output=qEnvironmentVariable("BANAPIG_UI_SCREENSHOTS");
            if (!output.isEmpty()) { QDir().mkpath(output); QVERIFY(panel->grab().save(output+"/"+name+".png")); }
        };
        auto* search=banapig::test::requireChild<QLineEdit>(panel,"settingsSearch");
        auto* scroll=banapig::test::requireChild<QScrollArea>(panel,"settingsDirectoryScroll");
        const auto* appearance=banapig::test::requireChild<QPushButton>(panel,"settingsAppearanceRow");
        QVERIFY(appearance->isVisible());
        QTRY_VERIFY(panel->rect().contains(search->mapTo(panel,search->rect().bottomRight())));
        QTRY_COMPARE(scroll->verticalScrollBar()->maximum(),0);
        QTRY_VERIFY(!scroll->verticalScrollBar()->isVisible());
        const auto originalSettings=controller.settings();
        const int standardRowHeight=appearance->height();
        const int standardCategoryHeight=categories->item(0)->sizeHint().height();
        capture("settings-window");
        auto* densityRow=banapig::test::requireChild<QPushButton>(panel,"settingsDensityRow");
        auto* densityChoice=banapig::test::requireChild<QComboBox>(panel,"uiDensityPreference");
        QCOMPARE(densityChoice->count(),3);
        const QStringList densityLabels{QCoreApplication::translate("Settings","Compact"),
                                        QCoreApplication::translate("Settings","Standard"),
                                        QCoreApplication::translate("Settings","Spacious")};
        QCOMPARE(densityRow->accessibleDescription(),densityLabels.at(1));
        const auto standard=UiTheme::densitySpacing();
        for (const auto level:{-1,1,0}) {
            densityRow->click();
            auto* choices=densityRow->findChild<QMenu*>("settingsChoiceMenu");
            QVERIFY(choices&&choices->actions().size()==3);
            auto* action=choices->actions().at(densityChoice->findData(level));
            QCOMPARE(action->text(),densityLabels.at(level+1));
            choices->hide();
            action->trigger();
            QTRY_COMPARE(controller.settings().uiDensity,level);
            QTRY_COMPARE(densityChoice->currentData().toInt(),level);
            QCOMPARE(densityRow->accessibleDescription(),densityLabels.at(level+1));
            QTRY_VERIFY(densityRow->isEnabled());
            QCOMPARE(controller.settings().textScale,originalSettings.textScale);
            const auto spacing=UiTheme::densitySpacing();
            const int expectedRowHeight=UiTheme::settingsDirectoryRowHeight();
            QTRY_COMPARE(appearance->height(),expectedRowHeight);
            if (level<0) QVERIFY(spacing.sections<standard.sections);
            if (level>0) QVERIFY(spacing.sections>standard.sections);
            if (level<0) QVERIFY(appearance->height()<standardRowHeight&&categories->item(0)->sizeHint().height()<standardCategoryHeight);
            if (level>0) QVERIFY(appearance->height()>standardRowHeight&&categories->item(0)->sizeHint().height()>standardCategoryHeight);
            QCOMPARE(Settings::fromJson(controller.settings().toJson()).uiDensity,level);
            capture(level<0?"settings-density-compact":level>0?"settings-density-spacious":"settings-density-standard");
        }
        auto* diagnostics=banapig::test::requireChild<QWidget>(panel,"settingsFilesSection");
        categories->setCurrentRow(categories->count()-1);
        QTRY_VERIFY(diagnostics->isVisible());
        QVERIFY(!appearance->isVisible());
        QTRY_VERIFY(panel->rect().contains(diagnostics->mapTo(panel,diagnostics->rect().bottomRight())));
        auto* root=banapig::test::requireChild<QWidget>(panel,"settingsRoot");
        QTRY_VERIFY(root->parentWidget()->rect().contains(root->geometry()));
        QTRY_COMPARE(scroll->verticalScrollBar()->maximum(),0);
        QTRY_VERIFY(!scroll->verticalScrollBar()->isVisible());
        capture("settings-window-diagnostics");
        search->setText(QCoreApplication::translate("Settings","Core version"));
        QTest::keyClick(search,Qt::Key_Return);
        QTRY_VERIFY(banapig::test::requireChild<QPushButton>(panel,"manageCoreUpdate")->isVisible());
        QVERIFY(diagnostics->isVisible());
        window.openSettingsTask("network");
        auto* row=banapig::test::requireChild<QPushButton>(panel,"settingsRuntimeRow");
        QTRY_VERIFY(row->isVisible());
        QVERIFY(!diagnostics->isVisible());
        row->click();
        auto* editor=banapig::test::requireChild<QDialog>(panel,"settingsTaskWindow");
        QTRY_VERIFY(editor->isVisible());
        QCOMPARE(window.currentRoute(),before);
        editor->close();
        QTRY_VERIFY(!editor->isVisible());
        panel->reject();
        QVERIFY(!panel->isVisible());
        QCOMPARE(window.currentRoute(),before);
        gear->click();
        QTRY_VERIFY(panel->isVisible());
        QCOMPARE(banapig::test::requireChild<QWidget>(panel,"settingsDirectory"),directory);
        QCOMPARE(window.currentRoute(),before);
        panel->resize(window.width(),panel->height());
        categories->setCurrentRow(0);
        QTRY_COMPARE(root->width(),style::settingsShortReadingWidth);
        categories->setCurrentRow(categories->count()-1);
        QTRY_COMPARE(root->width(),style::settingsReadingWidth);
        panel->resize(panel->minimumSize());
        controller.updateAppearance("dark",120);
        QTRY_COMPARE(controller.settings().textScale,120);
        QTRY_COMPARE(UiTheme::textScale(),120);
        QTRY_COMPARE(scroll->horizontalScrollBar()->maximum(),0);
        categories->setCurrentRow(0);
        QTRY_VERIFY(appearance->isVisible());
        QTRY_VERIFY(root->parentWidget()->rect().contains(root->geometry()));
        QTRY_VERIFY(search->mapTo(panel,QPoint()).x()>=categories->geometry().right()+UiTheme::Spacing2);
        QVERIFY(panel->rect().contains(appearance->mapTo(panel,appearance->rect().bottomRight())));
        capture("settings-window-large");
        controller.updateAppearance(originalSettings.appearance,originalSettings.textScale);
        QTRY_COMPARE(UiTheme::textScale(),originalSettings.textScale);
    }

    // 批 3 I3：重复点击当前导航项给 2s 短提示；既有操作消息不被覆盖。
    void repeatNavigationShowsTransientNotice() {
        QTemporaryDir data; QVERIFY(seedDashboardFixture(data.path()));
        AppController controller(data.path(),true); QSignalSpy initialized(&controller,&AppController::initialized);
        controller.initialize(); QTRY_COMPARE(initialized.size(),1);
        MainWindow window(&controller); window.resize(1040,720); window.show(); QTest::qWait(30);
        auto* notice=banapig::test::requireChild<QLabel>(&window,"transientNotice");
        auto* message=banapig::test::requireChild<QLabel>(&window,"operationMessage");
        window.navigate(Route{ViewIds::Overview}); QCoreApplication::processEvents();
        QVERIFY2(notice->text().isEmpty(),"首次导航不应产生「已在该页」提示");
        const auto operation=message->text();
        window.navigate(Route{ViewIds::Overview}); QCoreApplication::processEvents();
        QVERIFY(notice->text().isEmpty());
        QCOMPARE(window.currentRoute().view,int(ViewIds::Overview));
        // 独立短提示位：最近操作段原样保留。
        QCOMPARE(message->text(),operation);
        QTRY_VERIFY_WITH_TIMEOUT(notice->text().isEmpty(),2600);
    }

    // 批 3 I4/I5：在途写入时导航与关闭都被拒绝，并给出状态栏提示（窗口与托盘共用 confirmDiscardEdits）。
    void navigationAndCloseDuringPendingWriteGiveFeedback() {
        QTemporaryDir data; QVERIFY(seedDashboardFixture(data.path()));
        AppController controller(data.path(),true); QSignalSpy initialized(&controller,&AppController::initialized);
        controller.initialize(); QTRY_COMPARE(initialized.size(),1);
        MainWindow window(&controller); window.resize(1040,720); window.show(); QTest::qWait(30);
        auto* notice=banapig::test::requireChild<QLabel>(&window,"transientNotice");
        auto* dialog=new QDialog(&window);
        DialogDraftGuard::protect(dialog, [] { return false; }, [] { return true; });
        window.presentTask(dialog,"pending-write","模拟提交中");
        QCoreApplication::processEvents();
        const auto before=window.currentRoute();
        window.navigate(Route{ViewIds::Settings}); QCoreApplication::processEvents();
        QCOMPARE(window.currentRoute(),before);
        QCOMPARE(notice->text(),QString("正在提交，请稍后"));
        QVERIFY(window.isVisible());
        // 关闭路径（托盘退出也走 confirmDiscardEdits）：拒绝关闭但不再静默。
        window.close(); QCoreApplication::processEvents();
        QVERIFY2(window.isVisible(),"在途写入时窗口不得关闭");
        QCOMPARE(notice->text(),QString("正在提交，请稍后"));
        QVERIFY(!window.confirmDiscardEdits());
        QCOMPARE(notice->text(),QString("正在提交，请稍后"));
    }

    // 批 3 I6：navigate() 后焦点落在当前页面内，不再停留在侧栏。
    void navigationMovesFocusIntoPage() {
        QTemporaryDir data; QVERIFY(seedDashboardFixture(data.path()));
        AppController controller(data.path(),true); QSignalSpy initialized(&controller,&AppController::initialized);
        controller.initialize(); QTRY_COMPARE(initialized.size(),1);
        MainWindow window(&controller); window.resize(1200,800); window.show();
        window.activateWindow(); QApplication::setActiveWindow(&window); QTest::qWait(30);
        auto* pages=banapig::test::requireChild<QStackedWidget>(&window,"mainPages");
        const auto focusInside=[&](QWidget* page) {
            auto* focused=window.focusWidget();
            return focused && (focused==page || page->isAncestorOf(focused));
        };
        for (const int view:{ViewIds::Overview,ViewIds::Profiles,ViewIds::Settings}) {
            window.navigate(Route{view}); QCoreApplication::processEvents();
            auto* page=pages->currentWidget();
            QVERIFY2(page!=nullptr,"页面栈缺少当前页");
            QVERIFY2(focusInside(page),qPrintable(QStringLiteral("视图 %1 导航后焦点仍在页面外").arg(view)));
        }
    }

    // 批 3 I7：侧栏 QToolButton（设置齿轮）支持 Return 激活，与列表 Enter 一致。
    void sidebarToolButtonsActivateWithReturn() {
        QTemporaryDir data; QVERIFY(seedDashboardFixture(data.path()));
        AppController controller(data.path(),true); QSignalSpy initialized(&controller,&AppController::initialized);
        controller.initialize(); QTRY_COMPARE(initialized.size(),1);
        MainWindow window(&controller); window.resize(1040,720); window.show();
        window.activateWindow(); QApplication::setActiveWindow(&window); QTest::qWait(30);
        window.navigate(Route{ViewIds::Overview}); QCoreApplication::processEvents();
        auto* gear=banapig::test::requireChild<QToolButton>(&window,"sidebarSettings");
        banapig::test::keyboardFocus(gear); QCoreApplication::processEvents();
        QTest::keyClick(gear,Qt::Key_Return); QCoreApplication::processEvents();
        QCOMPARE(window.currentRoute().view,int(ViewIds::Overview));
        QVERIFY(banapig::test::requireChild<QDialog>(&window,"settingsWindow")->isVisible());
        QVERIFY(!gear->isChecked());
    }

    // 批 3 I8：任务页 Esc 返回目录，焦点回到打开它之前的控件。
    void taskWorkspaceEscapeReturnsAndRestoresFocus() {
        QTemporaryDir data; QVERIFY(seedDashboardFixture(data.path()));
        AppController controller(data.path(),true); QSignalSpy initialized(&controller,&AppController::initialized);
        controller.initialize(); QTRY_COMPARE(initialized.size(),1);
        MainWindow window(&controller); window.resize(1040,720); window.show();
        window.activateWindow(); QApplication::setActiveWindow(&window); QTest::qWait(30);
        window.navigate(Route{ViewIds::Settings}); QCoreApplication::processEvents();
        auto* source=banapig::test::requireChild<QLineEdit>(&window,"settingsSearch");
        banapig::test::keyboardFocus(source); QCoreApplication::processEvents();
        auto* dialog=new QDialog(&window);
        window.presentTask(dialog,"escape-task","Esc 返回测试");
        QCoreApplication::processEvents();
        auto* workspace=banapig::test::requireChild<TaskWorkspace>(&window,"taskWorkspace");
        QTRY_VERIFY(workspace->isVisible());
        auto* stack=banapig::test::requireChild<QStackedWidget>(&window,"contentHost");
        QVERIFY(stack->currentIndex()!=0);
        // 打开任务后焦点进入任务（Esc 只在任务获得焦点时生效）。
        QTRY_VERIFY(workspace->isAncestorOf(window.focusWidget()));
        QTest::keyClick(workspace,Qt::Key_Escape);
        QTRY_COMPARE(stack->currentIndex(),0);
        QTRY_COMPARE(window.focusWidget(),source);
        QCOMPARE(window.currentRoute().view,int(ViewIds::Settings));
    }

    // 批 3 I9：托盘「显示主窗口」是纯 show，不重置 contentStack / 路由。
    void trayShowKeepsOpenTask() {
        QTemporaryDir data; QVERIFY(seedDashboardFixture(data.path()));
        AppController controller(data.path(),true); QSignalSpy initialized(&controller,&AppController::initialized);
        controller.initialize(); QTRY_COMPARE(initialized.size(),1);
        GuiHost host(&controller,true); host.show(0); QVERIFY(host.window());
        auto* window=host.window(); window->resize(1040,720); window->show(); QTest::qWait(30);
        auto* dialog=new QDialog(window);
        window->presentTask(dialog,"tray-task","托盘显示测试");
        QCoreApplication::processEvents();
        auto* stack=banapig::test::requireChild<QStackedWidget>(window,"contentHost");
        QVERIFY(stack->currentIndex()!=0);
        const auto route=window->currentRoute();
        window->hide(); QCoreApplication::processEvents();
        host.show(); QCoreApplication::processEvents(); QTest::qWait(20);
        QVERIFY2(window->isVisible(),"托盘显示后窗口应可见");
        QCOMPARE(window->currentRoute(),route);
        QVERIFY2(stack->currentIndex()!=0,"托盘显示不得把任务踢回目录");
        QVERIFY(dialog->isVisible());
        host.dispose();
    }

    // Restored content is sufficient feedback; reopening must not emit a routine success notice.
    void lightweightReopenKeepsStatusQuiet() {
        QTemporaryDir data; QVERIFY(seedDashboardFixture(data.path()));
        AppController controller(data.path(),true); QSignalSpy initialized(&controller,&AppController::initialized);
        controller.initialize(); QTRY_COMPARE(initialized.size(),1);
        GuiHost host(&controller,true); host.show(0); QVERIFY(host.window());
        QCOMPARE(host.window()->findChild<QLabel*>("transientNotice")->text(),QString());
        host.dispose(); QVERIFY(!host.window());
        host.show(0); QVERIFY(host.window());
        auto* notice=banapig::test::requireChild<QLabel>(host.window(),"transientNotice");
        QVERIFY(notice->text().isEmpty());
        QTest::qWait(30);QVERIFY(notice->text().isEmpty());
        host.dispose();
    }

    // 批 3 刷新性能：1000 次路由刷新信号后总览不重排（字段/状态未变化不写 UI）。
    void overviewRefreshIsQuiet() {
        QTemporaryDir data; QVERIFY(seedDashboardFixture(data.path()));
        AppController controller(data.path(),true); QSignalSpy initialized(&controller,&AppController::initialized);
        controller.initialize(); QTRY_COMPARE(initialized.size(),1);
        MainWindow window(&controller); window.resize(1040,720); window.show();
        window.navigate(Route{ViewIds::Overview}); QCoreApplication::processEvents(); QTest::qWait(30);
        QCoreApplication::processEvents();
        auto* page=banapig::test::requireChild<QWidget>(&window,"workspaceOverview");
        QVERIFY(page->layout());
        LayoutRequestCounter layoutCounter;
        page->installEventFilter(&layoutCounter);
        for (auto* child:page->findChildren<QWidget*>()) child->installEventFilter(&layoutCounter);
        QStringList before;
        for (const auto* name:{"overviewProxyStatus","overviewTunnelStatus","overviewProxyProfile","overviewTunnelProfile"})
            before<<banapig::test::requireChild<QLabel>(&window,name)->text();
        QElapsedTimer timer; timer.start();
        for (int i=0;i<1000;++i) window.displayRouteChanged();
        QCoreApplication::processEvents();
        QCOMPARE(layoutCounter.count,0);
        QStringList after;
        for (const auto* name:{"overviewProxyStatus","overviewTunnelStatus","overviewProxyProfile","overviewTunnelProfile"})
            after<<banapig::test::requireChild<QLabel>(&window,name)->text();
        QCOMPARE(after,before);
        QVERIFY2(timer.elapsed()<3000,qPrintable(QStringLiteral("1000 次刷新耗时 %1ms").arg(timer.elapsed())));
    }

    // 批 4：主行动三态（无配置 / 有配置未运行 / 运行中）文案不同、目标正确。
    void overviewPrimaryActionFollowsConfigurationState() {
        // 纯投影层：离屏用例没有真实内核，运行中态的 AppState 直接构造后断言。
        AppState ready; ready.core=CoreState::Running; ready.ready=true; ready.mode="rule";ready.proxy=ProxyState::Owned;
        AppState idle; idle.core=CoreState::Stopped; idle.activeProfile="profile-1";idle.proxy=ProxyState::Disabled;
        AppState empty=idle; empty.activeProfile.clear();
        QCOMPARE(overviewProxyAction(false,empty).text,QString("导入配置"));
        QVERIFY(overviewProxyAction(false,empty).opensImport);
        QCOMPARE(overviewProxyAction(true,idle).text,QString("打开运行页"));
        QVERIFY(!overviewProxyAction(true,idle).opensImport);
        QCOMPARE(overviewProxyAction(true,ready).text,QString("查看运行页"));
        QVERIFY(!overviewProxyAction(true,ready).opensImport);
        QCOMPARE(overviewProxyStatus(ready).text,QString("已开启"));
        QCOMPARE(overviewProxyStatus(ready).state,QString("success"));
        QVERIFY(overviewProxyStatus(ready).emphasized);
        QCOMPARE(overviewProxyStatus(idle).state,QString());
        QVERIFY(!overviewProxyStatus(idle).emphasized);
        QCOMPARE(overviewProxyStatus(ready).state,QString("success"));
        TunnelDetail tunnelIdle;
        QCOMPARE(overviewTunnelAction(false,tunnelIdle).text,QString("导入配置"));
        QVERIFY(overviewTunnelAction(true,tunnelIdle).text==QString("打开运行页"));
        tunnelIdle.active=true;
        QCOMPARE(overviewTunnelAction(true,tunnelIdle).text,QString("查看运行页"));
        QCOMPARE(overviewTunnelStatus(tunnelIdle).state,QString("success"));
        QVERIFY(overviewTunnelStatus(tunnelIdle).emphasized);
        TunnelDetail tunnelError; tunnelError.cleanupPending=true;
        QCOMPARE(overviewTunnelStatus(tunnelError).state,QString("error"));
        QCOMPARE(overviewTunnelAlert(nullptr,tunnelError).actionText,QString("前往运行页"));
        QVERIFY(overviewTunnelAlert(nullptr,tunnelError).reason.contains("清理"));

        // UI：无配置 → 导入配置，点击后落在导入对话框。
        {
            QTemporaryDir data;auto platform=std::make_shared<ConsentPlatform>();AppController controller(data.path(),true,nullptr,platform);
            QSignalSpy initialized(&controller,&AppController::initialized);
            controller.initialize(); QTRY_COMPARE(initialized.size(),1);
            MainWindow window(&controller); window.resize(1040,720); window.show();
            window.navigate(Route{ViewIds::Overview}); QCoreApplication::processEvents(); QTest::qWait(20);
            auto* action=banapig::test::requireChild<QPushButton>(&window,"overviewProxyAction");
            QCOMPARE(action->accessibleName(),QString("导入代理配置"));QVERIFY(!action->icon().isNull());
            auto* dot=banapig::test::requireChild<QLabel>(&window,"overviewProxyStatusDot");
            const auto pixmapHas=[&](const QColor& colour) {
                const auto image=dot->pixmap().toImage();
                for (int y=0;y<image.height();++y) for (int x=0;x<image.width();++x) {
                    const auto pixel=image.pixelColor(x,y);
                    if (pixel.alpha()>0&&pixel.rgb()==colour.rgb()) return true;
                }
                QStringList colours;
                for (int y=0;y<image.height();++y) for (int x=0;x<image.width();++x) {
                    const auto pixel=image.pixelColor(x,y);
                    if (pixel.alpha()>0) colours<<pixel.name(QColor::HexArgb);
                }
                colours.removeDuplicates();
                qWarning("dot pixmap %dx%d secondary=%s colours=%s",image.width(),image.height(),qPrintable(colour.name()),qPrintable(colours.join(',')));
                return false;
            };
            QVERIFY2(pixmapHas(QColor(UiTheme::Secondary)),"未运行时状态点应使用 Secondary 语义色");
            QCOMPARE(banapig::test::requireChild<QLabel>(&window,"overviewProxyStatus")->text(),QString("其他代理已开启"));
            action->click(); QCoreApplication::processEvents();
            QCOMPARE(window.currentRoute().view,int(ViewIds::ProxyProfiles));
            QVERIFY(banapig::test::requireChild<QWidget>(&window,"proxyProfilesPage")->isVisible());
            QVERIFY(banapig::test::requireChild<QLineEdit>(&window,"proxyProfileImportInput")->hasFocus());
            QVERIFY(!window.findChild<ImportDialog*>());
        }
        // UI：有配置未运行 → 打开运行页。
        {
            QTemporaryDir data; QVERIFY(seedDashboardFixture(data.path()));
            AppController controller(data.path(),true);
            QSignalSpy initialized(&controller,&AppController::initialized);
            controller.initialize(); QTRY_COMPARE(initialized.size(),1);
            MainWindow window(&controller); window.resize(1040,720); window.show();
            window.navigate(Route{ViewIds::Overview}); QCoreApplication::processEvents(); QTest::qWait(20);
            auto* action=banapig::test::requireChild<QPushButton>(&window,"overviewProxyAction");
            QCOMPARE(action->accessibleName(),QString("运行页"));QVERIFY(!action->icon().isNull());
            action->click(); QCoreApplication::processEvents();
            QCOMPARE(window.currentRoute(),workspaceRoute(WorkspaceArea::Proxy,WorkspacePage::Run));
        }
        // UI：隧道运行中（注入观测）→ 查看运行页 + Success 状态点 + DemiBold 文本。
        {
            QTemporaryDir data; QVERIFY(data.isValid());
            const QByteArray source =
                "[Interface]\nPrivateKey = " + QByteArray(32,'a').toBase64() +
                "\nAddress = 10.42.0.11/16\n\n[Peer]\nPublicKey = " + QByteArray(32,'b').toBase64() +
                "\nAllowedIPs = 0.0.0.0/0\nEndpoint = 203.0.113.9:51820\n";
            const auto path = data.filePath("office.conf"); QVERIFY(writeAtomic(path, source).ok);
            AppController controller(data.path(),true);
            QSignalSpy initialized(&controller,&AppController::initialized),finished(&controller,&AppController::operationFinished);
            controller.initialize(); QTRY_COMPARE(initialized.size(),1);
            controller.importFile("office", path); QTRY_VERIFY(controller.wireGuardProfiles().size()==1);
            const auto id=controller.wireGuardProfiles().first().id;
            controller.configureWireGuardObservationForTests(QJsonObject{{"active",true},{"cleanup_pending",false},
                {"phase",""},{"error",""},{"profile_id",id}});
            MainWindow window(&controller); window.resize(1040,720); window.show();
            window.navigate(Route{ViewIds::Overview}); QCoreApplication::processEvents(); QTest::qWait(20);
            auto* action=banapig::test::requireChild<QPushButton>(&window,"overviewTunnelAction");
            QCOMPARE(action->accessibleName(),QString("运行页"));QVERIFY(!action->icon().isNull());
            auto* status=banapig::test::requireChild<QLabel>(&window,"overviewTunnelStatus");
            QCOMPARE(status->text(),QString("已连接"));
            QCOMPARE(status->property("statusState").toString(),QString("success"));
            QCOMPARE(int(status->font().weight()),int(UiTheme::EmphasisWeight));
            const auto image=banapig::test::requireChild<QLabel>(&window,"overviewTunnelStatusDot")->pixmap().toImage();
            bool successPixel=false;
            for (int y=0;y<image.height()&&!successPixel;++y) for (int x=0;x<image.width()&&!successPixel;++x) {
                const auto pixel=image.pixelColor(x,y);
                successPixel=pixel.alpha()>0&&pixel.rgb()==QColor(UiTheme::Success).rgb();
            }
            QVERIFY2(successPixel,"运行中状态点应使用 Success 语义色");
            action->click(); QCoreApplication::processEvents();
            QCOMPARE(window.currentRoute(),workspaceRoute(WorkspaceArea::Tunnel,WorkspacePage::Run));
        }
    }

    // 批 4 + P3-A：代理/隧道失败各自显示原因；错误行入口只导航到运行页，不发任何命令。
    void overviewFailureRowsExplainWithoutCommands() {
        // 代理：用不存在的内核路径制造真实失败（只写临时数据目录，不启动任何进程）。
        QTemporaryDir proxyData; QVERIFY(proxyData.isValid());
        auto platform=createPlatformServices();
        ProfileStore store(proxyData.path(),platform); QVERIFY(store.load().result.ok);
        Settings settings; settings.startCore=false; settings.desiredProxy=false;
        settings.corePath=proxyData.filePath("no-such-core.exe");
        Profile profile; profile.id=newId(); profile.name="失败注入"; profile.sourceType="file";
        auto prepared=store.prepare(profile,"proxies: []\nrules: ['MATCH,DIRECT']\n",settings,19090,QString(64,'a'));
        QVERIFY2(prepared.result.ok,qPrintable(QStringLiteral("prepare 失败：")+prepared.result.error));
        profile=prepared.profile; profile.active=profile.candidate; settings.activeProfile=profile.id;
        QVERIFY(store.save(settings,{profile}).ok);
        AppController controller(proxyData.path(),true);
        QSignalSpy initialized(&controller,&AppController::initialized),finished(&controller,&AppController::operationFinished),started(&controller,&AppController::operationStarted);
        controller.initialize(); QTRY_COMPARE(initialized.size(),1);
        MainWindow window(&controller); window.resize(1040,720); window.show();
        window.navigate(Route{ViewIds::Overview}); QCoreApplication::processEvents(); QTest::qWait(20);
        auto* page=banapig::test::requireChild<QWidget>(&window,"workspaceOverview");
        auto* proxyError=banapig::test::requireChild<QLabel>(&window,"overviewProxyError");
        auto* proxyRow=banapig::test::requireChild<QWidget>(&window,"overviewProxyErrorRow");
        auto* proxyRetry=banapig::test::requireChild<QPushButton>(&window,"overviewProxyRetry");
        QVERIFY(proxyError->text().isEmpty());
        QVERIFY(proxyRow->isHidden());
        QVERIFY(proxyRetry->isHidden());
        const int completed=finished.size();
        controller.startCore();
        QTRY_VERIFY_WITH_TIMEOUT(finished.size()>completed,10000);
        QVERIFY2(!finished.last()[0].toBool(),"注入缺失内核应失败");
        QCoreApplication::processEvents();
        const auto reason=controller.state().lastError;
        QVERIFY(!reason.isEmpty());
        // 代理链路投影携带代理自己的失败原因：卡片显示原因而不是占位。
        const auto links=controller.linkStates();
        QCOMPARE(findLink(links,LinkKind::Proxy)->lastError,reason);
        QVERIFY(findLink(links,LinkKind::Tunnel)->lastError.isEmpty());
        QCOMPARE(proxyError->text(),QString("连接遇到问题"));
        QVERIFY(!proxyError->property("secondary").toBool());
        QVERIFY(proxyRow->isVisible());
        QVERIFY(proxyRow->height()>=proxyError->height());
        QCOMPARE(proxyRetry->text(),QString("前往运行页"));
        QVERIFY(!proxyRetry->isHidden());
        // 代理失败不得串到隧道卡：隧道来源为空，隧道卡收起错误行。
        QVERIFY(banapig::test::requireChild<QLabel>(&window,"overviewTunnelError")->text().isEmpty());
        QVERIFY(banapig::test::requireChild<QWidget>(&window,"overviewTunnelErrorRow")->isHidden());
        QVERIFY(banapig::test::requireChild<QPushButton>(&window,"overviewTunnelRetry")->isHidden());
        auto* alarm=banapig::test::requireChild<QLabel>(&window,"operationAlarm");
        QVERIFY(alarm->isVisible());
        QCOMPARE(alarm->text(),QString("代理准备失败"));
        QVERIFY2(alarm->toolTip().contains(controller.state().lastError),qPrintable(alarm->toolTip()));
        // 总览零命令：可见且可点的非导入按钮都只导航，不发任何控制命令。
        const int startedBefore=started.size(), finishedBefore=finished.size();
        for (auto* button:page->findChildren<QPushButton*>())
            if ((button->objectName().endsWith("Action")||button->objectName().endsWith("Retry"))&&button->isVisible()&&button->isEnabled()&&!button->property("opensImport").toBool())
                button->click();
        QCoreApplication::processEvents();
        QCOMPARE(started.size(),startedBefore);
        QCOMPARE(finished.size(),finishedBefore);

        // 隧道：注入清理未确认，卡片显示原因与「前往运行页」导航入口。
        QTemporaryDir tunnelData; QVERIFY(tunnelData.isValid());
        const QByteArray source =
            "[Interface]\nPrivateKey = " + QByteArray(32,'a').toBase64() +
            "\nAddress = 10.42.0.11/16\n\n[Peer]\nPublicKey = " + QByteArray(32,'b').toBase64() +
            "\nAllowedIPs = 0.0.0.0/0\nEndpoint = 203.0.113.9:51820\n";
        const auto tunnelPath=tunnelData.filePath("office.conf"); QVERIFY(writeAtomic(tunnelPath,source).ok);
        AppController tunnelController(tunnelData.path(),true);
        QSignalSpy tunnelInit(&tunnelController,&AppController::initialized);
        QSignalSpy tunnelFinished(&tunnelController,&AppController::operationFinished);
        tunnelController.initialize(); QTRY_COMPARE(tunnelInit.size(),1);
        tunnelController.importFile("office",tunnelPath); QTRY_VERIFY(tunnelController.wireGuardProfiles().size()==1);
        tunnelController.configureWireGuardObservationForTests(QJsonObject{{"active",false},{"cleanup_pending",true},
            {"phase",""},{"error","上次清理未确认"},{"profile_id",tunnelController.wireGuardProfiles().first().id}});
        MainWindow tunnelWindow(&tunnelController); tunnelWindow.resize(1040,720); tunnelWindow.show();
        tunnelWindow.navigate(Route{ViewIds::Overview}); QCoreApplication::processEvents(); QTest::qWait(20);
        auto* tunnelError=banapig::test::requireChild<QLabel>(&tunnelWindow,"overviewTunnelError");
        QCOMPARE(tunnelError->text(),QString("连接遇到问题"));
        QCOMPARE(banapig::test::requireChild<QLabel>(&tunnelWindow,"overviewTunnelStatus")->property("statusState").toString(),QString("error"));
        auto* tunnelRetry=banapig::test::requireChild<QPushButton>(&tunnelWindow,"overviewTunnelRetry");
        QVERIFY(!tunnelRetry->isHidden());
        QCOMPARE(tunnelRetry->text(),QString("前往运行页"));
        auto* tunnelRow=banapig::test::requireChild<QWidget>(&tunnelWindow,"overviewTunnelErrorRow");
        QVERIFY(tunnelRow->isVisible());
        QVERIFY(tunnelRow->height()>=tunnelError->height());
        const auto errorDot=banapig::test::requireChild<QLabel>(&tunnelWindow,"overviewTunnelStatusDot")->pixmap().toImage();
        bool errorPixel=false;
        for (int y=0;y<errorDot.height()&&!errorPixel;++y) for (int x=0;x<errorDot.width()&&!errorPixel;++x) {
            const auto pixel=errorDot.pixelColor(x,y);
            errorPixel=pixel.alpha()>0&&pixel.rgb()==QColor(UiTheme::Error).rgb();
        }
        QVERIFY2(errorPixel,"异常状态点应使用 Error 语义色");
        // P3-A：隧道卡的错误入口同样只导航，不在总览里重发 disconnectWireGuard。
        const int tunnelCommands=tunnelFinished.size();
        tunnelRetry->click(); QCoreApplication::processEvents();
        QCOMPARE(tunnelWindow.currentRoute(),workspaceRoute(WorkspaceArea::Tunnel,WorkspacePage::Run));
        QCoreApplication::processEvents();
        QCOMPARE(tunnelFinished.size(),tunnelCommands);
        Q_UNUSED(page);
    }

    // CMakeLists 的 ui_components 仍以旧槽位名引用这条用例（CMake 不可改），
    // 这里保留同名薄用例承接重命名后的实现，避免用例名与门禁脱钩。
    void overviewFailureRowsShowReasonAndRetry() { overviewFailureRowsExplainWithoutCommands(); }

    // P3-A 错误源隔离：代理卡只读代理链路，隧道卡只读隧道来源，全局 lastError 不串卡。
    void overviewCardsKeepTheirOwnErrorSource() {
        // 0. 纯函数层：代理卡不认识 AppState，两卡的错误来源因此在接口上就分开。
        LinkState proxyOk; proxyOk.kind=LinkKind::Proxy; proxyOk.session=LinkSession::Configured;
        QVERIFY(overviewProxyAlert(&proxyOk).reason.isEmpty());
        QVERIFY(overviewProxyAlert(nullptr).reason.isEmpty());
        auto proxyFault=proxyOk; proxyFault.session=LinkSession::Failed; proxyFault.lastError=QString("代理启动失败：内核缺失");
        QCOMPARE(overviewProxyAlert(&proxyFault).reason,QString("代理启动失败：内核缺失"));
        QCOMPARE(overviewProxyAlert(&proxyFault).actionText,QString("前往运行页"));
        TunnelDetail tunnelClean;
        QVERIFY(overviewTunnelAlert(nullptr,tunnelClean).reason.isEmpty());
        // 投影层：两条链路各自只携带自己的错误来源，投影本身不做回退。
        LinkInputs proxyOnlyInput; proxyOnlyInput.proxyError=QString("代理启动失败：内核缺失");
        const auto proxyOnlyLinks=projectLinks(proxyOnlyInput);
        QCOMPARE(proxyOnlyLinks.at(0).lastError,QString("代理启动失败：内核缺失"));
        QVERIFY(proxyOnlyLinks.at(1).lastError.isEmpty());
        LinkInputs tunnelOnlyInput; tunnelOnlyInput.tunnelError=QString("隧道握手超时");
        const auto tunnelOnlyLinks=projectLinks(tunnelOnlyInput);
        QVERIFY(tunnelOnlyLinks.at(0).lastError.isEmpty());
        QCOMPARE(tunnelOnlyLinks.at(1).lastError,QString("隧道握手超时"));
        // 1. 全局 lastError 就是隧道自己的最近错误、代理链路自身正常 → 代理卡必须保持占位。
        QTemporaryDir data; QVERIFY(data.isValid());
        const QByteArray source =
            "[Interface]\nPrivateKey = " + QByteArray(32,'a').toBase64() +
            "\nAddress = 10.42.0.11/16\n\n[Peer]\nPublicKey = " + QByteArray(32,'b').toBase64() +
            "\nAllowedIPs = 0.0.0.0/0\nEndpoint = 203.0.113.9:51820\n";
        const auto path=data.filePath("office.conf"); QVERIFY(writeAtomic(path,source).ok);
        AppController controller(data.path(),true);
        QSignalSpy initialized(&controller,&AppController::initialized);
        controller.initialize(); QTRY_COMPARE(initialized.size(),1);
        controller.importFile("office",path); QTRY_VERIFY(controller.wireGuardProfiles().size()==1);
        // 生产端的隧道失败会同时写 wireGuard 观测的 error 与全局 lastError；
        // 这里按同一来源构造，验证代理卡不会借用隧道原因。
        const auto tunnelReason=QString("隧道链路失败：握手超时");
        controller.configureWireGuardObservationForTests(QJsonObject{{"active",false},{"cleanup_pending",true},
            {"phase",""},{"error",tunnelReason},{"profile_id",controller.wireGuardProfiles().first().id}});
        auto& state=const_cast<AppState&>(controller.state());
        state.lastError=tunnelReason;
        emit controller.stateChanged(); QCoreApplication::processEvents();
        MainWindow window(&controller); window.resize(1040,720); window.show();
        window.navigate(Route{ViewIds::Overview}); QCoreApplication::processEvents(); QTest::qWait(30);
        const auto links=controller.linkStates();
        QVERIFY(findLink(links,LinkKind::Proxy)->lastError.isEmpty());
        QCOMPARE(findLink(links,LinkKind::Tunnel)->lastError,tunnelReason);
        auto* proxyError=banapig::test::requireChild<QLabel>(&window,"overviewProxyError");
        auto* tunnelError=banapig::test::requireChild<QLabel>(&window,"overviewTunnelError");
        QCOMPARE(tunnelError->text(),QString("连接遇到问题"));
        QVERIFY2(proxyError->text().isEmpty(),qPrintable(QStringLiteral("代理卡串到了隧道错误：")+proxyError->text()));
        auto* proxyRetry=banapig::test::requireChild<QPushButton>(&window,"overviewProxyRetry");
        QVERIFY(proxyRetry->isHidden());
        QVERIFY(!banapig::test::requireChild<QPushButton>(&window,"overviewTunnelRetry")->isHidden());

        // 2. 代理启动失败、隧道没有错误 → 隧道卡收起错误行，代理卡显示自己的失败原因。
        QTemporaryDir proxyData; QVERIFY(proxyData.isValid());
        auto platform=createPlatformServices();
        ProfileStore store(proxyData.path(),platform); QVERIFY(store.load().result.ok);
        Settings settings; settings.startCore=false; settings.desiredProxy=false;
        settings.corePath=proxyData.filePath("no-such-core.exe");
        Profile profile; profile.id=newId(); profile.name="代理失败注入"; profile.sourceType="file";
        auto prepared=store.prepare(profile,"proxies: []\nrules: ['MATCH,DIRECT']\n",settings,19090,QString(64,'a'));
        QVERIFY2(prepared.result.ok,qPrintable(QStringLiteral("prepare 失败：")+prepared.result.error));
        profile=prepared.profile; profile.active=profile.candidate; settings.activeProfile=profile.id;
        QVERIFY(store.save(settings,{profile}).ok);
        AppController proxyController(proxyData.path(),true);
        QSignalSpy proxyInit(&proxyController,&AppController::initialized);
        QSignalSpy proxyFinished(&proxyController,&AppController::operationFinished);
        proxyController.initialize(); QTRY_COMPARE(proxyInit.size(),1);
        MainWindow proxyWindow(&proxyController); proxyWindow.resize(1040,720); proxyWindow.show();
        proxyWindow.navigate(Route{ViewIds::Overview}); QCoreApplication::processEvents(); QTest::qWait(20);
        proxyController.startCore();
        QTRY_VERIFY_WITH_TIMEOUT(proxyFinished.size()>0,10000);
        QVERIFY(!proxyFinished.last()[0].toBool());
        QCoreApplication::processEvents();
        const auto reason=proxyController.state().lastError;
        QVERIFY(!reason.isEmpty());
        // 代理链路投影携带代理自己的失败原因，隧道链路不带任何代理原因。
        const auto proxyLinks=proxyController.linkStates();
        QCOMPARE(findLink(proxyLinks,LinkKind::Proxy)->lastError,reason);
        QVERIFY(findLink(proxyLinks,LinkKind::Tunnel)->lastError.isEmpty());
        auto* proxyCardError=banapig::test::requireChild<QLabel>(&proxyWindow,"overviewProxyError");
        QCOMPARE(proxyCardError->text(),QString("连接遇到问题"));
        QVERIFY(!proxyCardError->property("secondary").toBool());
        auto* proxyCardRetry=banapig::test::requireChild<QPushButton>(&proxyWindow,"overviewProxyRetry");
        QCOMPARE(proxyCardRetry->text(),QString("前往运行页"));
        QVERIFY(!proxyCardRetry->isHidden());
        QVERIFY(banapig::test::requireChild<QLabel>(&proxyWindow,"overviewTunnelError")->text().isEmpty());
        QVERIFY(banapig::test::requireChild<QWidget>(&proxyWindow,"overviewTunnelErrorRow")->isHidden());
        QVERIFY(banapig::test::requireChild<QPushButton>(&proxyWindow,"overviewTunnelRetry")->isHidden());
        auto* proxyAlarm=banapig::test::requireChild<QLabel>(&proxyWindow,"operationAlarm");
        QVERIFY(proxyAlarm->isVisible());
        QVERIFY2(proxyAlarm->toolTip().contains(proxyController.state().lastError),qPrintable(proxyAlarm->toolTip()));
    }

    // ADR0093：显式开关可以发命令；错误入口与导航保持零命令，忙碌中导航仍可用。
    void overviewIssuesNoCommands() {
        // 隧道清理未确认：隧道卡有错误行 + 「前往运行页」入口，用它验证入口不发命令。
        QTemporaryDir data; QVERIFY(data.isValid());
        const QByteArray source =
            "[Interface]\nPrivateKey = " + QByteArray(32,'a').toBase64() +
            "\nAddress = 10.42.0.11/16\n\n[Peer]\nPublicKey = " + QByteArray(32,'b').toBase64() +
            "\nAllowedIPs = 0.0.0.0/0\nEndpoint = 203.0.113.9:51820\n";
        const auto path=data.filePath("office.conf"); QVERIFY(writeAtomic(path,source).ok);
        AppController controller(data.path(),true);
        QSignalSpy initialized(&controller,&AppController::initialized);
        QSignalSpy started(&controller,&AppController::operationStarted),finished(&controller,&AppController::operationFinished);
        controller.initialize(); QTRY_COMPARE(initialized.size(),1);
        controller.importFile("office",path); QTRY_VERIFY(controller.wireGuardProfiles().size()==1);
        controller.configureWireGuardObservationForTests(QJsonObject{{"active",false},{"cleanup_pending",true},
            {"phase",""},{"error","上次清理未确认"},{"profile_id",controller.wireGuardProfiles().first().id}});
        MainWindow window(&controller); window.resize(1040,720); window.show();
        window.navigate(Route{ViewIds::Overview}); QCoreApplication::processEvents(); QTest::qWait(30);
        auto* retry=banapig::test::requireChild<QPushButton>(&window,"overviewTunnelRetry");
        QVERIFY(!retry->isHidden());
        QCOMPARE(retry->text(),QString("前往运行页"));
        const int startedBefore=started.size(), finishedBefore=finished.size();
        // 1. 错误入口：只导航到隧道运行页，不重发 disconnectWireGuard。
        retry->click(); QCoreApplication::processEvents();
        QCOMPARE(window.currentRoute(),workspaceRoute(WorkspaceArea::Tunnel,WorkspacePage::Run));
        QCOMPARE(started.size(),startedBefore);
        QCOMPARE(finished.size(),finishedBefore);
        // 2. 主行动：纯导航不受 idle 门禁；忙碌中依然可点，且仍然零命令。
        window.navigate(Route{ViewIds::Overview}); QCoreApplication::processEvents(); QTest::qWait(20);
        auto* action=banapig::test::requireChild<QPushButton>(&window,"overviewTunnelAction");
        const_cast<AppState&>(controller.state()).busy=true;
        emit controller.stateChanged(); QCoreApplication::processEvents();
        QVERIFY2(action->isEnabled(),"纯导航按钮不应因内核忙碌而禁用");
        QVERIFY2(!retry->isHidden()&&retry->isEnabled(),"错误入口是导航，忙碌中也应可用");
        action->click(); QCoreApplication::processEvents();
        QCOMPARE(window.currentRoute(),workspaceRoute(WorkspaceArea::Tunnel,WorkspacePage::Run));
        const_cast<AppState&>(controller.state()).busy=false;
        emit controller.stateChanged(); QCoreApplication::processEvents();
        QCOMPARE(started.size(),startedBefore);
        QCOMPARE(finished.size(),finishedBefore);
    }

    // 刷新总览保持只读；只有显式快捷操作可写，页脚不重复流量入口。
    void overviewIsReadOnly() {
        QTemporaryDir data; QVERIFY(seedDashboardFixture(data.path()));
        AppController controller(data.path(),true);
        QSignalSpy initialized(&controller,&AppController::initialized);
        controller.initialize(); QTRY_COMPARE(initialized.size(),1);
        QSignalSpy started(&controller,&AppController::operationStarted),finished(&controller,&AppController::operationFinished);
        MainWindow window(&controller); window.resize(1040,720); window.show();
        window.navigate(Route{ViewIds::Overview}); QCoreApplication::processEvents(); QTest::qWait(100);
        for (int i=0;i<20;++i) emit controller.stateChanged();
        QCoreApplication::processEvents(); QTest::qWait(100);
        QCOMPARE(started.size(),0);
        QCOMPARE(finished.size(),0);
        auto* page=banapig::test::requireChild<QWidget>(&window,"workspaceOverview");
        QVERIFY(!window.findChild<QLabel*>("overviewDirectStatus"));
        QVERIFY(banapig::test::requireChild<QFrame>(&window,"overviewTrafficPanel")->toolTip().contains("直连"));
        for (auto* button:page->findChildren<QPushButton*>()) QVERIFY2(!button->text().contains("流量总览"),"页脚不再重复侧栏已有的流量入口");
    }

    void overviewAccessCardsShareEditableTargetsWithoutImplicitChecks(){
        QTemporaryDir data;QVERIFY(seedDashboardFixture(data.path()));auto platform=std::make_shared<ConsentPlatform>();
        AppController controller(data.path(),true,nullptr,platform);QSignalSpy initialized(&controller,&AppController::initialized);
        controller.initialize();QTRY_COMPARE(initialized.size(),1);MainWindow window(&controller);window.resize(1040,720);window.show();window.navigate(Route{ViewIds::Overview});
        QVERIFY(window.findChild<QWidget*>("overviewBanner"));
        QVERIFY(window.findChild<QWidget*>("trafficProxyRate")->isHidden());QVERIFY(window.findChild<QWidget*>("overviewTrafficChart")->isVisible());
        QCOMPARE(banapig::test::requireChild<QLabel>(&window,"trafficTunnelToday")->text(),QString("未连接"));
        QCOMPARE(banapig::test::requireChild<QLabel>(&window,"overviewBannerMetric2")->text(),QString("—"));
        auto& metrics=const_cast<QJsonObject&>(controller.homeMetrics()->snapshot());metrics={{"core_working_set",64.0*1024*1024},{"active_count",12}};
        emit const_cast<HomeMetrics*>(controller.homeMetrics())->changed();
        QCOMPARE(banapig::test::requireChild<QLabel>(&window,"overviewBannerMetric2")->text(),QString("64.0 MiB"));QVERIFY(!window.findChild<QLabel*>("overviewBannerMetric3"));
        const auto* batch=controller.connectivity()->accessCheck();QCOMPARE(batch->targets(),controller.websiteTests()->targets());
        QCOMPARE(batch->targets().size(),12);QVERIFY(!batch->running());
        for(const auto& item:batch->targets()){QVERIFY(window.findChild<QWidget*>("overviewAccessCard_"+item.id));QCOMPARE(banapig::test::requireChild<QLabel>(&window,("overviewAccessDelay_"+item.id).toUtf8().constData())->text(),QString("—"));}
        auto* all=banapig::test::requireChild<QPushButton>(&window,"overviewAccessTestAll");QCOMPARE(all->text(),QString("全部测试"));QVERIFY(all->isEnabled());
        auto* google=const_cast<AccessCheckSession*>(batch->session("google"));auto& evidence=const_cast<AccessCheckResult&>(google->result());
        evidence.phase=AccessCheckPhase::Finished;evidence.outcome=AccessCheckOutcome::ProxyOff;emit google->changed();
        QSignalSpy commands(&controller,&AppController::operationStarted);
        banapig::test::requireChild<QPushButton>(&window,"overviewAccessTarget_google")->click();
        QCOMPARE(banapig::test::requireChild<QPushButton>(&window,"overviewAccessRecover")->text(),QString("开启代理"));
        QVERIFY(banapig::test::requireChild<QLabel>(&window,"overviewAccessResult")->text().contains("节点可以访问"));QCOMPARE(commands.size(),0);QVERIFY(!batch->running());
        auto* detail=window.findChild<QDialog*>("overviewAccessDetails");QVERIFY(detail);QCOMPARE(detail->window()->objectName(),QString("overviewAccessDetailsWindow"));QVERIFY(detail->window()->width()<window.width());
        {
            const auto restore=qScopeGuard([]{Translation::instance().setLanguage("zh_CN");});
            auto* card=banapig::test::requireChild<QWidget>(&window,"overviewAccessCard_google");QVERIFY(card);
            auto* resultText=banapig::test::requireChild<QLabel>(detail,"overviewAccessResult");QVERIFY(resultText);
            auto* recover=banapig::test::requireChild<QPushButton>(detail,"overviewAccessRecover");QVERIFY(recover);
            const auto generation=controller.state().generation;
            QVERIFY(Translation::instance().setLanguage("en"));QCoreApplication::processEvents();QCoreApplication::processEvents();
            QCOMPARE(all->text(),QString("Test all"));QCOMPARE(recover->text(),QString("Enable proxy"));QVERIFY(resultText->text().contains("enable the system proxy"));
            auto* traffic=banapig::test::requireChild<QWidget>(&window,"overviewTrafficPanel");QVERIFY(traffic);
            auto* heading=banapig::test::requireChild<QLabel>(traffic,"sectionTitle");QVERIFY(heading);
            auto* today=banapig::test::requireChild<QLabel>(traffic,"trafficProxyToday");QVERIFY(today);
            QTRY_VERIFY(heading->width()>=heading->fontMetrics().horizontalAdvance(heading->text()));
            QTRY_VERIFY(today->width()>=today->fontMetrics().horizontalAdvance(today->text()));
            QTest::qWait(50);
            const QString cardName=card->objectName();
            QWidget* sameCard=nullptr;
            for(auto* candidate:window.findChildren<QWidget*>())
                if(candidate->objectName().startsWith("overviewAccessCard_")&&candidate->objectName()==cardName) sameCard=candidate;
            QCOMPARE(sameCard,card);QCOMPARE(evidence.outcome,AccessCheckOutcome::ProxyOff);QCOMPARE(controller.state().generation,generation);
            const auto shots=qEnvironmentVariable("BANAPIG_UI_SCREENSHOTS");if(!shots.isEmpty()){QVERIFY(QDir().mkpath(shots));QVERIFY(window.grab().save(shots+"/components-overview-en.png"));QVERIFY(detail->window()->grab().save(shots+"/components-access-en.png"));}
            QVERIFY(Translation::instance().setLanguage("zh_CN"));QCoreApplication::processEvents();QCoreApplication::processEvents();QCOMPARE(all->text(),QString("全部测试"));QCOMPARE(recover->text(),QString("开启代理"));
            QCOMPARE(commands.size(),0);QVERIFY(!batch->running());QCOMPARE(platform->writes,0);
        }
        detail->reject();
        QCoreApplication::sendPostedEvents(nullptr,QEvent::DeferredDelete);
        auto& runtime=const_cast<AppState&>(controller.state());
        runtime.ready=true;
        const_cast<QJsonObject&>(controller.proxies())={{"DIRECT",QJsonObject{{"type","Direct"}}}};
        evidence.outcome=AccessCheckOutcome::ProxyFailed;
        emit google->changed();
        banapig::test::requireChild<QPushButton>(&window,"overviewAccessTarget_google")->click();
        banapig::test::requireChild<QPushButton>(&window,"overviewAccessRecover")->click();
        QCOMPARE(window.currentRoute().view,int(ViewIds::ProxyTests));
        QVERIFY(!controller.websiteTests()->running());
        auto* testPage=banapig::test::requireChild<QWidget>(&window,"proxyTestsPage");
        auto* focused=testPage->focusWidget();
        QVERIFY(focused);
        QCOMPARE(focused->property("targetId").toString(),QString("google"));
        QCOMPARE(commands.size(),0);
        window.navigate(Route{ViewIds::Overview});
        banapig::test::requireChild<QPushButton>(&window,"overviewAccessEditTargets")->click();
        auto* editor=window.findChild<QDialog*>("websiteTargetsDialog");QVERIFY(editor);QTRY_VERIFY(editor->isVisible());editor->reject();
        QJsonArray custom{QJsonObject{{"id","google"},{"name","Google"},{"url","https://www.google.com/generate_204"}},QJsonObject{{"id","custom-site"},{"name","自定义网站"},{"url","https://example.org/"}}};
        controller.updateWebsiteTargets(custom);QTRY_COMPARE(batch->targets().size(),2);
        QTRY_VERIFY(banapig::test::requireChild<QWidget>(&window,"overviewAccessCard_custom-site"));QVERIFY(!window.findChild<QWidget*>("overviewAccessCard_youtube"));
        for(int i=0;i<10;++i)emit controller.stateChanged();QCoreApplication::processEvents();QVERIFY(!batch->running());QCOMPARE(platform->writes,0);
    }

    void overviewQuickControlsFollowObservedState(){
        {
            QTemporaryDir data;auto platform=std::make_shared<ConsentPlatform>();
            AppController controller(data.path(),true,nullptr,platform);
            QSignalSpy initialized(&controller,&AppController::initialized),commands(&controller,&AppController::operationStarted);
            controller.initialize();QTRY_COMPARE(initialized.size(),1);
            auto& empty=const_cast<AppState&>(controller.state());
            empty.proxy=ProxyState::Unknown;
            MainWindow window(&controller);window.show();window.navigate(Route{ViewIds::Overview});
            auto* import=banapig::test::requireChild<QPushButton>(&window,"overviewProxyAction");
            QVERIFY(import->property("opensImport").toBool());
            QVERIFY(!import->text().isEmpty());
            QVERIFY(banapig::test::requireChild<QCheckBox>(&window,"overviewProxyToggle")->isHidden());
            import->click();
            QCOMPARE(window.currentRoute().view,int(ViewIds::ProxyProfiles));
            QCOMPARE(commands.size(),0);QCOMPARE(platform->writes,0);
        }

        AppState state;state.busy=false;state.ready=true;state.core=CoreState::Running;state.proxy=ProxyState::Disabled;
        QVERIFY(!proxyControlView(state,true,false).checked);QCOMPARE(overviewProxyStatus(state).text,QString("未开启"));
        state.proxy=ProxyState::External;QVERIFY(!proxyControlView(state,true,false).checked);QVERIFY(proxyControlView(state,true,false).enabled);
        state.proxy=ProxyState::Unknown;QVERIFY(!proxyControlView(state,true,false).checked);QVERIFY(overviewProxyStatus(state).text.isEmpty());
        state.proxy=ProxyState::Owned;QVERIFY(proxyControlView(state,false,false).checked);QVERIFY(proxyControlView(state,false,false).enabled);
        QVERIFY(!proxyControlView(state,true,true).enabled);state.readOnly=true;QVERIFY(!proxyControlView(state,true,false).enabled);
        state.readOnly=false;state.busy=true;QVERIFY(!proxyControlView(state,true,false).enabled);state.busy=false;
        state.proxy=ProxyState::Disabled;state.tunObserved=true;QVERIFY(proxyControlView(state,true,false).checked);
        TunnelDetail detail;QVERIFY(!tunnelControlView(state,detail,false,false).visible);
        QVERIFY(!tunnelControlView(state,detail,true,true).visible);QVERIFY(tunnelControlView(state,detail,true,false).visible);
        detail.blockedReason="实际路由冲突";QVERIFY(tunnelControlView(state,detail,true,false).visible);QVERIFY(!tunnelControlView(state,detail,true,false).enabled);detail.blockedReason.clear();
        detail.active=true;QVERIFY(tunnelControlView(state,detail,false,true).checked);QVERIFY(tunnelControlView(state,detail,false,true).enabled);
        detail.phase="disconnecting";QVERIFY(!tunnelControlView(state,detail,true,false).enabled);
        detail.phase.clear();detail.active=false;detail.cleanupPending=true;QVERIFY(!tunnelControlView(state,detail,true,false).visible);
        QTemporaryDir data;QVERIFY(seedDashboardFixture(data.path()));auto platform=std::make_shared<ConsentPlatform>();
        AppController controller(data.path(),true,nullptr,platform);QSignalSpy initialized(&controller,&AppController::initialized);
        controller.initialize();QTRY_COMPARE(initialized.size(),1);MainWindow window(&controller);window.show();window.navigate(Route{ViewIds::Overview});
        auto* toggle=banapig::test::requireChild<QCheckBox>(&window,"overviewProxyToggle");
        auto& observed=const_cast<AppState&>(controller.state());observed.proxy=ProxyState::Owned;observed.busy=false;
        emit controller.stateChanged();QCOMPARE(toggle->isChecked(),true);
        observed.proxy=ProxyState::External;emit controller.stateChanged();QCOMPARE(toggle->isChecked(),false);
        observed.busy=true;emit controller.stateChanged();QVERIFY(!toggle->isEnabled());observed.busy=false;
        emit controller.stateChanged();QCOMPARE(platform->writes,0);
        QVERIFY(window.findChild<QLabel*>("overviewProxyEndpoint")->isHidden());
        controller.configureWireGuardObservationForTests({{"active",true},{"phase",""},{"cleanup_pending",false}});
        emit controller.wireGuardChanged();QVERIFY(!tunnelBlocksProxyTakeover(controller));
        controller.configureWireGuardObservationForTests({{"active",false},{"phase",""},{"cleanup_pending",true}});
        emit controller.wireGuardChanged();QVERIFY(tunnelBlocksProxyTakeover(controller));
        controller.configureWireGuardObservationForTests({{"active",false},{"phase",""},{"cleanup_pending",false}});
        emit controller.wireGuardChanged();
        observed.proxy=ProxyState::Unknown;emit controller.stateChanged();
        auto* recheck=banapig::test::requireChild<QPushButton>(&window,"overviewProxyAction");
        QCOMPARE(recheck->accessibleName(),QString("检查连接"));QVERIFY(!recheck->icon().isNull());recheck->click();
        QTRY_COMPARE(controller.state().proxy,ProxyState::External);QTRY_VERIFY(!controller.state().busy);
        QCOMPARE(platform->writes,0);
    }

    void overviewCurrentNodeUsesExplicitProbeAndExactResults(){
        QTemporaryDir data;QVERIFY(seedDashboardFixture(data.path()));auto platform=std::make_shared<ConsentPlatform>();
        AppController controller(data.path(),true,nullptr,platform);QSignalSpy initialized(&controller,&AppController::initialized);
        controller.initialize();QTRY_COMPARE(initialized.size(),1);
        MockHttp api;QVERIFY(listenIsolated(api));int wait=15;bool fail=false;
        api.handler=[&](const QByteArray&){return HttpResponse{fail?500:200,fail?QByteArray("{} "):QByteArray("{\"delay\":37}"),wait};};
        controller.configureApiForTests(api.serverPort(),"overview-test");
        auto& state=const_cast<AppState&>(controller.state());state.core=CoreState::Running;state.ready=true;state.busy=false;state.mode="global";
        auto& proxies=const_cast<QJsonObject&>(controller.proxies());
        proxies={{"GLOBAL",QJsonObject{{"type","Selector"},{"all",QJsonArray{"n1","n2","DIRECT"}},{"now","n1"}}},
            {"n1",QJsonObject{{"type","Http"}}},{"n2",QJsonObject{{"type","Http"}}},{"DIRECT",QJsonObject{{"type","Direct"}}}};
        MainWindow window(&controller);window.resize(1040,720);window.show();window.navigate(Route{ViewIds::Overview});QTest::qWait(30);
        auto* name=banapig::test::requireChild<QLabel>(&window,"overviewCurrentNodeName");
        auto* delay=banapig::test::requireChild<QLabel>(&window,"overviewCurrentNodeDelay");
        auto* test=banapig::test::requireChild<QPushButton>(&window,"overviewCurrentNodeTest");
        const auto probeRequests=[&]{int count=0;for(const auto& request:api.requests)if(request.contains("/delay?"))++count;return count;};
        QCOMPARE(name->text(),QString("n1"));QCOMPARE(delay->text(),QString("未测速"));QVERIFY(test->isEnabled());
        for(int i=0;i<10;++i)emit window.displayRouteChanged();QTest::qWait(25);QCOMPARE(probeRequests(),0);
        test->click();QTRY_VERIFY_WITH_TIMEOUT(!controller.testingNodes(),8000);QVERIFY2(delay->text()==QString("37 ms"),qPrintable(delay->text()+"\n"+delay->toolTip()));QCOMPARE(probeRequests(),1);
        {
            const auto restore=qScopeGuard([]{Translation::instance().setLanguage("zh_CN");});const auto generation=controller.state().generation;
            QVERIFY(Translation::instance().setLanguage("en"));QCoreApplication::processEvents();QCoreApplication::processEvents();
            QCOMPARE(name->text(),QString("n1"));QCOMPARE(delay->text(),QString("37 ms"));QCOMPARE(test->text(),QString("Test"));QCOMPARE(probeRequests(),1);QCOMPARE(controller.state().generation,generation);
            QVERIFY(Translation::instance().setLanguage("zh_CN"));QCoreApplication::processEvents();QCoreApplication::processEvents();QCOMPARE(test->text(),QString("测速"));QCOMPARE(probeRequests(),1);
        }
        auto group=proxies["GLOBAL"].toObject();group["now"]="n2";proxies["GLOBAL"]=group;emit controller.proxiesChanged();
        QTRY_COMPARE(name->text(),QString("n2"));QCOMPARE(delay->text(),QString("未测速"));
        wait=250;test->click();QCOMPARE(test->text(),QString("取消"));test->click();QTRY_VERIFY(!controller.testingNodes());
        QCOMPARE(delay->text(),QString("未测速"));
        fail=true;wait=10;test->click();QTRY_COMPARE(delay->text(),QString("测速失败"));QTRY_VERIFY(!controller.testingNodes());
        QVERIFY(!delay->toolTip().isEmpty());
        // 其它入口的队列不属于此按钮；仍可切换实际节点，不能把取消动作冒领过来。
        fail=false;wait=250;controller.testNodes({"n1"});QTRY_VERIFY(controller.testingNodes());
        QCOMPARE(test->text(),QString("测速"));QVERIFY(!test->isEnabled());controller.cancelTests();QTRY_VERIFY(!controller.testingNodes());
        group["now"]="DIRECT";proxies["GLOBAL"]=group;emit controller.proxiesChanged();QTRY_COMPARE(name->text(),QString("DIRECT"));QVERIFY(!test->isEnabled());
        group["now"]="unknown";proxies["GLOBAL"]=group;emit controller.proxiesChanged();QTRY_COMPARE(name->text(),QString("按策略选择"));QVERIFY(!test->isEnabled());
        state.ready=false;state.core=CoreState::Stopped;emit controller.stateChanged();QVERIFY(window.findChild<QWidget*>("overviewCurrentNode")->isHidden());
        QCOMPARE(platform->writes,0);
    }

    // 批 4：字段左对齐、长值 Elide + tooltip；两卡同名字段顶对齐；错误行固定占位。
    void overviewFieldsAlignAndElide() {
        QTemporaryDir data; QVERIFY(seedDashboardFixture(data.path()));
        AppController controller(data.path(),true);
        QSignalSpy initialized(&controller,&AppController::initialized);
        controller.initialize(); QTRY_COMPARE(initialized.size(),1);
        const auto longName=QString(48,QChar(0x914d))+QStringLiteral("Long Profile Name");
        const auto expectedProfile="已选用 · "+longName;
        auto& activeProfile=const_cast<Profile&>(controller.profiles().first());
        activeProfile.name=longName;
        emit controller.profilesChanged();
        MainWindow window(&controller); window.resize(1040,720); window.show();
        window.navigate(Route{ViewIds::Overview}); QCoreApplication::processEvents(); QTest::qWait(30);
        auto* page=banapig::test::requireChild<QWidget>(&window,"workspaceOverview");
        auto* profile=banapig::test::requireChild<QLabel>(&window,"overviewProxyProfile");
        QCOMPARE(profile->text(),expectedProfile);
        QCOMPARE(profile->toolTip(),expectedProfile);
        QVERIFY2(profile->fontMetrics().horizontalAdvance(expectedProfile)>profile->width(),"长值应超出可视宽度，确保真的发生 Elide");
        const QList<QPair<const char*,const char*>> sameRow{
            {"overviewProxyProfile","overviewTunnelProfile"},
            {"overviewProxyRoute","overviewTunnelRoutes"},
            {"overviewProxyEndpoint","overviewTunnelHandshake"}};
        for (const auto& pair:sameRow) {
            auto* left=banapig::test::requireChild<QLabel>(&window,pair.first);
            auto* right=banapig::test::requireChild<QLabel>(&window,pair.second);
            QVERIFY(left->alignment().testFlag(Qt::AlignLeft));
            QVERIFY(right->alignment().testFlag(Qt::AlignLeft));
            const int leftTop=left->mapTo(page,QPoint(0,0)).y();
            const int rightTop=right->mapTo(page,QPoint(0,0)).y();
            if (left->isVisible() && right->isVisible()) QCOMPARE(leftTop,rightTop);
            else QVERIFY(right->isHidden() || !right->parentWidget()->isVisible());
        }
        auto* proxyRow=banapig::test::requireChild<QWidget>(&window,"overviewProxyErrorRow");
        auto* tunnelRow=banapig::test::requireChild<QWidget>(&window,"overviewTunnelErrorRow");
        QVERIFY(proxyRow->isHidden());
        QVERIFY(tunnelRow->isHidden());
        QVERIFY(banapig::test::requireChild<QLabel>(&window,"overviewProxyError")->text().isEmpty());
        QVERIFY(banapig::test::requireChild<QLabel>(&window,"overviewTunnelError")->text().isEmpty());
        QVERIFY(banapig::test::requireChild<QWidget>(&window,"overviewTunnelErrorRow")->isHidden());
    }

    void toolbarControlsAlignActualBounds() {
        const auto previous=UiTheme::textScale();
        for(int scale:{100,120}) {
            UiTheme::setPreferences("light",scale);
            QWidget host;host.resize(820,100);auto* row=new WrapLayout(&host);
            auto* tabs=new QTabBar;tabs->addTab("活动");tabs->addTab("已结束");tabs->setExpanding(false);tabs->setDrawBase(false);row->addWidget(tabs);
            auto* pause=WindowParts::button("暂停刷新");row->addWidget(pause);
            auto* search=new QLineEdit;search->setPlaceholderText("搜索连接");row->addWidget(search);
            auto* icon=new QToolButton;icon->setFixedSize(UiTheme::MinimumTarget,UiTheme::MinimumTarget);row->addWidget(icon);
            host.show();QCoreApplication::processEvents();
            QCOMPARE(tabs->tabRect(0).height(),pause->height());QCOMPARE(search->height(),pause->height());
            QCOMPARE(icon->height(),UiTheme::MinimumTarget);
            QVERIFY(qAbs(icon->geometry().center().y()-pause->geometry().center().y())<=1);
            QVERIFY(tabs->tabRect(0).height()>=UiTheme::ControlHeight);
        }
        UiTheme::setPreferences("system",previous);
    }
    void dialogButtonsMeetControlHeight() {
        QDialog dialog;
        auto* box=new QDialogButtonBox(QDialogButtonBox::Ok|QDialogButtonBox::Cancel,&dialog);
        auto* layout=new QVBoxLayout(&dialog); layout->addWidget(box);
        auto* number=new QSpinBox;number->setRange(1,168);number->setSuffix(" 小时");applyFieldWidth(number,FieldWidth::Short);layout->addWidget(number);
        auto* text=new QLineEdit;applyFieldWidth(text,FieldWidth::Expanding);layout->addWidget(text);
        dialog.resize(UiTheme::TaskFormMaxWidth,UiTheme::ControlHeight*6);
        dialog.show(); QCoreApplication::processEvents();
        QVERIFY(number->maximumWidth()>=qRound(design::ShadowrocketStyle::shortFieldWidth*UiTheme::textScale()/100.0));
        QVERIFY(number->maximumWidth()<=qRound(design::ShadowrocketStyle::mediumFieldWidth*UiTheme::textScale()/100.0));
        QVERIFY(number->width()>=number->minimumSizeHint().width());QVERIFY(text->width()>number->width());
        for (auto* button : box->findChildren<QPushButton*>()) {
            QCOMPARE(button->height(),UiTheme::controlHeight());
        }
    }

    // 规范 §5.2：设置行在 840 宽 + 120% 字号下不得横向溢出（右侧不得被裁切）。
    void settingsRowsFitAtNarrowWidthAndLargeText() {
        QTemporaryDir data; QVERIFY(seedDashboardFixture(data.path()));
        AppController controller(data.path(),true);
        QSignalSpy initialized(&controller,&AppController::initialized);
        controller.initialize(); QTRY_COMPARE(initialized.size(),1);
        UiTheme::setPreferences("system",120);
        MainWindow window(&controller); window.resize(840,560); window.show();
        window.navigate(Route{ViewIds::Settings});
        QCoreApplication::processEvents(); QTest::qWait(60);
        auto* scroll=window.findChild<QScrollArea*>("settingsDirectoryScroll");
        QVERIFY(scroll);
        QVERIFY2(scroll->horizontalScrollBar()->maximum()==0,
                 qPrintable(QStringLiteral("设置页出现横向滚动: max=%1").arg(scroll->horizontalScrollBar()->maximum())));
        for (auto* field : window.findChildren<QWidget*>("settingValue")) {
            if (!field->isVisible()) continue;
            QVERIFY2(field->mapTo(scroll->viewport(),QPoint(field->width(),0)).x() <= scroll->viewport()->width(),
                     qPrintable(QStringLiteral("%1 右缘越界").arg(field->parentWidget()?field->parentWidget()->objectName():QString())));
        }
        // 复合整行内容在受限视口保留自然高度，而不是只保住外层行框。
        QScrollArea viewport;viewport.setWidgetResizable(true);viewport.resize(420,100);
        auto* body=new QWidget;auto* fields=new QVBoxLayout(body);fields->setSizeConstraint(QLayout::SetMinimumSize);
        auto* content=new QLineEdit;WindowParts::settingRow(fields,"整行内容",{},content,true);
        fields->addStretch();viewport.setWidget(body);viewport.show();QTest::qWait(30);
        auto* row=body->findChild<QWidget*>("settingRow");QVERIFY(row);
        QVERIFY(row->rect().contains(QRect(content->mapTo(row,QPoint()),content->size())));
        QVERIFY(content->height()>=content->minimumSizeHint().height());
        UiTheme::setPreferences("system",100);
    }

    void groupPickerShowsNoMatchHint() {
        QWidget anchor; anchor.resize(120, 30); anchor.show();
        GroupPickerPopup picker(&anchor);
        picker.addChoice(QStringLiteral("香港 01"), false);
        picker.addChoice(QStringLiteral("日本 02"), false);
        picker.openBelow(&anchor);
        QVERIFY(picker.isVisible());
        auto* query = picker.findChild<QLineEdit*>("groupSearch");
        auto* empty = picker.findChild<QLabel*>("groupPickerEmpty");
        QVERIFY(query && empty);
        QVERIFY(empty->isHidden());
        query->setText(QStringLiteral("zzz-no-such-group"));
        QCoreApplication::processEvents();
        QVERIFY2(empty->isVisible(), "无匹配时应显示提示");
        query->setText(QStringLiteral("香港"));
        QCoreApplication::processEvents();
        QVERIFY2(empty->isHidden(), "有匹配时不应显示提示");
        picker.close();
    }

    // P2.7：三个弹层共用一套壳——Esc/外点/焦点归还必须完全一致，且 token 宽度不越屏。
    void popupShellSharesDismissalAndFocusContract() {
        QWidget anchor; anchor.setFocusPolicy(Qt::StrongFocus); anchor.resize(160, 32); anchor.move(120, 160); anchor.show();
        QApplication::setActiveWindow(&anchor); anchor.setFocus(); QTRY_VERIFY(anchor.hasFocus());
        auto* picker = new GroupPickerPopup(&anchor);
        // 用例内保留对象以便重复断言；生产路径仍由 WA_DeleteOnClose 回收。
        picker->setAttribute(Qt::WA_DeleteOnClose, false);
        picker->addChoice(QStringLiteral("香港 01"), true);
        NodeFilterPopup filter(&anchor);
        auto* region = new CompactComboBox(&filter); region->setObjectName("nodeRegion");
        region->addItem(QStringLiteral("全部地区"), QString()); filter.addField(region);
        ConnectionColumnsPopup columns(&anchor); columns.addColumn(1, QStringLiteral("网络"), true, false);
        for (QWidget* popup : {static_cast<QWidget*>(picker), static_cast<QWidget*>(&filter),
                               static_cast<QWidget*>(&columns)}) {
            auto* shell = dynamic_cast<PopupShell*>(popup);
            QVERIFY2(shell, "三个弹层必须共用 PopupShell");
            shell->openBelow(&anchor);
            QTRY_VERIFY(popup->isVisible());
            QWidget* focused = popup->focusWidget();
            QVERIFY2(focused, "打开后必须落到初始焦点");
            QTest::keyClick(focused, Qt::Key_Escape);
            QTRY_VERIFY(!popup->isVisible());
            QTRY_VERIFY2(anchor.hasFocus(), "关闭后焦点必须归还锚点");
        }
        // 外点关闭：宿主（弹层之外的锚点）收到按下就必须关闭；与 Esc 一样不动锚点。
        filter.openBelow(&anchor); QTRY_VERIFY(filter.isVisible());
        QMouseEvent outside(QEvent::MouseButtonPress, QPointF(4, 4), QPointF(4, 4),
                            Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
        QCoreApplication::sendEvent(&anchor, &outside);
        QTRY_VERIFY(!filter.isVisible());
    }

    // P2.7：空态与列表互斥时不保留底部空白（旧实现按固定预算把空态高度常驻）。
    void groupPickerEmptyStateDoesNotReserveBottomSpace() {
        QWidget anchor; anchor.resize(140, 30); anchor.show();
        GroupPickerPopup picker(&anchor);
        picker.addChoice(QStringLiteral("香港 01"), false);
        picker.addChoice(QStringLiteral("日本 02"), false);
        picker.openBelow(&anchor);
        QTRY_VERIFY(picker.isVisible());
        auto* query = banapig::test::requireChild<QLineEdit>(&picker, "groupSearch");
        auto* empty = banapig::test::requireChild<QLabel>(&picker, "groupPickerEmpty");
        auto* choices = banapig::test::requireChild<QListWidget>(&picker, "groupChoices");
        const auto bottomGap = [&picker](QWidget* last) {
            return picker.height() - last->mapTo(&picker, QPoint(0, last->height())).y();
        };
        QVERIFY(empty->isHidden());
        QVERIFY2(bottomGap(choices) <= UiTheme::Spacing2 + 1,
                 qPrintable(QStringLiteral("列表底部留白 %1 DIP").arg(bottomGap(choices))));
        query->setText(QStringLiteral("zzz-no-such-group"));
        QCoreApplication::processEvents();
        QVERIFY2(empty->isVisible(), "无匹配时应显示提示");
        QVERIFY2(bottomGap(empty) <= UiTheme::Spacing2 + 1,
                 qPrintable(QStringLiteral("空态底部留白 %1 DIP").arg(bottomGap(empty))));
        query->clear();
        QCoreApplication::processEvents();
        QVERIFY(empty->isHidden());
        QVERIFY2(bottomGap(choices) <= UiTheme::Spacing2 + 1,
                 qPrintable(QStringLiteral("恢复列表后底部留白 %1 DIP").arg(bottomGap(choices))));
    }

    // P2.7：筛选重置有唯一入口；失效的筛选值回落时留下可见归因而不是静默。
    void nodeFilterResetAndStaleValuesStayVisible() {
        QTemporaryDir data; QVERIFY(seedDashboardFixture(data.path()));
        AppController controller(data.path(),true);
        QSignalSpy initialized(&controller,&AppController::initialized); controller.initialize(); QTRY_COMPARE(initialized.size(),1);
        auto& state=const_cast<AppState&>(controller.state()); state.ready=true; state.proxy=ProxyState::Owned;
        auto& proxies=const_cast<QJsonObject&>(controller.proxies());
        proxies={{"香港 01",QJsonObject{{"type","ss"}}},{"日本 02",QJsonObject{{"type","trojan"}}},
                 {"手动组",QJsonObject{{"type","Selector"},{"all",QJsonArray{"香港 01","日本 02"}},{"now","香港 01"}}}};
        MainWindow window(&controller); window.resize(940,700); window.show(); window.setPage(0); QCoreApplication::processEvents();
        auto* region=banapig::test::requireChild<QComboBox>(&window,"nodeRegion");
        auto* protocol=banapig::test::requireChild<QComboBox>(&window,"nodeProtocol");
        auto* health=banapig::test::requireChild<QComboBox>(&window,"nodeHealth");
        auto* maximum=banapig::test::requireChild<QComboBox>(&window,"nodeMaximumDelay");
        auto* favorites=banapig::test::requireChild<QCheckBox>(&window,"nodeFavoritesOnly");
        auto* count=banapig::test::requireChild<QLabel>(&window,"nodeHeadingCount");
        auto* panel=banapig::test::requireChild<QWidget>(&window,"nodeFilterPopup");
        auto* reset=banapig::test::requireChild<QPushButton>(panel,"resetNodeFilters");
        auto* notice=banapig::test::requireChild<QLabel>(panel,"nodeFilterNotice");
        QTRY_COMPARE(region->count(),3);
        auto* filterAction=banapig::test::requireChild<QAction>(&window,"nodeFilterAction");
        filterAction->trigger();
        QTRY_VERIFY(panel->isVisible());
        const QString unfiltered=count->text();
        region->setCurrentIndex(region->findData(QStringLiteral("HK")));
        protocol->setCurrentIndex(protocol->findData(QStringLiteral("ss")));
        health->setCurrentIndex(2); maximum->setCurrentIndex(2); favorites->setChecked(true);
        QCoreApplication::processEvents();
        QVERIFY(reset->isVisible());
        QVERIFY2(!reset->text().isEmpty(), "重置按钮必须有可见文案");
        reset->click(); QCoreApplication::processEvents();
        QCOMPARE(region->currentIndex(),0); QCOMPARE(protocol->currentIndex(),0);
        QCOMPARE(health->currentIndex(),0); QCOMPARE(maximum->currentIndex(),0);
        QVERIFY(!favorites->isChecked());
        QCOMPARE(count->text(),unfiltered);
        // 让当前地区筛选值失效：列表里不再有香港，回落必须可见。
        region->setCurrentIndex(region->findData(QStringLiteral("HK")));
        QCoreApplication::processEvents();
        proxies={{"日本 02",QJsonObject{{"type","trojan"}}},
                 {"手动组",QJsonObject{{"type","Selector"},{"all",QJsonArray{"日本 02"}},{"now","日本 02"}}}};
        emit controller.proxiesChanged(); emit controller.stateChanged(); QCoreApplication::processEvents();
        QTRY_VERIFY(region->currentData().toString().isEmpty());
        if (!panel->isVisible()) filterAction->trigger();
        QTRY_VERIFY(panel->isVisible());
        QVERIFY2(notice->isVisible(), "失效筛选值必须留下可见归因");
        QVERIFY2(notice->text().contains(QStringLiteral("HK")), qUtf8Printable(notice->text()));
        region->setCurrentIndex(1); QCoreApplication::processEvents();
        QVERIFY2(notice->isHidden(), "用户改选有效值后提示应收起");
        state.ready=false; QSignalSpy exited(&controller,&AppController::exitReady);
        controller.requestExit(); QTRY_COMPARE(exited.size(),1);
    }

    void fixedHeightsFollowTextScale() {
        UiTheme::setPreferences("system", 100);
        const int spacing100 = QFontMetrics(qApp->font()).lineSpacing();
        const int height100 = UiTheme::linesHeight(qApp->font(), 4);
        QCOMPARE(height100, spacing100 * 4 + 12);
        UiTheme::setPreferences("system", 120);
        const int height120 = UiTheme::linesHeight(qApp->font(), 4);
        QVERIFY2(height120 >= int(height100 * 1.15),
                 qPrintable(QStringLiteral("行高未随字号增长：100%%=%1 120%%=%2").arg(height100).arg(height120)));
        UiTheme::setPreferences("system", 100);

        // 回归守卫：四处曾写死的像素高度必须已被替换。
        const auto readFile=[](const QString& name) {
            QFile file(QStringLiteral(BANAPIG_SOURCE_DIR "/src/ui/") + name);
            if (!file.open(QIODevice::ReadOnly)) return QString();
            return QString::fromUtf8(file.readAll());
        };
        for (const auto name : {QStringLiteral("YamlFormEditor.cpp"), QStringLiteral("TunDialog.cpp"),
                                QStringLiteral("WebsiteTestsPage.cpp"), QStringLiteral("HomeMetricsView.cpp")}) {
            QVERIFY2(!readFile(name).isEmpty(), qPrintable(QStringLiteral("守卫读不到源文件: ") + name));
        }
        QVERIFY2(!readFile(QStringLiteral("YamlFormEditor.cpp")).contains(QStringLiteral("setFixedHeight(76)")), "YAML 列表编辑器仍写死 76");
        QVERIFY2(!readFile(QStringLiteral("TunDialog.cpp")).contains(QStringLiteral("routes_->setFixedHeight(80)")), "TUN 路由编辑器仍写死 80");
        QVERIFY2(!readFile(QStringLiteral("WebsiteTestsPage.cpp")).contains(QStringLiteral("details->setFixedHeight(180)")), "网站详情仍写死 180");
        QVERIFY2(!readFile(QStringLiteral("HomeMetricsView.cpp")).contains(QStringLiteral("setFixedHeight(26)")), "流量图仍写死 26");

        // S2b 尺寸 token 化（规范 §0.1/§1.6）：图标与控件尺寸不得再写字面量。
        for (const auto& guard : QList<QPair<QString, QString>>{
                 {QStringLiteral("MainWindowHome.cpp"), QStringLiteral("pixmap(22,22)")},
                 {QStringLiteral("MainWindowData.cpp"), QStringLiteral("setFixedSize(18,18)")},
                 {QStringLiteral("MainWindowWireGuard.cpp"), QStringLiteral("setFixedSize(22,22)")},
                 {QStringLiteral("PrototypeUi.h"), QStringLiteral("setFixedSize(13,18)")},
                 {QStringLiteral("SettingRow.h"), QStringLiteral("setFixedSize(21,21)")},
                 {QStringLiteral("WebsiteTestsPage.cpp"), QStringLiteral("setFixedSize(8,8)")},
                 {QStringLiteral("MainWindowSettings.cpp"), QStringLiteral("setFixedWidth(120)")},
                 {QStringLiteral("HotkeysDialog.cpp"), QStringLiteral("setFixedWidth(64)")},
                 {QStringLiteral("SettingsSearch.cpp"), QStringLiteral("setFixedWidth(64)")}}) {
            QVERIFY2(!readFile(guard.first).contains(guard.second),
                     qPrintable(guard.first + QStringLiteral(" 仍写死尺寸: ") + guard.second));
        }

        // C3 收口（规范 §3 规则 4）：浮层/状态栏/侧栏的尺寸字面量同样必须来自 token。
        // 这些值位于表达式内部，静态门禁只认纯数字实参，因此由运行期守卫兜底。
        for (const auto& guard : QList<QPair<QString, QString>>{
                 {QStringLiteral("GroupPickerPopup.h"), QStringLiteral("qMax(80")},
                 {QStringLiteral("ConnectionColumnsPopup.cpp"), QStringLiteral("qMin(360")},
                 {QStringLiteral("MainWindow.cpp"), QStringLiteral("statusHeight-8")},
                 {QStringLiteral("MainWindow.cpp"), QStringLiteral("statusHeight-6")},
                 {QStringLiteral("MainWindow.cpp"), QStringLiteral("desired-2*style::geometry.sidebarInset")},
                 {QStringLiteral("MainWindowWorkspaces.cpp"), QStringLiteral("SidebarItemHeight+6")}}) {
            QVERIFY2(!readFile(guard.first).contains(guard.second),
                     qPrintable(guard.first + QStringLiteral(" 仍写死尺寸表达式: ") + guard.second));
        }

        // S2 按钮三档（规范 §5.1）：工厂负责高度/内距/圆角/图标，调用点只选档位。
        QWidget tierHost;
        auto* tierRow = new QHBoxLayout(&tierHost);
        auto* primary = WindowParts::button(QStringLiteral("保存"), tierRow, WindowParts::ButtonTier::Primary);
        auto* secondary = WindowParts::button(QStringLiteral("取消"), tierRow, WindowParts::ButtonTier::Secondary);
        auto* quiet = WindowParts::quietButton(UiIcons::icon(UiIcons::Glyph::Settings, UiTheme::Secondary),
                                               QStringLiteral("设置"), tierRow);
        tierHost.show();
        QCoreApplication::processEvents();
        // 所有操作按语义总高度测量，包含实际边框和内距。
        QCOMPARE(primary->height(), UiTheme::controlHeight());
        QCOMPARE(secondary->height(), UiTheme::controlHeight());
        QCOMPARE(quiet->width(), UiTheme::MinimumTarget);
        QCOMPARE(quiet->height(), UiTheme::controlHeight());
        QCOMPARE(quiet->iconSize(), QSize(design::ShadowrocketStyle::icons.body, design::ShadowrocketStyle::icons.body));
        QVERIFY2(!quiet->accessibleName().isEmpty(), "安静图标按钮必须有 accessibleName");
        QCOMPARE(primary->property("primary").toBool(), true);
        QCOMPARE(primary->property("buttonTier").toString(), QStringLiteral("primary"));
        const auto stableHeight=primary->height();
        WindowParts::applyButtonTier(primary,WindowParts::ButtonTier::Quiet);QVERIFY(!primary->property("primary").toBool());QVERIFY(primary->property("quiet").toBool());
        WindowParts::applyButtonTier(primary,WindowParts::ButtonTier::Secondary);QVERIFY(!primary->property("primary").toBool());QVERIFY(!primary->property("quiet").toBool());
        WindowParts::applyButtonTier(primary,WindowParts::ButtonTier::Primary);QCOMPARE(primary->height(),stableHeight);
        TaskFooter footer(QDialogButtonBox::Save|QDialogButtonBox::Cancel);footer.show();QCoreApplication::processEvents();
        QVERIFY(footer.button(QDialogButtonBox::Save)->property("primary").toBool());QVERIFY(!footer.button(QDialogButtonBox::Cancel)->property("primary").toBool());
        footer.setPrimaryAction(footer.button(QDialogButtonBox::Cancel));QVERIFY(!footer.button(QDialogButtonBox::Save)->property("primary").toBool());QVERIFY(footer.button(QDialogButtonBox::Cancel)->isDefault());

        QCOMPARE(secondary->property("buttonTier").toString(), QStringLiteral("secondary"));
        QVERIFY(quiet->property("quiet").toBool());
        // 水平内距 12 = Space3：按钮宽度至少是文字宽 + 两侧内距。
        QVERIFY2(secondary->sizeHint().width() >= secondary->fontMetrics().horizontalAdvance(QStringLiteral("取消")) + 2 * UiTheme::Spacing3,
                 qPrintable(QStringLiteral("次操作水平内距不足: %1").arg(secondary->sizeHint().width())));
        // 圆角/内距必须来自 token：QSS 替换后的值应与 token 相等。
        const QString sheet = qApp->styleSheet();
        const auto ruleBody = [&sheet](const QString& selector) {
            const int at = sheet.indexOf(selector);
            if (at < 0) return QString();
            const int open = sheet.indexOf(QLatin1Char('{'), at);
            const int close = open < 0 ? -1 : sheet.indexOf(QLatin1Char('}'), open);
            return open < 0 || close < 0 ? QString() : sheet.mid(open + 1, close - open - 1);
        };
        const auto baseRule = ruleBody(QStringLiteral("QPushButton, QToolButton"));
        QVERIFY2(baseRule.contains(QStringLiteral("border-radius: %1;").arg(design::ShadowrocketStyle::radius.control)),
                 qPrintable(QStringLiteral("按钮圆角不是 Radius::control: %1").arg(baseRule)));
        for (const auto tier : {QStringLiteral("primary"), QStringLiteral("secondary")}) {
            const auto body = ruleBody(QStringLiteral("QPushButton[buttonTier=\"%1\"]").arg(tier));
            QVERIFY2(body.contains(QStringLiteral("padding: 0 %1px").arg(tier=="primary"?UiTheme::Spacing4:UiTheme::Spacing3)),
                     qUtf8Printable(QStringLiteral("%1 tier padding mismatches design tokens: %2").arg(tier, body)));
        }
        QVERIFY2(ruleBody(QStringLiteral("QPushButton[buttonTier=\"secondary\"]"))
                     .contains(QStringLiteral("border-color: %1").arg(QString::fromUtf8(UiTheme::Border))),
                 "次操作轮廓必须使用共享边框色");

        // S3 对话框内距（规范 §4）：对话框统一 12/16/12/16，由 WindowParts::dialogInsets 给出。
        QWidget insetHost;
        auto* insetLayout = new QVBoxLayout(&insetHost);
        WindowParts::dialogInsets(insetLayout);
        QCOMPARE(insetLayout->contentsMargins(),
                 QMargins(UiTheme::Spacing3, UiTheme::Spacing3, UiTheme::Spacing3, UiTheme::Spacing3));
        WindowParts::popupInsets(insetLayout);
        QCOMPARE(insetLayout->contentsMargins(),
                 QMargins(UiTheme::Spacing2, UiTheme::Spacing2, UiTheme::Spacing2, UiTheme::Spacing2));
        for (const auto& dialogFile : {QStringLiteral("AppUpdateDialog.cpp"), QStringLiteral("BackupDialog.cpp"),
                                       QStringLiteral("CoreUpdateDialog.cpp"), QStringLiteral("DnsDialog.cpp"),
                                       QStringLiteral("GeoDataDialog.cpp"), QStringLiteral("HotkeysDialog.cpp"),
                                       QStringLiteral("ImportDialog.cpp"), QStringLiteral("LocalBackupDialog.cpp"),
                                       QStringLiteral("OutboundDialog.cpp"), QStringLiteral("ProxyEditorDialog.cpp"),
                                       QStringLiteral("RemoteBackupDialog.cpp"), QStringLiteral("TaskWorkspace.cpp"),
                                       QStringLiteral("TunDialog.cpp"), QStringLiteral("WebsiteTargetsDialog.cpp")}) {
            QVERIFY2(readFile(dialogFile).contains(QStringLiteral("dialogInsets(")),
                     qPrintable(dialogFile + QStringLiteral(" 未使用对话框内距 token")));
        }
        for (const auto& literal : {QStringLiteral("setContentsMargins(18,16,18,16)"), QStringLiteral("setContentsMargins(14,14,14,14)"),
                                    QStringLiteral("setContentsMargins(16,16,16,14)"), QStringLiteral("setContentsMargins(16,12,16,12)"),
                                    QStringLiteral("setContentsMargins(20,18,20,16)"), QStringLiteral("setContentsMargins(16,14,16,14)"),
                                    QStringLiteral("setContentsMargins(12,8,12,12)"), QStringLiteral("setContentsMargins(14,10,14,10)"),
                                    QStringLiteral("setContentsMargins(10,10,10,10)")}) {
            for (const auto& dialogFile : {QStringLiteral("AppUpdateDialog.cpp"), QStringLiteral("BackupDialog.cpp"),
                                           QStringLiteral("CoreUpdateDialog.cpp"), QStringLiteral("DnsDialog.cpp"),
                                           QStringLiteral("ImportDialog.cpp"), QStringLiteral("ProxyEditorDialog.cpp"),
                                           QStringLiteral("TunDialog.cpp")}) {
                QVERIFY2(!readFile(dialogFile).contains(literal),
                         qPrintable(dialogFile + QStringLiteral(" 仍写死对话框内距: ") + literal));
            }
        }
    }

    // H2：独立图标按钮（无文字或单符号）的可点击尺寸不得低于 32 DIP。
    // 口径：只约束"图标型"按钮；文字链接与状态栏密集动作按 @ControlMinimum 走白名单。
    // 覆盖：主窗口各页面（逐个导航后扫描），避免只看首页漏掉其它页。





    void interactiveTargetsMeetMinimum() {
        QTemporaryDir data; QVERIFY(seedDashboardFixture(data.path()));
        AppController controller(data.path(),true);
        QSignalSpy initialized(&controller,&AppController::initialized);
        controller.initialize(); QTRY_COMPARE(initialized.size(),1);
        MainWindow window(&controller); window.resize(1200,800); window.show();
        QCoreApplication::processEvents();
        QStringList violations;
        for (auto* button : window.findChildren<QAbstractButton*>()) {
            if (!button->isVisible()) continue;
            const bool iconOnly = button->text().trimmed().isEmpty()
                || (button->text().trimmed().size() == 1 && !button->text().at(0).isLetterOrNumber());
            if (!iconOnly) continue;
            const QString name = button->objectName();
            if (allowlistedHitTarget(name)) continue;
            // 用实际布局后的尺寸：fixedSize 不会反映在 minimumSizeHint 上，而命中区由实际几何决定。
            const auto size = button->size();
            if (size.width() < 32 || size.height() < 32)
                violations << QStringLiteral("%1(%2x%3)").arg(name.isEmpty()?QStringLiteral("<unnamed>"):name)
                                  .arg(size.width()).arg(size.height());
        }
        // 集成外观下窗口按钮才可见，必须一起纳入。
        auto settings = controller.settings();
        settings.windowChrome = "integrated";
        controller.updateSettings(settings);
        QCoreApplication::processEvents(); QTest::qWait(30);
        for (auto* button : window.findChildren<QAbstractButton*>()) {
            if (!button->isVisible()) continue;
            const bool iconOnly = button->text().trimmed().isEmpty()
                || (button->text().trimmed().size() == 1 && !button->text().at(0).isLetterOrNumber());
            if (!iconOnly || allowlistedHitTarget(button->objectName())) continue;
            const auto size = button->size();
            if (size.width() < 32 || size.height() < 32)
                violations << QStringLiteral("%1(%2x%3)").arg(button->objectName().isEmpty()?QStringLiteral("<unnamed>"):button->objectName())
                                  .arg(size.width()).arg(size.height());
        }
        QVERIFY2(violations.isEmpty(), qPrintable(violations.join(QStringLiteral(", "))));

        // S4 列表滚动策略（规范 §3/§5.4）：数据视图逐像素滚动，避免按项跳动。
        // 只纳入有 objectName 的地址化视图；下拉弹层由 WidgetStyle::prepareCombo 在 polish 时统一设置。
        QStringList scrollViolations;
        for (auto* view : window.findChildren<QAbstractItemView*>()) {
            if (view->objectName().isEmpty()) continue;
            if (qobject_cast<QComboBox*>(view->parentWidget())) continue;
            if (view->verticalScrollMode() != QAbstractItemView::ScrollPerPixel) scrollViolations << view->objectName();
        }
        QVERIFY2(scrollViolations.isEmpty(), qPrintable(scrollViolations.join(QStringLiteral(", "))));
    }

    void prototypeSystemPagesAndResponsiveInspector() {
        QTemporaryDir data; QVERIFY(seedDashboardFixture(data.path())); AppController controller(data.path(),true);
        QSignalSpy initialized(&controller,&AppController::initialized); controller.initialize(); QTRY_COMPARE(initialized.size(),1);
        auto& state=const_cast<AppState&>(controller.state()); state.ready=true; state.core=CoreState::Running; state.proxy=ProxyState::Owned; state.mode="rule";
        auto& proxies=const_cast<QJsonObject&>(controller.proxies()); QJsonArray members;
        for (int i=0;i<40;++i) { const auto name=QString("JP 日本 节点 %1").arg(i); members.append(name); proxies.insert(name,QJsonObject{{"type","Http"}}); }
        proxies.insert("日常选择",QJsonObject{{"type","Selector"},{"all",members},{"now",members.first()}});
        MainWindow window(&controller); window.resize(1040,720); window.show(); QTest::qWait(40);
        auto* sidebar=banapig::test::requireChild<QWidget>(&window,"sidebar");
        auto* homeNav=banapig::test::requireChild<QToolButton>(&window,"workspaceRun");
        auto* settingsNav=banapig::test::requireChild<QToolButton>(&window,"sidebarSettings");
        QCOMPARE(sidebar->width(),UiTheme::SidebarWidth);
        QVERIFY(homeNav->isVisible());
        QVERIFY(!window.findChild<QLabel*>("sidebarVersion"));
        QCOMPARE(settingsNav->height(),design::ShadowrocketStyle::navigationRowHeight);
        QVERIFY(settingsNav->width()>32);
        auto& preferences=const_cast<Settings&>(controller.settings());
        const auto appearance=preferences.appearance;
        const auto textScale=preferences.textScale;
        for (const auto& theme:QStringList{"light","dark"}) for (const int scale:{100,120}) {
            preferences.appearance=theme;
            preferences.textScale=scale;
            UiTheme::setPreferences(theme,scale);
            window.navigate(Route{ViewIds::Home});
            QTRY_COMPARE(homeNav->height(),design::ShadowrocketStyle::navigationRowHeight);
            QVERIFY(!settingsNav->isChecked());
            QTest::mouseClick(settingsNav,Qt::LeftButton,Qt::NoModifier,QPoint(8,settingsNav->height()-3));
            auto* settingsDialog=banapig::test::requireChild<QDialog>(&window,"settingsWindow");
            QVERIFY(settingsDialog->isVisible());
            settingsDialog->reject();
            QVERIFY(!settingsNav->isChecked());
            QTRY_COMPARE(settingsNav->height(),design::ShadowrocketStyle::navigationRowHeight);
        }
        preferences.appearance=appearance;
        preferences.textScale=textScale;
        UiTheme::setPreferences(appearance,textScale);
        window.navigate(Route{ViewIds::Home});
        const auto save=[&](const QString& name) { const auto output=qEnvironmentVariable("BANAPIG_UI_SCREENSHOTS"); if (!output.isEmpty()) { QDir().mkpath(output); QVERIFY(window.grab().save(output+"/u11-"+name+".png")); } };
        auto* title=window.findChild<QLabel*>("topbarTitle"); QCOMPARE(title->text(),QString("首页"));
        QVERIFY(!window.findChild<QToolButton*>("toolbarAdd")); QVERIFY(!window.findChild<QToolButton*>("toolbarImport")); QVERIFY(!window.findChild<QToolButton*>("topbarMore"));
        QVERIFY(banapig::test::requireChild<QComboBox>(&window,"nodeProfile")->isHidden()); QVERIFY(banapig::test::requireChild<QToolButton>(&window,"browseGroup")->isVisible());
        auto* nodes=window.findChild<QListView*>("nodeList"); QVERIFY(nodes->model()->rowCount()>1); QCOMPARE(nodes->model()->index(0,0).data().toString(),QString("日常选择"));
        QVERIFY(!nodes->model()->index(0,0).data(NodeRowModel::Subtitle).toString().isEmpty());
        window.navigate(Route{ViewIds::Settings}); QCoreApplication::processEvents();
        auto* settings=window.findChild<QScrollArea*>("settingsDirectoryScroll"); QVERIFY(settings); QCOMPARE(window.findChild<QScrollArea*>("settingsDirectoryScroll"),settings);
        auto* searchStrip=window.findChild<QWidget*>("settingsSearchStrip");
        auto* locator=window.findChild<QWidget*>("settingsLocator");
        QVERIFY(locator->width()>searchStrip->width()/2);
        QVERIFY(searchStrip->rect().contains(QRect(locator->mapTo(searchStrip,QPoint()),locator->size())));
        QCOMPARE(searchStrip->height(),locator->height()+UiTheme::Spacing1);
        QVERIFY(locator->height()<=design::ShadowrocketStyle::navigationRowHeight); // 搜索不超过导航主行，计入控件光学内边距
        for (const auto* name:{"settingsAppearanceRow","settingsTextSizeRow"}) {
            auto* row=window.findChild<QPushButton*>(name);
            QVERIFY(row);
            QTest::mouseClick(row,Qt::LeftButton,Qt::NoModifier,QPoint(row->width()-18,row->height()/2));
            const QPointer<QMenu> menu=row->findChild<QMenu*>("settingsChoiceMenu");
            QTRY_VERIFY(menu && menu->isVisible());
            const QPoint anchor=row->mapToGlobal(QPoint(row->width()-10,row->height()));
            auto* screen=QGuiApplication::screenAt(anchor);
            if (!screen) screen=row->screen();
            const int right=qMin(anchor.x(),screen->availableGeometry().right()-3);
            QVERIFY(qAbs(menu->geometry().right()+1-right)<=12);
            const auto choices=menu->actions();
            QCOMPARE(std::count_if(choices.cbegin(),choices.cend(),[](const QAction* action) { return action->isChecked(); }),1);
            QTest::keyClick(menu,Qt::Key_Escape);
            QTRY_VERIFY(!menu || !menu->isVisible());
        }
        QVERIFY(window.findChild<QPushButton*>("settingsRuntimeRow"));
        QVERIFY(banapig::test::requireChild<QCheckBox>(&window,"lightweightMode")->isVisible());save("settings-directory");
        const auto originalUrl=controller.settings().testUrl;
        auto* testUrl=window.findChild<QLineEdit*>("connectivityTestUrl");testUrl->setFocus();
        QSignalSpy rejected(&controller,&AppController::operationFinished);
        testUrl->setText("file:///invalid-probe");emit testUrl->editingFinished();
        QTRY_COMPARE(rejected.size(),1);QVERIFY(!rejected.last()[0].toBool());
        QCOMPARE(controller.settings().testUrl,originalUrl);testUrl->setText(originalUrl);
        window.navigate(Route{ViewIds::Profiles}); QCoreApplication::processEvents(); save("profiles");
        // 数据工具条仅在数据子页显示。
        QVERIFY(!banapig::test::requireChild<QWidget>(&window,"dataTabs")->isVisible());
        window.navigate(Route{ViewIds::ProxyConnections,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Proxy}); QCoreApplication::processEvents(); save("proxy-connections");
        window.navigate(Route{ViewIds::Profiles}); QCoreApplication::processEvents();
        auto* local=window.findChild<QListView*>("proxyProfileList"); QVERIFY(local&&local->model()->rowCount());
        QTest::mouseClick(qobject_cast<ProfileCardWidget*>(local->indexWidget(local->model()->index(0,0)))->button(ProfileCardWidget::Action::Menu),Qt::LeftButton);
        auto* profileMenu=window.findChild<QMenu*>("profileContextMenu"); QVERIFY(profileMenu);
        profileMenu->hide(); profileMenu->actions().first()->trigger();
        auto* profileTasks=window.findChild<TaskWorkspace*>("taskWorkspace"); QVERIFY(profileTasks);
        QTRY_VERIFY(profileTasks->isVisible()); QVERIFY(profileTasks->editor("nodes"));
        QVERIFY(!banapig::test::requireChild<QTabBar>( profileTasks,"taskTabs")->isVisible()); save("profile-content");
        banapig::test::requireChild<QPushButton>( profileTasks,"taskBack")->click(); QTRY_VERIFY(local->isVisible());
        window.navigate(Route{ViewIds::Home}); QCoreApplication::processEvents(); save("home");
        const auto index=nodes->model()->index(1,0); nodes->scrollTo(index); QCoreApplication::processEvents();
        QTest::mouseClick(nodes->viewport(),Qt::LeftButton,{},NodeRowDelegate::infoRect(nodes->visualRect(index)).center());
        auto* inspector=window.findChild<QFrame*>("nodeDetailsDrawer"); QTRY_VERIFY(inspector&&inspector->isVisible());
        QCOMPARE(inspector->property("inspectorMode").toString(),QString("page")); QVERIFY(!banapig::test::requireChild<QStackedWidget>(&window,"mainPages")->isVisible()); save("inspector-page");
        window.resize(1440,900); QTest::qWait(40); QCOMPARE(inspector->property("inspectorMode").toString(),QString("side"));
        // H1：抽屉表面必须是 Surface，且 side 模式有左边框（此前 QSS 选择器类型写错，整块不渲染）。
        {
            const auto image=window.grab().toImage();
            // 抓图是设备像素；逻辑坐标必须乘 DPR，否则在 125%/150% 缩放平台上会取错列。
            const qreal dpr=image.devicePixelRatio()>0?image.devicePixelRatio():1.0;
            const auto devicePixel=[&](const QPoint& logical) {
                const auto mapped=inspector->mapTo(&window,logical);
                return QColor(image.pixel(qBound(0,int(mapped.x()*dpr),image.width()-1),
                                          qBound(0,int(mapped.y()*dpr),image.height()-1)));
            };
            QCOMPARE(devicePixel(QPoint(inspector->width()-6,inspector->height()-6)).name(),QColor(UiTheme::Surface).name());
            // 左边框：只要不是 Surface 即证明该列被描边覆盖（颜色可能被 DPR 取整采样到相邻列）。
            QVERIFY2(devicePixel(QPoint(0,inspector->height()/2)) != QColor(UiTheme::Surface),
                     "抽屉左边框未渲染（左缘像素仍是 Surface）");
        }
        QVERIFY(banapig::test::requireChild<QStackedWidget>(&window,"mainPages")->isVisible()); QVERIFY(banapig::test::requireChild<QStackedWidget>(&window,"mainPages")->contentsMargins().right()>300); save("inspector-side");
        banapig::test::requireChild<QToolButton>(&window,"drawerClose")->click(); QVERIFY(!inspector->isVisible()); QCOMPARE(banapig::test::requireChild<QStackedWidget>(&window,"mainPages")->contentsMargins(),QMargins(UiTheme::ContentInset,UiTheme::ContentTop,UiTheme::ContentInset,UiTheme::ContentTop));
        for (const auto scheme:QStringList{"light","dark"}) {
            UiTheme::setPreferences(scheme,120); window.resize(840,560); window.navigate(Route{ViewIds::Settings}); QTest::qWait(40); save("settings-"+scheme+"-120");
            auto* directory=window.findChild<QScrollArea*>("settingsDirectoryScroll"); QCOMPARE(directory->horizontalScrollBar()->maximum(),0); QVERIFY(directory->widget()->width()<=directory->viewport()->width());
        }
        UiTheme::setPreferences("system",100);
    }
    void compactNodeDelayDoesNotSelectAndProfileBrowseDoesNotApply() {
        QTemporaryDir data; AppController controller(data.path(),true); QSignalSpy initialized(&controller,&AppController::initialized);
        controller.initialize(); QTRY_COMPARE(initialized.size(),1); MainWindow window(&controller); window.show();
        auto* combo=window.findChild<QComboBox*>("nodeProfile"); QVERIFY(combo);
        QSignalSpy finished(&controller,&AppController::operationFinished);
        combo->addItem("Browse only","not-an-active-profile"); combo->setCurrentIndex(combo->count()-1);
        QCoreApplication::processEvents(); QVERIFY(controller.state().activeProfile.isEmpty()); QCOMPARE(finished.size(),0);
        auto* apply=window.findChild<QPushButton*>("useBrowsedProfile"); QVERIFY(apply&&apply->isHidden());
        // Independent delay target consumes the click before row selection.
        QStandardItemModel rows; auto* item=new QStandardItem("Japan"); item->setData(1,NodeRowModel::RowKind); rows.appendRow(item);
        NodeRowView view; view.setModel(&rows); view.setItemDelegate(new NodeRowDelegate(&view)); view.resize(500,120); view.show(); view.setTestEnabled(true);
        int tests=0; view.delayClicked=[&](const QModelIndex& index) { if (index.row()==0) ++tests; };
        QSignalSpy selected(&view,&QListView::clicked); QCoreApplication::processEvents();
        const auto hit=NodeRowDelegate::delayRect(view.visualRect(rows.index(0,0))).center();
        QTest::mouseClick(view.viewport(),Qt::LeftButton,Qt::NoModifier,hit); QCOMPARE(tests,1); QCOMPARE(selected.size(),0);
        view.setTestEnabled(false); QTest::mouseClick(view.viewport(),Qt::LeftButton,Qt::NoModifier,hit); QCOMPARE(tests,1); QCOMPARE(selected.size(),0);
        QVERIFY(!NodeRowDelegate::delayRect(view.rect()).intersects(NodeRowDelegate::infoRect(view.rect())));
    }
    void popupSurfacesWithoutMainWindow() {
        for (auto effect:{Qt::UI_AnimateCombo,Qt::UI_AnimateMenu,Qt::UI_FadeMenu}) QApplication::setEffectEnabled(effect,true);
        WidgetStyle::install(); WidgetStyle::install();
        for (auto effect:{Qt::UI_AnimateCombo,Qt::UI_AnimateMenu,Qt::UI_FadeMenu}) QVERIFY(!QApplication::isEffectEnabled(effect));
        QTemporaryDir data; AppController controller(data.path(),true); QSignalSpy initialized(&controller,&AppController::initialized); controller.initialize(); QTRY_COMPARE(initialized.size(),1);
        TrayController tray(&controller); auto* root=tray.findChild<QSystemTrayIcon*>()->contextMenu(); root->popup(QPoint(200,100)); QTRY_VERIFY(root->isVisible()); QCOMPARE(QApplication::style()->objectName(),QString("banapig-refined")); QVERIFY(root->testAttribute(Qt::WA_TranslucentBackground)); QCOMPARE(root->grab().toImage().pixelColor(0,0).alpha(),0);
        const auto output=qEnvironmentVariable("BANAPIG_UI_SCREENSHOTS"); if (!output.isEmpty()) { QDir().mkpath(output); QVERIFY(root->grab().save(output+"/tray-popup.png")); } root->hide();
        QDialog dialog; dialog.move(80,80); auto* layout=new QVBoxLayout(&dialog); auto* combo=new QComboBox; QPointer<QAbstractItemView> originalView=combo->view(); auto* originalSelection=originalView->selectionModel(); WidgetStyle::prepareCombo(combo); QVERIFY(originalView); QCOMPARE(combo->view(),originalView.data()); QCOMPARE(combo->view()->selectionModel(),originalSelection); combo->addItem("规则模式","rule"); combo->addItem("全局模式","global"); combo->addItem("直连模式","direct"); combo->setFixedWidth(70); layout->addWidget(combo); dialog.resize(260,90); dialog.show(); QApplication::setActiveWindow(&dialog); QSignalSpy activated(combo,&QComboBox::activated);
        combo->clearFocus(); combo->setFocus(Qt::MouseFocusReason); QCoreApplication::processEvents(); QVERIFY(!combo->property("keyboardFocus").toBool());
        combo->clearFocus(); banapig::test::keyboardFocus(combo); QCoreApplication::processEvents(); QVERIFY(combo->property("keyboardFocus").toBool());
        combo->showPopup(); QTRY_VERIFY(combo->view()->isVisible()); auto* popup=combo->view()->window(); QVERIFY(popup->geometry().top()>=combo->mapToGlobal(combo->rect().bottomLeft()).y()-2); QVERIFY(popup->width()>=QFontMetrics(combo->font()).horizontalAdvance(combo->itemText(0))+42); QCOMPARE(popup->grab().toImage().pixelColor(0,0).alpha(),0); const auto popupImage=popup->grab().toImage(); QCOMPARE(popupImage.pixelColor(popupImage.width()/2,popupImage.height()/2).alpha(),255);
        const auto initialGeometry=popup->geometry();
        for (int ms:{0,16,60,160}) { if (ms) QTest::qWait(ms); QCOMPARE(popup->geometry(),initialGeometry); QCOMPARE(popup->grab().toImage().pixelColor(0,0).alpha(),0); if (!output.isEmpty()) QVERIFY(popup->grab().save(output+QString("/combo-frame-%1.png").arg(ms))); }
        if (!output.isEmpty()) QVERIFY(popup->grab().save(output+"/combo-popup.png")); QTest::keyClick(combo->view(),Qt::Key_Down); if (!output.isEmpty()) QVERIFY(popup->grab().save(output+"/combo-keyboard.png")); QTest::keyClick(combo->view(),Qt::Key_Return); QTRY_VERIFY(!combo->view()->isVisible()); QCOMPARE(combo->currentData().toString(),QString("global")); QCOMPARE(activated.size(),1);
        combo->showPopup(); QTest::keyClick(combo->view(),Qt::Key_Escape); QTRY_VERIFY(!combo->view()->isVisible()); QCOMPARE(combo->currentData().toString(),QString("global")); QCOMPARE(activated.size(),1);
        combo->setEditable(true); for (int i=0;i<40;++i) combo->addItem(QString("节点 %1").arg(i),QString("n%1").arg(i)); combo->setEditText("自定义组"); combo->showPopup(); QVERIFY(combo->view()->window()->height()<400); QTest::keyClick(combo->view(),Qt::Key_Escape); QCOMPARE(combo->currentText(),QString("自定义组")); combo->showPopup(); QTest::keyClick(combo->view(),Qt::Key_End); QTest::keyClick(combo->view(),Qt::Key_Return); QTRY_VERIFY(!combo->view()->isVisible()); QCOMPARE(combo->currentData().toString(),QString("n39"));
        QMenu longMenu; QAction* last=nullptr; for (int i=0;i<500;++i) last=longMenu.addAction(QString("节点 %1").arg(i)); QSignalSpy triggered(&longMenu,&QMenu::triggered); longMenu.popup(QPoint(150,80)); QTRY_VERIFY(longMenu.isVisible()); QVERIFY2(longMenu.height()<=longMenu.screen()->availableGeometry().height(),qUtf8Printable(QString("menu %1x%2 screen %3 avail %4 scroll %5").arg(longMenu.width()).arg(longMenu.height()).arg(longMenu.screen()->geometry().height()).arg(longMenu.screen()->availableGeometry().height()).arg(longMenu.style()->styleHint(QStyle::SH_Menu_Scrollable)))); QCOMPARE(longMenu.actionGeometry(longMenu.actions().first()).left(),longMenu.actionGeometry(last).left()); QVERIFY(longMenu.width()<480);
        if (!output.isEmpty()) QVERIFY(longMenu.grab().save(output+"/long-menu.png")); QTest::keyClick(&longMenu,Qt::Key_End); QTest::keyClick(&longMenu,Qt::Key_Return); QTRY_VERIFY(!longMenu.isVisible()); QCOMPARE(triggered.size(),1); QCOMPARE(qvariant_cast<QAction*>(triggered.first()[0]),last);
        QMenu measured; for (int i=0;i<30;++i) measured.addAction(QString("选项 %1").arg(i));
        const QPoint anchor=QGuiApplication::primaryScreen()->availableGeometry().bottomRight()-QPoint(12,12);
        WidgetStyle::popupMenu(&measured,anchor); QTRY_VERIFY(measured.isVisible());
        const QRect placed=measured.geometry(), screen=measured.screen()->availableGeometry();
        QVERIFY(screen.contains(placed)); QVERIFY(placed.height()<=480);
        QCOMPARE(measured.grab().toImage().pixelColor(0,0).alpha(),0);
        if (!output.isEmpty()) QVERIFY(measured.grab().save(output+"/measured-menu.png"));
        QTest::qWait(60); QCOMPARE(measured.geometry(),placed);
        QTest::keyClick(&measured,Qt::Key_Escape); QTRY_VERIFY(!measured.isVisible());
        QSignalSpy exited(&controller,&AppController::exitReady); controller.requestExit(); QTRY_COMPARE(exited.size(),1);
    }
    void desktopPreferencesAndEnvironmentCopy() {
        QTemporaryDir root; ProfileStore store(root.path(),createPlatformServices()); QVERIFY(store.load().result.ok); Settings settings; settings.startCore=false; QVERIFY(store.save(settings,{}).ok);
        AppController controller(root.path(),true); QSignalSpy init(&controller,&AppController::initialized),finished(&controller,&AppController::operationFinished); controller.initialize(); QTRY_COMPARE(init.size(),1);
        MainWindow window(&controller); window.show(); window.setPage(6); auto* startup=window.findChild<QComboBox*>("startupPage"); auto* click=window.findChild<QComboBox*>("trayClick"); QVERIFY(startup && click);
        QCOMPARE(startup->currentIndex(),0);
        // Preference rows commit on their own; restart-class rows wait for the explicit action.
        startup->setCurrentIndex(2); QTRY_COMPARE_WITH_TIMEOUT(finished.size(),1,10000); QVERIFY(finished.last()[0].toBool()); QCOMPARE(store.load().settings.startupPage,startup->currentData().toInt());
        click->setCurrentIndex(click->findData("proxy-page")); QTRY_COMPARE_WITH_TIMEOUT(finished.size(),2,10000); QVERIFY(finished.last()[0].toBool()); QCOMPARE(store.load().settings.trayClick,QString("proxy-page"));
        auto* editor=banapig::test::openRuntimeSettings(window);QVERIFY(editor);auto* ipv6=editor->findChild<QComboBox*>("ipv6Mode");auto* unified=editor->findChild<QComboBox*>("unifiedDelayMode");QVERIFY(ipv6&&unified);
        ipv6->setCurrentIndex(ipv6->findData("enabled")); unified->setCurrentIndex(unified->findData("disabled")); QCOMPARE(finished.size(),2); QCOMPARE(store.load().settings.ipv6Mode,QString("source"));
        editor->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok)->click(); QTRY_COMPARE_WITH_TIMEOUT(finished.size(),3,10000); QVERIFY(finished.last()[0].toBool()); QCOMPARE(store.load().settings.ipv6Mode,QString("enabled")); QCOMPARE(store.load().settings.unifiedDelayMode,QString("disabled"));
        banapig::test::requireChild<QAction>(&window,"copyProxyEnvironmentPowerShell")->trigger(); const auto powershell=QApplication::clipboard()->text(); QVERIFY(powershell.contains("$env:HTTPS_PROXY=\"http://127.0.0.1:")); QVERIFY(powershell.contains('\n')); QVERIFY(!powershell.contains("secret")); banapig::test::requireChild<QAction>(&window,"copyProxyEnvironmentCMD")->trigger(); QVERIFY(QApplication::clipboard()->text().startsWith("set \"HTTP_PROXY="));
        // K1：旧编号 2（节点）已归一化为「代理运行页」——节点区在运行页内，page() 回到 0。
        GuiHost fresh(&controller,true); fresh.show(); QCOMPARE(fresh.window()->page(),7); QCOMPARE(fresh.window()->currentRoute().view,int(ViewIds::ProxyTests)); fresh.dispose();
        TrayController tray(&controller); auto* icon=tray.findChild<QSystemTrayIcon*>(); QVERIFY(icon); QSignalSpy show(&tray,&TrayController::showWindow),pages(&tray,&TrayController::showPage),routes(&tray,&TrayController::showRoute); icon->activated(QSystemTrayIcon::Trigger); QTRY_COMPARE(routes.size(),1); QCOMPARE(routes.first()[0].value<Route>().view,int(ViewIds::Home)); QCOMPARE(pages.size(),0);
        tray.measureMenuPreparation(); const auto menuCount=icon->contextMenu()->findChildren<QMenu*>().size(); for (int i=0;i<20;++i) tray.measureMenuPreparation(); QCOMPARE(icon->contextMenu()->findChildren<QMenu*>().size(),menuCount);
        auto desired=controller.settings(); desired.trayClick="toggle-proxy"; controller.updateSettings(desired); QTRY_COMPARE(finished.size(),4); icon->activated(QSystemTrayIcon::Trigger); icon->activated(QSystemTrayIcon::DoubleClick); QTest::qWait(QApplication::doubleClickInterval()+40); QCOMPARE(finished.size(),4); QCOMPARE(show.size(),1);
        const auto output=qEnvironmentVariable("BANAPIG_UI_SCREENSHOTS"); if (!output.isEmpty()) { QDir().mkpath(output); window.resize(840,560); QVERIFY(window.grab().save(output+"/settings-enhanced.png")); }
        QSignalSpy exited(&controller,&AppController::exitReady); controller.requestExit(); QTRY_COMPARE(exited.size(),1);
    }
    void responsivePageGeometry() {
        QTemporaryDir data; AppController controller(data.path(),true); QSignalSpy initialized(&controller,&AppController::initialized); controller.initialize(); QTRY_COMPARE(initialized.size(),1);
        MainWindow window(&controller); window.show(); const auto output=qEnvironmentVariable("BANAPIG_UI_SCREENSHOTS");
        if (!output.isEmpty()) { QVERIFY(QDir().mkpath(output)); QVERIFY(writeAtomic(output+"/render-context.json",QJsonDocument(QJsonObject{{"device_pixel_ratio",window.devicePixelRatioF()},{"logical_dpi",window.screen()->logicalDotsPerInch()},{"screen_scale_override",qEnvironmentVariable("QT_SCREEN_SCALE_FACTORS")},{"platform",QGuiApplication::platformName()}}).toJson()).ok); }
        for (const auto size:{QSize(840,560),QSize(940,620),QSize(1000,680),QSize(1180,810),QSize(1440,900)}) {
            window.resize(size);
            for (int page=0;page<8;++page) { window.setPage(page); QCoreApplication::processEvents(); if (page==4) { auto* connections=window.findChild<QTableView*>("connectionsTable"); QVERIFY2(connections->columnWidth(0)>=150,qPrintable(QString("size %1 width %2 viewport %3").arg(size.width()).arg(connections->columnWidth(0)).arg(connections->viewport()->width()))); QCOMPARE(connections->horizontalScrollBar()->maximum(),0); } if (!output.isEmpty()) QVERIFY(window.grab().save(output+QString("/size-%1x%2-page-%3.png").arg(size.width()).arg(size.height()).arg(page))); }
            auto* settings=window.findChild<QScrollArea*>("settingsDirectoryScroll"); QCOMPARE(settings->horizontalScrollBar()->maximum(),0);
            // K5：首页固定五段（控制卡 → 节点标题 → 节点列表 → inline-stat → 提示），不再有整卡空态。
            window.setPage(0); auto* controlCard=window.findChild<QWidget*>("homeControlCard"); QVERIFY(controlCard); QVERIFY(controlCard->isVisible());
            QVERIFY(window.rect().contains(controlCard->mapTo(&window,controlCard->rect().bottomRight())));
            QVERIFY(!window.findChild<QWidget*>("homeOnboarding"));
            // W3：数据页退役，四个独立页各自登记容器且仍可寻址。
            QVERIFY(!banapig::test::requireChild<QWidget>(&window,"dataTabs")->isVisible());
            QVERIFY(!window.findChild<QStackedWidget*>("dataPanels"));
            for (const auto* id:{ContainerIds::ProxyConnections,ContainerIds::ProxyTests,ContainerIds::ProxyLogs,ContainerIds::TunnelLogs})
                QVERIFY2(ui::containerWidget(&window,id)!=nullptr,id);
        }
        QSignalSpy exited(&controller,&AppController::exitReady); controller.requestExit(); QTRY_COMPARE(exited.size(),1);
    }
    // 原则 11/§3 规则 4：抽屉是布局容器，几何（间距/宽度/断点/内距）只能来自 token。
    // 抽屉里写裸数字时，改一次视觉值就要跨文件找常数，且设计层无法看出这处用了哪一档；
    // 这条守卫把"就地改数"挡在提交前。
    void drawerGeometryUsesNamedTokens() {
        QFile source(QStringLiteral(BANAPIG_SOURCE_DIR "/src/ui/DetailsDrawer.cpp"));
        QVERIFY2(source.open(QIODevice::ReadOnly | QIODevice::Text), qPrintable(source.errorString()));
        const auto text = QString::fromUtf8(source.readAll());
        QVERIFY2(!text.isEmpty(), "守卫读不到 DetailsDrawer.cpp");
        // 调用类：整数字面量一律不许（0 表示"无间距"，仍允许）。
        const QList<QRegularExpression> bareCalls{
            QRegularExpression(QStringLiteral(R"(\baddSpacing\(\s*-?[1-9]\d*\s*\))")),
            QRegularExpression(QStringLiteral(R"(\bsetMaximumWidth\(\s*-?[1-9]\d*\s*\))")),
            QRegularExpression(QStringLiteral(R"(\bsetMinimumWidth\(\s*-?[1-9]\d*\s*\))")),
            QRegularExpression(QStringLiteral(R"(\bsetSpacing\(\s*-?[1-9]\d*\s*\))")),
        };
        for (const auto& pattern : bareCalls) {
            const auto match = pattern.match(text);
            QVERIFY2(!match.hasMatch(),
                     qPrintable(QStringLiteral("抽屉几何仍是裸数字，请改为 UiTheme token：") + match.captured(0)));
        }
        // 表达式里的字面量：断点与底边收进量同样必须具名。
        for (const auto* literal : {"addSpacing(10)", "addSpacing(22)", "setMaximumWidth(540)",
                                    "setMinimumWidth(110)", ">= 860", "- 30"}) {
            QVERIFY2(!text.contains(QString::fromLatin1(literal)),
                     qPrintable(QStringLiteral("抽屉仍保留旧字面量：") + QString::fromLatin1(literal)));
        }
    }
    void persistentStatusBarDoesNotMovePages() {
        QTemporaryDir data; AppController controller(data.path(),true); QSignalSpy initialized(&controller,&AppController::initialized); controller.initialize(); QTRY_COMPARE(initialized.size(),1);
        MainWindow window(&controller); window.resize(840,560); window.show(); auto* status=window.findChild<QStatusBar*>("operationStatusBar"); auto* message=window.findChild<QLabel*>("operationMessage"); auto* pages=window.findChild<QStackedWidget*>("mainPages"); auto* details=window.findChild<QToolButton*>("statusDetails"); QVERIFY(status&&message&&pages&&details); QVERIFY(!message->wordWrap());
        const QString longMessage="连接失败 <原始文本>\n"+QString(4096,QChar(0x6D4B));
        for (int page=0;page<8;++page) {
            window.setPage(page); QCoreApplication::processEvents();
            const auto central=window.centralWidget()->geometry(),pageRect=pages->geometry();
            const int available=pages->height()+(status->isVisible()?status->height():0);
            const auto stable=[&] {
                QCoreApplication::processEvents();
                return window.centralWidget()->geometry()==central && pages->geometry().topLeft()==pageRect.topLeft()
                    && pages->width()==pageRect.width() && pages->height()+(status->isVisible()?status->height():0)==available;
            };
            controller.operationStarted(Result::notice("正在安全停止内核")); QVERIFY(stable()); controller.delayProgress(12,500); QVERIFY(stable());
            banapig::test::deliverReceiptFixture(controller,false,longMessage); QVERIFY(stable()); QVERIFY(status->isVisible()); QCOMPARE(message->toolTip(),longMessage); QVERIFY(message->text().isEmpty());
            banapig::test::deliverReceiptFixture(controller,true,"操作完成"); QVERIFY(stable());
        }
        const auto before=window.centralWidget()->geometry(); QTRY_VERIFY_WITH_TIMEOUT(message->text().isEmpty(),4500); QVERIFY(!details->isVisible()); QCOMPARE(window.centralWidget()->geometry(),before); QTRY_VERIFY_WITH_TIMEOUT(!status->isVisible(),4500);
        banapig::test::deliverReceiptFixture(controller,false,longMessage); details->click();
        QPointer<QDialog> detail=window.findChild<QDialog*>("statusDetailsDialog"); QVERIFY(detail&&detail->isVisible()); QVERIFY(!detail->isWindow());
        auto* full=detail->findChild<QPlainTextEdit*>(); QVERIFY(full&&full->isReadOnly()); QCOMPARE(full->toPlainText(),longMessage); QCOMPARE(window.centralWidget()->geometry(),before);
        detail->reject(); QTRY_VERIFY(detail.isNull());
        const auto output=qEnvironmentVariable("BANAPIG_UI_SCREENSHOTS"); if (!output.isEmpty()) { QVERIFY(QDir().mkpath(output)); for (int page:{0,2,6}) { window.setPage(page); QCoreApplication::processEvents(); QVERIFY(window.grab().save(output+QString("/status-page-%1.png").arg(page))); } }
    }
    // 外部代理的"需允许接管"提示属于就近提示，不得点亮全局运行告警（原内联改名用例一并保证过）。
    // 有实时投影时以投影为准，无投影时回落到字段；投影由控制器现算，不会过期。
    // 容器必须可按标识寻址：这是"从功能定位到代码"的下半段。
    // 数据页签的四个容器同样要能按标识找到。
    // 托盘菜单是窗口树之外的容器，也要能按标识找到。
    // 配置任务容器是懒创建的：打开前不存在，打开并选中任务后可按标识找到。
    void confirmDialogHelperDefaultsToNo() {
        QWidget parent;
        bool sawDefaultNo = false;
        QTimer::singleShot(0, [&sawDefaultNo] {
            if (auto* box = qobject_cast<QMessageBox*>(QApplication::activeModalWidget())) {
                sawDefaultNo = box->defaultButton() == box->button(QMessageBox::No);
                box->button(QMessageBox::No)->click();
            }
        });
        QVERIFY(!UiDialogs::confirm(&parent, localized("Test", "Confirm"), localized("Test", "Continue?"), "testConfirmDialog"));
        QVERIFY(sawDefaultNo);
        bool sawObjectName = false;
        QTimer::singleShot(0, [&sawObjectName] {
            if (auto* box = qobject_cast<QMessageBox*>(QApplication::activeModalWidget())) {
                sawObjectName = box->objectName() == "testConfirmDialog";
                box->button(QMessageBox::Yes)->click();
            }
        });
        QVERIFY(UiDialogs::confirm(&parent, localized("Test", "Confirm"), localized("Test", "Continue?"), "testConfirmDialog"));
        QVERIFY(sawObjectName);
    }
    void profileTaskContainersAppearOnlyWhenOpened() {
        QTemporaryDir data; QVERIFY(seedDashboardFixture(data.path()));
        AppController controller(data.path(),true);
        QSignalSpy initialized(&controller,&AppController::initialized);
        controller.initialize(); QTRY_COMPARE(initialized.size(),1);
        MainWindow window(&controller); window.resize(900,600); window.show();
        window.setPage(1); QCoreApplication::processEvents();

        const QList<const char*> ids{ContainerIds::ProfileSource,ContainerIds::ProfileVersions,
                                     ContainerIds::ProfileNodes,ContainerIds::ProfileRules,
                                     ContainerIds::ProfileDns,ContainerIds::ProfileChain,
                                     ContainerIds::ProfileProviders,ContainerIds::ProfileCompatibility};
        for (const auto* id:ids) QVERIFY2(ui::containerWidget(&window,id)==nullptr,id);

        auto* list=banapig::test::requireChild<QListView>(&window,"proxyProfileList");
        QVERIFY(list->model()->rowCount()>0);
        QTest::mouseClick(qobject_cast<ProfileCardWidget*>(list->indexWidget(list->model()->index(0,0)))->button(ProfileCardWidget::Action::Menu),Qt::LeftButton);
        auto* menu=banapig::test::requireChild<QMenu>(&window,"profileContextMenu");
        menu->actions().first()->trigger();
        auto* workspace=banapig::test::requireChild<TaskWorkspace>(&window,"taskWorkspace");
        QTRY_VERIFY(workspace->isVisible());
        workspace->select("nodes");
        QTRY_VERIFY(ui::containerWidget(&window,ContainerIds::ProfileNodes)!=nullptr);
        QPointer<ProfileTaskWindow> first=window.findChild<ProfileTaskWindow*>();QVERIFY(first);
        menu->actions().first()->trigger();QCOMPARE(window.findChildren<ProfileTaskWindow*>().size(),1);
        auto* nodes=first->findChild<QListWidget*>("editableNodes");QVERIFY(nodes);QTRY_VERIFY(nodes->viewport()->height()>=UiTheme::TableRow*6);
        for(auto* parent=nodes->parentWidget();parent;parent=parent->parentWidget())QVERIFY(parent->objectName()!="taskScroll");
        first->close();QTRY_VERIFY(first.isNull());
        const QStringList actions{"profileRulesAction","profileDnsAction","profileChainAction","profileProvidersAction","profileCompatibilityAction","profileSourceAction"};
        const QHash<QString,const char*> taskContainers{{"profileRulesAction",ContainerIds::ProfileRules},
            {"profileDnsAction",ContainerIds::ProfileDns},{"profileChainAction",ContainerIds::ProfileChain},
            {"profileProvidersAction",ContainerIds::ProfileProviders},
            {"profileCompatibilityAction",ContainerIds::ProfileCompatibility},
            {"profileSourceAction",ContainerIds::ProfileSource}};
        for(const auto& action:actions){
            auto* entry=menu->findChild<QAction*>(action);QVERIFY(entry);entry->trigger();
            QPointer<ProfileTaskWindow> host=window.findChild<ProfileTaskWindow*>();QVERIFY(host);QTRY_VERIFY(host->isVisible());
            const auto* container=taskContainers.value(action);
            QVERIFY2(container&&ui::containerWidget(&window,container)!=nullptr,qUtf8Printable(action));
            QVERIFY(!banapig::test::requireChild<QTabBar>( host,"taskTabs")->isVisible());
            QVERIFY(host->findChildren<QScrollArea*>("taskScroll").isEmpty());
            auto* close=host->findChild<QToolButton*>("windowClose");QVERIFY(close);
            QTRY_VERIFY(close->isVisibleTo(host));
            QTRY_VERIFY(host->rect().contains(QRect(close->mapTo(host,QPoint()),close->size())));
            QTest::qWait(30);
            QTRY_VERIFY(host->isAncestorOf(QApplication::focusWidget()));
            QVERIFY(!QApplication::focusWidget()->property("windowChromeButton").toBool());
            QVERIFY(close->width()>=UiTheme::MinimumTarget);QVERIFY(close->height()>=UiTheme::MinimumTarget);
            const auto closeRect=QRect(close->mapTo(host,QPoint()),close->size());
            qInfo()<<action<<"window"<<host->size()<<"workspace"<<host->workspace()->geometry()<<"title"<<banapig::test::requireChild<QLabel>( host,"taskTitle")->geometry()<<"close"<<closeRect;
            QCOMPARE(window.currentRoute().view,int(ViewIds::Profiles));
            const auto shots=qEnvironmentVariable("BANAPIG_UI_SCREENSHOTS");if(!shots.isEmpty()){
                QDir().mkpath(shots);
                if(QGuiApplication::platformName()=="windows"){QVERIFY(QTest::qWaitForWindowExposed(host));host->repaint();QTest::qWait(100);QVERIFY(host->screen()->grabWindow(host->winId()).save(shots+"/d03-"+action+"-screen.png"));}
                QVERIFY(host->grab().save(shots+"/d03-"+action+".png"));
            }
            host->close();QTRY_VERIFY(host.isNull());
        }
        // 规则源比对的「Review changes / Apply」与候选任务共用唯一构造入口：
        // 工厂产物必须在构造时即登记 profile:versions，不依赖挂载或动态寻址。
        auto* changes=ProfileChangesDialog::create(&controller,controller.profiles().first().id,&window);
        QVERIFY(changes);
        QVERIFY(ui::containerWidget(changes,ContainerIds::ProfileVersions)!=nullptr);
        QVERIFY(ui::boundContainerIds(changes).contains(QString::fromUtf8(ContainerIds::ProfileVersions)));
        changes->deleteLater();
    }

    void trayMenuContainerIsAddressable() {
        QTemporaryDir data; AppController controller(data.path(),true);
        QSignalSpy initialized(&controller,&AppController::initialized);
        controller.initialize(); QTRY_COMPARE(initialized.size(),1);
        TrayController tray(&controller);
        QObject* menu=tray.menu();
        QVERIFY(menu);
        QVERIFY(ui::containerWidget(menu,ContainerIds::TrayMenu)!=nullptr);
        QVERIFY(ui::boundContainerIds(menu).contains(QString::fromUtf8(ContainerIds::TrayMenu)));
    }

    void dataTabContainersAreAddressable() {
        QTemporaryDir data; AppController controller(data.path(),true);
        QSignalSpy initialized(&controller,&AppController::initialized);
        controller.initialize(); QTRY_COMPARE(initialized.size(),1);
        MainWindow window(&controller); window.show();
        // W3：Data 页签容器退役，四个独立页各自登记容器。
        for (const auto* id:{ContainerIds::ProxyConnections,ContainerIds::ProxyTests,
                             ContainerIds::ProxyLogs,ContainerIds::TunnelLogs}) {
            QVERIFY2(ui::containerWidget(&window,id)!=nullptr,id);
        }
        for (const auto* id:{ContainerIds::DataTraffic,ContainerIds::DataConnections,
                             ContainerIds::DataTests,ContainerIds::DataLogs,ContainerIds::Data}) {
            QVERIFY2(ui::containerWidget(&window,id)==nullptr,id);
        }
    }

    void viewContainersAreAddressable() {
        QTemporaryDir data; AppController controller(data.path(),true);
        QSignalSpy initialized(&controller,&AppController::initialized);
        controller.initialize(); QTRY_COMPARE(initialized.size(),1);
        MainWindow window(&controller); window.show();
        window.navigate(Route{ViewIds::Settings});
        const auto ids=ui::boundContainerIds(&window);
        const QList<const char*> expected{ContainerIds::Home,ContainerIds::Profiles,ContainerIds::Rules,
                                          ContainerIds::Settings,ContainerIds::Overview,ContainerIds::Tunnel,
                                          ContainerIds::ProxyConnections,ContainerIds::ProxyTests,
                                          ContainerIds::ProxyLogs,ContainerIds::TunnelLogs};
        for (const auto* id:expected) {
            QVERIFY2(ids.contains(QString::fromUtf8(id)),id);
            QVERIFY2(ui::containerWidget(&window,id)!=nullptr,id);
        }
    }

    // 强调色、短状态词与接管短语必须同源同判：同一组事实给出自洽的结论。
    // 路由键必须无损往返，并且旧整数入口的语义保持不变。
    // 页面副作用现在由页面对象驱动宿主接口；用假实现断言调用序列，不需要 MainWindow。
    // 显示/隐藏路径也必须经过页对象：不能只覆盖 navigate。
    void showAndHideDriveThePageObjects() {
        QTemporaryDir data; AppController controller(data.path(),true);
        QSignalSpy initialized(&controller,&AppController::initialized);
        controller.initialize(); QTRY_COMPARE(initialized.size(),1);
        MainWindow window(&controller); window.resize(900,600);
        window.show(); QCoreApplication::processEvents();
        QVERIFY(!controller.state().busy);
        // 显示时首页订阅应被打开，隐藏后关闭——由页对象驱动，而非窗口里的第二份 switch。
        window.hide(); QCoreApplication::processEvents();
        QVERIFY(!controller.state().busy);
        window.show(); QCoreApplication::processEvents();
        QCOMPARE(window.currentRoute().view,int(ViewIds::Home));
    }

    void pageObjectsDriveTheHostThroughServices() {
        struct Fake final : PageServices {
            QStringList calls; bool visible=true; int rulesTab=1; int dataTab=2; QString group="G";
            bool hostVisible() const override { return visible; }
            void setHomeVisible(bool v) override { calls<<QString("home:")+(v?"true":"false"); }
            void setRulesVisible(bool v) override { calls<<QString("rules:")+(v?"true":"false"); }
            void connectionsPageEntered() override { calls<<"connections-enter"; }
            void connectionsPageLeft() override { calls<<"connections-leave"; }
            void testsPageEntered(const QString&) override { calls<<"tests-enter"; }
            void testsPageLeft() override { calls<<"tests-leave"; }
            void logsPageEntered(WorkspaceArea area) override { calls<<QString("logs-enter:%1").arg(int(area)); }
            void logsPageLeft(WorkspaceArea area) override { calls<<QString("logs-leave:%1").arg(int(area)); }
            void refreshCore() override { calls<<"refresh-core"; }
            void refreshRules() override { calls<<"refresh-rules"; }
            void updateHome() override { calls<<"update-home"; }
            void updateActions() override { calls<<"update-actions"; }
            void applyHomeAnchor(HomeAnchor a) override { calls<<QString("anchor:%1").arg(int(a)); }
            void startHomeTimer(int ms) override { calls<<QString("timer:%1").arg(ms); }
            void stopHomeTimer() override { calls<<"timer-stop"; }
            void refreshRuleMirror() override { calls<<"load-draft"; }
            int rulesTabIndex() const override { return rulesTab; }
            QString selectedGroup() const override { return group; }
        };

        Fake fake;
        std::unique_ptr<PageLifecycle> home(makeHomePage(fake));
        home->onEnter(Route{ViewIds::Home,kNoCategory,HomeAnchor::Nodes});
        QVERIFY2(fake.calls.contains("home:true"), qPrintable(fake.calls.join(",")));
        QVERIFY(fake.calls.contains("timer:8000"));
        QVERIFY(fake.calls.contains(QString("anchor:%1").arg(int(HomeAnchor::Nodes))));
        home->onLeave();
        QVERIFY(fake.calls.contains("timer-stop"));
        QVERIFY(fake.calls.contains("home:false"));

        Fake overview;
        std::unique_ptr<PageLifecycle> overviewPage(makeOverviewPage(overview));
        overviewPage->onEnter(Route{ViewIds::Overview});QCOMPARE(overview.calls,QStringList{"home:true"});
        overviewPage->onLeave();QCOMPARE(overview.calls,QStringList({"home:true","home:false"}));
        overview.visible=false;overview.calls.clear();overviewPage->onEnter(Route{ViewIds::Overview});QCOMPARE(overview.calls,QStringList{"home:false"});

        Fake rules;
        std::unique_ptr<PageLifecycle> rulesPage(makeRulesPage(rules));
        rulesPage->onEnter(Route{ViewIds::Rules});
        QVERIFY(rules.calls.contains("rules:true"));
        QVERIFY(rules.calls.contains("refresh-rules"));
        QVERIFY(rules.calls.contains("load-draft"));
        rules.rulesTab=0; rules.visible=false; rules.calls.clear();
        rulesPage->onEnter(Route{ViewIds::Rules});
        QVERIFY(!rules.calls.contains("load-draft"));

        // W3：连接/测试/日志各有一个页面对象，进入/离开只驱动 PageServices 的对应契约。
        Fake connections;
        std::unique_ptr<PageLifecycle> connectionsPage(makeConnectionsPage(connections));
        connectionsPage->onEnter(Route{ViewIds::ProxyConnections,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Proxy});
        QVERIFY(connections.calls.contains("connections-enter"));
        connectionsPage->onLeave();
        QVERIFY(connections.calls.contains("connections-leave"));

        Fake tests;
        std::unique_ptr<PageLifecycle> testsPage(makeTestsPage(tests));
        testsPage->onEnter(Route{ViewIds::ProxyTests,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Proxy});
        QVERIFY(tests.calls.contains("tests-enter"));
        testsPage->onLeave();
        QVERIFY(tests.calls.contains("tests-leave"));

        Fake proxyLogs;
        std::unique_ptr<PageLifecycle> proxyLogsPage(makeLogsPage(proxyLogs,WorkspaceArea::Proxy));
        proxyLogsPage->onEnter(Route{ViewIds::ProxyLogs,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Proxy});
        QVERIFY(proxyLogs.calls.contains(QString("logs-enter:%1").arg(int(WorkspaceArea::Proxy))));
        proxyLogsPage->onLeave();
        QVERIFY(proxyLogs.calls.contains(QString("logs-leave:%1").arg(int(WorkspaceArea::Proxy))));

        Fake tunnelLogs;
        std::unique_ptr<PageLifecycle> tunnelLogsPage(makeLogsPage(tunnelLogs,WorkspaceArea::Tunnel));
        tunnelLogsPage->onEnter(Route{ViewIds::TunnelLogs,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Tunnel});
        QVERIFY(tunnelLogs.calls.contains(QString("logs-enter:%1").arg(int(WorkspaceArea::Tunnel))));
        tunnelLogsPage->onLeave();
        QVERIFY(tunnelLogs.calls.contains(QString("logs-leave:%1").arg(int(WorkspaceArea::Tunnel))));
    }

    void routeKeysRoundTripAndLegacyStaysStable() {
        const QList<Route> routes{
            Route{ViewIds::Home,kNoCategory,HomeAnchor::Control},
            Route{ViewIds::Home,kNoCategory,HomeAnchor::Nodes},
            Route{ViewIds::Overview},Route{ViewIds::Profiles},Route{ViewIds::Rules},
            Route{ViewIds::Settings,0},
            Route{ViewIds::Tunnel,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Tunnel},
            Route{ViewIds::ProxyConnections,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Proxy},
            Route{ViewIds::ProxyTests,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Proxy},
            Route{ViewIds::ProxyLogs,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Proxy},
            Route{ViewIds::TunnelLogs,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Tunnel},
            Route{ViewIds::Settings,0},Route{ViewIds::Settings,3},
            workspaceRoute(WorkspaceArea::Proxy,WorkspacePage::Run),
            workspaceRoute(WorkspaceArea::Proxy,WorkspacePage::Members),
            workspaceRoute(WorkspaceArea::Tunnel,WorkspacePage::Run),
            workspaceRoute(WorkspaceArea::Tunnel,WorkspacePage::Members),

        Route{ViewIds::ProxyNodes, kNoCategory, HomeAnchor::Control, -1, WorkspaceArea::Proxy},
        Route{ViewIds::ProxyProfiles, kNoCategory, HomeAnchor::Control, -1, WorkspaceArea::Proxy},
        Route{ViewIds::ProxyConnections, kNoCategory, HomeAnchor::Control, -1, WorkspaceArea::Proxy},
        Route{ViewIds::ProxyTests, kNoCategory, HomeAnchor::Control, -1, WorkspaceArea::Proxy},
        Route{ViewIds::ProxyLogs, kNoCategory, HomeAnchor::Control, -1, WorkspaceArea::Proxy},
        Route{ViewIds::TunnelPeers, kNoCategory, HomeAnchor::Control, -1, WorkspaceArea::Tunnel},
        Route{ViewIds::TunnelProfiles, kNoCategory, HomeAnchor::Control, -1, WorkspaceArea::Tunnel},
        Route{ViewIds::TunnelLogs, kNoCategory, HomeAnchor::Control, -1, WorkspaceArea::Tunnel},
        Route{ViewIds::Profiles, kNoCategory, HomeAnchor::Control, -1, WorkspaceArea::Proxy},
        Route{ViewIds::Profiles, kNoCategory, HomeAnchor::Control, -1, WorkspaceArea::Tunnel},
};
        for (const auto& route:routes) {
            const auto key=routeKey(route);
            QVERIFY2(!key.isEmpty(),qPrintable(QString::number(route.view)));
            const auto parsed=routeFromKey(key);
            QVERIFY2(parsed.has_value(),qPrintable(key));
            const auto back=*parsed;
            QVERIFY2(isRoutableView(back),qPrintable(key));
            // 整体比较：area 也是路由的一部分，漏掉它就等于没验 @tunnel/@proxy 后缀。
        // Home 恒属代理、Tunnel 恒属隧道：旧键无区域后缀，读取时按此归一化，比较用归一化期望。
        Route expected = route;
        // 2026-11-30：代理运行页是单一屏幕（节点信息在其内），Home 的锚点归一化到控制区；
        // ProxyNodes 退役为旧键别名，规范化后等同运行页。
        if (expected.view == ViewIds::Home) { expected.area = WorkspaceArea::Proxy; expected.anchor = HomeAnchor::Control; }
        if (expected.view == ViewIds::ProxyNodes) {
            expected.view = ViewIds::Home;
            expected.area = WorkspaceArea::Proxy;
            expected.anchor = HomeAnchor::Control;
        }
        if (expected.view == ViewIds::Tunnel) expected.area = WorkspaceArea::Tunnel;
        // P2.4：Profiles 是旧键别名，解析后归一化到两个配置页（无后缀/代理→代理配置，隧道→隧道配置）。
        if (expected.view == ViewIds::Profiles) {
            expected.anchor = HomeAnchor::Control;
            if (expected.area == WorkspaceArea::Tunnel) expected.view = ViewIds::TunnelProfiles;
            else expected.area = WorkspaceArea::Proxy;
        }
            QVERIFY2(back.view==expected.view && back.tab==expected.tab &&
                     int(back.anchor)==int(expected.anchor) && back.category==expected.category &&
                     int(back.area)==int(expected.area),
                     qPrintable(QStringLiteral("route=%1/%2/%3/%4/%5 key=%6 back=%7/%8/%9/%10/%11")
                        .arg(route.view).arg(route.tab).arg(int(route.anchor)).arg(route.category)
                        .arg(int(route.area)).arg(key)
                        .arg(back.view).arg(back.tab).arg(int(back.anchor)).arg(back.category)
                        .arg(int(back.area))));
        }
        // 未知键不得产出可路由结果。
        QVERIFY(!routeFromKey(u"view:ghost").has_value());
        QVERIFY(!routeFromKey(u"settings:-1").has_value());
        // 旧整数入口：4/5/7 落到连接/日志/网站测试三个独立页；0 仍是首页。
        QCOMPARE(fromLegacyPage(4).view,int(ViewIds::ProxyConnections));
        QCOMPARE(fromLegacyPage(5).view,int(ViewIds::ProxyLogs));
        QCOMPARE(fromLegacyPage(7).view,int(ViewIds::ProxyTests));
        QCOMPARE(fromLegacyPage(0).view,int(ViewIds::Home));
        QCOMPARE(fromLegacyPage(6).view,int(ViewIds::Settings));
        // W3 旧键真值表（§六）：每个 data:* 键都必须解析到新页，不得丢键。
        const auto oldKey=[&](const char* key) -> Route {
            const auto parsed=routeFromKey(QString::fromLatin1(key));
            if (!parsed.has_value()) { QTest::qFail(qPrintable(QStringLiteral("旧键无法解析：%1").arg(QString::fromLatin1(key))),__FILE__,__LINE__); return Route{}; }
            return *parsed;
        };
        QCOMPARE(oldKey("view:data").view,int(ViewIds::Overview));
        QCOMPARE(oldKey("data:traffic").view,int(ViewIds::Overview));
        QCOMPARE(oldKey("data:traffic@proxy").view,int(ViewIds::Overview));
        QCOMPARE(oldKey("data:connections").view,int(ViewIds::ProxyConnections));
        QCOMPARE(oldKey("data:connections@proxy").view,int(ViewIds::ProxyConnections));
        QCOMPARE(oldKey("data:connections@nodes").view,int(ViewIds::ProxyConnections));
        QCOMPARE(oldKey("data:tests").view,int(ViewIds::ProxyTests));
        QCOMPARE(oldKey("data:logs").view,int(ViewIds::ProxyLogs));
        QCOMPARE(oldKey("data:logs@proxy").view,int(ViewIds::ProxyLogs));
        QCOMPARE(oldKey("data:logs@tunnel").view,int(ViewIds::TunnelLogs));
        QCOMPARE(oldKey("data:logs@tunnel").area,WorkspaceArea::Tunnel);
        QCOMPARE(oldKey("view:data@tunnel").view,int(ViewIds::TunnelLogs));
        // P2.4：旧配置键只是别名，解析后全部落到两个配置页（无后缀 → 代理配置页）。
        QCOMPARE(oldKey("view:profiles@tunnel").view,int(ViewIds::TunnelProfiles));
        QCOMPARE(oldKey("view:profiles@tunnel").area,WorkspaceArea::Tunnel);
        QCOMPARE(oldKey("view:profiles@proxy").view,int(ViewIds::ProxyProfiles));
        QCOMPARE(oldKey("view:profiles@proxy").area,WorkspaceArea::Proxy);
        QCOMPARE(oldKey("view:profiles").view,int(ViewIds::ProxyProfiles));
        QCOMPARE(oldKey("view:profiles").area,WorkspaceArea::Proxy);
        QCOMPARE(fromLegacyPage(1).view,int(ViewIds::ProxyProfiles));
        QCOMPARE(fromLegacyPage(1).area,WorkspaceArea::Proxy);
        // 2026-11-30：ProxyNodes 退役为旧键别名——旧视图键、旧 Home@Nodes 与旧整数 2
        // 全部归一化到代理运行页（节点区就在其中），不留可导航空页。
        QCOMPARE(oldKey("view:proxynodes").view,int(ViewIds::Home));
        QCOMPARE(oldKey("view:proxynodes").anchor,HomeAnchor::Control);
        QCOMPARE(oldKey("view:proxynodes").area,WorkspaceArea::Proxy);
        QCOMPARE(oldKey("view:home@nodes").view,int(ViewIds::Home));
        QCOMPARE(oldKey("view:home@nodes").anchor,HomeAnchor::Control);
        QCOMPARE(oldKey("view:data@nodes").view,int(ViewIds::Home));
        QCOMPARE(fromLegacyPage(2).view,int(ViewIds::Home));
        QCOMPARE(fromLegacyPage(2).anchor,HomeAnchor::Control);
        QCOMPARE(fromLegacyPage(2).area,WorkspaceArea::Proxy);
        QCOMPARE(routeKey(Route{ViewIds::ProxyNodes,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Proxy}),
                 QStringLiteral("view:home"));
        QCOMPARE(routeKey(Route{ViewIds::Home,kNoCategory,HomeAnchor::Nodes}),QStringLiteral("view:home"));
        QVERIFY(!isRoutableView(Route{ViewIds::ProxyNodes,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Proxy}));
        QCOMPARE(workspaceRoute(WorkspaceArea::Proxy,WorkspacePage::Members),
                 (Route{ViewIds::Home,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Proxy}));
        QCOMPARE(routeKey(Route{ViewIds::Profiles,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Tunnel}),
                 QStringLiteral("view:tunnelprofiles"));
        QCOMPARE(routeKey(Route{ViewIds::Profiles,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Proxy}),
                 QStringLiteral("view:proxyprofiles"));
        QCOMPARE(routeKey(Route{ViewIds::Profiles}),QStringLiteral("view:proxyprofiles"));
        // Data 退役后不再产出可路由键（旧键只读兼容）。
        QVERIFY(routeKey(Route{ViewIds::Data,kNoCategory,HomeAnchor::Control,int(ViewIds::DataTab::Logs)}).isEmpty());
    }

    void statusWordsAgreeWithEachOther() {
        struct Case { CoreState core; ProxyState proxy; bool ready; bool tunObserved; bool tunRequested; const char* accent; const char* shortText; };
        const QList<Case> cases{
            {CoreState::Failed,ProxyState::Disabled,true,false,false,"error","连接失败"},
            {CoreState::Starting,ProxyState::Disabled,false,false,false,"warning","正在连接"},
            {CoreState::Running,ProxyState::Owned,true,false,false,"success","已开启"},
            {CoreState::Running,ProxyState::External,true,true,true,"warning","已开启"},
            {CoreState::Running,ProxyState::Disabled,true,true,true,"success","已开启"},
            {CoreState::Running,ProxyState::Disabled,true,false,false,"secondary","未开启"},
        };
        for (const auto& item:cases) {
            StatusFacts facts; facts.core=item.core; facts.proxy=item.proxy; facts.ready=item.ready;
            facts.tunObserved=item.tunObserved; facts.tunRequested=item.tunRequested;
            const auto sentence=statusSentence(facts);
            QCOMPARE(sentence.accent,QString::fromUtf8(item.accent));
            QCOMPARE(shortStatus(facts),QString::fromUtf8(item.shortText));
            QVERIFY(!takeoverText(facts).isEmpty());
        }
    }

    // 六态覆盖：每种事实都必须有确定的词与强调色，不允许落到默认分支。
    void statusCoversEveryFactKind() {
        // 每种事实都必须有确定的强调色，不允许落到未定义分支。
        const QVector<QPair<StatusFacts, QString>> cases{
            {StatusFacts{CoreState::Stopped,false,ProxyState::Disabled,false,false,{}}, QStringLiteral("secondary")},
            // 内核就绪但未接管：既不是成功也不是失败，保持中性。
            {StatusFacts{CoreState::Running,true,ProxyState::Disabled,false,false,{}}, QStringLiteral("secondary")},
            {StatusFacts{CoreState::Running,true,ProxyState::Owned,false,false,{}}, QStringLiteral("success")},
            {StatusFacts{CoreState::Running,true,ProxyState::External,true,false,{}}, QStringLiteral("warning")},
            {StatusFacts{CoreState::Running,true,ProxyState::Disabled,true,false,{}}, QStringLiteral("success")},
            {StatusFacts{CoreState::Starting,false,ProxyState::Disabled,false,false,{}}, QStringLiteral("warning")},
            {StatusFacts{CoreState::Failed,false,ProxyState::Disabled,false,false,{}}, QStringLiteral("error")},
        };
        for (const auto& item : cases) {
            const auto sentence = statusSentence(item.first);
            QCOMPARE(sentence.accent, item.second);
            QCOMPARE(sentence.line1.isEmpty(),item.first.proxy==ProxyState::Unknown&&item.first.core==CoreState::Stopped);
            QCOMPARE(shortStatus(item.first).isEmpty(),item.first.proxy==ProxyState::Unknown&&item.first.core==CoreState::Stopped);
            QCOMPARE(shortStatus(item.first), shortStatus(item.first));  // 同一事实必须稳定
        }
    }

    void unknownObservationIsNotAUserStatus(){
        StatusFacts facts;facts.core=CoreState::Running;facts.ready=true;facts.proxy=ProxyState::Unknown;
        QVERIFY(shortStatus(facts).isEmpty());QVERIFY(takeoverText(facts).isEmpty());QVERIFY(statusSentence(facts).line1.isEmpty());QCOMPARE(statusSentence(facts).accent,QString("secondary"));
    }

    void statusFactsPreferTheLiveProjection() {
        AppState state; state.core=CoreState::Running; state.ready=true;
        state.proxy=ProxyState::Disabled; state.tunObserved=false;
        QVector<LinkState> links{LinkState{LinkKind::Proxy,LinkSession::Running,OwnsTun,"p","P","rule"},
                                 LinkState{LinkKind::Tunnel,LinkSession::Stopped,OwnsNothing,{},{},{}}};
        QVERIFY(statusFacts(state,Settings{},QStringLiteral("P"),links).tunObserved);
        QVERIFY(!statusFacts(state,Settings{},QStringLiteral("P")).tunObserved);
        links[0].ownership = OwnsNothing;
        QVERIFY(!statusFacts(state,Settings{},QStringLiteral("P"),links).tunObserved);
    }

    void externalProxyConsentUsesExplicitDecisionAndRecovery() {
        QTemporaryDir data; QVERIFY(seedDashboardFixture(data.path()));
        auto platform=std::make_shared<ConsentPlatform>();AppController controller(data.path(),true,nullptr,platform);
        QSignalSpy initialized(&controller,&AppController::initialized);
        controller.initialize(); QTRY_COMPARE(initialized.size(),1);
        MainWindow window(&controller); window.resize(900,600); window.show();

        auto& state=const_cast<AppState&>(controller.state());
        state.core=CoreState::Running; state.ready=true;
        state.proxy=ProxyState::External;
        state.lastError=QStringLiteral("检测到系统已有代理，需明确允许接管");
        QVERIFY(needsProxyConsent(state,controller.settings(),true));auto tun=controller.settings();tun.tunEnabled=true;QVERIFY(!needsProxyConsent(state,tun,true));QVERIFY(needsProxyConsent(state,tun,true,true));QVERIFY(!needsProxyConsent(state,tun,false,true));
        controller.stateChanged(); QCoreApplication::processEvents();

        QSignalSpy commands(&controller,&AppController::operationFinished);
        int decisions=0;
        for(const auto* entry:{"proxyWorkspaceToggle","systemProxy","overviewProxyToggle"}) {
            auto* toggle=banapig::test::requireChild<QCheckBox>(&window,entry);QVERIFY(toggle->isEnabled());
            QTimer::singleShot(0,&window,[&]{auto* choice=window.findChild<QMessageBox*>("proxyTakeoverDecision");QVERIFY(choice);++decisions;QCOMPARE(choice->defaultButton()->text(),QString("取消"));choice->defaultButton()->click();});
            toggle->click();QCOMPARE(commands.size(),0);QCOMPARE(platform->writes,0);QCOMPARE(state.proxy,ProxyState::External);QVERIFY(!toggle->isChecked());
        }
        QCOMPARE(decisions,3);
        controller.operationClassified(ErrorCategory::UserAction,"PROXY_CONSENT_REQUIRED");banapig::test::deliverReceiptFixture(controller,false,state.lastError,OperationId::ProxyToggle);
        auto* alarm=window.findChild<QLabel*>("operationAlarm");
        auto* resolve=window.findChild<QToolButton*>("statusResolve");
        QVERIFY(alarm);
        QVERIFY(alarm->isVisible());QCOMPARE(alarm->text(),QString("需要接管确认"));
        QVERIFY(resolve&&resolve->isVisible());QVERIFY(resolve->menu());QVERIFY(QMetaObject::invokeMethod(resolve->menu(),"aboutToShow"));
        QStringList actions;for(auto* action:resolve->menu()->actions())actions.append(action->text());
        QVERIFY(actions.contains("接管系统代理…"));QVERIFY(!actions.contains("TUN 与服务…"));
        QTimer::singleShot(0,&window,[&]{auto* choice=window.findChild<QMessageBox*>("proxyTakeoverDecision");QVERIFY(choice);choice->defaultButton()->click();});
        resolve->menu()->actions().at(actions.indexOf("接管系统代理…"))->trigger();
        QCOMPARE(commands.size(),1);QCOMPARE(platform->writes,0);QVERIFY(!alarm->isVisible());
        controller.stateChanged();QVERIFY(!alarm->isVisible());
        ++state.generation;controller.operationClassified(ErrorCategory::UserAction,"PROXY_CONSENT_REQUIRED");banapig::test::deliverReceiptFixture(controller,false,state.lastError,OperationId::ProxyToggle);QVERIFY(alarm->isVisible());
    }

    void readOnlyAlarmKeepsFailureDetails() {
        QTemporaryDir data;
        QVERIFY(data.isValid());
        const auto statePath=data.path()+"/state.dat";
        const auto lastGoodPath=data.path()+"/state.last-good.dat";
        const QByteArray corruptState("unreadable fixture");
        const QByteArray lastGood("retained fixture");
        QVERIFY(writeAtomic(statePath,corruptState).ok);
        QVERIFY(writeAtomic(lastGoodPath,lastGood).ok);
        AppController controller(data.path(),true);
        QSignalSpy initialized(&controller,&AppController::initialized);
        controller.initialize();
        QTRY_COMPARE(initialized.size(),1);
        QVERIFY(controller.state().readOnly);
        const auto initialReason=controller.state().lastError;
        QVERIFY(initialReason.contains("state.dat")&&initialReason.contains("state.last-good.dat"));

        const auto settings=controller.settings();
        struct ResetTheme {
            const Settings& settings;
            ~ResetTheme() { UiTheme::setPreferences(settings.appearance,settings.textScale); }
        } resetTheme{settings};
        MainWindow window(&controller);
        window.resize(840,560);
        window.show();
        auto* bar=window.findChild<QStatusBar*>("operationStatusBar");
        auto* alarm=window.findChild<QWidget*>("statusAlarm");
        auto* summary=window.findChild<QLabel*>("operationAlarm");
        auto* details=window.findChild<QToolButton*>("statusAlarmDetails");
        auto* resolve=window.findChild<QToolButton*>("statusResolve");
        QVERIFY(bar&&alarm&&summary&&details&&resolve);
        const auto output=qEnvironmentVariable("BANAPIG_UI_SCREENSHOTS");
        for (const QString& theme : {QString("light"),QString("dark")}) {
            UiTheme::setPreferences(theme,120);
            QCoreApplication::processEvents();
            QVERIFY(alarm->isVisible()&&details->isVisible());
            QVERIFY(!resolve->isVisible());
            QCOMPARE(summary->text(),QString("只读保护"));
            QVERIFY(summary->contentsRect().width()>=summary->fontMetrics().horizontalAdvance(summary->text()));
            QVERIFY(alarm->rect().contains(details->geometry()));
            QVERIFY(bar->rect().contains(QRect(alarm->mapTo(bar,QPoint()),alarm->size())));
            const auto geometry=bar->geometry();
            if (!output.isEmpty()) {
                QVERIFY(QDir().mkpath(output));
                QVERIFY(window.grab().save(output+"/readonly-alarm-"+theme+".png"));
            }

            banapig::test::keyboardFocus(details);
            QTest::keyClick(details,Qt::Key_Space);
            QPointer<QDialog> task=window.findChild<QDialog*>("statusAlarmDialog");
            QVERIFY(task&&task->isVisible());
            auto* reason=task->findChild<QTextEdit*>("statusAlarmReason");
            QVERIFY(reason&&reason->isReadOnly());
            QCOMPARE(reason->toPlainText(),initialReason);
            auto* directory=task->findChild<QPushButton*>("openReadOnlyDataDirectory");
            QVERIFY(directory&&directory->isEnabled());
            QVERIFY(task->rect().contains(QRect(directory->mapTo(task,QPoint()),directory->size())));
            QCOMPARE(bar->geometry(),geometry);
            if (!output.isEmpty()) QVERIFY(window.grab().save(output+"/readonly-detail-"+theme+".png"));
            task->reject();
            QTRY_VERIFY(task.isNull());
        }

        const auto source=data.path()+"/fixture.yaml";
        QVERIFY(writeAtomic(source,"proxies: []\nrules: ['MATCH,DIRECT']\n").ok);
        QSignalSpy finished(&controller,&AppController::operationFinished);
        controller.importFile("Fixture",source);
        QTRY_COMPARE(finished.size(),1);
        QVERIFY(!finished.first().first().toBool());
        QVERIFY(controller.profiles().isEmpty());
        QVERIFY(details->isVisible());
        QCOMPARE(summary->toolTip(),initialReason);
        QByteArray contents;
        QVERIFY(readFile(statePath,contents).ok);
        QCOMPARE(contents,corruptState);
        QVERIFY(readFile(lastGoodPath,contents).ok);
        QCOMPARE(contents,lastGood);
    }
    void historyReadingAndDraftFeedback() {
        QTemporaryDir data; AppController controller(data.path(),true); QSignalSpy initialized(&controller,&AppController::initialized); controller.initialize(); QTRY_COMPARE(initialized.size(),1);
        MainWindow window(&controller); window.show(); window.setPage(5); auto* logs=window.findChild<QPlainTextEdit*>("logView"); auto* follow=window.findChild<QPushButton*>("followLatestLogs");
        for (int i=0;i<160;++i) controller.diagnostics()->append("core",QString("record-%1").arg(i));
        auto* scroll=logs->verticalScrollBar(); QTRY_VERIFY(scroll->maximum()>100); QCOMPARE(scroll->value(),scroll->maximum());
        scroll->setValue(20); auto cursor=logs->textCursor(); cursor.setPosition(20); cursor.setPosition(30,QTextCursor::KeepAnchor); logs->setTextCursor(cursor); scroll->setValue(20);
        const auto selection=logs->textCursor().selectedText(); const int position=scroll->value(); controller.diagnostics()->append("core","new-while-reading"); QCOMPARE(scroll->value(),position); QCOMPARE(logs->textCursor().selectedText(),selection); QVERIFY(follow->isEnabled());
        const auto raw=logs->toPlainText(); auto* wrap=window.findChild<QAction*>("wrapLogs"); QVERIFY(wrap); wrap->trigger(); QCOMPARE(logs->lineWrapMode(),QPlainTextEdit::WidgetWidth); QCOMPARE(logs->toPlainText(),raw); QCOMPARE(logs->textCursor().selectedText(),selection); wrap->trigger(); QCOMPARE(logs->lineWrapMode(),QPlainTextEdit::NoWrap); scroll->setValue(position);
        window.setPage(0); controller.diagnostics()->append("core","new-while-away"); window.setPage(5); QCOMPARE(logs->textCursor().selectedText(),selection); QCOMPARE(scroll->value(),position);
        QTest::mouseClick(follow,Qt::LeftButton); QCOMPARE(scroll->value(),scroll->maximum()); QVERIFY(!logs->textCursor().hasSelection()); controller.diagnostics()->append("core","latest"); QCOMPARE(scroll->value(),scroll->maximum());
        window.setPage(6); window.navigate(Route{ViewIds::Settings,1}); auto* runtimeEditor=banapig::test::openRuntimeSettings(window); QVERIFY(runtimeEditor); auto* port=runtimeEditor->findChild<QSpinBox*>("mixedPort"); auto* light=window.findChild<QCheckBox*>("lightweightMode"); port->setValue(port->value()+1); light->toggle(); QTRY_VERIFY(!controller.state().busy); QCOMPARE(port->value(),controller.settings().mixedPort+1);
        window.resize(840,560); QCoreApplication::processEvents(); auto* settings=window.findChild<QScrollArea*>("settingsDirectoryScroll"); QCOMPARE(settings->horizontalScrollBar()->maximum(),0);
        // K8：分类不再是页签；三组卡片同时可见，窄窗口靠纵向滚动而不是单列重排。
        window.setMinimumWidth(700); window.resize(700,560); QCoreApplication::processEvents();
        QVERIFY(!window.findChild<QTabBar*>("settingsCategories"));
        QList<QWidget*> groups;
        for(const auto& name:{"general","network","core"}) for(auto* group:window.findChildren<QWidget*>("settingsGroup")) if(group->property("settingsGroup").toString()==name) groups.append(group);
        QCOMPARE(groups.size(),3);
        { int visible=0; for (auto* group:groups) if (group->isVisible()) ++visible; QCOMPARE(visible,3); }
        QCOMPARE(settings->horizontalScrollBar()->maximum(),0);
        window.resize(940,620); QCoreApplication::processEvents();
        QCOMPARE(window.findChildren<QWidget*>("settingsGroup").size(),3); QCOMPARE(settings->horizontalScrollBar()->maximum(),0);
        QTRY_VERIFY(!controller.state().busy); QSignalSpy finished(&controller,&AppController::operationFinished); auto* url=window.findChild<QLineEdit*>("connectivityTestUrl"); url->setText("file:///invalid-test-address"); url->setFocus(); emit url->editingFinished(); QTRY_COMPARE(finished.size(),1); QVERIFY(!finished.last()[0].toBool()); QVERIFY(banapig::test::requireChild<QLabel>( &window,"operationAlarm")->toolTip().contains("HTTP/HTTPS")); QCOMPARE(port->value(),controller.settings().mixedPort+1); QCOMPARE(url->text(),QString("file:///invalid-test-address"));
        window.setPage(0); auto* message=window.findChild<QLabel*>("operationMessage"); QVERIFY(banapig::test::requireChild<QLabel>( &window,"operationAlarm")->isVisible()); window.setPage(6); QVERIFY(message->text().isEmpty());
        QSignalSpy exited(&controller,&AppController::exitReady); controller.requestExit(); QTRY_COMPARE(exited.size(),1);
    }
    void logPauseClearAndDiagnosticPrivacy() {
        QTemporaryDir data; ProfileStore store(data.path(), createPlatformServices()); QVERIFY(store.load().result.ok); Settings settings; settings.startCore = false;
        Profile p; p.id = newId(); p.candidate = newId(); p.name = "private-profile-name"; p.sourceType = "url"; p.source = "https://example.invalid/private-path-token?token=query-private"; QVERIFY(store.save(settings,{p}).ok);
        AppController controller(data.path(),true); QSignalSpy init(&controller,&AppController::initialized), finished(&controller,&AppController::operationFinished); controller.initialize(); QTRY_COMPARE(init.size(),1);
        MainWindow window(&controller); window.show();
        // W3：日志页从退役的 Data 视图迁到 ProxyLogs；暂停/清空/复制与失败-恢复语义保持不变。
        const Route proxyLogs{ViewIds::ProxyLogs,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Proxy};
        window.navigate(proxyLogs); QCoreApplication::processEvents();
        auto* page = banapig::test::requireChild<ProxyLogsPage>(&window,"proxyLogsPage"); QVERIFY(page->isVisible());
        auto* logs = banapig::test::requireChild<QPlainTextEdit>(page,"logView"); auto* level = banapig::test::requireChild<QComboBox>(page,"logLevelFilter"); auto* pause = banapig::test::requireChild<QPushButton>(page,"pauseLogs");
        auto* empty = banapig::test::requireChild<QLabel>(page,"logEmptyState");
        auto* search = banapig::test::requireChild<QLineEdit>(page,"logSearch");
        // 未就绪与无匹配彼此区分：空面板不再顶替任何状态。
        QTRY_VERIFY(empty->isVisible()); QVERIFY(empty->text().contains("暂无日志"));
        // 代理日志页只收 [core] 来源：路径令牌与口令都登记为 secret，证明显示层脱敏而不是把整行过滤掉。
        controller.diagnostics()->setSecrets({"test-node-password","private-path-token"}); controller.diagnostics()->append("core",p.source+" test-node-password");
        QTRY_VERIFY(logs->toPlainText().contains("[core]")); QVERIFY(logs->toPlainText().contains("[redacted]")); QVERIFY(!logs->toPlainText().contains("private-path-token")); QVERIFY(!logs->toPlainText().contains("query-private")); QVERIFY(!logs->toPlainText().contains("test-node-password"));
        controller.diagnostics()->append("core","level=info info-only"); controller.diagnostics()->append("core","level=warning warning-only"); level->setCurrentIndex(level->findData("warning")); QVERIFY(logs->toPlainText().contains("warning-only")); QVERIFY(!logs->toPlainText().contains("info-only"));
        auto* proxyType=banapig::test::requireChild<QComboBox>(page,"logProxyTypeFilter");
        const_cast<QJsonObject&>(controller.proxies()).insert("sample-node",QJsonObject{{"type","Vless"}});
        emit controller.proxiesChanged();
        controller.diagnostics()->append("core-log","warning [TCP] sample-warning using group[sample-node]");
        controller.diagnostics()->append("core-log","info [UDP] sample-info using sample-node");
        proxyType->setCurrentIndex(proxyType->findData("Vless"));
        QTRY_VERIFY(logs->toPlainText().contains("sample-warning"));
        QVERIFY(!logs->toPlainText().contains("sample-info"));
        QVERIFY(!logs->toPlainText().contains("warning-only"));
        if (const auto out=qEnvironmentVariable("BANAPIG_UI_SCREENSHOTS"); !out.isEmpty()) {
            QVERIFY(QDir().mkpath(out));
            QVERIFY(window.grab().save(out+"/proxy-log-type.png"));
        }
        search->setText("no-such-log"); QTRY_VERIFY(empty->isVisible()); QVERIFY(empty->text().contains("没有匹配的日志"));
        QTest::mouseClick(banapig::test::requireChild<QPushButton>(page,"logEmptyAction"),Qt::LeftButton);
        QVERIFY(search->text().isEmpty()); QCOMPARE(level->currentData().toString(),QString("all"));
        QCOMPARE(proxyType->currentIndex(),0);
        controller.diagnostics()->append("wireguard","peer-source-survives-clear");
        QTest::mouseClick(pause,Qt::LeftButton); const auto frozen = logs->toPlainText(); controller.diagnostics()->append("core","level=info during-pause"); QCOMPARE(logs->toPlainText(),frozen); window.navigate(Route{ViewIds::Home}); QCoreApplication::processEvents(); window.navigate(proxyLogs); QCOMPARE(logs->toPlainText(),frozen);
        banapig::test::requireChild<QAction>(page,"clearLogView")->trigger(); QVERIFY(logs->toPlainText().isEmpty()); for (const auto& line:controller.diagnostics()->lines()) QVERIFY(!line.mid(20).startsWith("[core] "));
        QVERIFY(controller.diagnostics()->lines().join('\n').contains("peer-source-survives-clear")); QVERIFY(pause->isChecked());
        QTRY_VERIFY(empty->isVisible()); QVERIFY(empty->text().contains("已暂停")); QVERIFY(empty->toolTip().contains("已清空"));
        controller.diagnostics()->append("core","level=error new-after-clear"); QVERIFY(logs->toPlainText().isEmpty());
        QTest::mouseClick(pause,Qt::LeftButton); level->setCurrentIndex(level->findData("error")); QVERIFY(logs->toPlainText().contains("new-after-clear")); QVERIFY(!logs->toPlainText().contains("during-pause"));
        // 恢复后可回：暂停期间只写入模型的行在恢复显示时重新出现，而不是永久丢失。
        QTest::mouseClick(pause,Qt::LeftButton); QVERIFY(pause->isChecked());
        controller.diagnostics()->append("core","level=error kept-during-pause"); QVERIFY(!logs->toPlainText().contains("kept-during-pause"));
        QTest::mouseClick(pause,Qt::LeftButton); QTRY_VERIFY(logs->toPlainText().contains("kept-during-pause"));
        // 复制选中仍从日志选项菜单进入，且只把选中的一行写进剪贴板。
        auto cursor = logs->textCursor(); cursor.movePosition(QTextCursor::Start); cursor.movePosition(QTextCursor::EndOfLine,QTextCursor::KeepAnchor); logs->setTextCursor(cursor);
        QVERIFY(logs->textCursor().hasSelection());
        QAction* copy = nullptr; for (auto* action : page->findChildren<QAction*>()) if (action->text()==QStringLiteral("复制选中")) copy = action; QVERIFY(copy); QTRY_VERIFY(copy->isEnabled());
        const auto oldClipboard = QApplication::clipboard()->text(); copy->trigger(); QCOMPARE(QApplication::clipboard()->text(),logs->textCursor().selectedText()); QApplication::clipboard()->setText(oldClipboard);
        // 导出前再次记录同一条订阅信息：日志已被清空过，这里确保隐私断言面对的是真实日志行。
        controller.diagnostics()->append("core",p.source+" test-node-password");
        const auto report = data.path()+"/diagnostics.json"; controller.exportDiagnostics(report); QTRY_COMPARE(finished.size(),1); QVERIFY(finished.last()[0].toBool()); QByteArray exported; QVERIFY(readFile(report,exported).ok);
        for (const auto& privateValue : {"private-path-token","query-private","test-node-password","private-profile-name","source.yaml","subscription_info"}) QVERIFY(!exported.contains(privateValue)); QVERIFY(exported.contains("new-after-clear")); QVERIFY(QJsonDocument::fromJson(exported).object().value("logs").isArray());
        QTRY_VERIFY(QFileInfo(data.path()+"/logs/app.log").size()>0); banapig::test::requireChild<QAction>(page,"clearLogView")->trigger(); for (const auto& line:controller.diagnostics()->lines()) QVERIFY(!line.mid(20).startsWith("[core] "));
        QVERIFY(controller.diagnostics()->lines().join('\n').contains("peer-source-survives-clear")); QVERIFY(logs->toPlainText().isEmpty()); QVERIFY(QFileInfo(data.path()+"/logs/app.log").size()>0);
        // 「刚清空」是独立状态：既不是「没有匹配」，也不是「还没有日志」。
        QTRY_VERIFY(empty->isVisible()); QVERIFY(empty->text().contains("视图已清空"));
        window.navigate(Route{ViewIds::Home}); QCoreApplication::processEvents(); window.navigate(proxyLogs); QVERIFY(logs->toPlainText().isEmpty()); QVERIFY(empty->isVisible()); QVERIFY(empty->text().contains("视图已清空")); controller.diagnostics()->append("core","level=error after-clear"); QTRY_VERIFY(logs->toPlainText().contains("after-clear")); QTRY_VERIFY(!empty->isVisible());
        window.setPage(6); auto* runtimeEditor=banapig::test::openRuntimeSettings(window); QVERIFY(runtimeEditor); auto* port = runtimeEditor->findChild<QSpinBox*>("mixedPort"); const auto draft = port->value()+1; port->setValue(draft); controller.renameProfile(p.id,"Renamed"); QTRY_COMPARE(finished.size(),2); QCOMPARE(port->value(),draft); QCOMPARE(controller.settings().mixedPort,settings.mixedPort);
        QSignalSpy exited(&controller,&AppController::exitReady); controller.requestExit(); QTRY_COMPARE(exited.size(),1);
    }
    void profilePolicyDialogPersistsOnlyOnSave() {
        QTemporaryDir data; ProfileStore store(data.path(), createPlatformServices()); QVERIFY(store.load().result.ok);
        Settings settings; settings.startCore = false; Profile profile; profile.id = newId(); profile.candidate = newId(); profile.name = "用量示例"; profile.sourceType = "url"; profile.source = "https://example.invalid/config";
        profile.subscriptionInfo = {{"upload","1024"},{"download","2048"},{"total","8192"},{"expire","2000000000"},{"observed_at","2026-10-13T12:00:00Z"}};
        QVERIFY(store.save(settings, {profile}).ok); AppController controller(data.path(), true); QSignalSpy init(&controller, &AppController::initialized), finished(&controller, &AppController::operationFinished);
        controller.initialize(); QTRY_COMPARE(init.size(), 1); MainWindow window(&controller); window.show(); window.setPage(1); auto* list = window.findChild<QListView*>("proxyProfileList"); QVERIFY(list); QTRY_COMPARE(list->model()->rowCount(), 1);
        const auto openSource=[&] {
            const auto index=list->model()->index(0,0);
            QTest::mouseClick(qobject_cast<ProfileCardWidget*>(list->indexWidget(index))->button(ProfileCardWidget::Action::Menu),Qt::LeftButton);
            auto* menu=window.findChild<QMenu*>("profileContextMenu"); QVERIFY(menu);
            menu->hide(); menu->actions().at(1)->trigger();
        };
        openSource();
        QCoreApplication::processEvents();
        QPointer<QDialog> dialog = window.findChild<QDialog*>("profilePolicyDialog"); QVERIFY(dialog);
        // 下载策略包含自动判断，且自定义时才显示主机与端口。
        {
            auto* route = dialog->findChild<QComboBox*>("downloadRoute"); QVERIFY(route); QCOMPARE(route->count(), 5);
            QVERIFY2(!route->accessibleName().isEmpty(), "下载路径下拉必须能从可见标签之外得到名字");
            route->setCurrentIndex(route->findData("custom")); QCOMPARE(route->currentData().toString(), QString("custom"));
            auto* host = dialog->findChild<QLineEdit*>("downloadProxyHost");
            auto* port = dialog->findChild<QSpinBox*>("downloadProxyPort");
            QVERIFY(host && port); QVERIFY(host->isVisible() && port->isVisible());
            // P5：主机与端口各自有标签，端口不再是无标签的裸数值框；两者都有读屏名字。
            QCOMPARE(host->accessibleName(), QString("下载代理主机"));
            QCOMPARE(port->accessibleName(), QString("下载代理端口"));
            QVERIFY2(!port->toolTip().isEmpty(), "端口需要范围/用途提示");
            QVERIFY2(!host->placeholderText().isEmpty(), "主机需要输入示例");
            auto* policyForm = qobject_cast<QFormLayout*>(host->parentWidget()->layout()); QVERIFY(policyForm);
            QStringList policyRowLabels;
            for (int row = 0; row < policyForm->rowCount(); ++row)
                if (auto* item = policyForm->itemAt(row, QFormLayout::LabelRole))
                    if (auto* label = qobject_cast<QLabel*>(item->widget())) policyRowLabels << label->text();
            QVERIFY2(policyRowLabels.contains("代理主机"), qPrintable(policyRowLabels.join(",")));
            QVERIFY2(policyRowLabels.contains("代理端口"), qPrintable(policyRowLabels.join(",")));
            route->setCurrentIndex(1);
        }
        auto* automatic = dialog->findChild<QCheckBox*>("profileAutoUpdate"); auto* hours = dialog->findChild<QSpinBox*>("profileUpdateHours"); QVERIFY(!automatic->isChecked()); QVERIFY(!hours->isEnabled()); automatic->setChecked(true); hours->setValue(3);
        banapig::test::requireChild<QComboBox>( dialog,"downloadRoute")->setCurrentIndex(banapig::test::requireChild<QComboBox>( dialog,"downloadRoute")->findData("core")); banapig::test::requireChild<QLineEdit>( dialog,"downloadUserAgent")->setText("Cancelled-Agent/1");
        QTimer::singleShot(0,[] { if (auto* box=qobject_cast<QMessageBox*>(QApplication::activeModalWidget())) box->button(QMessageBox::Yes)->click(); }); dialog->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Cancel)->click(); QTRY_VERIFY(dialog.isNull()); QCOMPARE(finished.size(), 0); QVERIFY(!controller.profiles()[0].autoUpdate); QCOMPARE(controller.profiles()[0].download.route, QString("direct")); QVERIFY(controller.profiles()[0].download.userAgent.isEmpty());
        QTRY_VERIFY(list->isVisible()); openSource();
        dialog = window.findChild<QDialog*>("profilePolicyDialog"); QVERIFY(dialog); automatic = dialog->findChild<QCheckBox*>("profileAutoUpdate"); hours = dialog->findChild<QSpinBox*>("profileUpdateHours"); automatic->setChecked(true); hours->setValue(3);
        banapig::test::requireChild<QComboBox>( dialog,"downloadRoute")->setCurrentIndex(banapig::test::requireChild<QComboBox>( dialog,"downloadRoute")->findData("core")); banapig::test::requireChild<QLineEdit>( dialog,"downloadUserAgent")->setText("Saved-Agent/1"); banapig::test::requireChild<QSpinBox>( dialog,"downloadTimeout")->setValue(45);
        const auto screenshots = qEnvironmentVariable("BANAPIG_UI_SCREENSHOTS"); if (!screenshots.isEmpty()) { QDir().mkpath(screenshots); dialog->window()->grab().save(screenshots+"/profile-policy.png"); }
        dialog->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Save)->click(); QTRY_COMPARE(finished.size(), 1); QVERIFY(finished.last()[0].toBool()); QVERIFY(controller.profiles()[0].autoUpdate); QCOMPARE(controller.profiles()[0].updateIntervalHours, 3);
        const auto loaded = store.load(); QVERIFY(loaded.result.ok); QVERIFY(loaded.profiles[0].autoUpdate); QCOMPARE(loaded.profiles[0].subscriptionInfo, profile.subscriptionInfo); QCOMPARE(loaded.profiles[0].download.route, QString("core")); QCOMPARE(loaded.profiles[0].download.userAgent, QString("Saved-Agent/1")); QCOMPARE(loaded.profiles[0].download.timeoutSeconds, 45);
        QSignalSpy exited(&controller, &AppController::exitReady); controller.requestExit(); QTRY_COMPARE(exited.size(), 1);
    }
    void providerAndCompatibilityDialogsRespectVersions() {
        QTemporaryDir data; ProfileStore store(data.path(), createPlatformServices()); QVERIFY(store.load().result.ok); Settings settings; settings.startCore = false;
        Profile profile; profile.id = newId(); profile.name = "Provider"; profile.sourceType = "file"; profile.download.route = "core";
        const QByteArray source = "proxy-providers: {nodes: {type: http, url: 'https://example.invalid/nodes?token=hidden'}}\nproxy-groups: [{name: Test, type: select, use: [nodes]}]\nrules: [\"MATCH,Test\"]\n";
        auto prepared = store.prepare(profile, source, settings, 19090, QString(64, 'a')); QVERIFY(prepared.result.ok); const auto provider = prepared.result.data.value("providers").toArray()[0].toObject(); const QByteArray payload = "proxies: [{name: Sample, type: http, server: example.test, port: 443}]\n";
        QVERIFY(writeAtomic(prepared.workPath + '/' + provider.value("path").toString(), payload).ok); QVERIFY(store.recordProviderSnapshot(prepared.workPath, provider, payload).ok); QVERIFY(store.save(settings, {prepared.profile}).ok);
        AppController controller(data.path(), true); QSignalSpy initialized(&controller, &AppController::initialized), finished(&controller, &AppController::operationFinished); controller.initialize(); QTRY_COMPARE(initialized.size(), 1);
        MainWindow window(&controller); window.resize(840,560); window.show(); window.setPage(1);
        auto* list = window.findChild<QListView*>("proxyProfileList"); QVERIFY(list); QTRY_COMPARE(list->model()->rowCount(), 1);
        QTest::mouseClick(qobject_cast<ProfileCardWidget*>(list->indexWidget(list->model()->index(0,0)))->button(ProfileCardWidget::Action::Menu),Qt::LeftButton);
        auto* menu=window.findChild<QMenu*>("profileContextMenu"); QVERIFY(menu); menu->hide(); menu->actions().first()->trigger();
        QPointer<ProfileTaskWindow> nodes=window.findChild<ProfileTaskWindow*>();QVERIFY(nodes);nodes->close();QTRY_VERIFY(nodes.isNull());
        banapig::test::requireChild<QAction>( menu,"profileCompatibilityAction")->trigger();
        auto* report = window.findChild<QPlainTextEdit*>("compatibilityReport"); QVERIFY(report); QTRY_VERIFY(report->toPlainText().contains("静态兼容检查通过")); QVERIFY(!report->toPlainText().contains("token=hidden")); banapig::test::requireChild<QDialog>(&window,"profileCompatibilityTask")->close();
        QTRY_VERIFY(!visibleProfileWorkspace(window));
        banapig::test::requireChild<QAction>(menu,"profileProvidersAction")->trigger(); QPointer<QDialog> dialog = window.findChild<QDialog*>("providersDialog"); QTRY_VERIFY(dialog); auto* table = dialog->findChild<QTableWidget*>("providersTable"); QTRY_COMPARE(table->rowCount(), 1); QCOMPARE(table->item(0,2)->text(), QString("1")); table->selectRow(0);
        auto* scope=dialog->findChild<QComboBox*>("providerScope");QVERIFY(scope);auto* refresh = dialog->findChild<QPushButton*>("refreshProvider");QTRY_VERIFY(refresh->isEnabled());
        {
            const auto restore=qScopeGuard([]{Translation::instance().setLanguage("zh_CN");});
            const auto identity=QPersistentModelIndex(table->model()->index(0,0));auto* cell=table->item(0,0);const auto version=controller.profiles()[0].candidate;
            QSignalSpy resets(table->model(),&QAbstractItemModel::modelReset),inserted(table->model(),&QAbstractItemModel::rowsInserted),commands(&controller,&AppController::operationStarted);
            QVERIFY(Translation::instance().setLanguage("en"));QCoreApplication::processEvents();QCoreApplication::processEvents();
            QCOMPARE(table->item(0,4)->text(),QString("Frozen"));QTest::qWait(50);QCOMPARE(scope->currentData().toString(),QString());QCOMPARE(table->item(0,0),cell);QVERIFY(identity.isValid());QVERIFY(table->selectionModel()->isSelected(identity));
            const auto shots=qEnvironmentVariable("BANAPIG_UI_SCREENSHOTS");if(!shots.isEmpty()){QVERIFY(QDir().mkpath(shots));QVERIFY(dialog->window()->grab().save(shots+"/components-providers-en.png"));}
            QVERIFY(Translation::instance().setLanguage("zh_CN"));QCoreApplication::processEvents();QCoreApplication::processEvents();QCOMPARE(table->item(0,4)->text(),QString("已冻结"));QCOMPARE(table->item(0,0),cell);
            QCOMPARE(controller.profiles()[0].candidate,version);QCOMPARE(resets.size(),0);QCOMPARE(inserted.size(),0);QCOMPARE(commands.size(),0);QCOMPARE(table->rowCount(),1);
        }
        scope->setCurrentIndex(scope->findData("rule-providers"));QVERIFY(table->isRowHidden(0));QVERIFY(!refresh->isEnabled());QVERIFY(!banapig::test::requireChild<QPushButton>(dialog,"refreshAllProviders")->isEnabled());
        scope->setCurrentIndex(0);QVERIFY(!table->isRowHidden(0));QTRY_VERIFY(refresh->isEnabled()); refresh->click(); QTRY_COMPARE(finished.size(),1); QVERIFY(!finished[0][0].toBool()); QCOMPARE(controller.profiles()[0].candidate, prepared.version);
        dialog->close(); QTRY_VERIFY(dialog.isNull()); QTRY_VERIFY(!visibleProfileWorkspace(window)); banapig::test::requireChild<QAction>(menu,"profileProvidersAction")->trigger(); dialog = window.findChild<QDialog*>("providersDialog"); QTRY_VERIFY(dialog); dialog->close(); QTRY_VERIFY(dialog.isNull());
        QSignalSpy exited(&controller,&AppController::exitReady); controller.requestExit(); QTRY_COMPARE(exited.size(),1);
    }
    void trayQuickSubscriptionsKeepCurrentAndBoundMenu() {
        QTemporaryDir data; ProfileStore store(data.path(),createPlatformServices()); QVERIFY(store.load().result.ok);
        Settings settings; settings.startCore=false; settings.desiredProxy=false;
        QList<Profile> profiles;
        for (int index=0;index<7;++index) {
            Profile profile; profile.id=newId(); profile.name=QString("配置 %1").arg(index); profile.sourceType="file";
            profile.source=data.path()+QString("/source-%1.yaml").arg(index);
            const QByteArray source="proxies: []\nproxy-groups: []\nrules: [\"MATCH,DIRECT\"]\n";
            QVERIFY(writeAtomic(profile.source,source).ok);
            const auto prepared=store.prepare(profile,source,settings,19090,QString(64,'a')); QVERIFY(prepared.result.ok);
            profiles.append(prepared.profile);
        }
        settings.activeProfile=profiles.last().id; QVERIFY(store.save(settings,profiles).ok);
        AppController controller(data.path(),true); QSignalSpy initialized(&controller,&AppController::initialized);
        controller.initialize(); QTRY_COMPARE(initialized.size(),1);
        TrayController tray(&controller); tray.measureMenuPreparation();
        auto* root=tray.findChild<QSystemTrayIcon*>()->contextMenu(); QVERIFY(root);
        QMenu* subscriptions=nullptr; for (auto* menu:root->findChildren<QMenu*>()) if (menu->title()=="配置") subscriptions=menu;
        QVERIFY(subscriptions); int quick=0; bool current=false;
        for (auto* action:subscriptions->actions()) if (action->isCheckable()) { ++quick; if (action->isChecked()&&action->text()==profiles.last().name) current=true; }
        QCOMPARE(quick,5); QVERIFY(current);
        QVERIFY(subscriptions->actions().last()->text().contains("配置页"));
        const auto actions=subscriptions->actions();QSignalSpy operations(&controller,&AppController::operationFinished);
        QVERIFY(Translation::instance().setLanguage("en"));QTRY_COMPARE(subscriptions->title(),QString("Profiles"));
        QCOMPARE(subscriptions->actions(),actions);QCOMPARE(operations.count(),0);
        for(auto* action:subscriptions->actions())if(action->isChecked())QCOMPARE(action->text(),profiles.last().name);
        QVERIFY(Translation::instance().setLanguage("zh_CN"));QTRY_COMPARE(subscriptions->title(),QString::fromUtf8("配置"));QCOMPARE(operations.count(),0);
        QSignalSpy exited(&controller,&AppController::exitReady); controller.requestExit(); QTRY_COMPARE(exited.size(),1);
    }
    void trayGroupDwellCacheAndSelection() {
        const auto restoreLanguage=qScopeGuard([]{Translation::instance().setLanguage("zh_CN");});
        QTemporaryDir data; MockHttp proxy; QVERIFY(listenIsolated(proxy)); int responseDelay=60;
        proxy.handler=[&](const QByteArray& request) { if (request.startsWith("CONNECT")) { HttpResponse response; response.tunnel=true; return response; } return HttpResponse{204,{},responseDelay}; };
        const auto requests=[&] { int count=0; for (const auto& request:proxy.requests) if (request.startsWith("HEAD")) ++count; return count; };
        ProfileStore store(data.path(),createPlatformServices()); QVERIFY(store.load().result.ok); Settings settings; settings.startCore=false; settings.desiredProxy=false; settings.corePath=QString(BANAPIG_SOURCE_DIR)+"/cores/mihomo.exe"; settings.testUrl="http://example.invalid/ping";
        settings.mixedPort=isolatedListenerPort(); QVERIFY(settings.mixedPort>0); QVERIFY(store.save(settings,{}).ok);
        QByteArray yaml="proxies:\n"; for (const auto& name:QStringList{"n1","n2","n3","n4","other"}) yaml+=QString("  - {name: %1, type: http, server: 127.0.0.1, port: %2}\n").arg(name).arg(proxy.serverPort()).toUtf8();
        yaml+="  - {name: bad, type: http, server: 127.0.0.1, port: 9}\nproxy-groups:\n  - {name: A, type: select, proxies: [n1, n2, n3, n4, bad, DIRECT, REJECT]}\n  - {name: B, type: select, proxies: [other]}\nrules: [\"MATCH,DIRECT\"]\n";
        const auto file=data.path()+"/tray.yaml"; QVERIFY(writeAtomic(file,yaml).ok); AppController controller(data.path(),true); QSignalSpy init(&controller,&AppController::initialized),finished(&controller,&AppController::operationFinished),delays(&controller,&AppController::nodeDelay); controller.initialize(); QTRY_COMPARE(init.size(),1); controller.importFile("Tray",file); QTRY_COMPARE(finished.size(),1); QVERIFY2(finished.last()[0].toBool(),qUtf8Printable(finished.last()[1].toString())); controller.activateProfile(controller.profiles().first().id); QTRY_COMPARE_WITH_TIMEOUT(finished.size(),2,15000); QVERIFY2(finished.last()[0].toBool(),qUtf8Printable(finished.last()[1].toString()));
        QTRY_VERIFY(controller.state().ready && controller.proxies().contains("A")); TrayController tray(&controller); tray.measureMenuPreparation(); auto* root=tray.findChild<QSystemTrayIcon*>()->contextMenu(); QMenu* group=nullptr; int quickGroups=0; for (auto* menu:root->findChildren<QMenu*>()) if (!menu->property("groupName").toString().isEmpty()) { ++quickGroups; if (menu->property("groupName").toString()=="A") group=menu; } QVERIFY(group); int expectedGroups=0; for (const auto& value:controller.proxies()) if (value.toObject().value("all").isArray()) ++expectedGroups; QCOMPARE(quickGroups,expectedGroups);
        group->popup(QPoint(100,100)); QTRY_VERIFY(group->isVisible()); int quickMembers=0; for (auto* action:group->actions()) if (!action->property("memberName").toString().isEmpty()) ++quickMembers; QCOMPARE(quickMembers,6); auto* all=group->findChild<QMenu*>("trayAllNodes"); QVERIFY(all); all->popup(QPoint(200,200)); QTRY_VERIFY(all->isVisible()); int allMembers=0; for (auto* action:all->actions()) if (!action->property("memberName").toString().isEmpty()) ++allMembers; QCOMPARE(allMembers,controller.proxies().value("A").toObject().value("all").toArray().size()); all->hide(); group->hide(); QTest::qWait(340); QCOMPARE(requests(),0); QCOMPARE(delays.size(),0);
        const auto pid=controller.coreProcessId(); const auto member=controller.proxies().value("A").toObject().value("now").toString(); group->popup(QPoint(100,100)); QTRY_VERIFY_WITH_TIMEOUT(delays.size()==5,2500); QVERIFY(!controller.state().busy); QCOMPARE(requests(),4); QCOMPARE(controller.coreProcessId(),pid); QCOMPARE(controller.proxies().value("A").toObject().value("now").toString(),member); QCOMPARE(finished.size(),2);
        QVERIFY(controller.trayNodeDelay("n1").value("delay").toInt()>0); QVERIFY(controller.trayNodeDelay("bad").value("known").toBool()); QCOMPARE(controller.trayNodeDelay("bad").value("delay").toInt(),-1); QVERIFY(!controller.trayNodeDelay("other").value("known").toBool());
        QAction* node=nullptr; for (auto* action:group->actions()) if (action->property("memberName").toString()=="n1") node=action; QVERIFY(node && node->isEnabled()); QVERIFY(node->text().contains(" ms")); QVERIFY(!node->icon().isNull());
        const auto existingActions=group->actions();group->setActiveAction(node);const int requestsBeforeLanguage=requests();
        QVERIFY(Translation::instance().setLanguage("en"));
        QTRY_COMPARE(group->findChild<QAction*>("trayRetestGroup")->text(),QString("Retest this group"));
        QCOMPARE(group->actions(),existingActions);QCOMPARE(group->activeAction(),node);QVERIFY(group->isVisible());QCOMPARE(requests(),requestsBeforeLanguage);QCOMPARE(finished.size(),2);QCOMPARE(delays.size(),5);
        for(auto* action:group->actions())if(action->property("memberName").toString()=="bad")QVERIFY(action->text().contains("Failed"));
        if(const auto out=qEnvironmentVariable("BANAPIG_UI_SCREENSHOTS");!out.isEmpty()){QDir().mkpath(out);QVERIFY(group->grab().save(out+"/tray-group-en.png"));}
        QVERIFY(Translation::instance().setLanguage("zh_CN"));QTRY_COMPARE(group->findChild<QAction*>("trayRetestGroup")->text(),QString::fromUtf8("重测本组延迟"));QCOMPARE(requests(),requestsBeforeLanguage);
        const auto output=qEnvironmentVariable("BANAPIG_UI_SCREENSHOTS"); if (!output.isEmpty()) { QDir().mkpath(output); QVERIFY(group->grab().save(output+"/tray-group-delays.png")); }
        group->hide(); group->popup(QPoint(100,100)); QTest::qWait(340); QCOMPARE(requests(),4); QCOMPARE(delays.size(),5);
        auto* automatic=root->findChild<QAction*>("trayAutoTestGroups"); QVERIFY(automatic); automatic->setChecked(false); group->hide(); group->popup(QPoint(100,100)); QTest::qWait(340); QCOMPARE(requests(),4);
        responseDelay=1000; auto* retest=group->findChild<QAction*>("trayRetestGroup"); QVERIFY(retest && retest->isEnabled()); group->setActiveAction(retest); QTest::keyClick(group,Qt::Key_Return); QVERIFY(group->isVisible()); QVERIFY(!controller.state().busy); QTRY_VERIFY_WITH_TIMEOUT(requests()==7,1000); QVERIFY(controller.trayNodeDelay("n1").value("pending").toBool());
        QVERIFY(Translation::instance().setLanguage("en"));QTRY_COMPARE(retest->text(),QString("Retest this group"));QVERIFY(controller.trayNodeDelay("n1").value("pending").toBool());QCOMPARE(requests(),7);QCOMPARE(finished.size(),2);QCOMPARE(group->activeAction(),retest);
        QVERIFY(Translation::instance().setLanguage("zh_CN"));QTRY_COMPARE(retest->text(),QString::fromUtf8("重测本组延迟"));QVERIFY(controller.trayNodeDelay("n1").value("pending").toBool());
        controller.selectMember("A","REJECT"); QTRY_COMPARE_WITH_TIMEOUT(finished.size(),3,3000); QVERIFY(finished.last()[0].toBool()); QCOMPARE(controller.proxies().value("A").toObject().value("now").toString(),QString("REJECT")); QVERIFY(!controller.trayNodeDelay("n1").value("pending").toBool()); QVERIFY(!controller.trayNodeDelay("n1").value("known").toBool()); group->hide(); QTest::qWait(100); QCOMPARE(delays.size(),5); QCOMPARE(requests(),7);
        automatic->setChecked(true); group->popup(QPoint(100,100)); QTRY_VERIFY_WITH_TIMEOUT(requests()==10,1000); group->hide(); const auto before=delays.size(); QTest::qWait(100); QCOMPARE(delays.size(),before); QVERIFY(!controller.trayNodeDelay("n1").value("pending").toBool()); QVERIFY(controller.state().ready);
        QPointer<QMenu> oldGroup=group; tray.measureMenuPreparation(); QVERIFY(oldGroup.isNull()); const auto count=root->findChildren<QMenu*>().size(); for (int i=0;i<10;++i) tray.measureMenuPreparation(); QCOMPARE(root->findChildren<QMenu*>().size(),count);
        // 首页主动整组测速与托盘悬停测速有不同生命周期：切换当前
        // 成员应保留正在运行的只读请求，并由原组结果继续更新。
        responseDelay=1200;
        MainWindow window(&controller); window.resize(900,600); window.show();
        window.restoreNodeBookmark({{"profile",controller.state().activeProfile},{"group","A"}});
        auto* homeTest=window.findChild<QAction*>("homeConnectivityTest"); QVERIFY(homeTest && homeTest->isEnabled());
        homeTest->trigger(); QVERIFY(controller.homeGroupTestStatus().value("running").toBool());
        const int beforeSwitch=finished.size(); controller.selectMember("A","n1");
        QTRY_COMPARE_WITH_TIMEOUT(finished.size(),beforeSwitch+1,3000);
        QVERIFY(finished.last()[0].toBool());
        QTRY_VERIFY_WITH_TIMEOUT(!controller.homeGroupTestStatus().value("running").toBool(),4000);
        const auto status=controller.homeGroupTestStatus();
        QCOMPARE(status.value("completed").toInt(),status.value("total").toInt());
        QVERIFY(!status.value("cancelled").toBool());
        homeTest->trigger();
        QVERIFY(controller.homeGroupTestStatus().value("running").toBool());
        auto* cancel=window.findChild<QToolButton*>("nodeTestButton");
        QVERIFY(cancel&&cancel->isEnabled());
        cancel->click();
        QTRY_VERIFY(controller.homeGroupTestStatus().value("cancelled").toBool());
        QSignalSpy testEnded(&controller,&AppController::nodeTestsFinished);
        responseDelay=40;
        const int beforeSingle=delays.size();
        controller.testNodes({"n1"},"A");
        QTRY_COMPARE(testEnded.size(),1);
        QVERIFY(!testEnded.last().at(0).toBool());
        QTRY_VERIFY(delays.size()>beforeSingle);
        QCOMPARE(delays.last().at(0).toString(),QString("n1"));
        QVERIFY(delays.last().at(1).toInt()>0);

        responseDelay=1200;
        controller.testNodes({"n2"},"A");
        QVERIFY(controller.testingNodes());
        cancel->click();
        QTRY_COMPARE(testEnded.size(),2);
        QVERIFY(testEnded.last().at(0).toBool());

        responseDelay=6500;
        controller.testNodes({"n3"},"A");
        QTRY_COMPARE_WITH_TIMEOUT(testEnded.size(),3,8500);
        QVERIFY(!testEnded.last().at(0).toBool());
        QCOMPARE(delays.last().at(0).toString(),QString("n3"));
        QCOMPARE(delays.last().at(1).toInt(),-1);
        QCOMPARE(delays.last().at(2).toString(),QCoreApplication::translate("GroupDelayTests","Test target timed out. Try another node or test URL."));
        QVERIFY(controller.state().ready);
        QVERIFY(!window.findChild<QLabel*>("homeControlMeta"));
        window.hide();
        QSignalSpy exited(&controller,&AppController::exitReady); controller.requestExit(); QTRY_COMPARE(exited.size(),1);
    }
    void trayAppearancePriorityAndResources() {
        const auto state = [](CoreState core, ProxyState proxy, QString mode = "rule", bool ready = true, bool exiting = false) { AppState value; value.core = core; value.proxy = proxy; value.mode = mode; value.ready = ready; value.exiting = exiting; return value; };
        const QList<QPair<AppState, QString>> cases{
            {state(CoreState::Stopped, ProxyState::Disabled, "rule", false), "idle"},
            {state(CoreState::Starting, ProxyState::Owned, "rule", false), "working"},
            {state(CoreState::Stopping, ProxyState::Owned), "working"},
            {state(CoreState::Failed, ProxyState::Unknown), "attention"},
            {state(CoreState::Running, ProxyState::Owned, "rule", false), "attention"},
            {state(CoreState::Running, ProxyState::Unknown), "checking"},
            {state(CoreState::Running, ProxyState::Owned, "unexpected"), "checking"},
            {state(CoreState::Failed, ProxyState::Owned, "rule", false, true), "working"},
            {state(CoreState::Running, ProxyState::Owned, "rule"), "rule"},
            {state(CoreState::Running, ProxyState::Owned, "global"), "global"},
            {state(CoreState::Running, ProxyState::Owned, "direct"), "direct"},
            {state(CoreState::Running, ProxyState::Disabled, "rule"), "ready-rule"},
            {state(CoreState::Running, ProxyState::Disabled, "global"), "ready-global"},
            {state(CoreState::Running, ProxyState::Disabled, "direct"), "ready-direct"},
            {state(CoreState::Running, ProxyState::External, "rule"), "external-rule"},
            {state(CoreState::Running, ProxyState::External, "global"), "external-global"},
            {state(CoreState::Running, ProxyState::External, "direct"), "external-direct"}
        };
        QHash<QString, QImage> images;
        for (const auto& item : cases) {
            QCOMPARE(TrayController::appearance(item.first), item.second);
            const auto icon = TrayController::statusIcon(item.first); QVERIFY(!icon.isNull());
            QCOMPARE(icon.cacheKey(), TrayController::statusIcon(item.first).cacheKey());
            auto busy = item.first; busy.busy = !busy.busy; QCOMPARE(TrayController::appearance(busy), item.second);
            const auto image = icon.pixmap(16, 16).toImage(); QVERIFY(!image.isNull()); QVERIFY(!icon.pixmap(24, 24).isNull()); QVERIFY(!icon.pixmap(32, 32).isNull());
            if (!images.contains(item.second)) { for (const auto& previous : images) QVERIFY(previous != image); images.insert(item.second, image); }
        }

        QCOMPARE(images.size(), 13);
        QCOMPARE(images.value("idle"),TrayController::icon().pixmap(16,16).toImage());
        const QRect sharedMark(0,0,8,8);
        for (auto it=images.cbegin(); it!=images.cend(); ++it)
            if (it.key()!="idle") QCOMPARE(it.value().copy(sharedMark),images.value("rule").copy(sharedMark));
        QVERIFY(TrayController::statusTooltip(state(CoreState::Running, ProxyState::Disabled, "global"),Settings()).contains("未开启"));
        QVERIFY(TrayController::statusTooltip(state(CoreState::Running, ProxyState::External, "direct"),Settings()).contains("其他代理已开启"));
        QVERIFY(TrayController::statusTooltip(state(CoreState::Running, ProxyState::Owned),Settings()).contains("规则模式"));
    }

    // U1 判别性要求：TUN 接管与系统代理接管必须给出不同的托盘表现。
    // 改动前两者都返回 state.mode，因此本用例在修复前必须失败。
    void trayDistinguishesTunFromSystemProxy() {
        AppState proxy; proxy.core = CoreState::Running; proxy.ready = true;
        proxy.mode = "rule"; proxy.proxy = ProxyState::Owned;
        AppState tun = proxy; tun.proxy = ProxyState::Disabled; tun.tunObserved = true;
        AppState both = proxy; both.tunObserved = true;
        const auto proxyKey = TrayController::appearance(proxy);
        const auto tunKey = TrayController::appearance(tun);
        const auto bothKey = TrayController::appearance(both);
        QVERIFY2(proxyKey != tunKey, qPrintable(proxyKey + " vs " + tunKey));
        QVERIFY2(tunKey != bothKey, qPrintable(tunKey + " vs " + bothKey));
        QVERIFY(TrayController::statusIcon(tun).pixmap(16, 16).toImage() !=
                TrayController::statusIcon(proxy).pixmap(16, 16).toImage());
    }
    void lightweightLifecycleAndQuickReopen() {
        QApplication::setQuitOnLastWindowClosed(false);
        QTemporaryDir data; AppController controller(data.path(), true); QSignalSpy initialized(&controller, &AppController::initialized); controller.initialize(); QTRY_COMPARE(initialized.count(), 1);
        QSignalSpy finished(&controller, &AppController::operationFinished); QSignalSpy exit(&controller, &AppController::exitReady);
        GuiHost host(&controller, true);
        struct Reenter final : QObject {
            GuiHost* host; bool invoked=false; QStringList unexpectedShows; QList<QSize> mainShowSizes;
            explicit Reenter(GuiHost* value) : host(value) {}
            bool eventFilter(QObject* object,QEvent* event) override {
                if (event->type()==QEvent::Show) {
                    if (auto* widget=qobject_cast<QWidget*>(object); widget && widget->isWindow()) {
                        if (widget==host->window()) mainShowSizes.append(widget->size());
                        else unexpectedShows.append(QString("%1:%2:%3x%4").arg(widget->metaObject()->className(),widget->objectName()).arg(widget->width()).arg(widget->height()));
                    }
                }
                if (!invoked && event->type()==QEvent::ChildAdded && dynamic_cast<MainWindow*>(object)) {
                    invoked=true; host->show();
                }
                return false;
            }
        } reenter(&host);
        qApp->installEventFilter(&reenter); host.show(6); qApp->removeEventFilter(&reenter);
        QVERIFY(reenter.invoked);
        QCOMPARE(reenter.unexpectedShows.size(),1);
        QVERIFY(reenter.unexpectedShows.first().startsWith("QDialog:settingsWindow:"));
        QVERIFY(banapig::test::requireChild<QDialog>(host.window(),"settingsWindow")->isVisible());
        int windows=0; for (auto* widget:QApplication::topLevelWidgets()) if (dynamic_cast<MainWindow*>(widget)) ++windows;
        QCOMPARE(windows,1);
        TrayController tray(&controller); auto* icon=tray.findChild<QSystemTrayIcon*>(); QVERIFY(icon);
        QSignalSpy shows(&tray,&TrayController::showWindow);
        connect(&tray,&TrayController::showWindow,&host,[&host] { host.show(); });
        auto* existing=host.window();
        icon->activated(QSystemTrayIcon::Trigger); icon->activated(QSystemTrayIcon::DoubleClick); icon->activated(QSystemTrayIcon::Trigger);
        QTest::qWait(QApplication::doubleClickInterval()+40); QCOMPARE(shows.size(),1); QCOMPARE(host.window(),existing);
        auto* light = host.window()->findChild<QCheckBox*>("lightweightMode"); QVERIFY(light->isChecked());
        host.window()->setMemberView(1); QPointer<MainWindow> old = host.window(); QList<QPointer<QObject>> resources; for (auto* object : old->findChildren<QObject*>()) resources.append(object); QVERIFY(resources.size() > 100);
        const auto available=old->screen()->availableGeometry().size();
        old->resize(qMax(old->minimumWidth(),qMin(1100,available.width()-80)),qMax(old->minimumHeight(),qMin(760,available.height()-80)));
        const QSize restoredSize=old->size();
        reenter.mainShowSizes.clear(); reenter.unexpectedShows.clear(); qApp->installEventFilter(&reenter);
        old->close(); host.show(4); QTRY_VERIFY(old.isNull()); QTRY_VERIFY(host.window() && host.window()->isVisible());
        qApp->removeEventFilter(&reenter);
        QVERIFY2(reenter.unexpectedShows.isEmpty(),qPrintable(reenter.unexpectedShows.join("; ")));
        QCOMPARE(reenter.mainShowSizes.size(),1); QCOMPARE(reenter.mainShowSizes.first(),restoredSize);
        QCOMPARE(host.window()->page(), 4); QCOMPARE(exit.count(), 0);
        for (const auto& resource : resources) QVERIFY(resource.isNull()); QCOMPARE(host.window()->memberView(),1);
        for (int i = 0; i < 6; ++i) { QPointer<MainWindow> previous = host.window(); previous->close(); QTRY_VERIFY(previous.isNull()); QVERIFY(!host.window()); QVERIFY(!controller.connectionsVisible()); host.show(i % 7); QVERIFY(host.window()); }
        auto settings = controller.settings(); settings.lightweight = false; controller.updateSettings(settings); QTRY_COMPARE(finished.count(), 1); QVERIFY(finished.last()[0].toBool());
        QPointer<MainWindow> retained = host.window(); retained->close(); QVERIFY(retained); QVERIFY(!retained->isVisible()); host.show(); QCOMPARE(host.window(), retained.data()); QVERIFY(retained->isVisible());
        settings.lightweight = true; controller.updateSettings(settings); QTRY_COMPARE(finished.count(), 2); QVERIFY(finished.last()[0].toBool());
        host.showSettingsTask("network"); QVERIFY(banapig::test::openRuntimeSettings(*retained)); auto* port = retained->findChild<QSpinBox*>("mixedPort"); port->setValue(port->value() + 1);
        QTimer::singleShot(0, [] { auto* dialog = qobject_cast<QMessageBox*>(QApplication::activeModalWidget()); if (dialog) dialog->button(QMessageBox::No)->click(); });
        retained->close(); QVERIFY(retained); QVERIFY(retained->isVisible());
        QTimer::singleShot(0, [] { auto* dialog = qobject_cast<QMessageBox*>(QApplication::activeModalWidget()); if (dialog) dialog->button(QMessageBox::Yes)->click(); });
        retained->close(); QTRY_VERIFY(retained.isNull()); QCOMPARE(exit.count(), 0);
        ProfileStore persisted(data.path(), createPlatformServices()); const auto loaded = persisted.load(); QVERIFY(loaded.result.ok); QVERIFY(loaded.settings.lightweight); QCOMPARE(loaded.settings.mixedPort, settings.mixedPort);
        GuiHost noTray(&controller, false); noTray.show(); noTray.window()->close(); QTRY_COMPARE(exit.count(), 1);
    }
    void providerToolbarWrapsInsideOneScrollingTask() {
        const auto restore=qScopeGuard([]{UiTheme::setPreferences("system",100);});
        QTemporaryDir data;QVERIFY(seedDashboardFixture(data.path()));AppController controller(data.path(),true);QSignalSpy init(&controller,&AppController::initialized);controller.initialize();QTRY_COMPARE(init.size(),1);
        MainWindow window(&controller);window.resize(1040,720);window.show();window.navigate(Route{ViewIds::Profiles});
        auto* list=window.findChild<QListView*>("proxyProfileList");QVERIFY(list);QTRY_COMPARE(list->model()->rowCount(),1);
        for(int scale:{100,120}){
            UiTheme::setPreferences("light",scale);auto* card=qobject_cast<ProfileCardWidget*>(list->indexWidget(list->model()->index(0,0)));QVERIFY(card);card->button(ProfileCardWidget::Action::Menu)->click();
            auto* menu=window.findChild<QMenu*>("profileContextMenu");QVERIFY(menu);menu->hide();banapig::test::requireChild<QAction>(menu,"profileProvidersAction")->trigger();
            QPointer<ProfileTaskWindow> host=window.findChild<ProfileTaskWindow*>();QVERIFY(host);host->resize(560,480);QCoreApplication::processEvents();
            auto* dialog=host->findChild<QDialog*>("providersDialog");QVERIFY(dialog);auto* toolbar=dialog->findChild<QWidget*>("providerToolbar");auto* table=dialog->findChild<QTableWidget*>("providersTable");QVERIFY(toolbar&&table);
            QVERIFY(dialog->windowTitle().contains("规则源与节点源"));for(auto* parent=table->parentWidget();parent;parent=parent->parentWidget())QVERIFY(parent->objectName()!="taskScroll");
            const QStringList names{"reloadProviderList","refreshProvider","providerPolicy","refreshAllProviders","providerApplyCandidate"};QList<QRect> controlRects;
            for(const auto& name:names){auto* button=toolbar->findChild<QPushButton*>(name);QVERIFY(button);QTRY_VERIFY(button->isVisible());const QRect box(button->mapTo(toolbar,QPoint()),button->size());QVERIFY2(toolbar->rect().contains(box),qUtf8Printable(name));for(const auto& previous:controlRects)QVERIFY(!previous.intersects(box));controlRects.append(box);QCOMPARE(button->height(),UiTheme::controlHeight());}
            QTRY_VERIFY(table->viewport()->height()>=UiTheme::TableRow*3);
            auto* scope=dialog->findChild<QComboBox*>("providerScope");QVERIFY(scope);QCOMPARE(scope->currentData().toString(),QString());
            window.setPage(3);auto* ruleEntry=window.findChild<QPushButton*>("ruleProviders");QVERIFY(ruleEntry);ruleEntry->click();
            QCOMPARE(window.findChildren<ProfileTaskWindow*>().size(),1);QCOMPARE(scope->currentData().toString(),QString("rule-providers"));
            banapig::test::requireChild<QAction>(menu,"profileProvidersAction")->trigger();QCOMPARE(window.findChildren<ProfileTaskWindow*>().size(),1);QCOMPARE(scope->currentData().toString(),QString());
            window.navigate(Route{ViewIds::Profiles});
            const auto shots=qEnvironmentVariable("BANAPIG_UI_SCREENSHOTS");if(!shots.isEmpty()){QDir().mkpath(shots);host->grab().save(shots+QString("/d06-provider-%1.png").arg(scale));}
            host->close();QTRY_VERIFY(host.isNull());
        }
    }
    void profileUpdateActivityUsesAcceptedObjectAndClearsAfterCompletion() {
        QTemporaryDir data;auto platform=createPlatformServices();ProfileStore store(data.path(),platform);QVERIFY(store.load().result.ok);
        Settings settings;settings.startCore=false;settings.desiredProxy=false;Profile updatingProfile;updatingProfile.id=newId();updatingProfile.name="更新活动";updatingProfile.sourceType="file";updatingProfile.source=data.path()+"/source.yaml";
        const QByteArray yaml="rules: ['MATCH,DIRECT']\n";QVERIFY(writeAtomic(updatingProfile.source,yaml).ok);
        const auto prepared=store.prepare(updatingProfile,yaml,settings,19090,QString(64,'a'));QVERIFY(prepared.result.ok);updatingProfile=prepared.profile;updatingProfile.active=updatingProfile.candidate;settings.activeProfile=updatingProfile.id;QVERIFY(store.save(settings,{updatingProfile}).ok);
        AppController controller(data.path(),true,nullptr,platform);QSignalSpy init(&controller,&AppController::initialized),finished(&controller,&AppController::operationFinished);controller.initialize();QTRY_COMPARE(init.size(),1);
        QStringList observed;connect(&controller,&AppController::stateChanged,this,[&]{observed.append(controller.profileUpdateId());});
        MainWindow window(&controller);window.navigate(Route{ViewIds::Profiles});window.show();auto* list=window.findChild<QListView*>("proxyProfileList");QVERIFY(list);QTRY_COMPARE(list->model()->rowCount(),1);
        controller.updateProfile(updatingProfile.id);QCOMPARE(controller.profileUpdateId(),updatingProfile.id);QVERIFY(observed.contains(updatingProfile.id));QVERIFY(list->model()->index(0,0).data(ProfileRowModel::Updating).toBool());
        QTRY_COMPARE(finished.size(),1);QVERIFY2(finished.last()[0].toBool(),qUtf8Printable(finished.last()[1].toString()));QCOMPARE(controller.profileUpdateId(),QString());QVERIFY(!list->model()->index(0,0).data(ProfileRowModel::Updating).toBool());QCOMPARE(controller.state().activeProfile,updatingProfile.id);QVERIFY(!controller.state().ready);
    }
    void profileCardsShareCompactStateAndIdentitySlots() {
        const auto restore=qScopeGuard([]{Translation::instance().setLanguage("zh_CN");UiTheme::setPreferences("system",100);});
        for(const auto& appearance:QStringList{"light","dark"})for(int scale:{100,120}){
            UiTheme::setPreferences(appearance,scale);QWidget host;auto* layout=new QVBoxLayout(&host);auto* proxy=new ProfileCardList;auto* tunnels=new ProfileCardList;layout->addWidget(proxy,3);layout->addWidget(tunnels,1);
            QVector<Profile> profiles;for(int i=0;i<6;++i){Profile p;p.id=QString("state-%1").arg(i);p.name=i==0?"example.test":QString("网络 %1").arg(i);p.sourceType=i==1?"file":"url";p.source=i==1?"local.yaml":"https://example.test/private?token=hidden";p.active=p.candidate="same";p.updated=QDateTime::currentDateTimeUtc().addSecs(-28800).toString(Qt::ISODate);profiles.append(p);}
            profiles[2].candidate="next";profiles[3].updateError="连接失败";profiles[4].name=QString(60,QChar(0x7f51));
            proxy->setProfiles(profiles,{});proxy->setState(profiles[5].id,true);proxy->model()->setUpdatingProfile(profiles[4].id);
            WireGuardProfile selected;selected.id="wg-selected";selected.name="办公室";selected.active=selected.candidate="same";selected.updated=profiles[0].updated;auto running=selected;running.id="wg-running";running.name="测试会话";
            tunnels->setProfiles({},{selected,running});tunnels->model()->setWireGuardSelection(selected.id);tunnels->setWireGuardState(running.id);
            host.resize(1100,640);host.show();QCoreApplication::processEvents();
            const auto cardAt=[](ProfileCardList* list,int row){return qobject_cast<ProfileCardWidget*>(list->view()->indexWidget(list->view()->model()->index(row,0)));};
            QCOMPARE(cardAt(proxy,0)->findChild<QLabel*>("profileCardSource")->text(),QString("订阅"));
            QVERIFY(cardAt(proxy,2)->findChild<QLabel*>("profileCardSource")->text().contains("待审更新"));QVERIFY(cardAt(proxy,3)->findChild<QLabel*>("profileCardSource")->text().contains("更新失败"));
            QVERIFY(cardAt(proxy,4)->findChild<QLabel*>("profileCardProgress")->isVisible());QVERIFY(!cardAt(proxy,4)->button(ProfileCardWidget::Action::Refresh)->isEnabled());
            QVERIFY(cardAt(proxy,5)->findChild<QLabel*>("profileCardSource")->text().contains("运行中"));QCOMPARE(cardAt(tunnels,0)->findChild<QLabel*>("profileCardCurrent")->accessibleName(),QString("待连接配置"));
            QVERIFY(!tunnels->model()->index(0,0).data(ProfileRowModel::IsRunning).toBool());QVERIFY(tunnels->model()->index(1,0).data(ProfileRowModel::IsRunning).toBool());
            for(auto* list:{proxy,tunnels})for(int row=0;row<list->model()->rowCount();++row){auto* card=cardAt(list,row);QVERIFY(card);auto* title=card->findChild<QLabel*>("profileCardTitle");auto* source=card->findChild<QLabel*>("profileCardSource");auto* time=card->findChild<QLabel*>("profileCardTime");
                QCOMPARE(title->x(),source->x());QVERIFY(!source->geometry().intersects(time->geometry()));QVERIFY(!title->geometry().intersects(banapig::test::requireChild<QStackedWidget>( card,"profileCardActionSlot")->geometry()));QVERIFY(!source->toolTip().contains("hidden"));
                const auto menuIcon=design::ShadowrocketStyle::icons.body;
                QCOMPARE(card->button(ProfileCardWidget::Action::Menu)->iconSize(),QSize(menuIcon,menuIcon));
            }
            const auto shots=qEnvironmentVariable("BANAPIG_UI_SCREENSHOTS");if(!shots.isEmpty()){QDir().mkpath(shots);host.grab().save(shots+QString("/d05-cards-%1-%2.png").arg(appearance).arg(scale));}
            if(appearance=="light"&&scale==100){
                auto* card=cardAt(proxy,1);const auto identity=QPersistentModelIndex(proxy->model()->index(1,0));
                proxy->view()->selectionModel()->select(identity,QItemSelectionModel::Select);card->beginRename();
                auto* draft=banapig::test::requireChild<QLineEdit>(card,"profileInlineName");QVERIFY(draft);draft->setText("User draft %1");
                QSignalSpy resets(proxy->model(),&QAbstractItemModel::modelReset),renames(card,&ProfileCardWidget::renameRequested),actions(card,&ProfileCardWidget::actionRequested),edited(draft,&QLineEdit::textChanged);
                QSignalSpy selection(proxy->view()->selectionModel(),&QItemSelectionModel::selectionChanged);
                WindowControls chrome(&host,&host);ProviderActionsToolbar providerTools;
                auto* sourceText=banapig::test::requireChild<QLabel>(cardAt(proxy,0),"profileCardSource");QVERIFY(sourceText);
                auto* pendingText=banapig::test::requireChild<QLabel>(cardAt(proxy,2),"profileCardSource");QVERIFY(pendingText);
                auto* maximize=banapig::test::requireChild<QToolButton>(&chrome,"windowMaximize");QVERIFY(maximize);
                GroupPickerPopup picker(&host);picker.setAttribute(Qt::WA_DeleteOnClose,false);picker.addChoice("User group %1",true);
                auto* query=banapig::test::requireChild<QLineEdit>(&picker,"groupSearch");QVERIFY(query);query->setText("User");QSignalSpy queryEdits(query,&QLineEdit::textChanged);
                QVERIFY(Translation::instance().setLanguage("en"));QCoreApplication::processEvents();
                QCOMPARE(cardAt(proxy,1),card);QVERIFY(identity.isValid());QVERIFY(proxy->view()->selectionModel()->isSelected(identity));
                QCOMPARE(draft->text(),QString("User draft %1"));QVERIFY(draft->isVisible());
                QCOMPARE(sourceText->text(),QString("Subscription"));
                QVERIFY(pendingText->text().contains("Review update"));QVERIFY(pendingText->fontMetrics().horizontalAdvance(pendingText->text())<=pendingText->width());
                QCOMPARE(maximize->accessibleName(),QString("Maximize"));
                QCOMPARE(providerTools.button(ProviderActionsToolbar::Action::Policy)->text(),QString("Download and updates…"));
                QCOMPARE(query->placeholderText(),QString("Search proxy groups"));QCOMPARE(query->text(),QString("User"));
                const auto shots=qEnvironmentVariable("BANAPIG_UI_SCREENSHOTS");if(!shots.isEmpty()){QDir().mkpath(shots);QVERIFY(host.grab().save(shots+"/shared-cards-en-draft.png"));}
                QVERIFY(Translation::instance().setLanguage("zh_CN"));QCoreApplication::processEvents();
                QCOMPARE(cardAt(proxy,1),card);QCOMPARE(draft->text(),QString("User draft %1"));QVERIFY(draft->isVisible());
                QCOMPARE(sourceText->text(),QString("订阅"));
                QCOMPARE(query->text(),QString("User"));QCOMPARE(queryEdits.size(),0);QCOMPARE(resets.size(),0);QCOMPARE(renames.size(),0);QCOMPARE(actions.size(),0);QCOMPARE(edited.size(),0);QCOMPARE(selection.size(),0);
                draft->hide();
            }
            ProfileCardList::Capabilities caps;caps.batchSelection=true;caps.selectCurrent=true;proxy->setCapabilities(caps);proxy->setBatchMode(true);proxy->view()->selectionModel()->select(proxy->model()->index(1,0),QItemSelectionModel::Select);QCOMPARE(proxy->model()->index(5,0).data(ProfileRowModel::IsCurrent).toBool(),true);proxy->setWritable(false);QVERIFY(cardAt(proxy,0)->findChild<QLabel*>("profileCardTitle")->isEnabled());QVERIFY(!cardAt(proxy,0)->button(ProfileCardWidget::Action::Refresh)->isEnabled());
        }
    }
    void importModesKeepCompactRowsAndConditionalPolicy() {
        const auto restore=qScopeGuard([]{UiTheme::setPreferences("system",100);});
        for(int scale:{100,120}){
            UiTheme::setPreferences("light",scale);ImportDialog dialog;dialog.resize(560,440);dialog.show();QCoreApplication::processEvents();
            auto* mode=dialog.findChild<QComboBox*>("importMode");QVERIFY(mode);QCOMPARE(mode->count(),3);
            QVERIFY(!dialog.findChild<QTabWidget*>("importTabs"));
            auto* url=dialog.findChild<QLineEdit*>("subscriptionUrl");auto* name=dialog.findChild<QLineEdit*>("subscriptionName");auto* route=dialog.findChild<QComboBox*>("downloadRoute");
            auto* agent=dialog.findChild<QLineEdit*>("downloadUserAgent");auto* timeout=dialog.findChild<QSpinBox*>("downloadTimeout");auto* host=dialog.findChild<QLineEdit*>("downloadProxyHost");
            auto* submit=dialog.findChild<QPushButton*>("importSubmit");QVERIFY(agent->isVisible()&&timeout->isVisible());QVERIFY(!host->isVisible());
            QCOMPARE(url->mapTo(&dialog,QPoint()).x(),name->mapTo(&dialog,QPoint()).x());QCOMPARE(route->mapTo(&dialog,QPoint()).x(),name->mapTo(&dialog,QPoint()).x());
            auto* scroll=dialog.findChild<QScrollArea*>("importScroll");QTRY_COMPARE(scroll->verticalScrollBar()->maximum(),0);
            QVERIFY(!DialogDraftGuard::hasDrafts(&dialog));const auto initialTimeout=timeout->value();timeout->setValue(initialTimeout+1);QVERIFY(DialogDraftGuard::hasDrafts(&dialog));timeout->setValue(initialTimeout);QVERIFY(!DialogDraftGuard::hasDrafts(&dialog));
            route->setCurrentIndex(route->findData("system"));QVERIFY(DialogDraftGuard::hasDrafts(&dialog));route->setCurrentIndex(route->findData("auto"));QVERIFY(!DialogDraftGuard::hasDrafts(&dialog));
            url->setText("https://example.test/subscription");QVERIFY(submit->isEnabled());
            route->setCurrentIndex(route->findData("custom"));QVERIFY(host->isVisible());QVERIFY(!submit->isEnabled());banapig::test::requireChild<QSpinBox>( &dialog,"downloadProxyPort")->setValue(3128);host->setText("invalid");QVERIFY(!submit->isEnabled());host->setText("127.0.0.1");QVERIFY(submit->isEnabled());
            mode->setCurrentIndex(1);QVERIFY(!agent->isVisible());auto* file=dialog.findChild<QLineEdit*>("subscriptionFile");file->setText("fixture.yaml");QCOMPARE(dialog.source(),QString("fixture.yaml"));
            mode->setCurrentIndex(0);QVERIFY(agent->isVisible());QCOMPARE(dialog.source(),QString("https://example.test/subscription"));QCOMPARE(host->text(),QString("127.0.0.1"));
            mode->setCurrentIndex(2);QVERIFY(dialog.isNodeLinks());QVERIFY(!agent->isVisible());mode->setCurrentIndex(1);QCOMPARE(file->text(),QString("fixture.yaml"));
            mode->setCurrentIndex(0);route->setCurrentIndex(route->findData("auto"));QCoreApplication::processEvents();
            QTRY_COMPARE(scroll->verticalScrollBar()->maximum(),0);
            QTRY_VERIFY(scroll->viewport()->rect().contains(QRect(timeout->mapTo(scroll->viewport(),QPoint()),timeout->size())));
            const auto shots=qEnvironmentVariable("BANAPIG_UI_SCREENSHOTS");if(!shots.isEmpty()){QDir().mkpath(shots);dialog.grab().save(shots+QString("/d04-import-%1.png").arg(scale));}
        }
    }
    void importValidationAndSecretVisibility() {
        ImportDialog dialog;
        auto* url = dialog.findChild<QLineEdit*>("subscriptionUrl"); auto* submit = dialog.findChild<QPushButton*>("importSubmit");
        QCOMPARE(banapig::test::requireChild<QLabel>(&dialog,"importHint")->textFormat(),Qt::PlainText);
        QCOMPARE(url->echoMode(), QLineEdit::Normal); QVERIFY(!submit->isEnabled());  // 默认明文
        url->setText("invalid"); QVERIFY(!submit->isEnabled());
        url->setText("https://user:pass@example.test/sub"); QVERIFY(!submit->isEnabled());
        url->setText("https://example.test/sub#fragment"); QVERIFY(!submit->isEnabled());
        url->setText("https://example.test/sub?token=private"); QVERIFY(submit->isEnabled());
        banapig::test::requireChild<QLineEdit>(&dialog,"subscriptionName")->setText("  我的订阅  "); QCOMPARE(dialog.profileName(), QString("我的订阅"));
        banapig::test::requireChild<QToolButton>( &dialog,"hideSubscriptionAddress")->setChecked(true); QCOMPARE(url->echoMode(), QLineEdit::Password);  // 勾选“隐藏地址”才打码
        banapig::test::requireChild<QLineEdit>(&dialog,"downloadUserAgent")->setText("无效代理头"); QVERIFY(!submit->isEnabled());
        dialog.setSourceMode(false); QVERIFY(!dialog.isUrl()); QVERIFY(!submit->isEnabled());
        banapig::test::requireChild<QLineEdit>(&dialog,"subscriptionFile")->setText("  C:/test/config.yaml  "); QVERIFY(submit->isEnabled()); QCOMPARE(dialog.source(), QString("C:/test/config.yaml"));
        dialog.setSourceMode(true); QVERIFY(!submit->isEnabled());
    }
    void failedImportRetainsDraftUntilExplicitRetry() {
        QTemporaryDir data; auto platform=createPlatformServices(); ProfileStore store(data.path(),platform);
        QVERIFY(store.load().result.ok); Settings settings; settings.startCore=false;
        settings.corePath=QString(BANAPIG_SOURCE_DIR)+"/cores/mihomo.exe";
        QVERIFY(store.save(settings,{}).ok);
        AppController controller(data.path(),true); QSignalSpy initialized(&controller,&AppController::initialized),finished(&controller,&AppController::operationFinished);
        controller.initialize(); QTRY_COMPARE(initialized.size(),1);
        QPointer<ImportDialog> dialog=new ImportDialog; dialog->setAttribute(Qt::WA_DeleteOnClose); dialog->bindController(&controller);
        dialog->setPrefill(data.path()+"/missing.yaml",false); dialog->show();
        auto* submit=dialog->findChild<QPushButton*>("importSubmit");
        auto* name=dialog->findChild<QLineEdit*>("subscriptionName"); name->setText("保留名称");
        submit->click(); controller.startCore();
        auto* sourceMode=dialog->findChild<QComboBox*>("importMode");QVERIFY(sourceMode);QVERIFY(!sourceMode->isEnabled());
        QTRY_COMPARE(finished.size(),2); QVERIFY(!finished.last()[0].toBool());
        QVERIFY(dialog); QVERIFY(dialog->isVisible()); QVERIFY(submit->isEnabled());
        QCOMPARE(name->text(),QString("保留名称")); QVERIFY(dialog->source().endsWith("missing.yaml"));
        const auto error=banapig::test::requireChild<QLabel>( dialog,"importHint")->text(); QVERIFY(!error.isEmpty());
        emit controller.stateChanged(); QCOMPARE(banapig::test::requireChild<QLabel>( dialog,"importHint")->text(),error);
        const auto output=qEnvironmentVariable("BANAPIG_UI_SCREENSHOTS");
        if (!output.isEmpty()) { QVERIFY(QDir().mkpath(output)); QVERIFY(dialog->grab().save(output+"/import-failure-retained.png")); }

        QTest::qWait(60); QCOMPARE(finished.size(),2); QVERIFY(controller.profiles().isEmpty());
        const auto path=data.path()+"/valid.yaml";
        const auto before=dialog->size();
        const auto submitPosition=submit->mapTo(dialog,QPoint());
        const auto invalid=QString("proxies: []\nrules: ['IP-CIDR,<b>%1</b>,DIRECT']\n").arg(QString(1200,'x')).toUtf8();
        QVERIFY(writeAtomic(path,invalid).ok); dialog->setPrefill(path,false); submit->click();
        QTRY_COMPARE_WITH_TIMEOUT(finished.size(),3,10000); QVERIFY(!finished.last()[0].toBool());
        auto* feedback=dialog->findChild<QLabel*>("importHint");
        QCOMPARE(feedback->textFormat(),Qt::PlainText); QCOMPARE(feedback->accessibleDescription(),finished.last()[1].toString());
        QVERIFY(feedback->accessibleDescription().size()<120);
        QVERIFY(feedback->text().contains("内核拒绝当前配置"));
        QCOMPARE(feedback->text(),feedback->accessibleDescription()); QVERIFY(feedback->wordWrap());
        QTRY_VERIFY(controller.diagnostics()->lines().join('\n').contains("IP-CIDR"));
        QVERIFY(!feedback->text().contains(QString(100,'x')));
        QCoreApplication::processEvents(); QCOMPARE(dialog->size(),before);
        QVERIFY(feedback->height()>=feedback->heightForWidth(feedback->width())); QCOMPARE(submit->mapTo(dialog,QPoint()),submitPosition);
        QHelpEvent tooltip(QEvent::ToolTip,QPoint(2,2),feedback->mapToGlobal(QPoint(2,2)));
        QApplication::sendEvent(feedback,&tooltip);
        QVERIFY(!QToolTip::text().contains("&lt;qt&gt;"));
        QVERIFY(!QToolTip::text().contains("&amp;lt;"));
        QCOMPARE(feedback->text(),feedback->accessibleDescription()); QToolTip::hideText();
        // Import validates a scalar rule with the actual pinned core.
        QVERIFY(writeAtomic(path,"proxies: []\nrules: ['MATCH,DIRECT']\n").ok);
        submit->click(); QTRY_COMPARE_WITH_TIMEOUT(finished.size(),4,10000);
        QVERIFY2(finished.last()[0].toBool(),qUtf8Printable(finished.last()[1].toString()));
        QTRY_VERIFY(dialog.isNull()); QCOMPARE(controller.profiles().size(),1);
        QCOMPARE(controller.profiles().first().name,QString("保留名称")); QVERIFY(!controller.state().ready);
    }
    void unchangedSnapshotsPreserveRowsAndChoices() {
        QTemporaryDir data; QVERIFY(seedDashboardFixture(data.path()));
        AppController controller(data.path(),true); QSignalSpy initialized(&controller,&AppController::initialized);
        controller.initialize(); QTRY_COMPARE(initialized.size(),1);
        auto& state=const_cast<AppState&>(controller.state()); state.ready=true; state.mode="rule";
        auto& proxies=const_cast<QJsonObject&>(controller.proxies());
        proxies={{"Test",QJsonObject{{"type","Selector"},{"all",QJsonArray{"HK 01","JP 02"}},{"now","HK 01"}}},
                 {"HK 01",QJsonObject{{"type","Http"}}},{"JP 02",QJsonObject{{"type","Http"}}}};
        MainWindow window(&controller); window.show(); window.setPage(2);
        // H3：表格换成行列表（QListView#nodeList），源模型仍是 ProxyTableModel。
        QVERIFY(!window.findChild<QTableView*>("nodesTable"));
        auto* rows=window.findChild<QListView*>("nodeList"); QVERIFY(rows);
        auto* model=rows->model(); QVERIFY(model);
        QTRY_VERIFY(model->rowCount()>=3);   // 组头 + 两个成员
        const auto groupHeader=model->index(0,0);
        rows->setCurrentIndex(model->index(1,0)); const QPersistentModelIndex selection=rows->currentIndex();
        QSignalSpy reset(model,&QAbstractItemModel::modelReset),changed(model,&QAbstractItemModel::dataChanged);
        for (int i=0;i<3;++i) { emit controller.proxiesChanged(); emit controller.stateChanged(); }
        QCOMPARE(reset.size(),0); QVERIFY(selection.isValid()); QCOMPARE(rows->currentIndex(),QModelIndex(selection));
        QVERIFY(groupHeader.isValid());
        proxies["Test"]=QJsonObject{{"type","Selector"},{"all",QJsonArray{"HK 01","JP 02"}},{"now","JP 02"}};
        emit controller.proxiesChanged(); QVERIFY(changed.size()>=2);
        QCOMPARE(banapig::test::requireChild<QWidget>(&window,"nodeSection")->findChildren<QListView*>("nodeList").size(),1);
        // 成员类型变化仍然只刷新受影响的行，不重建列表（折叠状态与滚动位置靠这一点保住）。
        auto leaf=proxies.value("JP 02").toObject(); leaf["type"]="Socks5"; proxies["JP 02"]=leaf;
        emit controller.proxiesChanged(); QTRY_VERIFY(banapig::test::requireChild<QLabel>(&window,"nodeHeadingCount")->text().contains("2"));
        window.setPage(7);
        auto* website=window.findChild<QComboBox*>("websiteNode"); QVERIFY(website);
        website->setCurrentIndex(website->findData("JP 02"));
        QSignalSpy websiteReset(website->model(),&QAbstractItemModel::modelReset),websiteRows(website->model(),&QAbstractItemModel::rowsInserted);
        website->showPopup(); QTRY_VERIFY(website->view()->isVisible());
        const QPersistentModelIndex popupIndex=website->model()->index(website->currentIndex(),0);
        for (int i=0;i<3;++i) { emit controller.proxiesChanged(); emit controller.stateChanged(); }
        QCOMPARE(websiteReset.size(),0); QCOMPARE(websiteRows.size(),0);
        QVERIFY(popupIndex.isValid()); QVERIFY(website->view()->isVisible());
        QCOMPARE(website->currentData().toString(),QString("JP 02"));
        website->hidePopup();
    }
    void emptyStateCannotIssueInvalidCommands() {
        QTemporaryDir data; AppController controller(data.path(), true); QSignalSpy initialized(&controller, &AppController::initialized);
        controller.initialize(); QTRY_COMPARE(initialized.count(), 1);
        MainWindow window(&controller); window.show(); QVERIFY(QTest::qWaitForWindowExposed(&window));
        // 无卡片时没有可触发的对象命令，批量更新也不应出现。
        auto* cards=window.findChild<QListView*>("proxyProfileList"); QVERIFY(cards);
        QCOMPARE(cards->model()->rowCount(),0);
        auto* cardMenu=window.findChild<QMenu*>("profileContextMenu"); QVERIFY(cardMenu);
        QVERIFY(cardMenu->actions().isEmpty());
        QVERIFY(!banapig::test::requireChild<QPushButton>(&window,"batchProfiles")->isVisible());
        QVERIFY(!window.findChild<QPushButton*>("profileDetailsActivate"));
        QVERIFY(!window.findChild<QPushButton*>("chooseMember"));
        QVERIFY(!banapig::test::requireChild<QAction>(&window,"automaticAction")->isEnabled());
        // K5：首页六卡与「更多运行信息」抽屉都已删除，控制卡在任何状态下都存在。
        QVERIFY(!window.findChild<QTableWidget*>("homeGroups")); QCOMPARE(window.findChildren<QWidget*>("dashboardCard").size(),0);
        QVERIFY(!window.findChild<QToolButton*>("homeDetailsDisclosure"));
        // K5：指标视图移进「数据 › 流量」，首页不再有它；控件本身仍在，只需断言首屏不可见。
        auto* metrics = window.findChild<QWidget*>("homeMetrics"); QVERIFY(!metrics || !metrics->isVisible());
        auto* master=window.findChild<QCheckBox*>("systemProxy"); QVERIFY(master); QVERIFY(master->text().isEmpty());
        QCOMPARE(master->accessibleName(),QString("代理系统接管"));
        QSignalSpy noStart(&controller,&AppController::operationStarted);
        // K5：空态下总开关禁用；节点区有唯一的就近导入动作。
        QVERIFY(!master->isEnabled()); QVERIFY(!master->isChecked());
        auto* emptyHome=window.findChild<QWidget*>("prototypeHomeEmpty"); QVERIFY(emptyHome); QVERIFY(emptyHome->isVisible());
        auto* importHome=emptyHome->findChild<QPushButton*>("homeSetupAction"); QVERIFY(importHome); QCOMPARE(importHome->text(),QString("导入配置"));
        QVERIFY(importHome->menu());
        importHome->menu()->actions().first()->trigger();
        QCOMPARE(window.currentRoute().view,int(ViewIds::Profiles));
        auto* input=window.findChild<QLineEdit*>("proxyProfileImportInput"); QVERIFY(input&&input->isVisible());
        QCOMPARE(noStart.size(),0); QVERIFY(!controller.state().ready);
        // P2.1：规则页没有页内提交/写入控件；空态下也不存在可触发的规则写入。
        window.navigate(Route{ViewIds::Rules}); QCoreApplication::processEvents();
        QVERIFY(banapig::test::requireChild<QWidget>(&window,"rulesNoProfile")->isVisible());
        QVERIFY(!window.findChild<QPushButton*>("addCustomRule"));
        QVERIFY(!window.findChild<QComboBox*>("ruleType"));
        QVERIFY(!window.findChild<QPushButton*>("saveCustomRules"));
        for (int page = 0; page < 8; ++page) { window.setPage(page); QCoreApplication::processEvents(); }
        auto* startup = window.findChild<QCheckBox*>("startCore");
        QVERIFY(startup); const auto checked = startup->isChecked(); QTest::mouseClick(startup, Qt::LeftButton, {}, QPoint(startup->width() - 5, startup->height() / 2)); QCOMPARE(startup->isChecked(), !checked); QTest::mouseClick(startup, Qt::LeftButton, {}, QPoint(startup->width() - 5, startup->height() / 2)); QCOMPARE(startup->isChecked(), checked);
        QSignalSpy exited(&controller, &AppController::exitReady); controller.requestExit(); QTRY_COMPARE(exited.count(), 1);
    }
    void refinedTaskGeometryAndSemantics() {
        {
            QDialog dialog; auto* layout=new QVBoxLayout(&dialog); auto* input=new QLineEdit; auto* tool=WindowParts::button("维护工具"); auto* primary=new QPushButton("保存"); primary->setProperty("primary",true); primary->setDefault(true); layout->addWidget(input); layout->addWidget(tool); layout->addWidget(primary);
            QSignalSpy tools(tool,&QPushButton::clicked),saved(primary,&QPushButton::clicked); dialog.show(); QApplication::setActiveWindow(&dialog); QVERIFY(!tool->autoDefault()); input->setFocus(); QTRY_VERIFY(input->hasFocus()); QTest::keyClick(input,Qt::Key_Return); QCOMPARE(saved.size(),1); QCOMPARE(tools.size(),0);
            banapig::test::keyboardFocus(tool); QTest::keyClick(tool,Qt::Key_Return); QCOMPARE(tools.size(),1); QCOMPARE(saved.size(),1);
        }
        QTemporaryDir data; QVERIFY(seedDashboardFixture(data.path()));
        AppController controller(data.path(),true); QSignalSpy initialized(&controller,&AppController::initialized);
        controller.initialize(); QTRY_COMPARE(initialized.size(),1);
        auto& state=const_cast<AppState&>(controller.state()); state.ready=true; state.core=CoreState::Running; state.proxy=ProxyState::Owned; state.mode="rule";
        auto& proxies=const_cast<QJsonObject&>(controller.proxies()); QJsonArray members;
        for (int i=0;i<500;++i) { const auto name=QString("JP 日本节点 %1").arg(i,3,10,QChar('0')); members.append(name); proxies.insert(name,QJsonObject{{"type","Http"}}); }
        proxies.insert("Test",QJsonObject{{"type","Selector"},{"all",members},{"now",members.first()}});
        MainWindow window(&controller); window.resize(940,620); window.show(); window.navigate(workspaceRoute(WorkspaceArea::Proxy,WorkspacePage::Members)); window.setMemberView(1); QCoreApplication::processEvents();
        // H3：显示方式收进「更多 › 显示方式」，节点区容器是 nodeSection（原 nodeContent 面板已删）。
        // 2026-11-30：节点信息回到运行页——节点区在首页滚动面内，不再由独立节点页承载。
        auto* cards=window.findChild<QListView*>("nodeCards"); auto* content=window.findChild<QWidget*>("nodeSection");
        // K1：页签宿主已删除；视图归属由固定的 72px 顶栏标题表达。
        auto* title=window.findChild<QWidget*>("topbar");
        auto* homeScroll=window.findChild<QScrollArea*>("homeScroll");
        QVERIFY(title&&content&&cards&&homeScroll); QCOMPARE(title->height(),UiTheme::TopbarHeight);
        QVERIFY(!window.findChild<QWidget*>("proxyNodesPage"));
        QVERIFY(content->isVisible()); QVERIFY(homeScroll->isAncestorOf(content));
        const int span=content->height();
        QVERIFY2(cards->viewport()->height()*100>=span*60,qPrintable(QString("node viewport %1 / content %2").arg(cards->viewport()->height()).arg(span)));
        QCOMPARE(cards->model()->rowCount(),500); const auto viewport=cards->viewport()->geometry();
        emit controller.delayProgress(1,500); QCoreApplication::processEvents(); QCOMPARE(cards->viewport()->geometry(),viewport);
        // 组切换收进「更多」溢出菜单（H3），首页不再有常驻的组合框。
        QVERIFY(!window.findChild<QComboBox*>("homeQuickGroup"));
        QVERIFY(!window.findChild<QComboBox*>("homeQuickMember"));
        QVERIFY(window.findChild<QToolButton*>("nodeToolsButton"));
        window.setPage(7); QCoreApplication::processEvents();
        // W3：旧入口 7 = 独立的网站测试页。
        QCOMPARE(window.currentRoute().view,int(ViewIds::ProxyTests));
        QVERIFY(banapig::test::requireChild<QWidget>(&window,"proxyTestsPage")->isVisible());
        QCoreApplication::processEvents();
        auto* scroll=window.findChild<QScrollArea*>("websiteScroll"); auto* surface=window.findChild<QWidget*>("websiteSurface");
        const int columns=surface->property("columns").toInt(); QVERIFY(columns>=2&&columns<=3);
        for (auto* details:window.findChildren<QToolButton*>("websiteResultDetails")) { QVERIFY2(details->isVisible(),qPrintable(QString("details target=%1 hidden=%2 parentVis=%3 websiteSurfaceVis=%4 surfaceHidden=%5 stackIdx=%6 stackCount=%7").arg(details->property("targetId").toString()).arg(details->isHidden()).arg(details->parentWidget()->isVisible()).arg(window.findChild<QWidget*>("websiteSurface")?banapig::test::requireChild<QWidget>(&window,"websiteSurface")->isVisible():-1).arg(window.findChild<QWidget*>("websiteSurface")?banapig::test::requireChild<QWidget>(&window,"websiteSurface")->isHidden():-1).arg(banapig::test::requireChild<QStackedWidget>(&window,"mainPages")->currentIndex()).arg(banapig::test::requireChild<QStackedWidget>(&window,"mainPages")->count()))); QVERIFY(details->focusPolicy()!=Qt::NoFocus); QVERIFY(details->property("quiet").toBool()); }
        const auto output=qEnvironmentVariable("BANAPIG_UI_SCREENSHOTS"); if (!output.isEmpty()) { QDir().mkpath(output); const QJsonObject geometry{{"node_viewport_height",cards->viewport()->height()},{"content_span",span},{"website_columns",columns},{"website_viewport_width",scroll->viewport()->width()},{"dpr",window.devicePixelRatioF()}}; QVERIFY(writeAtomic(output+"/refinement-geometry.json",QJsonDocument(geometry).toJson()).ok); QVERIFY(window.grab().save(output+"/refined-website.png")); window.setPage(2); QVERIFY(window.grab().save(output+"/refined-nodes.png")); }
        window.resize(840,560); QCoreApplication::processEvents(); QVERIFY(cards->viewport()->height()>=108);
        state.ready=false;
    }
    void refinedContextFitsAutomaticGroupsAndLargeText() {
        struct ResetAppearance { ~ResetAppearance() { UiTheme::setPreferences("system",100); } } resetAppearance;
        QTemporaryDir data; QVERIFY(seedDashboardFixture(data.path()));
        AppController controller(data.path(),true); QSignalSpy initialized(&controller,&AppController::initialized),finished(&controller,&AppController::operationFinished);
        controller.initialize(); QTRY_COMPARE(initialized.size(),1);
        auto settings=controller.settings(); settings.textScale=120; settings.appearance="light"; controller.updateSettings(settings); QTRY_COMPARE(finished.size(),1); QVERIFY(finished.first()[0].toBool());
        const_cast<QVector<Profile>&>(controller.profiles())[0].name=QString(80,QChar(0x8BA2));
        auto& state=const_cast<AppState&>(controller.state()); state.ready=true; state.core=CoreState::Running; state.proxy=ProxyState::Owned;
        auto& proxies=const_cast<QJsonObject&>(controller.proxies()); proxies={{"自动选择组",QJsonObject{{"type","URLTest"},{"all",QJsonArray{"香港节点","日本节点"}},{"now","香港节点"}}},{"香港节点",QJsonObject{{"type","Http"}}},{"日本节点",QJsonObject{{"type","Http"}}}};
        {
            MainWindow window(&controller); window.resize(840,560); window.show(); window.setPage(2); window.setMemberView(1); QCoreApplication::processEvents(); QCoreApplication::sendPostedEvents(nullptr,QEvent::LayoutRequest); QCoreApplication::processEvents();
            QCOMPARE(window.size(),QSize(840,560));
            QList<QPair<QString,QRect>> rectangles;
            // 搜索常驻共享工具带；窄窗自然换行，不再额外展开。
            QVERIFY(!window.findChild<QToolButton*>("nodeSearchToggle"));
            auto* heading=window.findChild<QWidget*>("nodeHeading"); QVERIFY(heading);
            auto* nodeSearch=window.findChild<QLineEdit*>("nodeSearch"); QVERIFY(nodeSearch&&nodeSearch->isVisible());
            auto* section=heading->parentWidget();
            QVERIFY(section->isAncestorOf(nodeSearch));
            const QRect searchRect(nodeSearch->mapTo(section,QPoint()),nodeSearch->size());
            QVERIFY(section->rect().contains(searchRect));
            QVERIFY(heading->isAncestorOf(nodeSearch));
            for (const auto& name:{"browseGroup","nodeSearch","testAllNodes","nodeToolsButton"}) {
                auto* control=window.findChild<QWidget*>(name); QVERIFY2(control,qPrintable(QString("missing %1").arg(name))); QVERIFY(control->isVisible());
                const QRect rect(control->mapTo(heading,QPoint()),control->size());
                QVERIFY2(heading->rect().contains(rect),qPrintable(QString("%1 at %2,%3 %4x%5 heading %6x%7").arg(name).arg(rect.x()).arg(rect.y()).arg(rect.width()).arg(rect.height()).arg(heading->width()).arg(heading->height())));
                rectangles.append({QString::fromUtf8(name),rect});
            }
            for (const auto& name:{"nodeRegion","nodeProtocol","nodeHealth","nodeMaximumDelay","nodeFavoritesOnly"} ) QVERIFY2(window.findChild<QWidget*>(name),qPrintable(QString("missing %1").arg(name)));
            for (int i=0;i<rectangles.size();++i) for (int j=i+1;j<rectangles.size();++j) QVERIFY2(!rectangles[i].second.intersects(rectangles[j].second),qPrintable(rectangles[i].first+" intersects "+rectangles[j].first));
            auto* cards=window.findChild<QListView*>("nodeCards"); QVERIFY(cards);
            QVERIFY(cards->viewport()->height()>=cards->gridSize().height());
            for (int row=0;row<cards->model()->rowCount();++row) {
                const auto card=cards->visualRect(cards->model()->index(row,0));
                QVERIFY2(cards->viewport()->rect().contains(card),qPrintable(QString("row %1 rect %2,%3 %4x%5 viewport %6x%7 grid %8x%9 scroll %10,%11")
                    .arg(row).arg(card.x()).arg(card.y()).arg(card.width()).arg(card.height())
                    .arg(cards->viewport()->width()).arg(cards->viewport()->height())
                    .arg(cards->gridSize().width()).arg(cards->gridSize().height())
                    .arg(cards->horizontalScrollBar()->value()).arg(cards->verticalScrollBar()->value())));
            }
            const auto output=qEnvironmentVariable("BANAPIG_UI_SCREENSHOTS"); if (!output.isEmpty()) { QDir().mkpath(output); QVERIFY(window.grab().save(output+"/refined-automatic-long-120.png")); }
        }
        state.ready=false;
    }
    void fileProfileOffersSourceSyncAndReplacement() {
        QTemporaryDir data; auto platform = createPlatformServices(); ProfileStore store(data.path(), platform); QVERIFY(store.load().result.ok);
        Settings settings; settings.startCore = false; settings.desiredProxy = false;
        Profile p; p.id = newId(); p.name = "本地配置"; p.sourceType = "file"; p.source=data.path()+"/original.yaml"; QVERIFY(writeAtomic(p.source,"proxies: []\nproxy-groups: []\nrules: [\"MATCH,DIRECT\"]\n").ok);
        auto prepared = store.prepare(p, "proxies: []\nproxy-groups: []\nrules: [\"MATCH,DIRECT\"]\n", settings, 19090, QString(64, 'a')); QVERIFY(prepared.result.ok);
        QVERIFY(store.save(settings, {prepared.profile}).ok);
        AppController controller(data.path(), true); QSignalSpy initialized(&controller, &AppController::initialized); controller.initialize(); QTRY_COMPARE(initialized.count(), 1);
        MainWindow window(&controller); window.setPage(1); window.show();
        auto* cards = window.findChild<QListView*>("proxyProfileList"); QVERIFY(cards); QTRY_COMPARE(cards->model()->rowCount(), 1);
        const auto index=cards->model()->index(0,0);
        QCOMPARE(index.data(ProfileRowModel::SourceLabel).toString(),QString("original.yaml"));
        QVERIFY(index.data(ProfileRowModel::CanRefresh).toBool());
        QTest::mouseClick(qobject_cast<ProfileCardWidget*>(cards->indexWidget(index))->button(ProfileCardWidget::Action::Menu),Qt::LeftButton);
        auto* localMenu=window.findChild<QMenu*>("profileContextMenu"); QVERIFY(localMenu);
        QCOMPARE(localMenu->property("profileKind").toString(),QString("local"));
        QVERIFY(localMenu->findChild<QAction*>("proxyProfileRenameAction"));
        localMenu->hide(); localMenu->actions().at(1)->trigger();
        auto* sourceEditor=window.findChild<QDialog*>("profilePolicyDialog"); QVERIFY(sourceEditor);
        QCOMPARE(banapig::test::requireChild<QLineEdit>( sourceEditor,"profileEditSource")->text(),p.source);
        sourceEditor->reject();
        banapig::test::requireChild<QPushButton>(&window,"taskBack")->click();
        auto* add = window.findChild<QPushButton*>("importSubscription"); QVERIFY(add); add->click();
        auto* dialog = window.findChild<ImportDialog*>(); QTRY_VERIFY(dialog && dialog->isVisible());
        QVERIFY(dialog->isWindow());
        dialog->setSourceMode(false); QVERIFY(!dialog->isUrl());
        dialog->reject(); QTRY_VERIFY(!window.findChild<ImportDialog*>());
        QSignalSpy exited(&controller, &AppController::exitReady); controller.requestExit(); QTRY_COMPARE(exited.count(), 1);
    }
    void coherentActionsAndBilingualRuleTokens() {
        QTemporaryDir data; ProfileStore store(data.path(),createPlatformServices()); QVERIFY(store.load().result.ok); Settings settings; settings.startCore=false;
        Profile profile; profile.id=newId(); profile.name="规则示例"; profile.sourceType="file"; auto prepared=store.prepare(profile,"proxies: []\nproxy-groups: []\nrules: [\"MATCH,DIRECT\"]\n",settings,19090,QString(64,'a')); QVERIFY(prepared.result.ok); QVERIFY(store.save(settings,{prepared.profile}).ok);
        AppController controller(data.path(),true); QSignalSpy initialized(&controller,&AppController::initialized),finished(&controller,&AppController::operationFinished); controller.initialize(); QTRY_COMPARE(initialized.size(),1);
        MainWindow window(&controller); window.show(); window.resize(840,560);
        // An imported but inactive profile needs a selection action before takeover.
        auto* master=banapig::test::requireChild<QAbstractButton>(&window,"mihomoLocalHomeToggle");
        QTRY_VERIFY(master->isVisible());
        QVERIFY(banapig::test::requireChild<QWidget>(&window,"homeControlCard")->isVisible());
        QVERIFY(!window.findChild<QPushButton*>("homeNextStep"));
        QVERIFY(!banapig::test::requireChild<QCheckBox>(&window,"systemProxy")->isVisible());
        window.setPage(3); QCoreApplication::processEvents();
        QCOMPARE(window.currentRoute().view,int(ViewIds::Rules));
        // P2.1：规则页只读，没有第二编辑面；双语类型标签由 RuleDraft 单点提供。
        auto* rulesTabs=window.findChild<QTabWidget*>("rulesTabs"); QVERIFY(rulesTabs); QCOMPARE(rulesTabs->currentIndex(),1);
        QVERIFY(!window.findChild<QPushButton*>("addCustomRule"));
        QVERIFY(!window.findChild<QPushButton*>("advancedRules"));
        QVERIFY(!window.findChild<QPushButton*>("resetCustomRules"));
        QVERIFY(!window.findChild<QPushButton*>("saveCustomRules"));
        QVERIFY(!window.findChild<QPlainTextEdit*>("customRulesEditor"));
        QVERIFY(!window.findChild<QLabel*>("rulesEditHint"));
        QVERIFY(RuleDraft::label("DOMAIN-SUFFIX").contains("域名后缀"));
        QCOMPARE(finished.size(),0);
        window.setPage(6);QVERIFY(!window.findChild<QPushButton*>("applySettings"));
        auto* editor=banapig::test::openRuntimeSettings(window);QVERIFY(editor);
        auto* port=editor->findChild<QSpinBox*>("mixedPort");port->setValue(port->value()+1);
        QCOMPARE(controller.settings().mixedPort,settings.mixedPort);port->setValue(settings.mixedPort);editor->reject();
        QCOMPARE(finished.size(),0);
        window.setPage(4); QVERIFY(!banapig::test::requireChild<QToolButton>(&window,"closeAllConnectionsButton")->isVisible()); QVERIFY(!banapig::test::requireChild<QWidget>(&window,"connectionSummary")->isVisible());
        // P3-A：底栏不再有"创建即隐藏"的详情/复制按钮；断开选中是常驻可见入口（无选中时禁用）。
        QVERIFY(!window.findChild<QToolButton*>("connectionDetailsButton"));
        QVERIFY(!window.findChild<QToolButton*>("connectionCopyButton"));
        auto* closeSelected=window.findChild<QPushButton*>("closeSelectedConnection"); QVERIFY(closeSelected); QVERIFY(!closeSelected->isEnabled());
        auto* detailsAction=window.findChild<QAction*>("connectionDetailsAction"); QVERIFY(detailsAction); QVERIFY(!detailsAction->isEnabled()); QVERIFY(!banapig::test::requireChild<QAction>(&window,"defaultConnectionOrder")->isEnabled());
        const auto output=qEnvironmentVariable("BANAPIG_UI_SCREENSHOTS"); if (!output.isEmpty()) { window.setPage(3); QVERIFY(window.grab().save(output+"/rules-bilingual.png")); window.setPage(6); QVERIFY(window.grab().save(output+"/settings-footer.png")); }
        QSignalSpy exited(&controller,&AppController::exitReady); controller.requestExit(); QTRY_COMPARE(exited.size(),1);
    }
    void alarmLanguageRetainsReasonAndRecoveryTarget() {
        const auto restore=qScopeGuard([]{Translation::instance().setLanguage("zh_CN");UiTheme::setPreferences("light",100);});
        QVERIFY(Translation::instance().setLanguage("zh_CN"));
        AppState state;const auto issue=alarmPresentation(state,{},"opaque fixture reason",OperationId::ProfileImport);
        QCOMPARE(issue.target,RecoveryTarget::Profiles);QVERIFY(issue.visible());
        AlarmDialog dialog(issue,false,nullptr);dialog.setAttribute(Qt::WA_DeleteOnClose,false);dialog.show();
        auto* reason=dialog.findChild<QTextEdit*>("statusAlarmReason");auto* explanation=dialog.findChild<QLabel*>("statusAlarmExplanation");
        QVERIFY(reason&&explanation&&dialog.recoveryButton());QSignalSpy recovery(dialog.recoveryButton(),&QPushButton::clicked);
        QVERIFY(Translation::instance().setLanguage("en"));
        QTRY_COMPARE(dialog.windowTitle(),QString("Profile operation incomplete"));
        QCOMPARE(dialog.recoveryButton()->text(),QString("Open Profiles"));QVERIFY(explanation->text().startsWith("Your input"));
        auto* footer=dialog.findChild<QDialogButtonBox*>();QVERIFY(footer);QTRY_COMPARE(footer->button(QDialogButtonBox::Close)->text(),QString("Done"));
        QCOMPARE(reason->toPlainText(),QString("opaque fixture reason"));QCOMPARE(recovery.count(),0);
        if(const auto out=qEnvironmentVariable("BANAPIG_UI_SCREENSHOTS");!out.isEmpty()){
            QDir().mkpath(out);UiTheme::setPreferences("dark",120);QTest::qWait(50);QVERIFY(dialog.grab().save(out+"/alarm-en-dark.png"));
        }
        QVERIFY(Translation::instance().setLanguage("zh_CN"));QTRY_COMPARE(dialog.windowTitle(),QString::fromUtf8("配置操作未完成"));
        QCOMPARE(dialog.recoveryButton()->text(),QString::fromUtf8("打开配置页"));QCOMPARE(reason->toPlainText(),QString("opaque fixture reason"));QCOMPARE(recovery.count(),0);
        QTRY_COMPARE(footer->button(QDialogButtonBox::Close)->text(),QString::fromUtf8("完成"));
    }
    void nodeLocationHints() {
        QCOMPARE(NodePresentation::icon("HK one",true).cacheKey(),NodePresentation::icon("香港 two").cacheKey());
        QCOMPARE(NodePresentation::icon("unknown one").cacheKey(),NodePresentation::icon("unknown two").cacheKey());
        NodePresentation::clearTransientCache();
        QCOMPARE(NodePresentation::location("Hong Kong fresh").code,QString("HK"));
        QCOMPARE(NodePresentation::location("HK 香港 中转 01").code,QString("HK"));
        QCOMPARE(NodePresentation::location("Japan Tokyo 02").code,QString("JP"));
        QCOMPARE(NodePresentation::location("🇸🇬 Singapore 03").code,QString("SG"));
        QCOMPARE(NodePresentation::location("🇯🇵 香港转发").code,QString("JP"));
        QCOMPARE(NodePresentation::location("US-01").label,QString("美国"));
        QVERIFY(Translation::instance().setLanguage("en"));
        QCOMPARE(NodePresentation::location("US-01").label,QString("United States"));
        QCOMPARE(NodePresentation::location("🇯🇵 香港转发").label,QString("Japan"));
        QCOMPARE(NodePresentation::location("香港").code,QString("HK"));
        QVERIFY(Translation::instance().setLanguage("zh_CN"));
        QCOMPARE(NodePresentation::location("US-01").label,QString("美国"));
        QVERIFY(NodePresentation::location("AUS route").code.isEmpty());
        QVERIFY(NodePresentation::location("VLESS unknown").code.isEmpty());
        QVERIFY(NodePresentation::location("made in nowhere").code.isEmpty());
        QVERIFY(!NodePresentation::icon("香港").isNull()); QVERIFY(!NodePresentation::icon("unknown").isNull());
        QCOMPARE(NodePresentation::iconKey("HK",true),QString("HK")); QCOMPARE(NodePresentation::iconKey("JP",true),QString("JP")); QCOMPARE(NodePresentation::iconKey("视频",true),QString("group")); QCOMPARE(NodePresentation::location("ES 马德里").code,QString("ES")); QCOMPARE(NodePresentation::location("匈牙利 01").code,QString("HU"));
        QFile manifest(QStringLiteral(BANAPIG_SOURCE_DIR "/resources/flags/manifest.json")); QVERIFY(manifest.open(QIODevice::ReadOnly)); const auto assets=QJsonDocument::fromJson(manifest.readAll()).object().value("files").toArray(); QCOMPARE(assets.size(),51);
        for (const auto& asset:assets) { const auto object=asset.toObject(); const auto code=object.value("code").toString(); const auto icon=NodePresentation::icon(code,true); QVERIFY(!icon.isNull()); QFile resource(":/flags/"+code+".png"); QVERIFY(resource.open(QIODevice::ReadOnly)); QCOMPARE(QString::fromLatin1(QCryptographicHash::hash(resource.readAll(),QCryptographicHash::Sha256).toHex()),object.value("sha256").toString()); }
        QVERIFY(NodePresentation::icon("HK",true).pixmap(24,18).toImage()!=NodePresentation::icon("JP",true).pixmap(24,18).toImage());
        QCOMPARE(NodePresentation::icon("HK",true).pixmap(24,18).toImage(),NodePresentation::icon("香港节点").pixmap(24,18).toImage());
        QCOMPARE(NodePresentation::icon("视频",true).pixmap(24,18).toImage(),NodePresentation::icon("unknown",true).pixmap(24,18).toImage());
    }
    void dashboardTabsAndSettingsFocus() {
        QTemporaryDir data; QVERIFY(seedDashboardFixture(data.path())); AppController controller(data.path(),true); QSignalSpy initialized(&controller,&AppController::initialized); controller.initialize(); QTRY_COMPARE(initialized.size(),1);
        MainWindow window(&controller); window.resize(840,560); window.show(); QApplication::setActiveWindow(&window);
        // K5/K6：首页的「更多运行信息」抽屉（含指标与内核启停）已删除；运行信息改由数据页承载。
        QVERIFY(!window.findChild<QToolButton*>("homeDetailsDisclosure"));
        QVERIFY(!window.findChild<QWidget*>("homeAdditionalInfo"));
        // 指标视图整体搬进「数据 › 流量」面板，因此对象存在但不在首页视野内。
        auto* metrics=window.findChild<QWidget*>("homeMetrics"); QVERIFY(!metrics || !metrics->isVisible());
        QVERIFY(!window.findChild<QToolButton*>("homeCoreToggle"));
        // W3：连接是独立页；进入才开始采样，切走即停。
        window.setPage(4); QCOMPARE(window.currentRoute().view,int(ViewIds::ProxyConnections));
        QVERIFY(banapig::test::requireChild<QWidget>(&window,"proxyConnectionsPage")->isVisible());
        QVERIFY(controller.connectionsVisible());
        window.setPage(0); QVERIFY(!controller.connectionsVisible()); QVERIFY(controller.connections().isEmpty());
        window.setPage(6); auto* scroll=window.findChild<QScrollArea*>("settingsDirectoryScroll"); auto* light=window.findChild<QCheckBox*>("lightweightMode"); scroll->ensureWidgetVisible(light); light->clearFocus(); light->setFocus(Qt::MouseFocusReason); QCoreApplication::processEvents(); QVERIFY(light->hasFocus()); const auto mouse=light->grab().toImage(); light->clearFocus(); banapig::test::keyboardFocus(light); QCoreApplication::processEvents(); const auto keyboard=light->grab().toImage(); QVERIFY(mouse!=keyboard); const auto before=light->isChecked(); QTest::keyClick(light,Qt::Key_Space); QCOMPARE(light->isChecked(),!before);
        QTest::mouseClick(light,Qt::LeftButton,{},QPoint(light->width()-10,light->height()/2)); QCOMPARE(light->isChecked(),before); light->clearFocus(); const auto plain=light->grab().toImage(); QTest::mouseClick(light,Qt::LeftButton,{},QPoint(light->width()-10,light->height()/2)); QTest::mouseClick(light,Qt::LeftButton,{},QPoint(light->width()-10,light->height()/2)); QCOMPARE(light->grab().toImage(),plain);
        QVERIFY(!window.findChild<QPushButton*>("applySettings"));
        QVERIFY(banapig::test::requireChild<QPushButton>(&window,"settingsDataDirectory")->property("prototypeRow").toBool());
        QVERIFY(window.findChild<QCheckBox*>("lightweightMode"));
        const auto output=qEnvironmentVariable("BANAPIG_UI_SCREENSHOTS"); if (!output.isEmpty()) { QDir().mkpath(output); QVERIFY(window.grab().save(output+"/settings-tools.png")); scroll->verticalScrollBar()->setValue(0); QVERIFY(window.grab().save(output+"/settings-list.png")); }
        QSignalSpy exited(&controller,&AppController::exitReady); controller.requestExit(); QTRY_COMPARE(exited.size(),1);
    }
    void quietMouseFocusAndGroupedSettings() {
        QTemporaryDir data; AppController controller(data.path(),true); QSignalSpy initialized(&controller,&AppController::initialized); controller.initialize(); QTRY_COMPARE(initialized.size(),1);
        MainWindow window(&controller); window.resize(840,560); window.show(); QApplication::setActiveWindow(&window);
        for (int page=0;page<8;++page) {
            window.setPage(page); QCoreApplication::processEvents();
            for (auto* widget:window.findChildren<QWidget*>()) {
                if (!widget->isVisible() || !widget->isEnabled() || widget->focusPolicy()==Qt::NoFocus || !(qobject_cast<QComboBox*>(widget) || qobject_cast<QPushButton*>(widget) || qobject_cast<QToolButton*>(widget) || qobject_cast<QLineEdit*>(widget) || qobject_cast<QSpinBox*>(widget))) continue;
                widget->clearFocus(); banapig::test::keyboardFocus(widget); QCoreApplication::processEvents(); QVERIFY2(widget->property("keyboardFocus").toBool(),qUtf8Printable(QString("page %1: %2 %3 focus %4").arg(page).arg(widget->metaObject()->className()).arg(widget->objectName()).arg(widget->hasFocus()))); widget->clearFocus(); widget->setFocus(Qt::MouseFocusReason); QCoreApplication::processEvents(); QVERIFY(!widget->property("keyboardFocus").toBool());
            }
        }
        // H3：排序收进「更多」菜单；键盘焦点样式用标题行的订阅下拉验证（同一条 QSS 规则）。
        window.setPage(6); auto* combo=window.findChild<QPushButton*>("settingsAppearanceRow"); QVERIFY(combo); combo->clearFocus(); const auto neutral=combo->grab().toImage(); combo->setFocus(Qt::MouseFocusReason); QCoreApplication::processEvents(); QCOMPARE(combo->grab().toImage(),neutral); combo->clearFocus(); banapig::test::keyboardFocus(combo); QCoreApplication::processEvents(); QVERIFY(combo->grab().toImage()!=neutral);
        // 鼠标选中下拉项不得留下键盘焦点环：用设置页的日志级别下拉（本用例没有订阅，
        // 节点区的订阅下拉是空的，弹不出列表）。
        window.setPage(6); window.navigate(Route{ViewIds::Settings,2}); auto* scroll=window.findChild<QScrollArea*>("settingsDirectoryScroll"); scroll->verticalScrollBar()->setValue(0);
        auto* runtimeEditor=banapig::test::openRuntimeSettings(window); QVERIFY(runtimeEditor); auto* popupCombo=runtimeEditor->findChild<QComboBox*>("coreLogLevel"); QVERIFY(popupCombo && popupCombo->count()>1);
         QCoreApplication::processEvents();
        popupCombo->showPopup(); QTRY_VERIFY(popupCombo->view()->isVisible()); QTest::qWait(50);
        const auto item=popupCombo->model()->index(1,0); const auto point=popupCombo->view()->visualRect(item).center();
        QCOMPARE(popupCombo->view()->indexAt(point),item);
        QMouseEvent move(QEvent::MouseMove,QPointF(point),QPointF(popupCombo->view()->viewport()->mapToGlobal(point)),Qt::NoButton,Qt::NoButton,Qt::NoModifier);
        QApplication::sendEvent(popupCombo->view()->viewport(),&move);
        QTest::mouseClick(popupCombo->view()->viewport(),Qt::LeftButton,{},point);
        QTRY_VERIFY(!popupCombo->view()->isVisible()); QCOMPARE(popupCombo->currentIndex(),1); QVERIFY(!popupCombo->property("keyboardFocus").toBool());
        // A wheel passing over a settings selector must scroll, not change the preference.
        auto* logLevel=window.findChild<QComboBox*>("coreLogLevel"); auto* portBox=window.findChild<QSpinBox*>("mixedPort"); QVERIFY(logLevel&&portBox);
        const auto logBefore=logLevel->currentIndex(); const auto portBefore=portBox->value(); logLevel->clearFocus(); portBox->clearFocus();
        auto wheel=[&](QWidget* target,int delta) { const QPointF point(target->width()/2.0,target->height()/2.0); QWheelEvent event(point,target->mapToGlobal(point.toPoint()),QPoint(),QPoint(0,delta),Qt::NoButton,Qt::NoModifier,Qt::NoScrollPhase,false); QApplication::sendEvent(target,&event); };
        wheel(logLevel,-120); QCOMPARE(logLevel->currentIndex(),logBefore);
        QApplication::setActiveWindow(runtimeEditor->window()); banapig::test::keyboardFocus(logLevel); QCoreApplication::processEvents(); wheel(logLevel,-120); QCOMPARE(logLevel->currentIndex(),logBefore); logLevel->clearFocus();
        logLevel->setCurrentIndex(logLevel->findData(controller.settings().logLevel));
        window.navigate(Route{ViewIds::Settings,1});
        wheel(portBox,-120); QCOMPARE(portBox->value(),portBefore);
        banapig::test::keyboardFocus(portBox);wheel(portBox,-120);QCOMPARE(portBox->value(),portBefore);
        QScrollArea sample;auto* fields=new QWidget;auto* fieldLayout=new QVBoxLayout(fields);
        auto* standard=new QComboBox;standard->addItems({"A","B","C"});fieldLayout->addWidget(standard);
        auto* number=new QDoubleSpinBox;number->setValue(5);fieldLayout->addWidget(number);
        auto* date=new QDateTimeEdit(QDateTime::currentDateTime());fieldLayout->addWidget(date);
        auto* slider=new QSlider(Qt::Horizontal);slider->setValue(30);fieldLayout->addWidget(slider);
        fieldLayout->addSpacing(UiTheme::ControlHeight*30);sample.setWidget(fields);sample.setWidgetResizable(true);sample.resize(300,200);sample.show();QCoreApplication::processEvents();
        const auto stamp=date->dateTime();
        for(auto* value:QList<QWidget*>{standard,number,date,slider}){banapig::test::keyboardFocus(value);wheel(value,-120);}
        QCOMPARE(standard->currentIndex(),0);QCOMPARE(number->value(),5.0);QCOMPARE(date->dateTime(),stamp);QCOMPARE(slider->value(),30);
        QVERIFY(sample.verticalScrollBar()->value()>0);
        number->setFocus();QTest::keyClick(number,Qt::Key_Up);QVERIFY(number->value()>5.0);
        QStyleOptionMenuItem plain;plain.font=window.font();plain.text="测试";plain.menuItemType=QStyleOptionMenuItem::Normal;
        const auto bare=qApp->style()->sizeFromContents(QStyle::CT_MenuItem,&plain,QSize(),nullptr);
        plain.menuHasCheckableItems=true;plain.maxIconWidth=design::ShadowrocketStyle::icons.body;
        const auto combined=qApp->style()->sizeFromContents(QStyle::CT_MenuItem,&plain,QSize(),nullptr);
        QVERIFY(combined.width()-bare.width()<=design::ShadowrocketStyle::icons.body+UiTheme::Spacing2);

        window.navigate(Route{ViewIds::Settings,1});
        // 分类路由定位同一根滚动面，不再隐藏其他一级分区。
        QVERIFY(!window.findChild<QTabBar*>("settingsCategories"));
        auto* rootScroll=window.findChild<QScrollArea*>("settingsDirectoryScroll"); QVERIFY(rootScroll->isVisible());
        const auto groups=rootScroll->widget()->findChildren<QWidget*>("settingsGroup"); QCOMPARE(groups.size(),3);
        for(auto* group:groups) { QVERIFY(group->isVisible()); QVERIFY(group->height()>=group->minimumSizeHint().height()); }
        QCOMPARE(rootScroll->horizontalScrollBar()->maximum(),0);
        // K5：控制卡在任何状态下都存在；首页不再有整卡空态或抽屉入口。
        window.setPage(0); QVERIFY(banapig::test::requireChild<QWidget>(&window,"homeControlCard")->isVisible());
        QVERIFY(!window.findChild<QWidget*>("homeOnboarding")); QVERIFY(!window.findChild<QToolButton*>("homeDetailsDisclosure"));
        QSignalSpy exited(&controller,&AppController::exitReady); controller.requestExit(); QTRY_COMPARE(exited.size(),1);
    }
    void currentGroupSelectionAndNativePreview() {
        const auto corePath = QString(BANAPIG_SOURCE_DIR) + "/cores/mihomo.exe";
        QVERIFY(QFile::exists(corePath)); QTemporaryDir data;
        auto platform = createPlatformServices(); ProfileStore store(data.path(), platform); QVERIFY(store.load().result.ok);
        Settings settings; settings.corePath = corePath; settings.startCore = false; settings.desiredProxy = false;
        // 与其余测试一致：用共享的端口选择器（它绕开系统代理并落在临时端口段之下），
        // 不要在这里另写一套——重复实现在满载时会与其它用例抢端口。
        settings.mixedPort = isolatedListenerPort();
        QVERIFY(settings.mixedPort > 0);
        QVERIFY(store.save(settings, {}).ok);
        QByteArray yaml = "proxies:\n  - {name: 香港示例, type: http, server: 127.0.0.1, port: 9}\n  - {name: 日本示例, type: http, server: 127.0.0.1, port: 9}\n  - {name: 新加坡示例, type: http, server: 127.0.0.1, port: 9}\nproxy-groups:\n  - {name: 节点选择, type: select, proxies: [DIRECT, REJECT, 香港示例, 日本示例, 新加坡示例, HK]}\n  - {name: HK, type: select, proxies: [香港示例, DIRECT]}\nrules: [\"MATCH,节点选择\"]\n";
        QByteArray services; for (int i=0;i<22;++i) services+=QString("\n  - {name: 服务 %1, type: select, proxies: [DIRECT]}").arg(i,2,10,QChar('0')).toUtf8(); yaml.replace("\nrules:",services+"\nrules:");
        const auto file = data.path() + "/sample.yaml"; QVERIFY(writeAtomic(file, yaml).ok);
        AppController controller(data.path(), true); QSignalSpy initialized(&controller, &AppController::initialized); QSignalSpy finished(&controller, &AppController::operationFinished);
        controller.initialize(); QTRY_COMPARE(initialized.count(), 1); controller.importFile("交互验证示例", file); QTRY_COMPARE(finished.count(), 1); QVERIFY(finished.last()[0].toBool());
        controller.activateProfile(controller.profiles().first().id); QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 2, 15000); QVERIFY2(finished.last()[0].toBool(), qUtf8Printable(finished.last()[1].toString())); QVERIFY(controller.state().ready);
        MainWindow window(&controller); window.setPage(2); window.show();
        window.setMemberView(0); QCoreApplication::processEvents();
        // H3：节点区是行列表（组头 + 成员行），组切换收进「更多」溢出菜单。
        // H3：节点区是行列表（组头 + 成员行），组切换收进「更多」溢出菜单。
        // 一律用 helper 现取控件：窗口在用例中途可能被重建，缓存裸指针会悬空。
        const auto listView=[&window]() -> QListView* { return window.findChild<QListView*>("nodeList"); };
        const auto listModel=[&listView]() -> QAbstractItemModel* { auto* view=listView(); if (!view) { qFatal("nodeList missing"); } return view->model(); };
        const auto memberRow=[&listModel](const QString& name) { auto* model=listModel(); if (!model) return -1; for (int row=0;row<model->rowCount();++row) if (model->data(model->index(row,0),NodeRowModel::RowKind).toInt()==1 && model->data(model->index(row,0),Qt::DisplayRole).toString()==name) return row; return -1; };
        const auto clickRow=[&listView,&listModel](int row) { auto* view=listView(); QTest::mouseClick(view->viewport(),Qt::LeftButton,{},view->visualRect(listModel()->index(row,0)).center()); };
        QVERIFY(listView()); QTRY_VERIFY_WITH_TIMEOUT(listModel()->rowCount() >= 6, 10000);   // 「节点选择」组头 + 5 个成员（含 HK 子组）
        QCOMPARE(memberRow("REJECT") > 0, true);
        // 组头折叠只改行数，不改过滤结果。
        const int expandedRows = listModel()->rowCount();
        clickRow(0); QTRY_VERIFY(listModel()->rowCount() < expandedRows);
        clickRow(0); QTRY_COMPARE(listModel()->rowCount(), expandedRows);

        // 手动组：单击成员即生效（ADR 0048），没有提交按钮。
        const auto rejectRow = memberRow("REJECT"); QVERIFY(rejectRow > 0);
        clickRow(rejectRow);
        QTRY_COMPARE(finished.count(),3); QTRY_COMPARE(controller.proxies().value("节点选择").toObject().value("now").toString(),QString("REJECT"));
        QCOMPARE(listModel()->data(listModel()->index(rejectRow,0),NodeRowModel::IsCurrent).toBool(),true);

        // Enter 与单击同义：点中的成员已是当前成员，因此不重复提交。
        const int afterClick=finished.count();
        listView()->setFocus(); QTest::keyClick(listView(), Qt::Key_Return); QCoreApplication::processEvents(); QCOMPARE(finished.count(), afterClick);
        auto shortcuts=window.findChildren<QShortcut*>();
        for (auto* shortcut:shortcuts) if (shortcut->key()==QKeySequence(Qt::Key_Escape) && shortcut->parentWidget() && shortcut->parentWidget()->isAncestorOf(listView())) { shortcut->activated(); break; }
        QTRY_VERIFY(!listView()->selectionModel()->hasSelection());

        // 「节点选择」是手动组：整段归在「手动选择」标题下。
        QCOMPARE(listModel()->data(listModel()->index(0,0),Qt::DisplayRole).toString(),QString("节点选择"));
        QCOMPARE(listModel()->data(listModel()->index(rejectRow,0),NodeRowModel::IsAutoGroup).toBool(), false);

        const auto cardOutput=qEnvironmentVariable("BANAPIG_UI_SCREENSHOTS"); if (!cardOutput.isEmpty()) { QDir().mkpath(cardOutput); QVERIFY(window.grab().save(cardOutput+"/home-nodes.png")); window.resize(840,560); QTest::qWait(50); QVERIFY(window.grab().save(cardOutput+"/home-nodes-compact.png")); }
        window.resize(940,620); QCoreApplication::processEvents();

        // 「最近选择」由保存后的 recentSelections 驱动：上面那次 click 已经把 REJECT 写进去。
        QTRY_VERIFY_WITH_TIMEOUT(!controller.profiles().isEmpty() && !controller.profiles()[0].recentSelections.isEmpty() &&
            controller.profiles()[0].recentSelections[0].toObject().value("member").toString()==QString("REJECT"), 10000);
        QCoreApplication::processEvents(); const int settled=finished.count();
        auto* recent=window.findChild<QAction*>("recentNodes"); QVERIFY(recent); auto* recentMenu=recent->menu(); QVERIFY(recentMenu);
        QSignalSpy recentOpened(recentMenu,&QMenu::aboutToShow);
        // 菜单只读打开：不得触发任何节点切换。
        recentMenu->popup(QCursor::pos()); QTRY_COMPARE(recentOpened.size(),1); QVERIFY(!recentMenu->isEmpty());
        QCOMPARE(finished.count(),settled); recentMenu->close(); QCoreApplication::processEvents();
        QVERIFY(!banapig::test::requireChild<QAction>(&window,"automaticAction")->isEnabled());
        window.navigate(Route{0,-1,HomeAnchor::Nodes}); QCoreApplication::processEvents();
        auto* currentNode=window.findChild<QLabel*>("homeCurrentNode"); QVERIFY(currentNode);
        QCOMPARE(currentNode->text(),controller.state().ready?controller.homeNode():QString());
        QVERIFY(!banapig::test::requireChild<QLabel>(&window,"homeTakeoverStatus")->text().isEmpty());

        // 六卡删除后，「当前成员」由控制区第一行与成员行勾选共同表达（H2/H3）。
        QVERIFY(!window.findChild<QLabel*>("homeStateLine"));
        // 节点空态在实际有节点后收起。
        QWidget* hintHost = window.findChild<QWidget*>("nodeSection"); QVERIFY(hintHost);
        for (auto* hint:hintHost->findChildren<QLabel*>("emptyState")) QVERIFY(hint->isHidden());
        window.setPage(0); window.resize(940,620); QCoreApplication::processEvents();
        auto* homeScroll=window.findChild<QScrollArea*>("homeScroll"); homeScroll->verticalScrollBar()->setValue(0);
        // K5：「更多运行信息」抽屉已删除；指标视图整体搬到「数据 › 流量」，所以它
        // 不再属于首页子树——只断言首页里没有它（控件本身仍在数据页）。
        QVERIFY(!window.findChild<QWidget*>("homeAdditionalInfo"));
        QWidget* homePage = banapig::test::requireChild<QStackedWidget>(&window,"mainPages")->widget(int(ViewIds::Home)); QVERIFY(homePage);
        QVERIFY(!homePage->findChild<QWidget*>("homeMetrics"));
        window.setPage(2);
        // H3：先等上一轮切换的保存与回读都结束，再发起导入（导入在忙碌时会被拒绝）。
        QTRY_VERIFY_WITH_TIMEOUT(!controller.state().busy,10000);
        const int beforeImport=finished.count();
        // 再导入一份不同的文件（同一来源重复导入会被拒，这与本用例无关）。
        const auto secondFile = data.path() + "/second.yaml";
        QVERIFY(writeAtomic(secondFile, yaml + QByteArrayLiteral("# second")).ok);
        controller.importFile("第二份示例", secondFile); QTRY_COMPARE(finished.count(), beforeImport+1);
        const auto importError=qUtf8Printable(finished.last()[1].toString());
        QVERIFY2(finished.last()[0].toBool(),importError);
        auto* sources = window.findChild<QComboBox*>("nodeProfile"); QVERIFY(sources); QCOMPARE(sources->count(), 2); sources->setCurrentIndex(1);
        QTRY_COMPARE(listModel()->rowCount(), 0); QVERIFY(!window.findChild<QPushButton*>("chooseMember"));
        // U10：浏览不应用，只有显式使用才进入原有激活事务。
        QCOMPARE(finished.count(),beforeImport+1);
        QVERIFY(controller.settings().activeProfile!=sources->currentData().toString());
        window.navigate(Route{ViewIds::Profiles}); auto* localProfiles=window.findChild<QListView*>("proxyProfileList"); QVERIFY(localProfiles);
        const auto secondProfileIndex=localProfiles->model()->index(1,0); localProfiles->scrollTo(secondProfileIndex); QCoreApplication::processEvents();
        QTest::mouseClick(qobject_cast<ProfileCardWidget*>(localProfiles->indexWidget(secondProfileIndex))->button(ProfileCardWidget::Action::Open),Qt::LeftButton);
        auto* cardTask=window.findChild<TaskWorkspace*>("taskWorkspace");
        QTRY_VERIFY(cardTask&&cardTask->isVisible());
        QCOMPARE(finished.count(),beforeImport+1);
        banapig::test::requireChild<QPushButton>( cardTask,"taskBack")->click();
        QTRY_VERIFY(localProfiles->isVisible());
        QTest::mouseClick(qobject_cast<ProfileCardWidget*>(localProfiles->indexWidget(secondProfileIndex))->button(ProfileCardWidget::Action::Menu),Qt::LeftButton);
        auto* useMenu=window.findChild<QMenu*>("profileContextMenu");
        QTRY_VERIFY(useMenu->isVisible());
        auto* useAction=useMenu->findChild<QAction*>("profileUseAction");
        QVERIFY(useAction && useAction->isEnabled());
        useMenu->hide();
        useAction->trigger();
        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), beforeImport+2, 15000); QVERIFY2(finished.last()[0].toBool(), qUtf8Printable(finished.last()[1].toString()));
        QTRY_VERIFY_WITH_TIMEOUT(listModel()->rowCount() >= 6, 10000); QCOMPARE(controller.settings().activeProfile, sources->currentData().toString());
        // K1/K6：旧入口 5 是「数据 › 日志」，回显仍是数据页；用 currentRoute 而不是 page() 断言。
        window.setPage(5); QCoreApplication::processEvents(); QCOMPARE(window.currentRoute().view, int(ViewIds::ProxyLogs)); QCOMPARE(window.currentRoute().area, WorkspaceArea::Proxy);
        window.setPage(0); QCoreApplication::processEvents(); QCOMPARE(window.currentRoute().view,int(ViewIds::Home));
        window.setPage(2); QTRY_VERIFY(memberRow("HK") > 0);
        const auto childRow = memberRow("HK"); listView()->setCurrentIndex(listModel()->index(childRow,0));
        QCOMPARE(listModel()->data(listModel()->index(childRow,0),NodeRowModel::RowKind).toInt(),1);
        // 进入子组：与「→」同一个入口（enterSelectedGroup），这里直接触发「更多 › 进入所选策略组」。
        const auto beforeBrowse = finished.count();
        auto* enterGroupAction=window.findChild<QAction*>("enterGroup"); QVERIFY(enterGroupAction);
        QVERIFY(enterGroupAction->isEnabled()); enterGroupAction->trigger();
        QTRY_COMPARE(listModel()->rowCount(), 3);   // 「HK」组头 + 2 个成员
        QCOMPARE(finished.count(), beforeBrowse);
        auto* backGroup = window.findChild<QAction*>("backGroup"); QVERIFY(backGroup->isVisible()); backGroup->trigger(); QTRY_VERIFY(listModel()->rowCount() >= 6); QCOMPARE(finished.count(), beforeBrowse);
        window.setPage(3);
        QCOMPARE(window.currentRoute().view,int(ViewIds::Rules));
        auto* rulesTabs = window.findChild<QTabWidget*>("rulesTabs"); QVERIFY(rulesTabs); QCOMPARE(rulesTabs->currentIndex(),1);
        // P2.1：规则页只读；唯一写入口是订阅右键的 RuleOverlayDialog。
        QVERIFY(!window.findChild<QPushButton*>("addCustomRule"));
        QVERIFY(!window.findChild<QPushButton*>("advancedRules"));
        QVERIFY(!window.findChild<QPushButton*>("saveCustomRules"));
        QVERIFY(!window.findChild<QPlainTextEdit*>("customRulesEditor"));
        const QString rule = "IP-CIDR,127.0.0.1/32,DIRECT,no-resolve";
        const auto activeId = controller.state().activeProfile;
        const auto editId = activeId;   // 只读页展示“当前生效规则”，编辑必须落到活动配置
        QPointer<RuleOverlayDialog> rulesDialog = new RuleOverlayDialog(&controller, editId); rulesDialog->show();
        QTRY_VERIFY(banapig::test::requireChild<QPushButton>( rulesDialog,"addOverlayRule")->isEnabled());
        QTest::mouseClick(rulesDialog->findChild<QPushButton*>("addOverlayRule"), Qt::LeftButton);
        auto* overlayTable = rulesDialog->findChild<QTableWidget*>("prependRulesTable"); QVERIFY(overlayTable); QCOMPARE(overlayTable->rowCount(),1);
        overlayTable->item(0,0)->setText("IP-CIDR"); overlayTable->item(0,1)->setText("127.0.0.1/32"); overlayTable->item(0,2)->setText("DIRECT"); overlayTable->item(0,3)->setText("no-resolve");
        auto* overlaySave = rulesDialog->findChild<QPushButton*>("saveRuleOverlay"); QVERIFY(overlaySave->isEnabled());
        QTest::mouseClick(overlaySave, Qt::LeftButton); QTRY_COMPARE_WITH_TIMEOUT(finished.count(), beforeImport+3, 15000); QVERIFY2(finished.last()[0].toBool(), qUtf8Printable(finished.last()[1].toString()));
        QTRY_VERIFY(rulesDialog.isNull()); rulesTabs->setCurrentIndex(0); rulesTabs->setCurrentIndex(1);
        if (controller.activeRules().isEmpty()) { QString st; for (int i=0;i<200 && controller.activeRules().isEmpty();++i) { QTest::qWait(50); st=QString("ready=%1 busy=%2 view=%3 err=%4 stateText=%5 tab=%6").arg(controller.state().ready).arg(controller.state().busy).arg(window.currentRoute().view).arg(controller.rulesError()).arg(window.findChild<QLabel*>("operationMessage")?banapig::test::requireChild<QLabel>(&window,"operationMessage")->text():QString("?")) .arg(rulesTabs->currentIndex()); } qWarning("%s",qUtf8Printable(st)); }
        QTRY_VERIFY(!controller.activeRules().isEmpty()); QCOMPARE(controller.activeRules()[0].toObject().value("payload").toString(), QString("127.0.0.1/32")); QCOMPARE(controller.activeRules()[0].toObject().value("proxy").toString(), QString("DIRECT"));
        QVERIFY(controller.profiles()[0].customRules.isEmpty()); QCOMPARE(controller.profiles()[1].customRules, QStringList{rule});
        auto* ruleSearch = window.findChild<QLineEdit*>("activeRulesSearch"); auto* ruleTable = window.findChild<QTableView*>("activeRulesTable"); ruleSearch->setText("no-rule-match-example"); QCOMPARE(ruleTable->model()->rowCount(),0); ruleSearch->setText("127.0.0.1/32"); QCOMPARE(ruleTable->model()->rowCount(),1);
        const auto rulesPreview = qEnvironmentVariable("BANAPIG_UI_SCREENSHOTS"); if (!rulesPreview.isEmpty()) { QDir().mkpath(rulesPreview); window.grab().save(rulesPreview+"/rules-readonly.png"); }
        ruleSearch->clear(); rulesTabs->setCurrentIndex(0); QVERIFY(controller.activeRules().isEmpty());
        QTcpServer destination; QVERIFY(listenIsolated(destination)); QTcpSocket tunnel; tunnel.connectToHost(QHostAddress::LocalHost, controller.settings().mixedPort); QTRY_COMPARE_WITH_TIMEOUT(tunnel.state(), QAbstractSocket::ConnectedState, 10000);
        const auto address = QByteArray("127.0.0.1:") + QByteArray::number(destination.serverPort()); tunnel.write("CONNECT " + address + " HTTP/1.1\r\nHost: " + address + "\r\n\r\n"); QTRY_VERIFY(destination.hasPendingConnections()); auto* remote = destination.nextPendingConnection(); QVERIFY(remote); remote->setParent(&destination);
        window.setPage(4); QTRY_VERIFY_WITH_TIMEOUT(!controller.connections().isEmpty(), 5000); QVERIFY(controller.connectionsVisible());
        bool matched = false; for (const auto& value : controller.connections()) if (value.toObject().value("rulePayload").toString() == "127.0.0.1/32") matched = true; QVERIFY(matched);
        window.hide(); QVERIFY(!controller.connectionsVisible()); QVERIFY(controller.connections().isEmpty()); QSignalSpy hiddenUpdates(&controller, &AppController::connectionsChanged); QTest::qWait(2200); QCOMPARE(hiddenUpdates.count(), 0);
        window.show(); QTRY_VERIFY_WITH_TIMEOUT(!controller.connections().isEmpty(), 5000);
        const auto output = qEnvironmentVariable("BANAPIG_UI_SCREENSHOTS");
        if (!output.isEmpty()) {
            QVERIFY(writeAtomic(output+"/render-context.json",QJsonDocument(QJsonObject{{"device_pixel_ratio",window.devicePixelRatioF()},{"screen_device_pixel_ratio",window.screen()->devicePixelRatio()},{"logical_dpi",window.screen()->logicalDotsPerInch()},{"screen_scale_override",qEnvironmentVariable("QT_SCREEN_SCALE_FACTORS")},{"scale_factor",qEnvironmentVariable("QT_SCALE_FACTOR")},{"platform",QGuiApplication::platformName()}}).toJson()).ok);
            QVERIFY(QDir().mkpath(output));
            for (int page = 0; page < 8; ++page) {
                window.setPage(page);
                QTest::qWait(100);
                if (page == 4) QTRY_VERIFY(!controller.connections().isEmpty());
                QVERIFY(window.grab().save(output + QString("/page-%1.png").arg(page)));
                if (page == 0) {
                    auto* tools=window.findChild<QToolButton*>("nodeToolsButton");
                    QVERIFY(tools && tools->menu());
                    auto* menu=tools->menu();
                    menu->popup(tools->mapToGlobal(QPoint(0,tools->height())));
                    QTRY_VERIFY(menu->isVisible());
                    QVERIFY(menu->grab().save(output+"/node-tools-menu.png"));
                    QTest::keyClick(menu,Qt::Key_Escape);
                    QTRY_VERIFY(!menu->isVisible());
                }
            }
            for (const auto size:{QSize(1000,680),QSize(1180,810),QSize(1440,900)}) { window.resize(size); for (int page=0;page<8;++page) { window.setPage(page); QTest::qWait(20); QVERIFY(window.grab().save(output+QString("/size-%1x%2-page-%3.png").arg(size.width()).arg(size.height()).arg(page))); } }
            window.setPage(2); window.resize(840, 560); QTest::qWait(100); QVERIFY(window.grab().save(output + "/compact.png"));
            for (int page : {0, 1, 3, 4, 5, 6}) { window.setPage(page); QTest::qWait(100); if (page == 4) QTRY_VERIFY(!controller.connections().isEmpty()); QVERIFY(window.grab().save(output + QString("/compact-%1.png").arg(page))); }
            ImportDialog dialog(&window); dialog.show(); QTest::qWait(100); QVERIFY(dialog.grab().save(output + "/import.png"));
        }
        window.setPage(0); window.hide(); QVERIFY(!controller.connectionsVisible());
        GuiHost lightweight(&controller, true); lightweight.show(4); QTRY_VERIFY(!controller.connections().isEmpty()); QPointer<MainWindow> released = lightweight.window();
        released->close(); QTRY_VERIFY(released.isNull()); QVERIFY(controller.state().ready); QCOMPARE(controller.state().activeProfile, activeId); QVERIFY(!controller.connectionsVisible()); QVERIFY(controller.connections().isEmpty()); QVERIFY(controller.activeRules().isEmpty());
        tunnel.write("ping"); QTRY_VERIFY(remote->bytesAvailable() >= 4); QCOMPARE(remote->read(4), QByteArray("ping"));
        lightweight.show(2); QVERIFY(lightweight.window()->findChild<QListView*>("nodeList")->model()->rowCount() > 0); QVERIFY(controller.state().ready); lightweight.dispose();
        TrayController tray(&controller);
        int completed = finished.count();
        for (const auto& mode : {QString("global"), QString("direct"), QString("rule")}) { ++completed; controller.setMode(mode); QTRY_COMPARE(finished.count(), completed); QVERIFY(finished.last()[0].toBool()); QCOMPARE(controller.state().mode, mode); QCOMPARE(tray.visualKey(), TrayController::appearance(controller.state())); }
        window.show(); window.setPage(4); QTRY_VERIFY(!controller.connections().isEmpty()); auto* connections = window.findChild<QTableView*>("connectionsTable"); connections->selectRow(0); auto* close = window.findChild<QPushButton*>("closeSelectedConnection"); QVERIFY(close->isEnabled()); ++completed; QTest::mouseClick(close,Qt::LeftButton); QTRY_COMPARE(finished.count(),completed); QVERIFY2(finished.last()[0].toBool(),qUtf8Printable(finished.last()[1].toString())); QTRY_VERIFY(controller.connections().isEmpty()); QTRY_COMPARE(tunnel.state(),QAbstractSocket::UnconnectedState); QVERIFY(controller.state().ready); QVERIFY(!close->isEnabled());
        QVERIFY(!controller.closedConnections().isEmpty()); auto* view=window.findChild<QTabBar*>("connectionView"); view->setCurrentIndex(1); QVERIFY(connections->model()->rowCount()>0); connections->selectRow(0); QVERIFY(!close->isEnabled()); banapig::test::requireChild<QAction>(&window,"connectionDetailsAction")->trigger(); auto* detail=window.findChild<QFrame*>("nodeDetailsDrawer"); QVERIFY(detail&&detail->isVisible()); QCOMPARE(banapig::test::requireChild<QLabel>( detail,"drawerTitle")->text(),QString("连接详情")); QVERIFY(banapig::test::requireChild<QLabel>( detail,"connectionField_destination")->text().contains("127.0.0.1"));
        window.setPage(0); QTRY_VERIFY(!detail->isVisible()); QVERIFY(controller.closedConnections().isEmpty()); QVERIFY(controller.connectionTotals().isEmpty()); window.setPage(4); view->setCurrentIndex(0);
        QTcpSocket second,third; for (auto* socket:{&second,&third}) { socket->connectToHost(QHostAddress::LocalHost,controller.settings().mixedPort); QTRY_COMPARE_WITH_TIMEOUT(socket->state(),QAbstractSocket::ConnectedState,10000); socket->write("CONNECT "+address+" HTTP/1.1\r\nHost: "+address+"\r\n\r\n"); }
        QTRY_VERIFY_WITH_TIMEOUT(controller.connections().size()>=2,5000); auto* closeAll=window.findChild<QAction*>("closeAllConnections"); QVERIFY(banapig::test::requireChild<QToolButton>(&window,"closeAllConnectionsButton")->isVisible()); QVERIFY(banapig::test::requireChild<QWidget>(&window,"connectionSummary")->isVisible());
        QTimer::singleShot(0,&window,[&window] { auto* box=window.findChild<QMessageBox*>(); QVERIFY(box); box->button(QMessageBox::No)->click(); }); closeAll->trigger(); QCOMPARE(finished.size(),completed); QVERIFY(!controller.connections().isEmpty());
        ++completed; QTimer::singleShot(0,&window,[&window] { auto* box=window.findChild<QMessageBox*>(); QVERIFY(box); box->button(QMessageBox::Yes)->click(); }); closeAll->trigger(); QTRY_COMPARE(finished.size(),completed); QVERIFY(finished.last()[0].toBool()); QTRY_VERIFY(controller.connections().isEmpty()); QTRY_COMPARE(second.state(),QAbstractSocket::UnconnectedState); QTRY_COMPARE(third.state(),QAbstractSocket::UnconnectedState); QVERIFY(controller.closedConnections().size()>=2); QVERIFY(controller.state().ready);
        window.setPage(6); banapig::test::requireChild<QAction>(&window,"previewActiveConfig")->trigger(); QPointer<QDialog> config; QTRY_VERIFY((config=window.findChild<QDialog*>("configPreview"))); QVERIFY(config->findChild<QPlainTextEdit*>()->isReadOnly()); QVERIFY(config->findChild<QPlainTextEdit*>()->toPlainText().contains("[redacted]")); window.hide(); QTRY_VERIFY(config.isNull());
        // K7：同一张卡片网格承载两份本地配置；菜单始终绑定当前卡片 ID。
        window.show(); window.setPage(1); auto* profiles=window.findChild<QListView*>("proxyProfileList");
        auto* menu=window.findChild<QMenu*>("profileContextMenu"); QVERIFY(profiles && menu);
        const auto target=profiles->model()->index(0,0).data(ProfileRowModel::ProfileId).toString(),active=controller.state().activeProfile; const auto corePid=controller.coreProcessId(); const int beforeRename=finished.size();
        QCOMPARE(profiles->model()->rowCount(),2);
        window.activateWindow(); QApplication::setActiveWindow(&window); QTest::qWait(50);
        const auto rowPoint=ProfileCardWidget::surfaceRect(profiles->visualRect(profiles->model()->index(0,0))).center();
        QContextMenuEvent rowMenu(QContextMenuEvent::Mouse,rowPoint,profiles->viewport()->mapToGlobal(rowPoint)); QApplication::sendEvent(profiles->viewport(),&rowMenu);
        QTRY_VERIFY(menu->isVisible()); QCOMPARE(menu->property("contextProfileId").toString(),target); QCOMPARE(menu->property("profileKind").toString(),QString("local")); menu->hide();
        menu->actions().at(1)->trigger();
        auto* sourceEditor=window.findChild<QDialog*>("profilePolicyDialog"); QVERIFY(sourceEditor);
        auto* nameInput=sourceEditor->findChild<QLineEdit*>("profileEditName"); QVERIFY(nameInput); nameInput->setText("右键重命名示例");
        sourceEditor->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Save)->click();
        QTRY_COMPARE(finished.size(),beforeRename+1); QVERIFY(finished.last()[0].toBool());
        QCOMPARE(controller.state().activeProfile,active); QCOMPARE(controller.coreProcessId(),corePid);
        bool renamed=false; for (const auto& profile:controller.profiles()) if (profile.id==target) { QCOMPARE(profile.name,QString("右键重命名示例")); renamed=true; } QVERIFY(renamed);
        auto* workspace=window.findChild<TaskWorkspace*>("taskWorkspace"); QVERIFY(workspace);
        banapig::test::requireChild<QPushButton>( workspace,"taskBack")->click();
        QApplication::setActiveWindow(&window); profiles->setFocus(); QCoreApplication::processEvents(); QTest::keyClick(profiles,Qt::Key_F10,Qt::ShiftModifier); QTRY_VERIFY(menu->isVisible()); menu->hide(); // K7：列表底部留白处的右键不针对任何行，也不弹菜单；同一列表的两个菜单互斥。
        const QPoint blankPoint(20,profiles->viewport()->height()-5); const QModelIndex blankIndex=profiles->indexAt(blankPoint);
        if (!blankIndex.isValid()) {
            QContextMenuEvent blankMenu(QContextMenuEvent::Mouse,blankPoint,profiles->viewport()->mapToGlobal(blankPoint)); QApplication::sendEvent(profiles->viewport(),&blankMenu); QVERIFY(!menu->isVisible());
        }   // 列表恰好铺满视口（无留白）时不构造该事件，避免点中最后一行本身。

        // H3：节点区改为行列表。P3-A：测速/取消是工具条上的可见入口，进行中状态与
        // 「为什么切不动」都由 nodeActionHint 明说。
        auto& observedState=const_cast<AppState&>(controller.state());
        const auto previousProxy=observedState.proxy;
        // Expose the running node tools without taking over the host system proxy.
        observedState.proxy=ProxyState::Owned;
        emit controller.stateChanged();
        window.setPage(2);
        auto* nodeRowsView = window.findChild<QListView*>("nodeList"); QVERIFY(nodeRowsView);
        auto* viewsRows = nodeRowsView->model(); QVERIFY(viewsRows);
        QTRY_VERIFY(viewsRows->rowCount() >= 6);
        auto* nodeTestButton=window.findChild<QToolButton*>("nodeTestButton"); QVERIFY(nodeTestButton);
        QVERIFY2(window.findChild<QToolButton*>("testAllNodes")->isVisible(),"节点工具条必须有可见的测速入口（不能只藏在更多菜单里）");
        QVERIFY(!nodeTestButton->text().isEmpty());
        auto* nodeHint=window.findChild<QLabel*>("nodeActionHint"); QVERIFY(nodeHint);
        // 选中一个成员后才可测速。
        nodeRowsView->setCurrentIndex(viewsRows->index(memberRow("香港示例"),0));
        QTRY_COMPARE(nodeTestButton->text(),QString("测速"));
        QVERIFY(nodeTestButton->isEnabled());
        const auto nowBeforeTest=controller.proxies().value("节点选择").toObject().value("now").toString();
        QSignalSpy probesFinished(&controller,&AppController::nodeTestsFinished);
        controller.testNodes({"香港示例","日本示例","新加坡示例"}); QVERIFY(!controller.state().busy); QVERIFY(controller.testingNodes());
        QVERIFY(nodeRowsView->isEnabled()); QVERIFY(banapig::test::requireChild<QLineEdit>(&window,"nodeSearch")->isEnabled()); QVERIFY(!window.findChild<QPushButton*>("chooseMember"));
        // 进行中状态：同一个入口变成「取消测速」，并给出可见进度说明。
        QTRY_COMPARE(nodeTestButton->text(),QString("取消测速"));
        QVERIFY(nodeTestButton->isEnabled());
        QVERIFY(!nodeHint->isVisible());
        QVERIFY(nodeTestButton->toolTip().contains("测速"));
        // Batch measurements leave foreground selection enabled.
        QVERIFY(nodeRowsView->isEnabled());
        QVERIFY(banapig::test::requireChild<QLineEdit>(&window,"nodeSearch")->isEnabled());
        QCOMPARE(controller.proxies().value("节点选择").toObject().value("now").toString(),nowBeforeTest);
        // 「更多」菜单里的「恢复自动」在手动组上不可用。
        QVERIFY(!banapig::test::requireChild<QAction>(&window,"automaticAction")->isEnabled());
        if (!output.isEmpty()) QVERIFY(window.grab().save(output+"/proxy-testing.png"));
        // 可见入口自己就能取消：取消后文案回到「测速」，归因行收起。
        nodeTestButton->click(); QTRY_VERIFY(!controller.state().busy); QVERIFY(!controller.testingNodes());
        QTRY_COMPARE(nodeTestButton->text(),QString("测速"));
        QTRY_VERIFY(!nodeHint->isVisible());
        QVERIFY(controller.state().lastError.isEmpty()); QCOMPARE(probesFinished.size(),1); QVERIFY(probesFinished.last()[0].toBool());
        // P3-A 窄窗回归：节点工具条新增入口不得把首页挤出横向滚动（840×560 / 120% / light）。
        UiTheme::setPreferences("light",120); window.resize(840,560);
        window.setPage(0); QCoreApplication::processEvents(); QTest::qWait(30);
        auto* narrowScroll=window.findChild<QScrollArea*>("homeScroll"); QVERIFY(narrowScroll);
        auto* nodeHeading=window.findChild<QWidget*>("nodeHeading"); QVERIFY(nodeHeading);
        QVERIFY2(narrowScroll->horizontalScrollBar()->maximum()==0,
            qPrintable(QStringLiteral("homeScroll 横向溢出 %1px（节点工具条过宽）").arg(narrowScroll->horizontalScrollBar()->maximum())));
        QVERIFY2(nodeHeading->width()>=nodeHeading->minimumSizeHint().width(),"节点标题行必须容得下自己的最小宽度");
        UiTheme::setPreferences("system",100); window.resize(940,620); QCoreApplication::processEvents();

        // 卡片视图保留为「更多 › 显示方式」，测速热区与行列表的点击语义一致。
        auto* cards=window.findChild<QListView*>("nodeCards"); QVERIFY(cards);
        window.setMemberView(1); banapig::test::requireChild<QLineEdit>(&window,"nodeSearch")->clear(); QCoreApplication::processEvents();
        auto* sorted=qobject_cast<QSortFilterProxyModel*>(cards->model()); QVERIFY(sorted);
        auto* members=qobject_cast<ProxyTableModel*>(sorted->sourceModel()); QVERIFY(members);
        const auto memberIndexFor=[sorted](const QString& name) { for (int row=0;row<sorted->rowCount();++row) if (sorted->index(row,0).data(Qt::UserRole).toString()==name) return sorted->index(row,0); return QModelIndex(); };
        const auto hkIndex=memberIndexFor("香港示例"); QVERIFY(hkIndex.isValid());
        cards->setCurrentIndex(hkIndex); const auto selectedBefore=hkIndex.data(Qt::UserRole).toString();
        const auto nowBefore=controller.proxies().value("节点选择").toObject().value("now").toString(); const auto pidBefore=controller.coreProcessId();
        cards->scrollTo(hkIndex); const auto cardRect=cards->visualRect(hkIndex).adjusted(3,3,-5,-5);
        const QPoint delayPoint=WindowParts::NodeCardDelegate::delayRect(cardRect,cards->font(),hkIndex.siblingAtColumn(2).data().toString()).center();
        QVERIFY(cards->viewport()->hasMouseTracking());
        QMouseEvent hoverMove(QEvent::MouseMove,QPointF(delayPoint),QPointF(cards->viewport()->mapToGlobal(delayPoint)),Qt::NoButton,Qt::NoButton,Qt::NoModifier); QApplication::sendEvent(cards->viewport(),&hoverMove);
        QTRY_COMPARE(cards->property("nodeDelayHover").toString(),QString("香港示例")); QCOMPARE(cards->viewport()->cursor().shape(),Qt::PointingHandCursor); QVERIFY(cards->property("nodeTestEnabled").toBool());
        if (!output.isEmpty()) QVERIFY(window.grab().save(output+"/nodes-delay-hover.png"));
        QSignalSpy measured(&controller,&AppController::nodeDelay); const int beforeTest=finished.size();
        QTest::mouseClick(cards->viewport(),Qt::LeftButton,{},delayPoint); QVERIFY(controller.testingNodes());
        QTRY_COMPARE_WITH_TIMEOUT(measured.size(),1,6000); QTRY_COMPARE(probesFinished.size(),2); QCOMPARE(finished.size(),beforeTest); QCOMPARE(measured.first()[0].toString(),QString("香港示例"));
        QCOMPARE(controller.proxies().value("节点选择").toObject().value("now").toString(),nowBefore); QCOMPARE(controller.coreProcessId(),pidBefore);
        QCOMPARE(cards->currentIndex().data(Qt::UserRole).toString(),selectedBefore);
        members->setDelay("香港示例",2000,{}); const int beforeSortPress=finished.size(); QCoreApplication::processEvents(); QCOMPARE(finished.size(),beforeSortPress);
        cards->setFocus(); QApplication::setActiveWindow(&window); QTest::keyClick(cards,Qt::Key_F5); QVERIFY(controller.testingNodes()); controller.cancelTests(); QTRY_VERIFY(!controller.state().busy);
        window.setMemberView(0);
        observedState.proxy=previousProxy;
        QSignalSpy exited(&controller, &AppController::exitReady); controller.requestExit(); QTRY_COMPARE_WITH_TIMEOUT(exited.count(), 1, 5000);
    }
    void routesCarryHomeAnchorAndSettingsCategory() {
        QTemporaryDir data; AppController controller(data.path(),true); QSignalSpy initialized(&controller,&AppController::initialized); controller.initialize(); QTRY_COMPARE(initialized.size(),1);
        // 纯转换：入口 ID ↔ 路由。
        QCOMPARE(toLegacyPage(fromLegacyPage(0)),0);
        // 2026-11-30：旧编号 2 曾表达「首页节点锚点」；节点信息回到运行页后，旧入口 2 落到运行页
        // （控制区锚点），page() 仍回显 0。
        QCOMPARE(toLegacyPage(fromLegacyPage(2)),0);
        QCOMPARE(fromLegacyPage(2).view,int(ViewIds::Home)); QCOMPARE(fromLegacyPage(2).anchor,HomeAnchor::Control);
        QCOMPARE(fromLegacyPage(6).category,-1); QCOMPARE(fromLegacyPage(6).view,int(ViewIds::Settings));
        QVERIFY(isRoutableView(fromLegacyPage(0))); QVERIFY(isRoutableView(fromLegacyPage(2))); QVERIFY(isRoutableView(fromLegacyPage(7)));
        // K1：视图编号只剩 0–4；旧入口 2 与越界编号都不是视图 ID，只能经 fromLegacyPage 解释。
        // 2026-11-30：Home@Nodes 仅作旧路由兼容（键读取时归一化到运行页），旧整数 2 已落到控制区。
        QVERIFY(!isRoutableView(Route{ViewIds::Count,-1,HomeAnchor::Control}));
        QVERIFY(!isRoutableView(Route{ViewIds::Count,-1,HomeAnchor::Control})); QVERIFY(!isRoutableView(Route{-1,-1,HomeAnchor::Control}));
        QVERIFY(isRoutableView(Route{ViewIds::Home,-1,HomeAnchor::Nodes}));
        QVERIFY(isRoutableView(fromLegacyPage(2))); QCOMPARE(fromLegacyPage(2).view, int(ViewIds::Home));
        QCOMPARE(fromLegacyPage(2).anchor, HomeAnchor::Control);

        MainWindow window(&controller); window.show(); QCoreApplication::processEvents();
        // 侧栏「首页」回显入口 0；显式节点入口回显 2，且 currentRoute 才是权威。
        // 数据页把页签写回 route_.tab，所以这里用显式 tab=-1 的首页路由比较。
        window.setPage(0); QCOMPARE(window.page(),0); QCOMPARE(window.currentRoute(),fromLegacyPage(0));
        window.navigate(Route{0,-1,HomeAnchor::Nodes}); QCOMPARE(window.page(),0); QCOMPARE(window.currentRoute().anchor,HomeAnchor::Nodes);
        // 非法路由被忽略，不改变当前路由。
        window.navigate(Route{ViewIds::Count,-1,HomeAnchor::Control}); QCOMPARE(window.page(),0); QCOMPARE(window.currentRoute().anchor,HomeAnchor::Nodes);
        // K1 修正：视图 2 现在是规则视图，navigate 不再按数字猜「首页节点」。
        // 旧编号 2 只能经 fromLegacyPage 归一化；直接给 Route{2} 就是规则页。
        window.navigate(Route{2,-1,HomeAnchor::Control}); QCOMPARE(window.currentRoute().view,int(ViewIds::Rules)); QCOMPARE(window.page(),3);
        window.setPage(2); QCOMPARE(window.currentRoute(),fromLegacyPage(2)); QCOMPARE(window.currentRoute().view,int(ViewIds::Home)); QCOMPARE(window.page(),0);
        // 设置分类可深链；未指定分类时沿用当前分类。
        // K8：设置分类不再是页签，而是「视野滚到第几组」；窗口标题仍带分类名。
        // K1/K8：视图号只剩 0–4；旧编号 6 只能经 fromLegacyPage 解释。分类 2 = 内核与维护。
        window.navigate(Route{ViewIds::Settings,2}); QCOMPARE(window.page(),6); QCOMPARE(window.currentRoute().category,2);
        QVERIFY(!window.findChild<QTabBar*>("settingsCategories"));
        QList<QWidget*> groups;
        for(const auto& name:{"general","network","core"}) for(auto* group:window.findChildren<QWidget*>("settingsGroup")) if(group->property("settingsGroup").toString()==name) groups.append(group);
        QCOMPARE(groups.size(),3);
        auto* scroll=window.findChild<QScrollArea*>("settingsDirectoryScroll"); QVERIFY(scroll); QCoreApplication::processEvents();
        QTRY_VERIFY2(scroll->viewport()->rect().intersects(QRect(groups[2]->mapTo(scroll->viewport(),QPoint()),QSize(groups[2]->width(),1))),
            qUtf8Printable(QString("core top %1, scroll %2/%3, viewport %4, parent %5").arg(groups[2]->mapTo(scroll->viewport(),QPoint()).y()).arg(scroll->verticalScrollBar()->value()).arg(scroll->verticalScrollBar()->maximum()).arg(scroll->viewport()->height()).arg(scroll->objectName())));
        window.navigate(Route{ViewIds::Settings}); QCOMPARE(window.currentRoute().category,-1); QVERIFY(banapig::test::requireChild<QPushButton>(&window,"settingsRuntimeRow")->isVisible());
        window.navigate(fromLegacyPage(6)); QCOMPARE(window.currentRoute().category,-1);
        QVERIFY(banapig::test::requireChild<QCheckBox>(&window,"silentStart")->isVisible());
        // 轻量重建后 anchor 仍在。
        GuiHost host(&controller,true); host.show(Route{0,-1,HomeAnchor::Nodes}); QTRY_VERIFY(host.window()); QCOMPARE(host.window()->currentRoute().anchor,HomeAnchor::Nodes); QCOMPARE(host.window()->page(),0);
        host.dispose();

        QSignalSpy exited(&controller,&AppController::exitReady); controller.requestExit(); QTRY_COMPARE(exited.size(),1);
    }
    void titleSlotIsSingleAndWindowTitleFollowsRoute() {
        QTemporaryDir data; AppController controller(data.path(),true); QSignalSpy initialized(&controller,&AppController::initialized); controller.initialize(); QTRY_COMPARE(initialized.size(),1);
        MainWindow window(&controller); window.resize(940,620); window.show(); QCoreApplication::processEvents();
        // 页面不再自绘标题（ADR 0047）：视图名由页签与窗口标题承载。
        QCOMPARE(window.findChildren<QLabel*>("pageTitle").size(),0);
        // K1：旧的页签宿主已删除；视图名由固定顶栏（标题 + 副标题）与窗口标题共同表达。
        QVERIFY(!window.findChild<QTabBar*>("sectionNavigation"));
        auto* topbar=window.findChild<QWidget*>("topbar"); auto* topbarTitle=window.findChild<QLabel*>("topbarTitle"); QVERIFY(topbar && topbarTitle);
        QCOMPARE(topbar->height(),UiTheme::TopbarHeight); QCoreApplication::processEvents(); const QRect host=topbar->geometry();
        auto* sidebar=window.findChild<QWidget*>("sidebar"); QVERIFY(sidebar);
        auto* content=window.findChild<QWidget*>("contentSurface"); QVERIFY(content);
        QCOMPARE(topbar->parentWidget(),content);
        QCOMPARE(content->geometry().left(),sidebar->geometry().right()+1);
        QVERIFY(topbarTitle->alignment().testFlag(Qt::AlignLeft));
        QCOMPARE(topbarTitle->geometry().left(),design::ShadowrocketStyle::geometry.topbarHorizontalInset);
        QVERIFY(!window.findChild<QLabel*>("chromeBrand"));
        QVERIFY(!banapig::test::requireChild<QLabel>(&window,"topbarStatusText")->isVisible());
        QVERIFY(!window.findChild<QLabel*>("sidebarProduct"));
        // 旧入口 0/2 归一化为代理工作区的运行页（节点信息在运行页内），标题沿用工作区口径。
        window.setPage(0); QCOMPARE(topbarTitle->text(),QString("首页")); QCOMPARE(window.windowTitle(),QString("Banapig · 代理 / 运行"));
        window.setPage(2); QCOMPARE(topbarTitle->text(),QString("首页")); QCOMPARE(window.windowTitle(),QString("Banapig · 代理 / 运行"));
        window.setPage(1); QCOMPARE(topbarTitle->text(),QString("配置")); QCOMPARE(window.windowTitle(),QString("Banapig · 代理 / 配置"));
        // 同一顶栏在所有视图里位置一致：不再由各页标题行替换。
        for (const int page:{3,4,5,7}) { window.setPage(page); QCoreApplication::processEvents(); QCOMPARE(topbar->geometry(),host); QVERIFY(topbar->isVisible()); }
        // W3：兼容入口 7 落到独立的网站测试页，标题是工作区口径。
        QCOMPARE(window.windowTitle(),QString("Banapig · 代理 / 网站测试"));
        QVERIFY(banapig::test::requireChild<QWidget>(&window,"dataTabs")->isVisible());
        QVERIFY(banapig::test::requireChild<QToolButton>(&window,"workspaceData")->isChecked());
        // K8：设置页没有分类页签，窗口标题仍逐个带出三组的名称。
        window.setPage(6); QVERIFY(topbar->isVisible()); QCOMPARE(topbarTitle->text(),QString("设置"));
        const QStringList categories{"启动与托盘","本地代理","内核与数据"};
        for (int index = 0; index < categories.size(); ++index) {
            window.navigate(Route{ViewIds::Settings, index}); QCoreApplication::processEvents();
            QCOMPARE(window.currentRoute().category, index);
            QCOMPARE(window.windowTitle(),QStringLiteral("Banapig · 设置 › ") + categories[index]);
        }
        window.navigate(Route{ViewIds::Settings,2}); QCOMPARE(window.windowTitle(),QString("Banapig · 设置 › 内核与数据"));
        // 首页分区没有页签，切到分区页签不应跳进旧的节点视图。
        window.setPage(1);
        QSignalSpy exited(&controller,&AppController::exitReady); controller.requestExit(); QTRY_COMPARE(exited.size(),1);
    }
    void homeOwnsNodeSectionInOneScrollView() {
        QTemporaryDir data; QVERIFY(seedDashboardFixture(data.path())); AppController controller(data.path(),true); QSignalSpy initialized(&controller,&AppController::initialized); controller.initialize(); QTRY_COMPARE(initialized.size(),1);
        auto& homeState=const_cast<AppState&>(controller.state()); homeState.core=CoreState::Running; homeState.ready=true; homeState.proxy=ProxyState::Owned;
        MainWindow window(&controller); window.resize(940,620); window.show(); QCoreApplication::processEvents();
        // ADR 0048 + K1：节点页并入首页、网站测试并入数据页签，页面栈只剩五个视图。
        auto* stack=window.findChild<QStackedWidget*>("mainPages"); QVERIFY(stack); QCOMPARE(stack->count(),ViewIds::Count);
        auto* nodes=window.findChild<QWidget*>("nodeSection"); auto* home=window.findChild<QScrollArea*>("homeScroll"); auto* views=window.findChild<QStackedWidget*>("nodeViews");
        QVERIFY(nodes && home && views); QCOMPARE(views->parentWidget(),nodes);
        int homeIndex=-1; for (int i=0;i<stack->count();++i) if (stack->widget(i)->isAncestorOf(home)) homeIndex=i;
        QCOMPARE(homeIndex,0); QVERIFY(stack->widget(0)->isAncestorOf(nodes));
        // 视图 ID → 页面栈索引：设置与网站测试仍指向各自页面。
        window.setPage(6); QCOMPARE(stack->currentIndex(),int(ViewIds::Settings)); QCOMPARE(window.page(),6);
        // W3：旧入口 7 落在独立的网站测试页。
        window.setPage(7); QCOMPARE(stack->currentIndex(),int(ViewIds::ProxyTests)); QCOMPARE(window.page(),7);
        QCOMPARE(window.windowTitle(),QString("Banapig · 代理 / 网站测试"));
        QVERIFY(banapig::test::requireChild<QWidget>(&window,"proxyTestsPage")->isVisible());
        window.setPage(1); QCOMPARE(stack->currentIndex(),int(ViewIds::Profiles));
        // 旧整数 2（曾表达「首页节点锚点」）现在统一落到代理运行页：
        // 节点区就在运行页的滚动视图内，不再有可导航的独立节点页。
        window.setPage(0); QCoreApplication::processEvents();
        auto* inner=home->widget(); QVERIFY(inner);
        const int before=inner->height();
        window.setPage(2); QTRY_VERIFY_WITH_TIMEOUT(window.page()==0,2000);
        QCOMPARE(window.currentRoute().view,int(ViewIds::Home));
        QCOMPARE(window.currentRoute().area,WorkspaceArea::Proxy);
        QCOMPARE(window.currentRoute().anchor,HomeAnchor::Control);
        QCOMPARE(stack->currentIndex(),0);
        QVERIFY(home->isAncestorOf(nodes));
        // 代理成员页已并入运行页：旧 Members 路由落到同一屏幕，节点区不迁移控件。
        window.navigate(workspaceRoute(WorkspaceArea::Proxy,WorkspacePage::Members)); QCoreApplication::processEvents();
        QCOMPARE(window.currentRoute().view,int(ViewIds::Home));
        QCOMPARE(window.currentRoute().anchor,HomeAnchor::Control);
        QCOMPARE(stack->currentIndex(),0);
        QVERIFY(!window.findChild<QWidget*>("proxyNodesPage"));
        QVERIFY2(nodes->isVisible(), "节点区应可见：空夹具会让几何断言失效");
        QVERIFY(home->isAncestorOf(nodes));
        QVERIFY(nodes->mapTo(inner,QPoint(0,0)).y() > 0);
        QCOMPARE(inner->height(),before);
        QSignalSpy exited(&controller,&AppController::exitReady); controller.requestExit(); QTRY_COMPARE(exited.size(),1);
    }
    void emptyStatesOfferFocusableNextStep() {
        QTemporaryDir data; AppController controller(data.path(),true); QSignalSpy initialized(&controller,&AppController::initialized); controller.initialize(); QTRY_COMPARE(initialized.size(),1);
        MainWindow window(&controller); window.resize(940,620); window.show(); QCoreApplication::processEvents();
        // 快速输入常驻列表上方，高级新增使用独立窗口。
        window.setPage(1); QCoreApplication::processEvents();
        auto* profiles=window.findChild<QListView*>("proxyProfileList"); QVERIFY(profiles);
        auto* profilesAction=profiles->viewport()->findChild<QPushButton*>("emptyStateAction"); QVERIFY(profilesAction);
        QVERIFY(!profilesAction->isVisible());
        auto* combinedImport=window.findChild<QPushButton*>("combinedProfileImport"); QVERIFY(combinedImport&&combinedImport->isVisible());
        // The combined page's toolbar import opens the advanced dialog; the inline quick row is the
        // home empty-state path, so exercise that entry before asserting the quick import geometry.
        window.navigate(Route{ViewIds::Home});
        auto* homeImport=window.findChild<QPushButton*>("homeSetupAction"); QVERIFY(homeImport&&homeImport->menu());
        homeImport->menu()->actions().first()->trigger(); QCoreApplication::processEvents();
        auto* add=window.findChild<QPushButton*>("importSubscription"); QVERIFY(add&&add->isVisible());
        auto* quick=window.findChild<QWidget*>("proxyProfileQuickImport");
        auto* input=window.findChild<QLineEdit*>("proxyProfileImportInput");
        QVERIFY(quick&&quick->isVisible()&&input&&input->isVisible());
        auto* browse=quick->findChild<QToolButton*>("proxyProfileBrowse");
        auto* submit=quick->findChild<QPushButton*>("proxyProfileQuickSubmit");
        auto* entry=quick->findChild<QWidget*>("proxyProfileImportField");
        QVERIFY(browse&&submit&&entry);
        QCOMPARE(add->text(),QString("新建"));
        QVERIFY(add->icon().isNull());
        QCOMPARE(input->parentWidget(),entry);
        QCOMPARE(browse->parentWidget(),entry);
        QVERIFY(!browse->accessibleName().isEmpty());
        QVERIFY(browse->focusPolicy()&Qt::TabFocus);
        QVERIFY(quick->mapTo(&window,QPoint()).y()<profiles->mapTo(&window,QPoint()).y());
        window.resize(840,560);
        const auto shots=qEnvironmentVariable("BANAPIG_UI_SCREENSHOTS");
        for (const auto& theme:{QString("light"),QString("dark")}) {
            UiTheme::setPreferences(theme,120);
            QCoreApplication::processEvents();
            QVERIFY(quick->height()<=54);
            QVERIFY(qAbs(submit->height()-entry->height())<=2);
            QVERIFY(qAbs(add->height()-entry->height())<=2);
            for (auto* control:QList<QWidget*>{input,browse,submit,add}) {
                QVERIFY(control->isVisible());
                QVERIFY(quick->rect().contains(QRect(control->mapTo(quick,QPoint()),control->size())));
            }
            QStyleOptionFrame field;
            field.initFrom(input);
            field.lineWidth=input->style()->pixelMetric(QStyle::PM_DefaultFrameWidth,&field,input);
            const auto textArea=input->style()->subElementRect(QStyle::SE_LineEditContents,&field,input);
            QVERIFY(textArea.width()>=input->fontMetrics().horizontalAdvance(input->placeholderText())+4);
            const auto panel=quick->grab();
            const auto pixels=panel.toImage();
            QVERIFY(pixels.pixelColor(qRound(6*panel.devicePixelRatio()),pixels.height()/2)!=QColor(UiTheme::Selection));
            if (!shots.isEmpty()) { QVERIFY(QDir().mkpath(shots)); QVERIFY(window.grab().save(shots+"/quick-import-"+theme+".png")); }
        }
        UiTheme::setPreferences(controller.settings().appearance,controller.settings().textScale);
        add->click();
        QPointer<ImportDialog> dialog=window.findChild<ImportDialog*>();
        QTRY_VERIFY(dialog&&dialog->isWindow()&&dialog->isVisible());
        QVERIFY(banapig::test::requireChild<QLineEdit>( dialog,"subscriptionName")->isVisible());
        auto* sourceField=banapig::test::requireChild<QLineEdit>(dialog,"subscriptionUrl");
        auto* nameField=banapig::test::requireChild<QLineEdit>(dialog,"subscriptionName");
        QTRY_VERIFY(nameField->mapTo(dialog,QPoint()).y()>sourceField->mapTo(dialog,sourceField->rect().bottomLeft()).y());
        auto* importViewport=banapig::test::requireChild<QScrollArea>(dialog,"importScroll")->viewport();
        QTRY_VERIFY(importViewport->rect().contains(nameField->mapTo(importViewport,nameField->rect().bottomRight())));
        if (!shots.isEmpty()) QVERIFY(dialog->grab().save(shots+"/advanced-import.png"));
        dialog->reject();
        QTRY_VERIFY(dialog.isNull());
        QVERIFY(quick->isVisible());
        // 连接页：无配置时唯一空态动作直接前往配置。
        window.setPage(4); QCoreApplication::processEvents();
        auto* connections=window.findChild<QTableView*>("connectionsTable"); QVERIFY(connections);
        auto* connectionsAction=connections->viewport()->findChild<QPushButton*>("emptyStateAction"); QVERIFY(connectionsAction);
        QVERIFY(connectionsAction->isVisible()); QVERIFY(!connectionsAction->text().isEmpty()); QCOMPARE(connectionsAction->focusPolicy(),Qt::StrongFocus);
        QTest::mouseClick(connectionsAction,Qt::LeftButton); QTRY_VERIFY(add->isVisible());
        QSignalSpy exited(&controller,&AppController::exitReady); controller.requestExit(); QTRY_COMPARE(exited.size(),1);
    }
    // P4.1 反馈路由：页面级结果只出现在所属页面，跨页结果进状态栏「最近操作」段，
    // 而「当前告警」段独立存在、不被操作结果顶掉（ADR 0046 / N10）。
    void operationResultsGoToTheirOwnPage() {
        QTemporaryDir data; AppController controller(data.path(),true);
        QSignalSpy initialized(&controller,&AppController::initialized); controller.initialize(); QTRY_COMPARE(initialized.size(),1);
        MainWindow window(&controller); window.resize(940,640); window.show();
        auto* notice=window.findChild<QLabel*>("operationMessage");
        auto* alarm=window.findChild<QLabel*>("operationAlarm");
        QVERIFY(notice && alarm);
        window.setPage(1); QCoreApplication::processEvents();
        QVERIFY(!window.findChild<QLabel*>("proxyProfileImportHint"));
        banapig::test::deliverReceiptFixture(controller,false,"订阅源返回 404",OperationId::ProfileUpdate);
        QCoreApplication::processEvents();
        QVERIFY(notice->text().isEmpty());QVERIFY(alarm->toolTip().contains("404"));
        window.setPage(5); QCoreApplication::processEvents();
        QVERIFY(!window.findChild<QLabel*>("proxyProfileImportHint"));
        // 3. 跨页结果进「最近操作」段，而不是页面提示。
        banapig::test::deliverReceiptFixture(controller,false,"安装失败：权限不足",OperationId::CoreUpdate);
        QCoreApplication::processEvents();
        QVERIFY(notice->text().isEmpty());QVERIFY(alarm->toolTip().contains("权限不足"));
        // 4. 首页对象内结果（代理总开关失败）落在控制区，不进状态栏。
        window.setPage(0); QCoreApplication::processEvents();
        const auto noticeAfterCrossPage=notice->text();
        banapig::test::deliverReceiptFixture(controller,false,"请先导入并激活一个订阅，再开启代理",OperationId::ProxyToggle);
        QCoreApplication::processEvents();
        QVERIFY(!window.findChild<QLabel*>("homeControlHint")); QVERIFY(alarm->toolTip().contains("激活"));
        QCOMPARE(notice->text(),noticeAfterCrossPage);
        // 4b. 真实命令路径：代理总开关被拒绝时回执必须带 ProxyToggle 归属，由首页控制区承接；
        // 作用域若在拒绝分支之后建立，回执会掉成 Unspecified 并被状态栏当成跨页结果。
        QSignalSpy rejected(&controller,&AppController::operationFinished);
        controller.setProxyEnabled(true);
        QCOMPARE(rejected.size(),1);
        QVERIFY(!rejected.last()[0].toBool());
        QCOMPARE(qvariant_cast<OperationId>(rejected.last()[2]),OperationId::ProxyToggle);
        QCOMPARE(alarm->toolTip(),rejected.last()[1].toString());
        QCOMPARE(notice->text(),noticeAfterCrossPage);
        // 4c. 同一条根因的其余命令：早退拒绝也要带自己的归属（页面级/对象级）。
        rejected.clear(); controller.updateCustomRules("missing",{},QJsonValue());
        QCOMPARE(rejected.size(),1); QVERIFY(!rejected.last()[0].toBool());
        QCOMPARE(qvariant_cast<OperationId>(rejected.last()[2]),OperationId::RulesSave);
        rejected.clear(); controller.updateProfile("missing");
        QCOMPARE(rejected.size(),1); QVERIFY(!rejected.last()[0].toBool());
        QCOMPARE(qvariant_cast<OperationId>(rejected.last()[2]),OperationId::ProfileUpdate);
        rejected.clear(); controller.updateProfilesBatch({"missing"});
        QCOMPARE(rejected.size(),1); QVERIFY(!rejected.last()[0].toBool());
        QCOMPARE(qvariant_cast<OperationId>(rejected.last()[2]),OperationId::ProfileBatch);
        DownloadPolicy invalidDownload; invalidDownload.timeoutSeconds=0; QVERIFY(!invalidDownload.valid());
        rejected.clear(); controller.importUrl("bad",QUrl("https://example.test/source.yaml"),invalidDownload);
        QCOMPARE(rejected.size(),1); QVERIFY(!rejected.last()[0].toBool());
        QCOMPARE(qvariant_cast<OperationId>(rejected.last()[2]),OperationId::ProfileImport);
        auto& observed=const_cast<AppState&>(controller.state());observed.lastError="先前的运行问题";
        banapig::test::deliverReceiptFixture(controller,false,"新的订阅操作失败",OperationId::ProfileUpdate);QCOMPARE(alarm->toolTip(),QString("新的订阅操作失败"));
        auto* resolve=banapig::test::requireChild<QToolButton>(&window,"statusResolve");QVERIFY(resolve->menu());QVERIFY(QMetaObject::invokeMethod(resolve->menu(),"aboutToShow"));
        QAction* runtimeIssue=nullptr;for(auto* action:resolve->menu()->actions())if(action->text()=="查看运行状态问题")runtimeIssue=action;QVERIFY(runtimeIssue);runtimeIssue->trigger();
        QPointer<QDialog> context=window.findChild<QDialog*>("statusAlarmDialog");QVERIFY(context);auto* runtimeReason=banapig::test::requireChild<QTextEdit>(context,"statusAlarmReason");QCOMPARE(runtimeReason->toPlainText(),observed.lastError);context->reject();QTRY_VERIFY(context.isNull());
        window.navigate(Route{ViewIds::ProxyProfiles,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Proxy});controller.operationStarted(Result::notice("导入夹具"),OperationId::ProfileImport);
        window.navigate(Route{ViewIds::TunnelProfiles,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Tunnel});banapig::test::deliverReceiptFixture(controller,false,"原代理工作区导入失败",OperationId::ProfileImport);
        QVERIFY(QMetaObject::invokeMethod(resolve->menu(),"aboutToShow"));QAction* originalProfiles=nullptr;for(auto* action:resolve->menu()->actions())if(action->text()=="打开配置页")originalProfiles=action;QVERIFY(originalProfiles);originalProfiles->trigger();QCOMPARE(window.currentRoute().view,int(ViewIds::ProxyProfiles));QCOMPARE(window.currentRoute().area,WorkspaceArea::Proxy);
        // 5. 告警段与最近操作段互不覆盖：注入告警后，跨页结果仍然在「最近操作」段。
        QSignalSpy exited(&controller,&AppController::exitReady); controller.requestExit(); QTRY_COMPARE(exited.size(),1);
    }
    // 页级回执 tone 贯通（页1）：失败/成功都能从结果行读出语义色，且切页后由缓存重放，
    // 不是重放一次就把错误/成功色退化成中性（旧 setPageFeedback 只带文案，重放直接 setText）。
    void startupUpdateWarningsStayIndependent() {
        QTemporaryDir data; AppController controller(data.path(),true);
        QSignalSpy initialized(&controller,&AppController::initialized);controller.initialize(false);QTRY_COMPARE(initialized.size(),1);
        const auto coreError=controller.state().lastError;
        auto& state=const_cast<AppState&>(controller.state());state.appUpdateWarning="更新启动确认失败：测试拒写。请重新打开。";state.appUpdateConfirmationFailed=true;
        MainWindow window(&controller);window.show();QCoreApplication::processEvents();
        auto* alarm=banapig::test::requireChild<QLabel>(&window,"operationAlarm");
        QVERIFY(alarm->isVisible());QCOMPARE(alarm->text(),QString("更新确认失败"));QVERIFY(alarm->toolTip().contains("测试拒写"));
        AppUpdateDialog panel(&controller);panel.show();QCoreApplication::processEvents();
        auto* warning=banapig::test::requireChild<QLabel>(&panel,"appStartupWarning");QVERIFY(warning->isVisible());QVERIFY(warning->toolTip().contains("测试拒写"));
        QCOMPARE(controller.state().lastError,coreError);
        window.setPage(5);const auto previousRoute=window.currentRoute();
        auto* resolve=banapig::test::requireChild<QToolButton>(&window,"statusResolve");QVERIFY(resolve->menu());QVERIFY(QMetaObject::invokeMethod(resolve->menu(),"aboutToShow"));
        const auto actions=resolve->menu()->actions();QCOMPARE(actions.size(),2);QCOMPARE(actions.last()->text(),QString("更新与版本"));actions.first()->trigger();
        auto* detail=window.findChild<QDialog*>("statusAlarmDialog");QVERIFY(detail&&detail->isVisible());QCOMPARE(window.currentRoute(),previousRoute);QCOMPARE(detail->windowTitle(),QString("更新确认失败"));
        auto* description=banapig::test::requireChild<QLabel>(detail,"statusAlarmExplanation");QVERIFY(description->text().contains("新版本"));
        auto* technical=banapig::test::requireChild<QTextEdit>(detail,"statusAlarmReason");
        // RT09: a dedicated alert shows its reason directly, without another disclosure step.
        QVERIFY(technical->isVisible());QVERIFY(technical->isReadOnly());QCOMPARE(technical->toPlainText(),state.appUpdateWarning);
        auto* recovery=banapig::test::requireChild<QPushButton>(detail,"resolveCurrentIssue");

        QVERIFY(!detail->findChild<SettingsDisclosure*>());QCoreApplication::processEvents();
        for(auto* ancestor=recovery->parentWidget();ancestor;ancestor=ancestor->parentWidget()){
            QVERIFY(ancestor->rect().contains(QRect(recovery->mapTo(ancestor,QPoint()),recovery->size())));if(ancestor==detail)break;
        }
        const auto output=qEnvironmentVariable("BANAPIG_UI_SCREENSHOTS");
        if(!output.isEmpty()){QDir().mkpath(output);QVERIFY(detail->window()->grab().save(output+"/update-confirmation-visible.png"));}
        QVERIFY(detail->rect().contains(QRect(recovery->mapTo(detail,QPoint()),recovery->size())));
        const auto beforeRecovery=window.currentRoute();
        recovery->click();
        QDialog* settingsWindow=nullptr;
        QTRY_VERIFY((settingsWindow=window.findChild<QDialog*>("settingsWindow"))!=nullptr);
        QTRY_VERIFY(settingsWindow->isVisible());
        QCOMPARE(window.currentRoute(),beforeRecovery);
        QVERIFY(banapig::test::requireChild<QWidget>(settingsWindow,"settingsUpdateSection")->isVisible());
        settingsWindow->reject();
        state.appUpdateWarning="旧版本清理暂缓";state.appUpdateConfirmationFailed=false;controller.stateChanged();
        QVERIFY(!alarm->isVisible());QVERIFY(warning->property("tone").toString().isEmpty());
        QCOMPARE(warning->text(),QString("存储维护：暂缓自动清理"));QVERIFY(warning->toolTip().contains("清理暂缓"));
        QCoreApplication::processEvents();if(!output.isEmpty())QVERIFY(panel.grab().save(output+"/maintenance-local-neutral.png"));
        state.appUpdateWarning.clear();state.appUpdateConfirmationFailed=false;controller.stateChanged();
        QVERIFY(!alarm->isVisible());QVERIFY(!warning->isVisible());panel.close();
        QSignalSpy exited(&controller,&AppController::exitReady);controller.requestExit();QTRY_COMPARE(exited.size(),1);
    }
    void pageFeedbackKeepsToneAcrossPages() {
        QTemporaryDir data; AppController controller(data.path(),true);
        QSignalSpy initialized(&controller,&AppController::initialized); controller.initialize(); QTRY_COMPARE(initialized.size(),1);
        MainWindow window(&controller); window.resize(940,640); window.show(); window.setPage(1);
        auto* notice=banapig::test::requireChild<QLabel>(&window,"operationMessage");
        auto* failure=banapig::test::requireChild<QLabel>(&window,"operationAlarm");
        banapig::test::deliverReceiptFixture(controller,false,"订阅源返回 404",OperationId::ProfileUpdate);
        QTRY_VERIFY(failure->toolTip().contains("404"));QVERIFY(notice->text().isEmpty());
        window.setPage(5); window.setPage(1);
        QVERIFY(!window.findChild<QLabel*>("proxyProfileImportHint"));
        banapig::test::deliverReceiptFixture(controller,true,"操作完成",OperationId::ProfileUpdate);
        QTRY_VERIFY(!failure->toolTip().contains("404"));
        auto* page=banapig::test::requireChild<ProxyProfilesPage>(&window,"proxyProfilesPage");
        auto* input=banapig::test::requireChild<QLineEdit>(page,"proxyProfileImportInput");
        input->setText("invalid.conf"); banapig::test::requireChild<QPushButton>(page,"proxyProfileQuickSubmit")->click();
        QTRY_VERIFY(failure->toolTip().contains("YAML"));QVERIFY(notice->text().isEmpty());
        QVERIFY(!window.findChild<QLabel*>("proxyProfileImportHint"));
        {
            const auto languageRestore=qScopeGuard([]{Translation::instance().setLanguage("zh_CN");});
            QVERIFY(Translation::instance().setLanguage("en"));
            window.navigate(Route{ViewIds::ProxyConnections,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Proxy});QCoreApplication::processEvents();
            auto* connections=banapig::test::requireChild<ProxyConnectionsPage>(&window,"proxyConnectionsPage");QVERIFY(connections);
            auto* sampling=banapig::test::requireChild<QLabel>(connections,"connectionSamplingStatus");QVERIFY(sampling);
            auto& rows=const_cast<QJsonArray&>(controller.connections());const auto originalRows=rows;const auto originalState=controller.state();
            const auto restoreState=qScopeGuard([&]{rows=originalRows;const_cast<AppState&>(controller.state())=originalState;});
            rows=QJsonArray{QJsonObject{{"id","source-a"},{"metadata",QJsonObject{{"host","example.test"},{"network","tcp"}}}},QJsonObject{{"id","source-b"},{"metadata",QJsonObject{{"host","other.test"},{"network","tcp"}}}}};
            emit controller.connectionsChanged();QCoreApplication::processEvents();QCOMPARE(connections->table()->model()->rowCount(),2);connections->table()->selectRow(1);
            const auto identity=QPersistentModelIndex(connections->table()->model()->index(1,0));
            auto result=Result::fail(localized("AppControllerProfiles","The subscription does not exist"));
            const_cast<AppState&>(controller.state()).lastError=result.error;
            controller.operationClassified(ErrorCategory::Retryable,"BUSY");controller.operationReceipt(result,OperationId::ConnectionClose);
            QTRY_VERIFY(sampling->text().contains("Operation incomplete · The subscription does not exist"));
            QSignalSpy resets(connections->table()->model(),&QAbstractItemModel::modelReset),starts(&controller,&AppController::operationStarted),finishes(&controller,&AppController::operationFinished);
            QSignalSpy selection(connections->table()->selectionModel(),&QItemSelectionModel::selectionChanged);
            QVERIFY(Translation::instance().setLanguage("zh_CN"));QCoreApplication::processEvents();QVERIFY(sampling->text().contains("订阅不存在"));
            QCOMPARE(controller.state().lastError,result.error);QVERIFY(identity.isValid());QVERIFY(connections->table()->selectionModel()->isSelected(identity));
            QVERIFY(Translation::instance().setLanguage("en"));QCoreApplication::processEvents();QVERIFY(sampling->text().contains("The subscription does not exist"));
            QCOMPARE(resets.size(),0);QCOMPARE(selection.size(),0);QCOMPARE(starts.size(),0);QCOMPARE(finishes.size(),0);
            controller.operationStarted(Result::notice(localized("AppControllerProfiles","Downloading the subscription")));
            QCOMPARE(notice->text(),QString("Downloading the subscription"));
            QVERIFY(Translation::instance().setLanguage("zh_CN"));QCoreApplication::processEvents();QCOMPARE(notice->text(),QString("正在下载订阅"));
            QCOMPARE(starts.size(),1);QCOMPARE(finishes.size(),0);QCOMPARE(controller.state().lastError,result.error);
        }
    }

    void settingsApplyFeedbackKeepsTone() {
        QTemporaryDir data; AppController controller(data.path(),true);
        QSignalSpy initialized(&controller,&AppController::initialized);
        controller.initialize(); QTRY_COMPARE(initialized.size(),1);
        MainWindow window(&controller); window.resize(940,700); window.show(); window.setPage(6);
        auto* message=window.findChild<QLabel*>("operationMessage");
        auto* alarm=window.findChild<QLabel*>("operationAlarm"); QVERIFY(message&&alarm);
        banapig::test::deliverReceiptFixture(controller,false,"端口 7890 已被占用",OperationId::SettingsApply);
        QVERIFY(alarm->toolTip().contains("占用"));
        window.setPage(0);window.setPage(6);QVERIFY(alarm->toolTip().contains("占用"));
        banapig::test::deliverReceiptFixture(controller,true,"设置已应用",OperationId::SettingsApply);
        QVERIFY(message->text().isEmpty());QVERIFY(!alarm->toolTip().contains("占用"));

    }
    // 归属表本身是纯函数，逐条钉住，避免以后把页面级结果悄悄挪回状态栏。
    void feedbackTargetsStayExplicit() {
        using namespace banapig;
        for (const auto id:{OperationId::ProfileUpdate,OperationId::ProfileActivate,OperationId::ProfileBatch,OperationId::ProfileImport})
            QCOMPARE(feedbackTarget(id).kind,FeedbackTarget::StatusNotice);
        QCOMPARE(feedbackTarget(OperationId::ProfileImport,WorkspaceArea::Proxy).kind,FeedbackTarget::StatusNotice);
        QCOMPARE(feedbackTarget(OperationId::ProfileImport, WorkspaceArea::Tunnel).page, int(ViewIds::TunnelProfiles));
        QCOMPARE(feedbackTarget(OperationId::ProfileImport, WorkspaceArea::Tunnel).kind, FeedbackTarget::PageHint);
        for (const auto id:{OperationId::ProxyToggle,OperationId::ModeSwitch,OperationId::MemberSelect,OperationId::TunToggle})
            QCOMPARE(feedbackTarget(id).kind,FeedbackTarget::StatusNotice);
        for (const auto id:{OperationId::ConnectionClose,OperationId::ConnectionCloseAll})
            QCOMPARE(feedbackTarget(id).page, 4);
        QCOMPARE(feedbackTarget(OperationId::SettingsApply).kind,FeedbackTarget::StatusNotice);
        QCOMPARE(feedbackTarget(OperationId::RulesSave).page, 3);
        for (const auto id:{OperationId::CoreStart,OperationId::CoreStop,OperationId::CoreUpdate,OperationId::Backup,OperationId::Restore,OperationId::Unspecified})
            QCOMPARE(feedbackTarget(id).kind, FeedbackTarget::StatusNotice);
        QCOMPARE(statusNoticeText(false,"失败"), QString("操作未完成 · 失败"));
        QCOMPARE(statusNoticeText(true,"完成"), QString("完成"));
    }
    // P3 遗留：setMode/selectMember 的早退拒绝也要带当前操作归属。启动中（忙但未就绪）
    // 或已有操作在跑时，拒绝文案必须落在首页控制区提示行；按 Unspecified 发出时它会被
    // 反馈路由当成跨页结果塞进状态栏，控制区因此没有原因——这就是本用例钉住的缺陷。
    void homeControlRejectionsCarryTheirOperationAttribution() {
        QTemporaryDir data; AppController controller(data.path(),true);
        QSignalSpy initialized(&controller,&AppController::initialized);
        controller.initialize(); QTRY_COMPARE(initialized.size(),1);
        MainWindow window(&controller); window.resize(940,640); window.show();
        window.setPage(0); QCoreApplication::processEvents();
        auto* notice=window.findChild<QLabel*>("operationMessage"); QVERIFY(notice);
        QVERIFY(!window.findChild<QLabel*>("homeControlHint"));
        auto& state=const_cast<AppState&>(controller.state());
        QSignalSpy finished(&controller,&AppController::operationFinished);
        // 1) 启动中：忙且未就绪——旧实现这条早退发 2 参 Unspecified，结论只进状态栏。
        state.busy=true; state.ready=false;
        auto* alarm=banapig::test::requireChild<QLabel>(&window,"operationAlarm");
        controller.setMode("global");
        QCOMPARE(finished.size(),1);
        QVERIFY(!finished[0][0].toBool());
        QCOMPARE(qvariant_cast<OperationId>(finished[0][2]),OperationId::ModeSwitch);
        QCoreApplication::processEvents();
        QVERIFY(alarm->isVisible());
        QVERIFY2(alarm->toolTip().contains("未就绪"),qUtf8Printable(alarm->toolTip()));
        QVERIFY(notice->text().isEmpty());
        // 2) 已就绪但忙：begin() 的拒绝同样按 ModeSwitch 落到控制区。
        state.ready=true;
        controller.setMode("global");
        QCOMPARE(finished.size(),2);
        QCOMPARE(qvariant_cast<OperationId>(finished[1][2]),OperationId::ModeSwitch);
        QCoreApplication::processEvents();
        QVERIFY2(alarm->toolTip().contains("尚未结束"),qUtf8Printable(alarm->toolTip()));
        QVERIFY(notice->text().isEmpty());
        // 3) 组成员选择：早退（组不支持手动选择）同样带 MemberSelect 归属。
        controller.selectMember("G","M");
        QCOMPARE(finished.size(),3);
        QVERIFY(!finished[2][0].toBool());
        QCOMPARE(qvariant_cast<OperationId>(finished[2][2]),OperationId::MemberSelect);
        QCoreApplication::processEvents();
        QVERIFY2(alarm->toolTip().contains("策略组"),qUtf8Printable(alarm->toolTip()));
        QVERIFY(notice->text().isEmpty());
        state.busy=false; state.ready=false;
        QSignalSpy exited(&controller,&AppController::exitReady); controller.requestExit(); QTRY_COMPARE(exited.size(),1);
    }
    // 窗口层面：切到连接页会打开采样，离开会关闭——S1 搬迁后必须仍成立。
    void viewSwitchingKeepsControllerSideEffects() {
        QTemporaryDir data; AppController controller(data.path(),true);
        QSignalSpy initialized(&controller,&AppController::initialized); controller.initialize(); QTRY_COMPARE(initialized.size(),1);
        MainWindow window(&controller); window.resize(940,640); window.show();
        // 旧入口 4 = 数据 › 连接，5 = 数据 › 日志；两者都是同一个「数据」视图。
        window.setPage(4); QCoreApplication::processEvents(); QVERIFY(controller.connectionsVisible());
        window.setPage(5); QCoreApplication::processEvents(); QVERIFY(!controller.connectionsVisible());
        window.setPage(4); QCoreApplication::processEvents(); QVERIFY(controller.connectionsVisible());
        window.setPage(0); QCoreApplication::processEvents(); QVERIFY(!controller.connectionsVisible());
        QSignalSpy exited(&controller,&AppController::exitReady); controller.requestExit(); QTRY_COMPARE(exited.size(),1);
    }
    // S2 工具窗口：同一「工具+对象」第二次打开返回同一实例；对象被删时窗口关闭。
    void windowContractsIgnoreLegacyGeometryAndClampScreens(){
        QCOMPARE(taskWindowHeading("维护信息","维护信息"),QString("维护信息"));
        QCOMPARE(taskWindowHeading("规则","示例配置"),QString("规则 · 示例配置"));
        for(auto kind:{TaskWindowKind::Message,TaskWindowKind::Form,TaskWindowKind::ListEditor,TaskWindowKind::TextEditor}){
            const auto narrow=taskWindowSize(kind,{340,260},30);
            QVERIFY(narrow.preferred.width()<=308);QVERIFY(narrow.preferred.height()<=228);
            QVERIFY(narrow.minimum.width()<=308);QVERIFY(narrow.minimum.height()<=228);
        }
        QWidget parent;parent.resize(1040,720);parent.show();
        QPointer<ProfileTaskWindow> host=new ProfileTaskWindow(&parent,TaskWindowKind::Form);
        auto* editor=new TaskDialog;editor->resize(1800,1400);auto* body=new QVBoxLayout(editor);body->addWidget(new QLineEdit("保留输入"));
        const auto before=host->size();host->workspace()->configure("test","运行参数",{},[host]{host->close();});host->workspace()->mount(editor,"test","运行参数");host->show();QTest::qWait(30);
        QCOMPARE(host->width(),before.width());QVERIFY(host->height()<=before.height());QCOMPARE(host->findChild<QLabel*>("taskTitle")->text(),QString("运行参数"));
        QCOMPARE(host->findChild<QLabel*>("taskTitle")->font().pointSizeF(),UiTheme::BodyPoints);
        QVERIFY(!host->findChild<QToolButton*>("windowMinimize")->isVisible());
        QVERIFY(!host->findChild<QToolButton*>("windowMaximize")->isVisible());
        QVERIFY(host->width()<parent.width());host->close();QTRY_VERIFY(host.isNull());
    }
    void disclosureAndMenuStatesKeepDistinctMeaning(){
        QWidget parent;auto* layout=new QVBoxLayout(&parent);
        auto* row=new SettingsDisclosure("许可信息",UiIcons::Glyph::Info);row->body()->addWidget(new QLabel("GPL-3.0-or-later"));layout->addWidget(row);
        auto* anchor=new QPushButton("搜索选项");layout->addWidget(anchor);ConnectionSearchPopup popup(anchor);
        auto* option=popup.addOption("区分大小写","sampleCase","匹配大小写");popup.addOption("匹配整词","sampleWord","单词边界");popup.addOption("正则表达式","sampleRegex","正则表达式");
        parent.show();row->toggle()->click();QVERIFY(row->isExpanded());QVERIFY(!row->toggle()->isChecked());row->toggle()->click();QVERIFY(!row->isExpanded());
        popup.openBelow(anchor);QTest::qWait(30);QVERIFY(popup.width()<UiTheme::ColumnsPopupWidth);
        const auto size=option->size();QTest::mouseClick(option,Qt::LeftButton);QVERIFY(option->isChecked());QCOMPARE(option->size(),size);
        QTest::keyClick(option,Qt::Key_Space);QVERIFY(!option->isChecked());QTest::keyClick(option,Qt::Key_Escape);QVERIFY(!popup.isVisible());
    }
    void nativeRoleSamples(){
        const auto output=qEnvironmentVariable("BANAPIG_UI_SCREENSHOTS");
        QWidget parent;parent.resize(1040,720);parent.show();
        for(const auto& theme:{QString("light"),QString("dark")})for(int scale:{100,120}){
            UiTheme::setPreferences(theme,scale);
            for(auto kind:{TaskWindowKind::Message,TaskWindowKind::Form,TaskWindowKind::ListEditor}){
                QPointer<ProfileTaskWindow> host=new ProfileTaskWindow(&parent,kind);
                QWidget* editor=nullptr;QString title;
                if(kind==TaskWindowKind::Message){
                    title="操作未完成";auto* message=new AlarmDialog({title,"配置尚未保存，请检查输入后重试。已有配置仍然有效。","示例校验原因：字段内容不完整。",RecoveryTarget::Profiles},false,host->workspace());
                    editor=message;QVERIFY(!message->findChild<SettingsDisclosure*>());
                }else{
                    title=kind==TaskWindowKind::Form?"订阅来源":"编辑规则";
                    auto* dialog=new TaskDialog;auto* body=new QVBoxLayout(dialog);
                    if(kind==TaskWindowKind::Form){auto* form=new QFormLayout;form->addRow("名称",new QLineEdit("示例订阅"));form->addRow("订阅地址",new QLineEdit("https://example.test/subscription"));auto* period=new QSpinBox;period->setRange(1,720);period->setValue(12);period->setSuffix(" 小时");applyFieldWidth(period,FieldWidth::Short);form->addRow("更新周期",period);body->addLayout(form);body->addStretch();}
                    else {auto* table=new QTableWidget(16,3);WindowParts::styleTable(table);table->horizontalHeader()->setSectionResizeMode(1,QHeaderView::Stretch);table->setColumnWidth(0,160);table->setColumnWidth(2,120);table->verticalHeader()->hide();table->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);table->setHorizontalHeaderLabels({"类型","匹配内容","策略"});for(int i=0;i<16;++i){table->setItem(i,0,new QTableWidgetItem("DOMAIN-SUFFIX"));table->setItem(i,1,new QTableWidgetItem(QString("example%1.test").arg(i)));table->setItem(i,2,new QTableWidgetItem("DIRECT"));}body->addWidget(table);TaskScrolling::declareEditorOwnsScrolling(dialog);}
                    auto* actions=new QDialogButtonBox(QDialogButtonBox::Save|QDialogButtonBox::Cancel);body->addWidget(actions);editor=dialog;
                }
                host->workspace()->configure("sample",title,{},[host]{host->close();});host->workspace()->mount(editor,"sample",title);host->show();QTest::qWait(45);
                QVERIFY(host->findChild<QLabel*>("taskTitle")->text()==title);
                for(auto* box:host->findChildren<QDialogButtonBox*>())for(auto* button:box->buttons())if(button->isVisible()) {
                    for(auto* ancestor=button->parentWidget();ancestor;ancestor=ancestor->parentWidget()){
                        QVERIFY2(ancestor->rect().contains(QRect(button->mapTo(ancestor,QPoint()),button->size())),"Footer action clipped by an ancestor viewport");
                        if(ancestor==host)break;
                    }
                }
                if(!output.isEmpty()){QDir().mkpath(output);QVERIFY(host->grab().save(output+QString("/ds3-%1-%2-%3.png").arg(int(kind)).arg(theme).arg(scale)));}
                host->close();QTRY_VERIFY(host.isNull());
            }
            QPushButton anchor("搜索选项",&parent);anchor.show();ConnectionSearchPopup popup(&anchor);auto* first=popup.addOption("区分大小写","sampleCase","大小写");popup.addOption("匹配整词","sampleWord","整词");popup.addOption("正则表达式","sampleRegex","正则");first->setChecked(true);popup.openBelow(&anchor);QTest::qWait(25);
            if(!output.isEmpty())QVERIFY(popup.grab().save(output+QString("/ds3-menu-%1-%2.png").arg(theme).arg(scale)));popup.hide();
        }
        UiTheme::setPreferences("system",100);
    }
    void profileTaskWindowRetainsGuardsAndChildDraft() {
        QWidget parent;parent.resize(1040,720);parent.show();
        auto* origin=new QPushButton("来源",&parent);origin->show();origin->setFocus();
        ToolWindowRegistry registry;
        QPointer<ProfileTaskWindow> host=static_cast<ProfileTaskWindow*>(registry.show("profile-task","fixture",[&parent]{return new ProfileTaskWindow(&parent);}));
        auto* workspace=host->workspace();workspace->configure("profile:fixture:rules","示例配置",{},[host]{if(host)host->close();});
        auto* editor=new TaskDialog;editor->setObjectName("parentEditor");editor->resize(480,300);auto* layout=new QVBoxLayout(editor);auto* input=new QLineEdit;layout->addWidget(input);
        bool pending=true;DialogDraftGuard::protect(editor,[]{return false;},[&pending]{return pending;});
        workspace->mount(editor,"rules","规则");host->show();QTRY_VERIFY(editor->isVisible());
        QCOMPARE(host->width(),design::ShadowrocketStyle::formWindow.width);
        QVERIFY(host->height()<300+UiTheme::TopbarHeight);
        host->resize(620,500);const auto manuallySized=host->size();
        QVERIFY(!banapig::test::requireChild<QTabBar>( workspace,"taskTabs")->isVisible());
        QVERIFY(banapig::test::requireChild<QLabel>( workspace,"taskTitle")->text().contains("示例配置"));
        QVERIFY(!host->close());QVERIFY(host);QVERIFY(editor->isVisible());
        registry.close("profile-task","fixture");QVERIFY(registry.contains("profile-task","fixture"));
        QCOMPARE(registry.show("profile-task","fixture",[]{return static_cast<QWidget*>(nullptr);}),host.data());
        auto* child=new TaskDialog(editor);auto* childLayout=new QVBoxLayout(child);childLayout->addWidget(new QLineEdit("child draft"));
        presentTaskDialog(child);QTRY_VERIFY(child->isVisible());QVERIFY(!editor->isVisible());
        QCOMPARE(host->size(),manuallySized);
        child->reject();QTRY_VERIFY(editor->isVisible());QVERIFY(host);
        QCOMPARE(host->size(),manuallySized);workspace->select("rules");QCOMPARE(host->size(),manuallySized);
        pending=false;input->setText("draft");DialogDraftGuard::protect(editor,[input]{return !input->text().isEmpty();});
        QTimer::singleShot(0,[]{for(auto* widget:QApplication::topLevelWidgets())if(auto* box=qobject_cast<QMessageBox*>(widget))box->done(QMessageBox::No);});
        QVERIFY(!host->close());QVERIFY(host);QCOMPARE(input->text(),QString("draft"));
        int prompts=0;QTimer answer;answer.setInterval(1);
        connect(&answer,&QTimer::timeout,&parent,[&prompts]{for(auto* widget:QApplication::topLevelWidgets())if(auto* box=qobject_cast<QMessageBox*>(widget);box&&box->isVisible()){++prompts;box->button(QMessageBox::Yes)->click();}});
        answer.start();editor->reject();QTRY_VERIFY(host.isNull());answer.stop();QCOMPARE(prompts,1);
    }
    void toolWindowsAreReusedPerObject() {
        using namespace banapig;
        ToolWindowRegistry registry; int created = 0;
        const auto factory = [&created] { ++created; auto* w = new QWidget; w->setObjectName("toolFixture"); w->show(); return w; };
        auto* first = registry.show("dns", "profile-a", factory);
        auto* again = registry.show("dns", "profile-a", factory);
        QCOMPARE(created, 1);               // 第二次不再构造
        QCOMPARE(first, again);
        auto* other = registry.show("dns", "profile-b", factory);
        QCOMPARE(created, 2); QVERIFY(other != first);
        // 不同工具同对象键互不复用。
        auto* chained = registry.show("proxy-chain", "profile-a", factory);
        QCOMPARE(created, 3); QVERIFY(chained != first);
        QVERIFY(registry.contains("dns", "profile-a"));
        QVERIFY(registry.contains("dns"));  // 按工具查
        // 对象被删：只关它的窗口，另一个对象的窗口保留。
        registry.closeMissing("dns", QSet<QString>{"profile-b"});
        QVERIFY(!registry.contains("dns", "profile-a"));
        QVERIFY(registry.contains("dns", "profile-b"));
        QVERIFY(registry.contains("proxy-chain", "profile-a"));
        // 窗口自行销毁（WA_DeleteOnClose）后不能复用失效指针。
        chained->deleteLater(); QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        QVERIFY(!registry.contains("proxy-chain", "profile-a"));
        auto* recreated = registry.show("proxy-chain", "profile-a", factory);
        QCOMPARE(created, 4); QVERIFY(recreated);
        delete first; delete other; delete recreated;
    }
    // V1 状态形状：五个 state 映射到五个不同形状，且颜色仍来自 token。
    void statusStatesUseDistinctShapes() {
        using namespace banapig;
        const QList<QString> states{"success", "warning", "error", "active", "idle"};
        QSet<int> kinds; QSet<QString> names;
        for (const auto& state : states) {
            kinds.insert(int(StatusShape::kindOf(state)));
            names.insert(StatusShape::accessibleName(state));
            const auto image = StatusShape::pixmap(state, 1.0);
            QVERIFY(!image.isNull());
            QCOMPARE(image.size(), QSize(12, 12));
        }
        // 五个状态五把钥匙：色盲用户不依赖颜色也能分辨。
        QCOMPARE(kinds.size(), states.size());
        QCOMPARE(names.size(), states.size());
        // 未声明的状态退化为「空闲」，不会画出一个空白点。
        QCOMPARE(StatusShape::kindOf("unknown"), StatusShape::Kind::Dot);
        // 形状改变时像素确实不同（防止映射改了但绘制没跟上）。
        const auto solid = StatusShape::pixmap("success", 1.0).toImage();
        const auto square = StatusShape::pixmap("error", 1.0).toImage();
        QVERIFY(solid != square);
    }
    // V1 骨架屏必须真的挂在界面上：只在代码里存在、没有界面使用，等于没做。
    // 冒烟模式没有内核 API，无法稳定构造「读取中」瞬时状态，因此这里验的是接线本身：
    // 骨架块已创建在规则表的视口内，并随「就绪 + 无错误 + 尚无数据」显示。
    void rulesTableHasSkeletonWired() {
        QTemporaryDir data; AppController controller(data.path(),true);
        QSignalSpy initialized(&controller,&AppController::initialized); controller.initialize(); QTRY_COMPARE(initialized.size(),1);
        auto& state=const_cast<AppState&>(controller.state()); state.ready=true;
        MainWindow window(&controller); window.resize(940,700); window.show();
        window.setPage(3); QCoreApplication::processEvents();
        auto* tabs=window.findChild<QTabWidget*>("rulesTabs"); QVERIFY(tabs);
        tabs->setCurrentIndex(1); QCoreApplication::processEvents();
        auto* skeleton=window.findChild<QWidget*>("rulesSkeleton");
        QVERIFY2(skeleton, "规则表视口内应创建骨架占位");
        auto* table=window.findChild<QTableView*>("activeRulesTable"); QVERIFY(table);
        QCOMPARE(skeleton->parentWidget(), table->viewport());
        // 未就绪时骨架必须收起：不能把「没在读」画成「正在读」。
        state.ready=false; QCoreApplication::processEvents();
        QVERIFY(!skeleton->isVisible());
        QSignalSpy exited(&controller,&AppController::exitReady); controller.requestExit(); QTRY_COMPARE(exited.size(),1);
    }
    // V1 骨架屏：加载态给出占位块，而不是与空态相同的空白面板。
    void skeletonBlockOccupiesContentSpace() {
        using namespace banapig;
        SkeletonBlock block(3);
        block.resize(300, block.height());
        QVERIFY(block.height() > 0);
        QVERIFY(!block.testAttribute(Qt::WA_TransparentForMouseEvents) ? false : true);
        QCOMPARE(block.accessibleName(), QString("正在读取"));
        QVERIFY(block.grab().toImage().width() > 0);
    }
    // V2 用量条：有额度时显示并在列里，完全没有额度时整列隐藏（不留空白列）。
    void profileUsageColumnFollowsAvailableData() {
        QTemporaryDir data; auto platform=createPlatformServices(); ProfileStore store(data.path(),platform);
        QVERIFY(store.load().result.ok); Settings settings; settings.startCore=false;
        Profile withQuota; withQuota.id=newId(); withQuota.name="有额度"; withQuota.sourceType="url"; withQuota.source="https://example.invalid/a";
        withQuota.candidate=withQuota.active=newId();
        withQuota.subscriptionInfo=QJsonObject{{"upload","1024"},{"download","1024"},{"total","4096"}};
        Profile without; without.id=newId(); without.name="无额度"; without.sourceType="url"; without.source="https://example.invalid/b";
        without.candidate=without.active=newId();
        QVERIFY2(store.save(settings,{withQuota,without}).ok, "fixture save failed");
        { const auto reload=store.load(); QVERIFY2(reload.result.ok, qUtf8Printable("fixture reload failed: "+reload.result.error));
          QCOMPARE(reload.profiles.size(), 2); QVERIFY(reload.profiles[0].subscriptionInfo.contains("total")); }
        AppController controller(data.path(),true);
        QSignalSpy initialized(&controller,&AppController::initialized); controller.initialize(); QTRY_COMPARE(initialized.size(),1);
        MainWindow window(&controller); window.show(); window.setPage(1); QCoreApplication::processEvents();
        // 同一网格的有额度卡片显示真实摘要；无额度卡片不保留假进度。
        auto* remote=window.findChild<QListView*>("proxyProfileList"); QVERIFY(remote);
        QCOMPARE(remote->model()->rowCount(),2);
        const auto first=remote->model()->index(0,0), second=remote->model()->index(1,0);
        QCOMPARE(first.data(ProfileRowModel::UsageRatio).toDouble(), 0.5);   // 2 KiB / 4 KiB
        QVERIFY(!first.data(ProfileRowModel::UsageText).toString().isEmpty());
        QCOMPARE(second.data(ProfileRowModel::UsageRatio).toDouble(), 0.0);
        QVERIFY(second.data(ProfileRowModel::UsageText).toString().isEmpty());
        QSignalSpy exited(&controller,&AppController::exitReady); controller.requestExit(); QTRY_COMPARE(exited.size(),1);
    }
    // V3 设置行内当前值：值不在控件里的行显示现状，控件本身显示值的行不重复。
    void settingsRowsShowCurrentValue() {
        QTemporaryDir data; AppController controller(data.path(),true);
        QSignalSpy initialized(&controller,&AppController::initialized); controller.initialize(); QTRY_COMPARE(initialized.size(),1);
        MainWindow window(&controller); window.resize(940,700); window.show(); window.setPage(6); QCoreApplication::processEvents();
        const auto values = window.findChildren<QLabel*>("settingValue");
        for (auto* label : values) {
            QVERIFY(!label->text().isEmpty());
        }
        auto* coreRow=window.findChild<QPushButton*>("manageCoreUpdate");QVERIFY(coreRow);
        QCOMPARE(coreRow->accessibleDescription(),QString("未运行"));
        // P2.5：TUN 状态改由目录行承载（隐藏的 TUN 任务行已删除）。
        QVERIFY(window.findChild<QPushButton*>("settingsTunRow"));
        QVERIFY(!window.findChild<QWidget*>("tunDialog"));
        // 下拉/数字框本身显示值的行不应再挂一个当前值标签，避免同一事实两处。
        for (auto* row : window.findChildren<QWidget*>("settingRow")) {
            const auto name = row->property("settingSearchName").toString();
            if (!QStringList{"本地端口","日志等级","IPv6","统一延迟"}.contains(name)) continue;
            QVERIFY2(!row->findChild<QLabel*>("settingValue"), qPrintable(name + " 不应重复显示当前值"));
        }
        // 840×560 下不得出现横向滚动（既有约束，V3 不得退让）。
        window.resize(840,560); QCoreApplication::processEvents();
        auto* settings=window.findChild<QScrollArea*>("settingsDirectoryScroll"); QVERIFY(settings);
        QCOMPARE(settings->horizontalScrollBar()->maximum(),0);
        QSignalSpy exited(&controller,&AppController::exitReady); controller.requestExit(); QTRY_COMPARE(exited.size(),1);
    }
    // 订阅对象菜单只保留低频入口；高频使用、刷新和候选操作留在卡片。
    void menuSectionsLabelGroupsWithoutAddingCommands() {
        QTemporaryDir data; auto platform=createPlatformServices(); ProfileStore store(data.path(),platform);
        QVERIFY(store.load().result.ok); Settings settings; settings.startCore=false;
        Profile p; p.id=newId(); p.name="菜单示例"; p.sourceType="url"; p.source="https://example.invalid/x"; p.candidate=p.active=newId();
        QVERIFY(store.save(settings,{p}).ok);
        AppController controller(data.path(),true);
        QSignalSpy initialized(&controller,&AppController::initialized); controller.initialize(); QTRY_COMPARE(initialized.size(),1);
        MainWindow window(&controller); window.show(); window.setPage(1); QCoreApplication::processEvents();
        auto* cards=window.findChild<QListView*>("proxyProfileList"); QVERIFY(cards);
        const auto index=cards->model()->index(0,0);
        QTest::mouseClick(qobject_cast<ProfileCardWidget*>(cards->indexWidget(index))->button(ProfileCardWidget::Action::Menu),Qt::LeftButton);
        auto* menu=window.findChild<QMenu*>("profileContextMenu"); QVERIFY(menu);
        QCOMPARE(menu->property("contextProfileId").toString(),p.id);
        QVERIFY(menu->findChild<QAction*>("proxyProfileRenameAction"));
        QStringList labels; for (const auto* action:menu->actions()) if (!action->isSeparator()) labels.append(action->text());
        QVERIFY(labels.contains("编辑节点与组…"));QVERIFY(labels.contains("编辑 DNS…"));QVERIFY(labels.contains("使用此配置"));
        QVERIFY(!labels.join(' ').contains("刷新"));
        // 规则入口现在直接放在订阅菜单里（规则跟订阅走）。
        QVERIFY(labels.join(' ').contains("编辑分流规则"));
        menu->hide();
        QSignalSpy exited(&controller,&AppController::exitReady); controller.requestExit(); QTRY_COMPARE(exited.size(),1);
    }
    // V5 首页控制区：节点卡片带协议标签，组标题说明选路规则，失败原因落在控制区。
    void homeControlAreaStatesRoutingRulesAndFailure() {
        QTemporaryDir data; QVERIFY(seedDashboardFixture(data.path()));
        AppController controller(data.path(),true);
        QSignalSpy initialized(&controller,&AppController::initialized); controller.initialize(); QTRY_COMPARE(initialized.size(),1);
        auto& state=const_cast<AppState&>(controller.state()); state.ready=true; state.proxy=ProxyState::Owned;
        // 成员必须同时出现在 proxies 里：模型按名字回查节点对象，缺一个就会读到空对象。
        auto& proxies=const_cast<QJsonObject&>(controller.proxies());
        const QJsonObject nodeA{{"type","ss"},{"name","节点甲"}}, nodeB{{"type","trojan"},{"name","节点乙"}};
        const QJsonObject manual{{"type","Selector"},{"all",QJsonArray{"节点甲","节点乙"}},{"now","节点甲"}};
        const QJsonObject automatic{{"type","URLTest"},{"all",QJsonArray{"节点甲","节点乙"}},{"now","节点乙"}};
        proxies={{"节点甲",nodeA},{"节点乙",nodeB},{"手动组",manual},{"自动组",automatic}};
        MainWindow window(&controller); window.resize(940,700); window.show(); window.setPage(0); QCoreApplication::processEvents();
        auto* mode=window.findChild<QPushButton*>("homeRouteRow"); QVERIFY(mode); QTRY_VERIFY(mode->isEnabled());
        QTest::mouseClick(mode,Qt::LeftButton); QPointer<QMenu> routeMenu=mode->findChild<QMenu*>("routeModeMenu"); QVERIFY(routeMenu); QTRY_VERIFY(routeMenu->isVisible());
        QCOMPARE(routeMenu->actions().size(),3); int checked=0; for (auto* action:routeMenu->actions()) checked+=action->isChecked(); QCOMPARE(checked,1);
        QCOMPARE(routeMenu->actions().at(0)->property("mode").toString(),QString("rule"));
        QCOMPARE(routeMenu->actions().at(1)->property("mode").toString(),QString("global"));
        QCOMPARE(routeMenu->actions().at(2)->property("mode").toString(),QString("direct"));
        QVERIFY(routeMenu->actions().at(0)->text().contains("按配置规则分流"));
        QVERIFY(routeMenu->actions().at(1)->text().contains("所有请求走代理"));
        QVERIFY(routeMenu->actions().at(2)->text().contains("不经代理转发"));
        const QRect routePosition=routeMenu->geometry(); QTest::qWait(60); QCOMPARE(routeMenu->geometry(),routePosition);
        const QPoint anchor=mode->mapToGlobal(QPoint(mode->width(),mode->height()));
        auto* screen=QGuiApplication::screenAt(anchor);
        if (!screen) screen=mode->screen();
        const int right=qMin(anchor.x(),screen->availableGeometry().right()-3);
        QVERIFY(qAbs(routePosition.right()+1-right)<=12);
        QCOMPARE(routeMenu->grab().toImage().pixelColor(0,0).alpha(),0);
        const auto output=qEnvironmentVariable("BANAPIG_UI_SCREENSHOTS"); if (!output.isEmpty()) { QVERIFY(QDir().mkpath(output)); QVERIFY(routeMenu->grab().save(output+"/route-menu.png")); }
        QTest::keyClick(routeMenu,Qt::Key_Escape); QTRY_VERIFY(!routeMenu || !routeMenu->isVisible());
        QTest::mouseClick(mode,Qt::LeftButton); routeMenu=mode->findChild<QMenu*>("routeModeMenu"); QVERIFY(routeMenu && routeMenu->isVisible());
        window.setPage(1); QTRY_VERIFY(!routeMenu || !routeMenu->isVisible()); window.setPage(0);
        auto* filterAction=window.findChild<QAction*>("nodeFilterAction"); QVERIFY(filterAction);
        filterAction->trigger(); auto* filterPanel=window.findChild<QWidget*>("nodeFilterPopup"); QVERIFY(filterPanel);
        QTRY_VERIFY(filterPanel->isVisible()); const QRect filterPosition=filterPanel->geometry();
        QCOMPARE(filterPanel->grab().toImage().pixelColor(0,0).alpha(),0);
        QTest::qWait(60); QCOMPARE(filterPanel->geometry(),filterPosition);
        if (!output.isEmpty()) QVERIFY(filterPanel->grab().save(output+"/node-filter.png"));
        auto* region=window.findChild<QComboBox*>("nodeRegion"); QVERIFY(region && region->hasFocus());
        QKeyEvent escape(QEvent::KeyPress,Qt::Key_Escape,Qt::NoModifier);
        QCoreApplication::sendEvent(region,&escape);
        QVERIFY(!filterPanel->isVisible());
        filterAction->trigger(); QTRY_VERIFY(filterPanel->isVisible());
        window.setPage(1); QTRY_VERIFY(!filterPanel->isVisible()); window.setPage(0);
        filterAction->trigger(); QTRY_VERIFY(filterPanel->isVisible());
        window.move(window.pos()+QPoint(6,0)); QTRY_VERIFY(!filterPanel->isVisible());
        auto* hint=window.findChild<QLabel*>("nodeGroupHint"); QVERIFY(hint);
        // H3：浏览另一个策略组走「更多 › 策略组」子菜单（原 groupSwitcher_ + 卡片选择器）。
        auto* groupMenu=window.findChild<QMenu*>("nodeGroupMenu"); QVERIFY(groupMenu);
        const auto browse=[groupMenu](const QString& name) {
            for (auto* action:groupMenu->actions()) if (action->text()==name) { action->trigger(); return true; }
            return false;
        };
        // 手动组：说明「单击即切换」。
        QVERIFY(browse("手动组")); QCoreApplication::processEvents();
        QVERIFY(hint->isHidden()); QVERIFY(banapig::test::requireChild<QListView>(&window,"nodeList")->toolTip().contains("单击成员即切换"));
        QCOMPARE(hint->text(), QString("单击成员即切换；自动策略组不可手动切换。"));
        // 自动组：说明不可手动切换——交互规则不同必须就地说明。
        QVERIFY(browse("自动组")); QCoreApplication::processEvents();
        QTRY_COMPARE(hint->text(), QString("自动策略组由内核选路，不能手动切换组内成员。"));
        // 自动组的成员行整段归到「自动策略组」，且不给切换入口：回车被守卫拦住。
        auto* rows=window.findChild<QListView*>("nodeList"); QVERIFY(rows);
        QTRY_COMPARE(rows->model()->data(rows->model()->index(0,0),Qt::DisplayRole).toString(),QString("自动组"));
        // 回车不提交：自动组的成员行不给切换入口（H3 修的缺陷）。
        const auto autoNowBefore=controller.proxies().value("自动组").toObject().value("now").toString();
        rows->setCurrentIndex(rows->model()->index(1,0)); QTest::keyClick(rows,Qt::Key_Return); QCoreApplication::processEvents();
        QCOMPARE(controller.proxies().value("自动组").toObject().value("now").toString(),autoNowBefore);
        // 控制区失败原因：代理总开关被拒绝时，原因落在控制区而不是全局状态栏。
        QVERIFY(!window.findChild<QLabel*>("homeControlHint"));
        banapig::test::deliverReceiptFixture(controller,false,"请先导入并激活一个订阅，再开启代理",OperationId::ProxyToggle);
        QCoreApplication::processEvents();
        auto* failure=banapig::test::requireChild<QLabel>(&window,"operationAlarm");QVERIFY(failure->isVisible());QVERIFY(failure->toolTip().contains("激活"));
        state.ready=false;
        QSignalSpy exited(&controller,&AppController::exitReady); controller.requestExit(); QTRY_COMPARE(exited.size(),1);
    }
    // 工具栏几何：WrapLayout 在窄容器里会把按钮压成竖排；这条测试固定「工具条横向铺满、
    // 搜索框不被挤没」。窗口宽度取 940，与冒烟截图的默认尺寸一致。
    // 诊断：找出 840 宽 + 120% 字号下把首页撑出横向滚动条的控件。




    // 菜单项行高统一：不随字体、图标或勾选态漂移。
    // 真实菜单项行高统一：图标/勾选/快捷键都不改变行高，120% 字号也一致。
    void menuRowsShareOneHeight() {
        QTemporaryDir data; QVERIFY(seedDashboardFixture(data.path()));
        AppController controller(data.path(), true); QSignalSpy initialized(&controller, &AppController::initialized);
        controller.initialize(); QTRY_COMPARE(initialized.size(), 1);
        MainWindow window(&controller); window.resize(1040, 720); window.show();
        QCoreApplication::processEvents();
        // 阶梯绝对值与单源校验：token 改动必须同时改测试与设计文档。
        QCOMPARE(UiTheme::RowSection, 24);
        QCOMPARE(UiTheme::MenuRowHeight, 28);
        QCOMPARE(UiTheme::RowControl, 32);
        QCOMPARE(UiTheme::RowStandard, 36);
        QCOMPARE(UiTheme::RowBar, 44);
        QVERIFY(UiTheme::RowSection < UiTheme::MenuRowHeight);
        QVERIFY(UiTheme::MenuRowHeight < UiTheme::RowControl);
        QVERIFY(UiTheme::RowControl < UiTheme::RowStandard);
        QVERIFY(UiTheme::RowStandard < UiTheme::RowBar);
        QCOMPARE(UiTheme::TableRow, UiTheme::MenuRowHeight);
        QMenu menu(&window); menu.setObjectName("rowHeightProbe");
        auto* plain = menu.addAction(QStringLiteral("规则模式 · 按配置规则分流"));
        auto* withIcon = menu.addAction(QStringLiteral("带图标"));
        withIcon->setIcon(UiIcons::icon(UiIcons::Glyph::Globe, UiTheme::Ink));
        auto* checkable = menu.addAction(QStringLiteral("勾选项\tCtrl+1"));
        checkable->setCheckable(true); checkable->setChecked(true);
        menu.addSeparator();
        auto* disabled = menu.addAction(QStringLiteral("禁用项")); disabled->setEnabled(false);
        menu.popup(window.mapToGlobal(QPoint(40, 40)));
        QTRY_VERIFY(menu.isVisible());
        const auto assertHeights = [&menu](int* badRows) {
            int rows = 0; *badRows = 0;
            for (auto* action : menu.actions()) {
                if (action->isSeparator()) continue;
                const int height = menu.actionGeometry(action).height();
                if (height != qMax(UiTheme::MenuRowHeight,menu.fontMetrics().height()+UiTheme::Spacing2)) ++*badRows;
                ++rows;
            }
            return rows;
        };
        int badRows = 0;
        QVERIFY(assertHeights(&badRows) >= 4);
        QCOMPARE(badRows, 0);
        Q_UNUSED(plain);
        // 120% 字号：同一菜单各行共享派生高度，正文与上下内距仍完整。
        UiTheme::setPreferences("system", 120);
        QCoreApplication::processEvents();
        badRows = 0;
        QVERIFY(assertHeights(&badRows) >= 4);
        QCOMPARE(badRows, 0);
        UiTheme::setPreferences("system", 100);
        menu.close();
        QSignalSpy exited(&controller, &AppController::exitReady); controller.requestExit(); QTRY_COMPARE(exited.size(), 1);
    }

    void pageToolbarsStayHorizontal() {
        QTemporaryDir data; AppController controller(data.path(),true);
        QSignalSpy initialized(&controller,&AppController::initialized); controller.initialize(); QTRY_COMPARE(initialized.size(),1);
        MainWindow window(&controller); window.resize(940,700); window.show();
        // 连接页（视图 4）：工具条与搜索框必须在同一行铺开。
        window.setPage(4); QCoreApplication::processEvents();
        auto* connectionBar = window.findChild<QWidget*>("connectionToolbar"); QVERIFY(connectionBar);
        QVERIFY(connectionBar->isVisible());
        QVERIFY2(connectionBar->width() > 300, qUtf8Printable(QString("connectionToolbar too narrow: %1").arg(connectionBar->width())));
        QVERIFY2(connectionBar->height() < 60, qUtf8Printable(QString("connectionToolbar wrapped to %1px tall").arg(connectionBar->height())));
        auto* connectionSearch = window.findChild<QLineEdit*>("connectionsSearch"); QVERIFY(connectionSearch);
        // 阈值不绑定具体字体：系统字体切换后字宽会变，这里只要求搜索框至少容纳约 10 个字符。
        const int searchFloor = connectionSearch->fontMetrics().horizontalAdvance(QStringLiteral("搜索目标、规则")) / 3;
        QVERIFY2(connectionSearch->width() >= searchFloor, qUtf8Printable(QString("connection search too narrow: %1 (floor %2)").arg(connectionSearch->width()).arg(searchFloor)));
        // 日志页（视图 5）：同样的约束。
        window.setPage(5); QCoreApplication::processEvents();
        auto* logBar = window.findChild<QWidget*>("logToolbar"); QVERIFY(logBar);
        QVERIFY(logBar->isVisible());
        QVERIFY2(logBar->width() > 300, qUtf8Printable(QString("logToolbar too narrow: %1").arg(logBar->width())));
        QVERIFY2(logBar->height() < 60, qUtf8Printable(QString("logToolbar wrapped to %1px tall").arg(logBar->height())));
        // P2.2：回到最新是视口浮层胶囊，不占工具条骨架行（出现/消失都不改变工具条高度）。
        auto* logView = window.findChild<QPlainTextEdit*>("logView"); QVERIFY(logView);
        auto* follow = window.findChild<QPushButton*>("followLatestLogs"); QVERIFY(follow);
        QVERIFY(!logBar->isAncestorOf(follow)); QCOMPARE(follow->parentWidget(), logView->viewport());
        const int toolbarHeight = logBar->height();
        for (int i=0;i<160;++i) controller.diagnostics()->append("core",QString("record-%1").arg(i));
        QTRY_VERIFY(logView->verticalScrollBar()->maximum()>0);
        logView->verticalScrollBar()->setValue(20);
        QTRY_VERIFY(follow->isVisible()); QCOMPARE(logBar->height(), toolbarHeight);
        QSignalSpy exited(&controller,&AppController::exitReady); controller.requestExit(); QTRY_COMPARE(exited.size(),1);
    }

    // DEF-1：图标缓存按「有效 DPR」分桶，档位不再在首次调用时冻结。
    // 区分度只能来自 test-only 过渡：先在 1.5 下取图，再在不调用 invalidate() 的前提下
    // 切到 2.0 —— 旧实现命中冻结档位的旧 QIcon（36@1.64 一类），必须拿到精确的 44@2.0。
    void dpiIconCacheFollowsDpr() {
        DpiTestingGuard guard;
        UiIcons::invalidate();
        UiIcons::Testing::setScreenScalesOverride({1.0, 1.5});
        UiIcons::Testing::setDprOverride(1.5);
        const auto iconAt15 = UiIcons::icon(UiIcons::Glyph::Play);
        const auto first = iconAt15.pixmap(QSize(22, 22), 1.5);
        QCOMPARE(first.size(), QSize(33, 33));
        QCOMPARE(first.devicePixelRatio(), 1.5);
        QVERIFY2(!iconAt15.availableSizes().contains(QSize(48, 48)), "1.5 档不应已含 2.0 物理位图");
        // 不 invalidate：新 DPR 必须落到新桶，否则拿回 1.5 档的旧 QIcon。
        UiIcons::Testing::setScreenScalesOverride({1.0, 2.0});
        UiIcons::Testing::setDprOverride(2.0);
        const auto iconAt20 = UiIcons::icon(UiIcons::Glyph::Play);
        const auto second = iconAt20.pixmap(QSize(22, 22), 2.0);
        QCOMPARE(second.size(), QSize(44, 44));
        QCOMPARE(second.devicePixelRatio(), 2.0);
        // 档位本身也必须按新屏幕集合重建：2.0 档物理位图（48）只在重建后出现。
        QVERIFY2(iconAt20.availableSizes().contains(QSize(48, 48)),
                 "屏幕集合变化后必须按新档位重建 QIcon");
        // invalidate() 清缓存并递增代数，清空后仍按当前 DPR 重建。
        const quint64 generation = UiIcons::cacheGeneration();
        UiIcons::invalidate();
        QCOMPARE(UiIcons::cacheGeneration(), generation + 1);
        const auto rebuilt = UiIcons::icon(UiIcons::Glyph::Play).pixmap(QSize(22, 22), 2.0);
        QCOMPARE(rebuilt.size(), QSize(44, 44));
        QCOMPARE(rebuilt.devicePixelRatio(), 2.0);
        // 源守卫：冻结档位的静态表不得复活。
        QFile source(QStringLiteral(BANAPIG_SOURCE_DIR "/src/ui/UiIcons.cpp"));
        QVERIFY2(source.open(QIODevice::ReadOnly | QIODevice::Text), qPrintable(source.errorString()));
        const auto text = QString::fromUtf8(source.readAll());
        QVERIFY2(!text.contains(QStringLiteral("static const QList<qreal> scales")),
                 "图标档位不得再冻结为 static const QList<qreal> scales");
        QVERIFY2(text.contains(QStringLiteral("devicePixelRatio")), "缓存必须按有效 DPR 分桶");
    }

    // DEF-4：弹层描边必须落在 1 个设备像素上。旧实现用 0.5 DIP 内距 + 1 DIP 画笔，
    // 在 1.5 缩放下覆盖率 ≈1.5；新实现用 0.5/devicePixelRatioF() 内距 + 0 宽（cosmetic）画笔。
    // WA_TranslucentBackground 下必须先用 Surface 填满画布再 render()，否则透明混合会让覆盖率失真。
    void popupBorderStaysOneDevicePixel() {
        QWidget anchor; anchor.resize(120, 30); anchor.show();
        GroupPickerPopup picker(&anchor);
        picker.addChoice(QStringLiteral("DIRECT"), true);
        picker.addChoice(QStringLiteral("Proxy"), false);
        picker.openBelow(&anchor);
        QVERIFY(picker.isVisible());
        QCoreApplication::processEvents();
        const qreal dpr = picker.devicePixelRatioF();
        QVERIFY2(dpr > 1.0, "本用例需要 >1 的缩放进程（ui_components 固定 QT_SCALE_FACTOR=1.5）");
        const int physicalWidth = qRound(picker.width() * dpr);
        const int physicalHeight = qRound(picker.height() * dpr);
        QImage canvas(physicalWidth, physicalHeight, QImage::Format_ARGB32_Premultiplied);
        canvas.fill(QColor(UiTheme::Surface));
        QPainter painter(&canvas);
        painter.scale(dpr, dpr);
        picker.render(&painter);
        painter.end();
        const QColor surface(UiTheme::Surface), border(UiTheme::Border);
        // 沿水平方向累加单行像素的覆盖率：每像素取与 surface 对比度最大的通道反解混合比例。
        const auto edgeCoverage = [&](int y, int firstX, int step) {
            double total = 0.0;
            for (int i = 0; i < 6; ++i) {
                const int x = firstX + i * step;
                if (x < 0 || x >= canvas.width()) break;
                const QColor pixel = canvas.pixelColor(x, y);
                const int channels[3] = {pixel.red(), pixel.green(), pixel.blue()};
                const int from[3] = {surface.red(), surface.green(), surface.blue()};
                const int to[3] = {border.red(), border.green(), border.blue()};
                int best = -1;
                double coverage = 0.0;
                for (int c = 0; c < 3; ++c) {
                    const int delta = from[c] - to[c];
                    if (qAbs(delta) < 8) continue;
                    if (qAbs(delta) <= best) continue;
                    best = qAbs(delta);
                    coverage = qBound(0.0, double(from[c] - channels[c]) / double(delta), 1.0);
                }
                if (best < 0) continue;
                total += coverage;
            }
            return total;
        };
        const int midY = canvas.height() / 2;
        const double left = edgeCoverage(midY, 0, 1);
        const double right = edgeCoverage(midY, canvas.width() - 1, -1);
        QVERIFY2(left >= 0.9 && left <= 1.1,
                 qPrintable(QString("左边框覆盖率 %1 应≈1 设备像素（旧实现 1.5 缩放下≈1.5）").arg(left)));
        QVERIFY2(right >= 0.9 && right <= 1.1,
                 qPrintable(QString("右边框覆盖率 %1 应≈1 设备像素（旧实现 1.5 缩放下≈1.5）").arg(right)));
        picker.close();
    }

    // DEF-5：网站测试状态点必须按控件实际 DPR 生成（旧实现硬编码 setDevicePixelRatio(2)）。
    // 注意 Qt 6.10 的 QLabel 把 setPixmap 存成 QIcon、读回时按 app DPR 重新解析，
    // 「生成档位」无法在运行时观测，因此用源守卫断言生成方式，运行时只固定
    // 「逻辑尺寸仍是 statusMark.dot、dpr 跟随 app」这两个不变量。
    void websiteStatusDotsFollowDevicePixelRatio() {
        QTemporaryDir data; QVERIFY(data.isValid());
        AppController controller(data.path(), true);
        WebsiteTestsPage page(&controller);
        page.resize(900, 600);
        page.show();
        QCoreApplication::processEvents();
        const auto dots = page.findChildren<QLabel*>("websiteStatusDot");
        QVERIFY2(!dots.isEmpty(), "默认目标应生成状态点");
        const int dot = design::ShadowrocketStyle::statusMark.dot;
        for (auto* label : dots) {
            QVERIFY(!label->pixmap().isNull());
            QCOMPARE(label->pixmap().deviceIndependentSize(), QSizeF(dot, dot));
            QCOMPARE(label->pixmap().devicePixelRatio(), page.devicePixelRatioF());
            QCOMPARE(label->size(), QSize(dot, dot));
        }
        QFile source(QStringLiteral(BANAPIG_SOURCE_DIR "/src/ui/WebsiteTestsPage.cpp"));
        QVERIFY2(source.open(QIODevice::ReadOnly | QIODevice::Text), qPrintable(source.errorString()));
        const auto text = QString::fromUtf8(source.readAll());
        QVERIFY2(text.contains(QStringLiteral("devicePixelRatioF()")),
                 "状态点必须按控件实际 DPR 生成");
        QVERIFY2(!text.contains(QStringLiteral("setDevicePixelRatio(2)")),
                 "不得再把状态点位图的 DPR 硬编码为 2");
    }

    // DEF-1/DEF-2 接线：MainWindow 必须创建并启动 watcher，且它驱动的是既有
    // AppearanceNotifier::changed 刷新总线（同一批消费者）：先 invalidate、再 emit；
    // 生产 QIcon 消费者必须在 changed 里按新 DPR 重设（QToolButton 保存的是
    // QIcon 值副本，invalidate() 不会回写它）。
    void dpiWatcherDrivesPixmapRefresh() {
        DpiTestingGuard guard;
        QTemporaryDir data; QVERIFY(data.isValid());
        AppController controller(data.path(), true);
        QSignalSpy initialized(&controller, &AppController::initialized);
        controller.initialize(); QTRY_COMPARE(initialized.size(), 1);
        MainWindow window(&controller);
        auto* object = banapig::test::requireChild<QObject>(&window, "dpiWatcher");
        // DpiWatcher 是 header-only、无 Q_OBJECT 的 QObject：用 dynamic_cast 而不是 qobject_cast。
        auto* watcher = dynamic_cast<UiDpi::DpiWatcher*>(object);
        QVERIFY2(watcher, "dpiWatcher 必须是 UiDpi::DpiWatcher");
        QVERIFY2(watcher->isStarted(), "watcher 必须在窗口构造时启动");
        QVERIFY2(watcher->triggerSourceCount() >= 2, "至少接入应用级信号与每屏信号");
        auto* toolbar = banapig::test::requireChild<QToolButton>(&window, "windowClose");
        QVERIFY2(!toolbar->icon().availableSizes().contains(QSize(48, 48)),
                 "基线档位已含 2.0 物理位图时本用例无法区分新旧接线");
        quint64 generationSeenByConsumer = 0;
        QObject::connect(UiTheme::notifier(), &UiTheme::AppearanceNotifier::changed, &window,
                         [&generationSeenByConsumer] { generationSeenByConsumer = UiIcons::cacheGeneration(); });
        const quint64 generation = UiIcons::cacheGeneration();
        UiIcons::Testing::setScreenScalesOverride({1.0, 2.0});
        UiIcons::Testing::setDprOverride(2.0);
        watcher->refresh();
        // 顺序写死：消费者看到 changed 时缓存必须已经失效（反了会拿回旧 QIcon）。
        QCOMPARE(generationSeenByConsumer, generation + 1);
        QCOMPARE(UiIcons::cacheGeneration(), generation + 1);
        // 生产 QIcon 消费者按新 DPR 重设后，2.0 档物理位图必须出现在其 QIcon 里。
        QVERIFY2(toolbar->icon().availableSizes().contains(QSize(48, 48)),
                 "changed 后生产 QIcon 消费者必须按新 DPR 重设");

        // 先停掉本用例前半段创建的 watcher，避免它响应同一条信号影响"停用后不再失效"的断言。
        watcher->stop();
        // 真实接线断言：不手动调 refresh()，而是经 QGuiApplication::screenAdded 的真实信号路径触发；
        // stop() 之后同一信号必须不再引起缓存失效。
        UiIcons::Testing::setDprOverride(1.5);
        int handlerCalls = 0;
        UiDpi::DpiWatcher signalWatcher([&handlerCalls] { ++handlerCalls; UiDpi::applyDpiRefresh(); });
        signalWatcher.start();
        QVERIFY(signalWatcher.isStarted());
        QVERIFY(signalWatcher.triggerSourceCount() >= 2);
        const auto beforeSignal = UiIcons::cacheGeneration();
        UiIcons::Testing::setDprOverride(2.0);  // 让快照与基线不同
        QVERIFY(QMetaObject::invokeMethod(qApp, "screenAdded", Qt::DirectConnection, Q_ARG(QScreen*, nullptr)));
        QTest::qWait(20);
        QVERIFY2(handlerCalls >= 1, "screenAdded 信号未触发 watcher");
        QVERIFY2(UiIcons::cacheGeneration() > beforeSignal, "信号路径未失效缓存");
        signalWatcher.stop();
        const auto afterStop = UiIcons::cacheGeneration();
        UiIcons::Testing::setDprOverride(1.25);  // 再次改变快照，若仍连着就会刷新
        QMetaObject::invokeMethod(qApp, "screenAdded", Qt::DirectConnection, Q_ARG(QScreen*, nullptr));
        QTest::qWait(20);
        QCOMPARE(UiIcons::cacheGeneration(), afterStop);
        UiIcons::Testing::clear();
    }

    // W2：两个配置页共用的卡片网格只呈现调用方给的数据集。
    // 组件自己绝不把代理与隧道两个数据源合并，页面才因此互不串数据。
    void profileCardListShowsOnlyTheGivenDataset() {
        ProfileCardList list;
        list.resize(900,480);
        list.show();
        QCoreApplication::processEvents();
        auto* view = banapig::test::requireChild<QListView>(&list,"profileCardList");
        auto* model = list.model(); QVERIFY(model);
        QCOMPARE(view->model(),model);

        Profile proxy; proxy.id="proxy-1"; proxy.name="订阅甲"; proxy.sourceType="url";
        proxy.source="https://example.test/a"; proxy.active="v1"; proxy.candidate="v1";
        Profile local=proxy; local.id="proxy-2"; local.name="本地 YAML"; local.sourceType="file";
        local.source="/tmp/local.yaml";
        WireGuardProfile tunnel; tunnel.id="tunnel-1"; tunnel.name="隧道甲";
        tunnel.active="v1"; tunnel.candidate="v1";
        tunnel.summary=QJsonObject{{"peer_count",2}};

        list.setProfiles({proxy,local},{});
        QCOMPARE(model->rowCount(),2);
        for (int row=0;row<2;++row)
            QVERIFY(model->index(row,0).data(ProfileRowModel::Kind).toString()!="wireguard");
        QVERIFY(model->index(0,0).data(ProfileRowModel::ProfileId).toString()!="tunnel-1");

        // 只喂隧道数据时，代理数据集必须完全消失（不残留上一批行）。
        list.setProfiles({},{tunnel});
        QCOMPARE(model->rowCount(),1);
        QCOMPARE(model->index(0,0).data(ProfileRowModel::Kind).toString(),QString("wireguard"));
        QCOMPARE(model->index(0,0).data(ProfileRowModel::ProfileId).toString(),QString("tunnel-1"));

        // 返回列表时按 ID 恢复选择与滚动位置，而不是退回第一行。
        list.setProfiles({proxy,local},{});
        list.select("proxy-2");
        QCOMPARE(list.currentId(),QString("proxy-2"));
        list.view()->verticalScrollBar()->setValue(0);
        list.setProfiles({proxy,local},{});
        QCOMPARE(list.currentId(),QString("proxy-2"));

        // P3-B 增量刷新：同一批稳定 id 只更新行数据，卡片控件不重建，
        // 当前项、多选、键盘焦点与滚动位置都保留。
        QVector<Profile> many{proxy,local};
        for (int index=3;index<=14;++index) {
            Profile extra=proxy; extra.id=QString("proxy-%1").arg(index); extra.name=QString("订阅 %1").arg(index);
            many.append(extra);
        }
        list.setProfiles(many,{});
        QCOMPARE(model->rowCount(),14);
        QCoreApplication::processEvents();
        list.select("proxy-2");
        auto* stableCard=list.view()->indexWidget(model->index(1,0));
        QVERIFY(stableCard);
        auto* focusedButton=qobject_cast<ProfileCardWidget*>(stableCard)->button(ProfileCardWidget::Action::Menu);
        QVERIFY(focusedButton);
        QApplication::setActiveWindow(&list);
        banapig::test::keyboardFocus(focusedButton);
        QTRY_VERIFY(focusedButton->hasFocus());
        list.view()->selectionModel()->select(model->index(1,0),QItemSelectionModel::ClearAndSelect|QItemSelectionModel::Rows);
        list.view()->verticalScrollBar()->setValue(list.view()->verticalScrollBar()->maximum());
        QCoreApplication::processEvents();
        const int keptScroll=list.scrollPosition();
        QVERIFY2(keptScroll>0,"用例需要可滚动的内容才有意义");
        QVector<Profile> refreshed=many;
        const auto usageInfo=SubscriptionInfo::parse("upload=1024; download=2048; total=4096; expire=2000000000");
        for (auto& item:refreshed) { item.updated="2026-11-28T03:04:05Z"; item.subscriptionInfo=usageInfo; }
        list.setProfiles(refreshed,{});
        QCoreApplication::processEvents();
        QCOMPARE(list.view()->indexWidget(model->index(1,0)),stableCard);
        QVERIFY2(stableCard->isVisible(),"刷新不应销毁并重建卡片");
        QCOMPARE(list.currentId(),QString("proxy-2"));
        QCOMPARE(list.selectedIds(),(QStringList{"proxy-2"}));
        QVERIFY2(focusedButton->hasFocus(),"刷新后键盘焦点必须留在原卡片上");
        QCOMPARE(list.scrollPosition(),keptScroll);
        QVERIFY2(!model->index(1,0).data(ProfileRowModel::UsageText).toString().isEmpty(),"刷新后的数据必须进入卡片");
    }

    // P3-B 遗留：结构变化下增量刷新的边界必须可预期。删行仍是增量——其它卡片控件不重建，
    // 当前项/选中/键盘焦点/滚动保留；换序退回整表重置——选中与滚动按 id/位置恢复，
    // 旧卡片随之销毁，不会留一张挂在新行上、内容却属于上一份快照的控件（行身份始终是 ProfileId）。
    void profileCardListKeepsStateThroughRemovalAndReorder() {
        ProfileCardList list;
        list.resize(900,480);
        list.show();
        QCoreApplication::processEvents();
        auto* view=banapig::test::requireChild<QListView>(&list,"profileCardList");
        auto* model=list.model(); QVERIFY(model);
        const auto makeProfile=[](int index) {
            Profile profile; profile.id=QString("proxy-%1").arg(index); profile.name=QString("订阅 %1").arg(index);
            profile.sourceType="url"; profile.source="https://example.test/"+profile.id;
            profile.active="v1"; profile.candidate="v1"; profile.updated="2026-11-27T01:00:00Z";
            return profile;
        };
        QVector<Profile> snapshot;
        for (int index=0;index<16;++index) snapshot.append(makeProfile(index));
        list.setProfiles(snapshot,{});
        QCoreApplication::processEvents();
        QCOMPARE(model->rowCount(),16);
        // 固定可观察状态：当前项、选中、键盘焦点、滚动位置。
        list.select("proxy-6");
        QCOMPARE(list.currentId(),QString("proxy-6"));
        auto* card=qobject_cast<ProfileCardWidget*>(view->indexWidget(model->index(6,0)));
        QVERIFY(card);
        auto* focusedButton=card->button(ProfileCardWidget::Action::Menu);
        QVERIFY(focusedButton);
        QApplication::setActiveWindow(&list);
        banapig::test::keyboardFocus(focusedButton);
        QTRY_VERIFY(focusedButton->hasFocus());
        view->selectionModel()->select(model->index(6,0),QItemSelectionModel::ClearAndSelect|QItemSelectionModel::Rows);
        view->verticalScrollBar()->setValue(view->verticalScrollBar()->maximum()/3);
        QCoreApplication::processEvents();
        const int keptScroll=list.scrollPosition();
        QVERIFY2(keptScroll>0,"用例需要可滚动的内容才有意义");
        // 删除一行（在焦点行之前）：行号前移，其它卡片控件与其焦点不重建。
        QPointer<ProfileCardWidget> removedCard(qobject_cast<ProfileCardWidget*>(view->indexWidget(model->index(2,0))));
        QVERIFY(removedCard);
        auto shrunk=snapshot; shrunk.removeAt(2);
        list.setProfiles(shrunk,{});
        QCoreApplication::processEvents();
        QCOMPARE(model->rowCount(),15);
        QCOMPARE(model->index(2,0).data(ProfileRowModel::ProfileId).toString(),QString("proxy-3"));
        QCOMPARE(model->index(5,0).data(ProfileRowModel::ProfileId).toString(),QString("proxy-6"));
        QCOMPARE(view->indexWidget(model->index(5,0)),static_cast<QWidget*>(card));
        QVERIFY2(card->isVisible(),"删行不应销毁其它卡片");
        QVERIFY2(focusedButton->hasFocus(),"删行不应把键盘焦点甩掉");
        QCOMPARE(list.currentId(),QString("proxy-6"));
        QCOMPARE(list.selectedIds(),(QStringList{"proxy-6"}));
        QCOMPARE(list.scrollPosition(),keptScroll);
        QVERIFY2(removedCard.isNull()||!removedCard->isVisible(),"被删除的行不能留下可见的旧卡片");
        // 交换前两行：行序变化故意退回整表重置。
        const auto firstCardBefore=view->indexWidget(model->index(0,0));
        QPointer<ProfileCardWidget> cardGuard(card);
        QPointer<QAbstractButton> focusedGuard(focusedButton);
        auto swapped=shrunk; swapped.swapItemsAt(0,1);
        list.setProfiles(swapped,{});
        QCoreApplication::processEvents();
        QCOMPARE(model->rowCount(),15);
        QCOMPARE(model->index(0,0).data(ProfileRowModel::ProfileId).toString(),QString("proxy-1"));
        QCOMPARE(model->index(1,0).data(ProfileRowModel::ProfileId).toString(),QString("proxy-0"));
        QVERIFY2(view->indexWidget(model->index(0,0))!=firstCardBefore,"换序走整表重置，卡片按新顺序重建");
        // 重置是登记的退化分支：旧卡片控件不重建也不复用，但绝不能再显示在新行上。
        // （重置后旧控件仍以隐藏状态挂住，属 ProfileCardList 的既有债务，已在回归里登记。）
        QVERIFY2(!cardGuard||!cardGuard->isVisible(),"旧卡片不能继续显示在新顺序的行上");
        QVERIFY2(QApplication::focusWidget()!=focusedGuard.data(),"焦点不能留在已被替换的旧卡片上");
        // 重置后选中/当前项按 id 恢复，滚动按位置恢复（因此行序变化时不丢用户上下文）。
        QCOMPARE(list.currentId(),QString("proxy-6"));
        QCOMPARE(list.selectedIds(),(QStringList{"proxy-6"}));
        QTRY_COMPARE(list.scrollPosition(),keptScroll);
        // 重建的卡片必须显示自己的新行，而不是上一份快照的旧行。
        auto* reorderedCard=qobject_cast<ProfileCardWidget*>(view->indexWidget(model->index(0,0)));
        QVERIFY(reorderedCard);
        auto* reorderedTitle=reorderedCard->findChild<QLabel*>("profileCardTitle");
        QVERIFY(reorderedTitle);
        QCOMPARE(reorderedTitle->text(),QString("订阅 1"));
    }

    // W2：代理配置页只显示 mihomo 数据集；WireGuard 配置留在隧道配置页。
    // 导入入口只收订阅 URL 与 YAML：`.conf` 既不展示入口也不触发导入。
    void proxyProfilesPageKeepsWireGuardOutAndAcceptsOnlyUrlOrYaml() {
        QTemporaryDir data; QVERIFY(seedDashboardFixture(data.path()));
        AppController controller(data.path(),true);
        QSignalSpy initialized(&controller,&AppController::initialized);
        controller.initialize(); QTRY_COMPARE(initialized.size(),1);
        WireGuardProfile tunnel; tunnel.id="tunnel-fixture"; tunnel.name="办公隧道";
        tunnel.active="v1"; tunnel.candidate="v1"; tunnel.summary=QJsonObject{{"peer_count",2}};
        const_cast<QVector<WireGuardProfile>&>(controller.wireGuardProfiles()).append(tunnel);
        controller.wireGuardChanged();
        MainWindow window(&controller); window.resize(1040,720); window.show();
        window.navigate(Route{ViewIds::ProxyProfiles,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Proxy});
        QCoreApplication::processEvents();
        auto* page=banapig::test::requireChild<QWidget>(&window,"proxyProfilesPage");
        QVERIFY(page->isVisible());
        window.findChild<ProxyProfilesPage*>()->focusImport(); QCoreApplication::processEvents();
        QCOMPARE(window.currentRoute().view,int(ViewIds::ProxyProfiles));
        auto* list=banapig::test::requireChild<QListView>(page,"proxyProfileList");
        QCOMPARE(list->model()->rowCount(),1);
        for (int row=0;row<list->model()->rowCount();++row) {
            const auto index=list->model()->index(row,0);
            QVERIFY(index.data(ProfileRowModel::Kind).toString()!="wireguard");
            QVERIFY(index.data(ProfileRowModel::ProfileId).toString()!="tunnel-fixture");
        }
        auto* input=banapig::test::requireChild<QLineEdit>(page,"proxyProfileImportInput");
        auto* browse=banapig::test::requireChild<QToolButton>(page,"proxyProfileBrowse");
        auto* submit=banapig::test::requireChild<QPushButton>(page,"proxyProfileQuickSubmit");
        QVERIFY(input->isVisible()&&browse->isVisible());
        QCOMPARE(browse->property("importKinds").toString(),QString("url,yaml"));
        QVERIFY(!page->findChild<QWidget*>("proxyProfilePaste"));
        QVERIFY(!page->findChild<QWidget*>("tunnelProfilePaste"));
        // .conf 路径被代理页拒绝：既不接受扩展名，也不发起导入。
        QSignalSpy started(&controller,&AppController::operationStarted);
        input->setText(QDir::toNativeSeparators(data.filePath("office.conf")));
        submit->click();
        QCoreApplication::processEvents();
        QCOMPARE(started.size(),0);
        auto* hint=banapig::test::requireChild<QLabel>(&window,"operationAlarm");
        QVERIFY(hint->isVisible()&&hint->toolTip().contains("YAML"));
        QVERIFY(!page->findChild<QLabel*>("proxyProfileImportHint"));
        input->clear(); QCoreApplication::processEvents();
        QVERIFY(!submit->isEnabled());
        // P3-B：代理配置页刷新（profilesChanged）后选中、当前项、键盘焦点与滚动位置保持，
        // 卡片控件不重建——页面只把新数据集交给共享网格，不需要重新装配。
        QVector<Profile> moreProfiles=controller.profiles();
        for (int index=0;index<20;++index) {
            Profile extra=moreProfiles.first(); extra.id=QString("proxy-extra-%1").arg(index);
            extra.name=QString("额外订阅 %1").arg(index); extra.updated="2026-11-27T01:00:00Z";
            moreProfiles.append(extra);
        }
        const_cast<QVector<Profile>&>(controller.profiles())=moreProfiles;
        emit controller.profilesChanged();
        QCoreApplication::processEvents();
        auto* cards=banapig::test::requireChild<ProfileCardList>(page,"profileCardGrid");
        QCOMPARE(list->model()->rowCount(),moreProfiles.size());
        const auto selectedId=moreProfiles.at(4).id;
        cards->select(selectedId);
        QCOMPARE(cards->currentId(),selectedId);
        const auto row=list->model()->index(4,0);
        auto* stableCard=list->indexWidget(row);
        QVERIFY(stableCard);
        auto* focusedButton=qobject_cast<ProfileCardWidget*>(stableCard)->button(ProfileCardWidget::Action::Menu);
        QApplication::setActiveWindow(&window);
        banapig::test::keyboardFocus(focusedButton);
        QTRY_VERIFY(focusedButton->hasFocus());
        auto* pageScroll=window.findChild<QScrollArea*>("combinedProfilesScroll"); QVERIFY(pageScroll);
        QTRY_VERIFY(pageScroll->verticalScrollBar()->maximum()>0);
        pageScroll->verticalScrollBar()->setValue(pageScroll->verticalScrollBar()->maximum());
        QCoreApplication::processEvents();
        const int keptScroll=pageScroll->verticalScrollBar()->value();
        QVERIFY2(keptScroll>0,"代理配置页需要可滚动的内容才有意义");
        const auto previousLabel=row.data(ProfileRowModel::UpdatedLabel).toString();
        auto refreshed=moreProfiles; refreshed[4].updated="2026-11-28T09:08:07Z";
        const_cast<QVector<Profile>&>(controller.profiles())=refreshed;
        emit controller.profilesChanged();
        QCoreApplication::processEvents();
        QCOMPARE(list->model()->rowCount(),refreshed.size());
        QCOMPARE(list->indexWidget(list->model()->index(4,0)),stableCard);
        QCOMPARE(cards->currentId(),selectedId);
        QCOMPARE(cards->selectedIds(),QStringList{selectedId});
        QVERIFY2(focusedButton->hasFocus(),"代理配置页刷新后焦点必须留在原卡片上");
        QCOMPARE(pageScroll->verticalScrollBar()->value(),keptScroll);
        QVERIFY2(list->model()->index(4,0).data(ProfileRowModel::UpdatedLabel).toString()!=previousLabel,
                 "刷新后的数据必须进入卡片");
    }

    // W2：隧道配置页只显示 WireGuard 数据集；导入入口只有 .conf 选择与粘贴，
    // 右键能力集为使用/查看隧道/替换/重命名/删除，且没有规则入口。
    void tunnelProfilesPageKeepsSubscriptionsOutAndOffersOnlyConfOrPaste() {
        QTemporaryDir data; QVERIFY(seedDashboardFixture(data.path()));
        AppController controller(data.path(),true);
        QSignalSpy initialized(&controller,&AppController::initialized);
        controller.initialize(); QTRY_COMPARE(initialized.size(),1);
        const auto proxyId=controller.profiles().first().id;
        WireGuardProfile first; first.id="tunnel-a"; first.name="办公隧道";
        first.active="v1"; first.candidate="v1"; first.summary=QJsonObject{{"peer_count",2}};
        WireGuardProfile second=first; second.id="tunnel-b"; second.name="家庭隧道";
        const_cast<QVector<WireGuardProfile>&>(controller.wireGuardProfiles())={first,second};
        controller.wireGuardChanged();
        MainWindow window(&controller); window.resize(1040,720); window.show();
        window.navigate(Route{ViewIds::TunnelProfiles,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Tunnel});
        QCoreApplication::processEvents();
        auto* page=banapig::test::requireChild<QWidget>(&window,"tunnelProfilesPage");
        QVERIFY(page->isVisible());
        window.findChild<TunnelProfilesPage*>()->focusImport(); QCoreApplication::processEvents();
        QCOMPARE(window.currentRoute().view,int(ViewIds::TunnelProfiles));
        auto* list=banapig::test::requireChild<QListView>(page,"tunnelProfileList");
        QCOMPARE(list->model()->rowCount(),2);
        for (int row=0;row<list->model()->rowCount();++row) {
            const auto index=list->model()->index(row,0);
            QCOMPARE(index.data(ProfileRowModel::Kind).toString(),QString("wireguard"));
            QVERIFY(index.data(ProfileRowModel::ProfileId).toString()!=proxyId);
        }
        // 入口分离：没有 URL 输入框；只有 .conf 选择与粘贴。
        for(auto* field:page->findChildren<QLineEdit*>())QVERIFY(!field->isVisible()); // 仅有隐藏的卡片改名输入
        QVERIFY(!page->findChild<QWidget*>("tunnelProfileImportInput"));
        auto* browse=banapig::test::requireChild<QToolButton>(page,"tunnelProfileBrowse");
        QCOMPARE(browse->property("importKinds").toString(),QString("conf"));
        auto* paste=banapig::test::requireChild<QPushButton>(page,"tunnelProfilePaste");
        QVERIFY(paste->isVisible());
        QVERIFY(browse->isVisible());
        // 右键能力集：隧道没有规则入口。
        QCoreApplication::processEvents();
        auto* card=qobject_cast<ProfileCardWidget*>(list->indexWidget(list->model()->index(0,0)));
        QVERIFY(card);
        QTest::mouseClick(card->button(ProfileCardWidget::Action::Menu),Qt::LeftButton);
        auto* menu=banapig::test::requireChild<QMenu>(&window,"tunnelProfileContextMenu");
        QStringList labels;
        for (auto* action:menu->actions()) if (!action->isSeparator()) labels.append(action->text());
        QVERIFY2(labels.contains(QStringLiteral("使用此配置")),qPrintable(labels.join('|')));
        QVERIFY2(labels.contains(QStringLiteral("查看隧道")),qPrintable(labels.join('|')));
        QVERIFY2(labels.contains(QStringLiteral("替换配置文件…")),qPrintable(labels.join('|')));
        QVERIFY2(labels.contains(QStringLiteral("重命名…")),qPrintable(labels.join('|')));
        QVERIFY2(labels.contains(QStringLiteral("删除配置…")),qPrintable(labels.join('|')));
        QVERIFY(!menu->findChild<QAction*>("profileRulesAction"));
        for (auto* action:menu->actions()) QVERIFY(!action->text().contains(QStringLiteral("规则")));
        menu->hide();
        // P3-B：隧道配置页刷新（wireGuardChanged）后同样保留选中/焦点/滚动，卡片不重建。
        QVector<WireGuardProfile> moreTunnels=controller.wireGuardProfiles();
        for (int index=0;index<28;++index) {
            WireGuardProfile extra=first; extra.id=QString("tunnel-extra-%1").arg(index);
            extra.name=QString("额外隧道 %1").arg(index); extra.updated="2026-11-27T01:00:00Z";
            moreTunnels.append(extra);
        }
        const_cast<QVector<WireGuardProfile>&>(controller.wireGuardProfiles())=moreTunnels;
        emit controller.wireGuardChanged();
        QCoreApplication::processEvents();
        auto* cards=banapig::test::requireChild<ProfileCardList>(page,"profileCardGrid");
        QCOMPARE(list->model()->rowCount(),moreTunnels.size());
        const auto selectedId=moreTunnels.at(3).id;
        cards->select(selectedId);
        const auto row=list->model()->index(3,0);
        QCOMPARE(row.data(ProfileRowModel::ProfileId).toString(),selectedId);
        auto* stableCard=list->indexWidget(row);
        QVERIFY(stableCard);
        auto* focusedButton=qobject_cast<ProfileCardWidget*>(stableCard)->button(ProfileCardWidget::Action::Menu);
        QApplication::setActiveWindow(&window);
        banapig::test::keyboardFocus(focusedButton);
        QTRY_VERIFY(focusedButton->hasFocus());
        auto* pageScroll=window.findChild<QScrollArea*>("combinedProfilesScroll"); QVERIFY(pageScroll);
        QTRY_VERIFY(pageScroll->verticalScrollBar()->maximum()>0);
        pageScroll->verticalScrollBar()->setValue(pageScroll->verticalScrollBar()->maximum());
        QCoreApplication::processEvents();
        const int keptScroll=pageScroll->verticalScrollBar()->value();
        QVERIFY2(keptScroll>0,"隧道配置页需要可滚动的内容才有意义");
        const auto previousLabel=row.data(ProfileRowModel::UpdatedLabel).toString();
        auto refreshed=moreTunnels; refreshed[3].updated="2026-11-28T09:08:07Z";
        const_cast<QVector<WireGuardProfile>&>(controller.wireGuardProfiles())=refreshed;
        emit controller.wireGuardChanged();
        QCoreApplication::processEvents();
        QCOMPARE(list->model()->rowCount(),refreshed.size());
        QCOMPARE(list->indexWidget(list->model()->index(3,0)),stableCard);
        QCOMPARE(cards->currentId(),selectedId);
        QCOMPARE(cards->selectedIds(),QStringList{selectedId});
        QVERIFY2(focusedButton->hasFocus(),"隧道配置页刷新后焦点必须留在原卡片上");
        QCOMPARE(pageScroll->verticalScrollBar()->value(),keptScroll);
        QVERIFY2(list->model()->index(3,0).data(ProfileRowModel::UpdatedLabel).toString()!=previousLabel,
                 "刷新后的数据必须进入卡片");
    }

    // P2.4：影子页独有的能力必须活在拆分后的页面上（排序 / 批量更新 / 高级新增 / 拖放与首页 +）。
    void retiredProfileCapabilitiesLiveOnTheSplitPages() {
        QTemporaryDir data; QVERIFY(seedDashboardFixture(data.path()));
        AppController controller(data.path(),true);
        QSignalSpy initialized(&controller,&AppController::initialized),finished(&controller,&AppController::operationFinished);
        controller.initialize(); QTRY_COMPARE(initialized.size(),1);
        Profile second=controller.profiles().first();
        second.id=newId(); second.name="第二个配置"; second.candidate=second.active;
        second.sourceType="url"; second.source="https://example.invalid/second";
        const auto secondId=second.id;
        // 批量更新只对有来源的配置计数：两份都补上来源，批量按钮才可用。
        const_cast<Profile&>(controller.profiles().first()).sourceType="url";
        const_cast<Profile&>(controller.profiles().first()).source="https://example.invalid/first";
        const_cast<QVector<Profile>&>(controller.profiles()).append(second);
        emit controller.profilesChanged();
        MainWindow window(&controller); window.resize(1040,720); window.show();
        window.setPage(1); QCoreApplication::processEvents();
        QCOMPARE(int(window.currentRoute().view),int(ViewIds::ProxyProfiles));
        auto* cards=banapig::test::requireChild<QListView>(&window,"proxyProfileList");
        QTRY_COMPARE(cards->model()->rowCount(),2);
        cards->setCurrentIndex(cards->model()->index(1,0));
        QTest::mouseClick(qobject_cast<ProfileCardWidget*>(cards->indexWidget(cards->model()->index(1,0)))->button(ProfileCardWidget::Action::Menu),Qt::LeftButton);
        auto* orderMenu=window.findChild<QMenu*>("profileContextMenu");QVERIFY(orderMenu);QTRY_VERIFY(orderMenu->isVisible());
        auto* moveUp=orderMenu->findChild<QAction*>("profileMoveUp");QVERIFY(moveUp&&moveUp->isEnabled());orderMenu->hide();moveUp->trigger();
        QTRY_COMPARE(finished.size(),1);QVERIFY(finished.last()[0].toBool());
        QCOMPARE(controller.profiles().first().id,secondId);
        QCOMPARE(cards->currentIndex().data(ProfileRowModel::ProfileId).toString(),secondId);
        auto* batch=banapig::test::requireChild<QPushButton>(&window,"batchProfiles");QVERIFY(!batch->isVisible());
        auto* manage=banapig::test::requireChild<QToolButton>(&window,"manageProfileSelection");manage->click();
        QVERIFY(batch->isVisible());QVERIFY(!batch->isEnabled());
        auto* collection=window.findChild<ProxyProfilesPage*>()->cards();
        cards->selectionModel()->select(cards->model()->index(0,0),QItemSelectionModel::Select|QItemSelectionModel::Rows);
        QCOMPARE(window.findChild<ProxyProfilesPage*>()->batchScope().ids,QStringList{secondId});
        QVERIFY(batch->isEnabled());banapig::test::requireChild<QPushButton>( &window,"finishProfileSelection")->click();QVERIFY(!collection->batchMode());
        // 代理高级新增不再包含WireGuard类型。
        window.findChild<ProxyProfilesPage*>()->focusImport(); QCoreApplication::processEvents();
        auto* advanced=banapig::test::requireChild<QPushButton>(&window,"importSubscription");
        QVERIFY(advanced->isVisible());
        advanced->click();
        QPointer<ImportDialog> importDialog=window.findChild<ImportDialog*>();
        QTRY_VERIFY(importDialog&&importDialog->isVisible());
        QVERIFY(!importDialog->findChild<QToolButton*>("importTypeWireGuard"));
        QVERIFY(importDialog->isWindow());
        importDialog->reject(); QTRY_VERIFY(importDialog.isNull());
        // 拖放订阅 URL：落代理配置页并预填输入框，不直接发命令。
        {
            QMimeData mime; mime.setUrls({QUrl("https://example.test/sub?token=PRIVATE")});
            QDragEnterEvent enter(QPoint(20,20),Qt::CopyAction,&mime,Qt::LeftButton,Qt::NoModifier);
            QApplication::sendEvent(&window,&enter); QVERIFY(enter.isAccepted());
            QDropEvent drop(QPointF(20,20),Qt::CopyAction,&mime,Qt::LeftButton,Qt::NoModifier);
            QApplication::sendEvent(&window,&drop);
        }
        QCoreApplication::processEvents();
        auto* input=banapig::test::requireChild<QLineEdit>(&window,"proxyProfileImportInput");
        QCOMPARE(input->text(),QString("https://example.test/sub?token=PRIVATE"));
        QCOMPARE(input->echoMode(),QLineEdit::Normal);
        QVERIFY(!window.findChild<QDialog*>("importDialog"));
        QVERIFY(!controller.state().busy);
        // P5：宿主拒绝类回执（拖入不支持的文件）与页内导入共用同一条 hint，必须带错误色。
        {
            const auto unsupported=data.filePath("notes.txt");
            QMimeData mime; mime.setUrls({QUrl::fromLocalFile(unsupported)});
            QDragEnterEvent enter(QPoint(20,20),Qt::CopyAction,&mime,Qt::LeftButton,Qt::NoModifier);
            QApplication::sendEvent(&window,&enter); QVERIFY(enter.isAccepted());
            QDropEvent drop(QPointF(20,20),Qt::CopyAction,&mime,Qt::LeftButton,Qt::NoModifier);
            QApplication::sendEvent(&window,&drop);
        }
        QCoreApplication::processEvents();
        QVERIFY(!banapig::test::requireChild<QLabel>(&window,"operationAlarm")->toolTip().isEmpty());
        // 从首页打开配置集合，保留导入框中的草稿。
        window.navigate(Route{ViewIds::Home}); QCoreApplication::processEvents();
        QVERIFY(!window.findChild<QToolButton*>("toolbarAdd"));
        banapig::test::requireChild<QToolButton>(&window,"workspaceProfiles")->click(); QCoreApplication::processEvents();
        QCOMPARE(int(window.currentRoute().view),int(ViewIds::ProxyProfiles));
        QTRY_VERIFY(input->isVisible());
        QCOMPARE(input->text(),QString("https://example.test/sub?token=PRIVATE"));
        QSignalSpy exited(&controller,&AppController::exitReady); controller.requestExit(); QTRY_COMPARE(exited.size(),1);
    }

    // P2.4：影子配置页退役。旧键 view:profiles 只是别名，解析后落到两个独立配置页；
    // 两页各自只显示自己的数据集，且旧容器标识仍可按名寻址到代理配置页。
    void legacyProfileKeyLandsOnSplitPages() {
        QTemporaryDir data; QVERIFY(seedDashboardFixture(data.path()));
        AppController controller(data.path(),true);
        QSignalSpy initialized(&controller,&AppController::initialized);
        controller.initialize(); QTRY_COMPARE(initialized.size(),1);
        WireGuardProfile tunnel; tunnel.id="tunnel-shadow"; tunnel.name="影子隧道";
        tunnel.active="v1"; tunnel.candidate="v1"; tunnel.summary=QJsonObject{{"peer_count",1}};
        const_cast<QVector<WireGuardProfile>&>(controller.wireGuardProfiles()).append(tunnel);
        controller.wireGuardChanged();
        controller.profilesChanged();
        MainWindow window(&controller); window.resize(1040,720); window.show();
        // 旧键仍可解析，但归一化到代理配置页；影子页不再存在。
        const auto legacy=routeFromKey(QStringLiteral("view:profiles"));
        QVERIFY(legacy.has_value());
        QCOMPARE(int(legacy->view),int(ViewIds::ProxyProfiles));
        QCOMPARE(int(legacy->area),int(WorkspaceArea::Proxy));
        window.navigate(*legacy); QCoreApplication::processEvents();
        QCOMPARE(int(window.currentRoute().view),int(ViewIds::ProxyProfiles));
        QVERIFY(!window.findChild<QWidget*>("profilesSurface"));
        auto* proxyPage=banapig::test::requireChild<QWidget>(&window,"proxyProfilesPage");
        QVERIFY(proxyPage->isVisible());
        // 旧容器标识是别名：与规范标识指向同一页面。
        QCOMPARE(ui::containerWidget(&window,ContainerIds::Profiles),proxyPage);
        QCOMPARE(ui::containerWidget(&window,ContainerIds::ProxyProfiles),proxyPage);
        auto* proxyList=banapig::test::requireChild<QListView>(&window,"proxyProfileList");
        QCOMPARE(proxyList->model()->rowCount(),1);
        for (int row=0;row<proxyList->model()->rowCount();++row)
            QVERIFY(proxyList->model()->index(row,0).data(ProfileRowModel::ProfileId).toString()!="tunnel-shadow");
        // 旧整数入口 1 回显为「配置」，落代理配置页。
        window.setPage(1); QCoreApplication::processEvents();
        QCOMPARE(int(window.currentRoute().view),int(ViewIds::ProxyProfiles));
        QCOMPARE(window.page(),1);
        // 旧键带 @tunnel 后缀落到隧道配置页。
        const auto tunnelLegacy=routeFromKey(QStringLiteral("view:profiles@tunnel"));
        QVERIFY(tunnelLegacy.has_value());
        QCOMPARE(int(tunnelLegacy->view),int(ViewIds::TunnelProfiles));
        QCOMPARE(int(tunnelLegacy->area),int(WorkspaceArea::Tunnel));
        window.navigate(*tunnelLegacy); QCoreApplication::processEvents();
        QCOMPARE(int(window.currentRoute().view),int(ViewIds::TunnelProfiles));
        QVERIFY(banapig::test::requireChild<QWidget>(&window,"tunnelProfilesPage")->isVisible());
        QVERIFY(proxyPage->isVisible());
        auto* tunnelList=banapig::test::requireChild<QListView>(&window,"tunnelProfileList");
        QCOMPARE(tunnelList->model()->rowCount(),1);
        QCOMPARE(tunnelList->model()->index(0,0).data(ProfileRowModel::ProfileId).toString(),QString("tunnel-shadow"));
        // 规则右键只在代理配置卡出现；代理页同时提供重命名。
        window.navigate(Route{ViewIds::ProxyProfiles,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Proxy});
        QCoreApplication::processEvents();
        auto* card=qobject_cast<ProfileCardWidget*>(proxyList->indexWidget(proxyList->model()->index(0,0)));
        QVERIFY(card);
        QTest::mouseClick(card->button(ProfileCardWidget::Action::Menu),Qt::LeftButton);
        auto* menu=banapig::test::requireChild<QMenu>(&window,"profileContextMenu");
        auto* rules=menu->findChild<QAction*>("profileRulesAction");
        QVERIFY2(rules,"代理配置卡的右键必须有规则入口");
        QCOMPARE(rules->text(),QStringLiteral("编辑分流规则…"));
        QVERIFY2(menu->findChild<QAction*>("proxyProfileRenameAction"),"代理配置卡的右键必须有重命名");
        menu->hide();
    }

    // W3：四个数据页各自独立可达，Data 视图与页签宿彻底退役。
    void dataPagesAreIndependentAndRetireTheDataView() {
        QTemporaryDir data; AppController controller(data.path(),true);
        QSignalSpy initialized(&controller,&AppController::initialized);
        controller.initialize(); QTRY_COMPARE(initialized.size(),1);
        MainWindow window(&controller); window.resize(1040,720); window.show();
        QVERIFY(!banapig::test::requireChild<QWidget>(&window,"dataTabs")->isVisible());
        QVERIFY(!window.findChild<QStackedWidget*>("dataPanels"));
        struct Case { Route route; int legacy; const char* pageName; };
        const QList<Case> cases{
            {Route{ViewIds::ProxyConnections,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Proxy},4,"proxyConnectionsPage"},
            {Route{ViewIds::ProxyTests,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Proxy},7,"proxyTestsPage"},
            {Route{ViewIds::ProxyLogs,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Proxy},5,"proxyLogsPage"},
            {Route{ViewIds::TunnelLogs,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Tunnel},5,"tunnelLogsPage"},
        };
        for (const auto& item:cases) {
            window.navigate(item.route); QCoreApplication::processEvents();
            QCOMPARE(window.currentRoute(),item.route);
            QCOMPARE(window.page(),item.legacy);
            auto* page=banapig::test::requireChild<QWidget>(&window,item.pageName);
            QVERIFY2(page->isVisible(),item.pageName);
            QVERIFY2(ui::containerWidget(&window,item.route.view==ViewIds::ProxyConnections?ContainerIds::ProxyConnections
                :item.route.view==ViewIds::ProxyTests?ContainerIds::ProxyTests
                :item.route.view==ViewIds::ProxyLogs?ContainerIds::ProxyLogs:ContainerIds::TunnelLogs)!=nullptr,item.pageName);
        }
        // Data 不再可路由：旧编号 3 与 Route{Data} 都不得改变当前页。
        const auto before=window.currentRoute();
        window.navigate(Route{ViewIds::Data,kNoCategory,HomeAnchor::Control,int(ViewIds::DataTab::Logs)});
        QCOMPARE(window.currentRoute(),before);
        QVERIFY(!isRoutableView(Route{ViewIds::Data}));
        QSignalSpy exited(&controller,&AppController::exitReady); controller.requestExit(); QTRY_COMPARE(exited.size(),1);
    }

    // 2026-11-30：代理节点信息回归运行页（侧栏不再有「节点与组」入口），
    // 对端表也可经旧路由独立查看；旧节点键归一化到运行页。
    void proxyNodesLiveOnRunPageAndPeersKeepTheirPage() {
        QTemporaryDir data; QVERIFY(seedDashboardFixture(data.path()));
        AppController controller(data.path(),true);
        QSignalSpy initialized(&controller,&AppController::initialized);
        controller.initialize(); QTRY_COMPARE(initialized.size(),1);
        const_cast<AppState&>(controller.state()).proxy=ProxyState::Owned;
        MainWindow window(&controller); window.resize(1040,720); window.show();
        auto* stack=banapig::test::requireChild<QStackedWidget>(&window,"mainPages");
        // 代理工作区：成员槽不渲染，运行页同时承载控制区与节点列表。
        auto* membersButton=banapig::test::requireChild<QToolButton>(&window,"workspaceMembers");
        QVERIFY(!membersButton->isVisible());
        banapig::test::requireChild<QToolButton>(&window,"workspaceRun")->click();
        QCoreApplication::processEvents();
        QCOMPARE(window.currentRoute().view,int(ViewIds::Home));
        QCOMPARE(window.currentRoute().area,WorkspaceArea::Proxy);
        QCOMPARE(stack->currentIndex(),int(ViewIds::Home));
        auto* nodeSection=banapig::test::requireChild<QWidget>(&window,"nodeSection");
        QVERIFY(nodeSection->isVisible());
        QVERIFY(banapig::test::requireChild<QScrollArea>(&window,"homeScroll")->isAncestorOf(nodeSection));
        QVERIFY(banapig::test::requireChild<QListView>(&window,"nodeList")->isVisible());
        // 节点区在运行页内仍可搜索、筛选、测速与选择。
        QVERIFY(!window.findChild<QToolButton*>("nodeSearchToggle"));
        auto* search=banapig::test::requireChild<QLineEdit>(&window,"nodeSearch");
        QVERIFY(search->isVisible());
        QVERIFY(banapig::test::requireChild<QToolButton>(&window,"testAllNodes")->isVisible());
        QVERIFY(banapig::test::requireChild<QToolButton>(&window,"browseGroup")->isVisible());
        // 独立节点页已删除：视图 7 不再有页面容器，也不残留占位页。
        QVERIFY(!window.findChild<QWidget*>("proxyNodesPage"));
        QVERIFY(!window.findChild<QWidget*>("pagePlaceholder7"));
        QVERIFY(!banapig::ui::containerWidget(&window,ContainerIds::ProxyNodes));
        // 旧键归一化：view:home@nodes 与 view:proxynodes 都落到运行页（锚点归控制区）。
        const auto homeNodes=routeFromKey(QStringLiteral("view:home@nodes"));
        QVERIFY(homeNodes.has_value());
        QCOMPARE(homeNodes->view,int(ViewIds::Home));
        QCOMPARE(homeNodes->area,WorkspaceArea::Proxy);
        QCOMPARE(homeNodes->anchor,HomeAnchor::Control);
        const auto retiredNodes=routeFromKey(QStringLiteral("view:proxynodes"));
        QVERIFY(retiredNodes.has_value());
        QCOMPARE(retiredNodes->view,int(ViewIds::Home));
        QCOMPARE(retiredNodes->anchor,HomeAnchor::Control);
        QVERIFY(!isRoutableView(Route{ViewIds::ProxyNodes,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Proxy}));
        // 隧道工作区 slot1：Peer 页保持不变，Peer 表随页迁移。
        window.navigate(workspaceRoute(WorkspaceArea::Tunnel,WorkspacePage::Run));
        QCoreApplication::processEvents();
        QVERIFY(!membersButton->isVisible());
        window.navigate(workspaceRoute(WorkspaceArea::Tunnel,WorkspacePage::Members));
        QCoreApplication::processEvents();
        QCOMPARE(window.currentRoute().view,int(ViewIds::TunnelPeers));
        QCOMPARE(window.currentRoute().area,WorkspaceArea::Tunnel);
        QCOMPARE(stack->currentIndex(),int(ViewIds::TunnelPeers));
        auto* peersPage=banapig::test::requireChild<QWidget>(&window,"tunnelPeersPage");
        QVERIFY(peersPage->isVisible());
        auto* peers=banapig::test::requireChild<QTableWidget>(&window,"workspaceTunnelPeers");
        QVERIFY2(peersPage->isAncestorOf(peers),"TunnelPeers 必须承载 Peer 表");
        QVERIFY(!peers->isColumnHidden(1));
        QVERIFY(!peers->isColumnHidden(2));
        QVERIFY(!peers->isColumnHidden(3));
        QVERIFY(banapig::ui::containerWidget(&window,ContainerIds::TunnelPeers));
        QVERIFY(!window.findChild<QWidget*>("pagePlaceholder12"));
        // 旧隧道运行页维持摘要，进入统一连接后表回到正文。
        window.navigate(Route{ViewIds::Tunnel,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Tunnel});
        QCoreApplication::processEvents();
        QCOMPARE(stack->currentIndex(),int(ViewIds::Tunnel));
        QVERIFY(peersPage->isAncestorOf(peers));
        QVERIFY(!peers->isVisible());
        window.navigate(Route{ViewIds::Home,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Proxy});
        QCoreApplication::processEvents();
        QCOMPARE(stack->currentIndex(),int(ViewIds::Home));
        QVERIFY2(banapig::test::requireChild<QScrollArea>(&window,"homeScroll")->isAncestorOf(nodeSection),"运行页仍可看节点区");
        QSignalSpy exited(&controller,&AppController::exitReady); controller.requestExit(); QTRY_COMPARE(exited.size(),1);
    }

    // W3：离开连接页必须停采样并清空快照；回来再开（破坏性 setter 由 page lifecycle 承担）。
    void connectionsPageStopsSamplingOnLeave() {
        QTemporaryDir data; AppController controller(data.path(),true);
        QSignalSpy initialized(&controller,&AppController::initialized);
        controller.initialize(); QTRY_COMPARE(initialized.size(),1);
        MainWindow window(&controller); window.show();
        window.navigate(Route{ViewIds::ProxyConnections,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Proxy});
        QTRY_VERIFY(controller.connectionsVisible());
        window.navigate(Route{ViewIds::Overview}); QCoreApplication::processEvents();
        QVERIFY(!controller.connectionsVisible());
        QVERIFY(controller.connections().isEmpty());
        // 连接详情仍可用：注入快照 → 选中行 → 详情证据仍能取到。
        window.navigate(Route{ViewIds::ProxyConnections,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Proxy});
        QTRY_VERIFY(controller.connectionsVisible());
        QJsonArray snapshot; snapshot.append(QJsonObject{{"id","connection-a"},
            {"metadata",QJsonObject{{"host","detail.example"},{"destinationPort",443}}},
            {"upload",12},{"download",34}});
        const_cast<QJsonArray&>(controller.connections())=snapshot;
        emit controller.connectionsChanged();
        auto* page=banapig::test::requireChild<ProxyConnectionsPage>(&window,"proxyConnectionsPage");
        auto* table=page->table(); QVERIFY(table);
        QTRY_COMPARE(table->model()->rowCount(),1);
        table->selectRow(0);
        QTRY_VERIFY(!page->selectedId().isEmpty());
        QVERIFY(!page->selectedRow().isEmpty());
        QVERIFY(!page->selectedEvidence().isEmpty());
        window.hide(); QCoreApplication::processEvents();
        QVERIFY(!controller.connectionsVisible());
        QSignalSpy exited(&controller,&AppController::exitReady); controller.requestExit(); QTRY_COMPARE(exited.size(),1);
    }

    // W3：代理日志只显示代理来源、隧道日志只显示隧道来源；搜索/暂停状态两页独立。
    void logsPagesFilterByWorkspaceAndKeepOwnState() {
        QTemporaryDir data; AppController controller(data.path(),true);
        QSignalSpy initialized(&controller,&AppController::initialized);
        controller.initialize(); QTRY_COMPARE(initialized.size(),1);
        MainWindow window(&controller); window.resize(900,600); window.show();
        auto* proxyPage=banapig::test::requireChild<ProxyLogsPage>(&window,"proxyLogsPage");
        auto* tunnelPage=banapig::test::requireChild<TunnelLogsPage>(&window,"tunnelLogsPage");
        auto* proxyView=banapig::test::requireChild<QPlainTextEdit>(proxyPage,"logView");
        auto* tunnelView=banapig::test::requireChild<QPlainTextEdit>(tunnelPage,"tunnelLogView");
        window.navigate(Route{ViewIds::ProxyLogs,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Proxy});
        controller.diagnostics()->append("core","proxy source line");
        controller.diagnostics()->append("wireguard","tunnel source line");
        QTRY_VERIFY(proxyView->toPlainText().contains("proxy source line"));
        QVERIFY(!proxyView->toPlainText().contains("tunnel source line"));
        auto* proxySearch=banapig::test::requireChild<QLineEdit>(proxyPage,"logSearch");
        proxySearch->setText("proxy source");
        QTRY_VERIFY(proxyView->toPlainText().contains("proxy source line"));
        window.navigate(Route{ViewIds::TunnelLogs,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Tunnel});
        QTRY_VERIFY(tunnelView->toPlainText().contains("tunnel source line"));
        QVERIFY(!tunnelView->toPlainText().contains("proxy source line"));
        auto* tunnelSearch=banapig::test::requireChild<QLineEdit>(tunnelPage,"tunnelLogSearch");
        QVERIFY(tunnelSearch->text().isEmpty());
        QCOMPARE(proxySearch->text(),QString("proxy source"));
        tunnelSearch->setText("tunnel");
        window.navigate(Route{ViewIds::ProxyLogs,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Proxy});
        QCOMPARE(proxySearch->text(),QString("proxy source"));
        QCOMPARE(tunnelSearch->text(),QString("tunnel"));
        QTRY_VERIFY(proxyView->toPlainText().contains("proxy source line"));
        QSignalSpy exited(&controller,&AppController::exitReady); controller.requestExit(); QTRY_COMPARE(exited.size(),1);
    }
    // P2.2：级别只过滤本页视图（不改订阅/来源），来源按页面固定；两页动作与暂停状态各自独立。
    void logLanguageKeepsPausedDocumentSelectionAndFilters() {
        const auto restore=qScopeGuard([]{Translation::instance().setLanguage("zh_CN");});
        QTemporaryDir data;AppController controller(data.path(),true);QSignalSpy initialized(&controller,&AppController::initialized);
        controller.initialize();QTRY_COMPARE(initialized.size(),1);
        for(const auto area:{WorkspaceArea::Proxy,WorkspaceArea::Tunnel}){
            const bool tunnel=area==WorkspaceArea::Tunnel;LogPanel panel(&controller,area);panel.resize(900,480);panel.show();panel.setActive(true);
            for(int i=0;i<50;++i)controller.diagnostics()->append(tunnel?"wireguard":"core","needle fixture "+QString::number(i));
            panel.searchField()->setText("needle");panel.levelFilter()->setCurrentIndex(panel.levelFilter()->findData("info"));panel.refresh();
            auto* view=panel.findChild<QPlainTextEdit*>();QVERIFY(view);QTRY_VERIFY(view->toPlainText().contains("needle"));panel.pauseButton()->click();
            auto cursor=view->textCursor();cursor.setPosition(0);cursor.setPosition(10,QTextCursor::KeepAnchor);view->setTextCursor(cursor);view->verticalScrollBar()->setValue(0);
            const auto content=view->toPlainText(),selection=view->textCursor().selectedText();auto* document=view->document();const auto lines=controller.diagnostics()->lines();
            QSignalSpy edits(document,&QTextDocument::contentsChanged),filter(panel.levelFilter(),&QComboBox::currentIndexChanged),pause(panel.pauseButton(),&QPushButton::toggled);
            QVERIFY(Translation::instance().setLanguage("en"));QTRY_COMPARE(panel.levelFilter()->itemText(0),QString("All"));
            QCOMPARE(panel.pauseButton()->text(),QString("Resume display"));QCOMPARE(panel.searchField()->text(),QString("needle"));QCOMPARE(panel.levelFilter()->currentData().toString(),QString("info"));
            QCOMPARE(view->document(),document);QCOMPARE(view->toPlainText(),content);QCOMPARE(view->textCursor().selectedText(),selection);QCOMPARE(view->verticalScrollBar()->value(),0);QCOMPARE(controller.diagnostics()->lines(),lines);
            QCOMPARE(edits.count(),0);QCOMPARE(filter.count(),0);QCOMPARE(pause.count(),0);QVERIFY(panel.paused());
            if(const auto out=qEnvironmentVariable("BANAPIG_UI_SCREENSHOTS");!out.isEmpty()){QDir().mkpath(out);QVERIFY(panel.grab().save(out+(tunnel?"/tunnel-logs-en.png":"/proxy-logs-en.png")));}
            QVERIFY(Translation::instance().setLanguage("zh_CN"));QTRY_COMPARE(panel.levelFilter()->itemText(0),QString::fromUtf8("全部"));QCOMPARE(edits.count(),0);QCOMPARE(filter.count(),0);QCOMPARE(pause.count(),0);
            panel.setActive(false);
        }
    }
    void ordinaryLogsAndTemporaryDebugHaveSeparateLifetimes() {
        QTemporaryDir data;MockHttp server;QVERIFY(listenIsolated(server));
        server.handler=[](const QByteArray&){return HttpResponse{200,"{\"type\":\"warning\",\"payload\":\"fixture warning\"}\n",0,{},true};};
        AppController controller(data.path(),true);QSignalSpy initialized(&controller,&AppController::initialized);controller.initialize();QTRY_COMPARE(initialized.size(),1);
        auto* api=controller.findChild<MihomoClient*>();QVERIFY(api);api->configure(server.serverPort(),"fixture-secret");
        auto& state=const_cast<AppState&>(controller.state());state.ready=true;
        LogPanel panel(&controller,WorkspaceArea::Proxy);panel.show();panel.setActive(true);QTRY_VERIFY(!server.requests.isEmpty());
        QVERIFY(server.requests.last().contains("level=warning"));const auto ordinaryCount=server.requests.size();
        panel.levelFilter()->setCurrentIndex(panel.levelFilter()->findData("error"));panel.searchField()->setText("needle");QTest::qWait(30);QCOMPARE(server.requests.size(),ordinaryCount);
        auto* capture=panel.findChild<QAction*>("captureDebugLogs");auto* timer=panel.findChild<QTimer*>("debugLogCaptureTimer");QVERIFY(capture&&timer&&capture->isEnabled());
        capture->trigger();QTRY_VERIFY(server.requests.last().contains("level=debug"));QCOMPARE(controller.settings().logLevel,QString("warning"));
        const int requestsBeforeLanguage=server.requests.size(),remaining=timer->remainingTime();
        QSignalSpy captureChanges(capture,&QAction::toggled),filterChanges(panel.levelFilter(),&QComboBox::currentIndexChanged);
        QVERIFY(Translation::instance().setLanguage("en"));QTRY_COMPARE(panel.levelFilter()->itemText(0),QString("All"));
        QCOMPARE(capture->text(),QString("Stop debug capture"));QVERIFY(capture->isChecked());QVERIFY(timer->isActive());QVERIFY(timer->remainingTime()>0&&timer->remainingTime()<=remaining);
        QCOMPARE(server.requests.size(),requestsBeforeLanguage);QCOMPARE(captureChanges.count(),0);QCOMPARE(filterChanges.count(),0);
        QVERIFY(Translation::instance().setLanguage("zh_CN"));QTRY_COMPARE(panel.levelFilter()->itemText(0),QString::fromUtf8("全部"));QCOMPARE(server.requests.size(),requestsBeforeLanguage);QCOMPARE(captureChanges.count(),0);
        QVERIFY(QMetaObject::invokeMethod(timer,"timeout",Qt::DirectConnection));QTRY_VERIFY(server.requests.last().contains("level=warning"));QVERIFY(!capture->isChecked());
        capture->trigger();QTRY_VERIFY(server.requests.last().contains("level=debug"));panel.pauseButton()->click();QVERIFY(!capture->isChecked());QTRY_COMPARE(server.activeConnections(),0);
        panel.pauseButton()->click();QTRY_VERIFY(server.requests.last().contains("level=warning"));
        capture->trigger();QTRY_VERIFY(server.requests.last().contains("level=debug"));++state.generation;emit controller.stateChanged();QTRY_VERIFY(!capture->isChecked());QTRY_VERIFY(server.requests.last().contains("level=warning"));
        capture->trigger();panel.hide();QVERIFY(!capture->isChecked());QTRY_COMPARE(server.activeConnections(),0);
        panel.show();panel.setActive(true);QTRY_VERIFY(server.requests.last().contains("level=warning"));panel.setActive(false);QTRY_COMPARE(server.activeConnections(),0);
    }
    void logLevelsStayViewOnlyAndPagesShareOneActionSet() {
        QTemporaryDir data; AppController controller(data.path(),true);
        QSignalSpy initialized(&controller,&AppController::initialized);
        controller.initialize(); QTRY_COMPARE(initialized.size(),1);
        MainWindow window(&controller); window.resize(900,600); window.show();
        const Route proxyLogs{ViewIds::ProxyLogs,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Proxy};
        const Route tunnelLogs{ViewIds::TunnelLogs,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Tunnel};
        // 隧道页「未连接」与「已连接但还没有事件」是两种结论。
        window.navigate(tunnelLogs); QCoreApplication::processEvents();
        auto* tunnelPage=banapig::test::requireChild<TunnelLogsPage>(&window,"tunnelLogsPage");
        auto* tunnelView=banapig::test::requireChild<QPlainTextEdit>(tunnelPage,"tunnelLogView");
        auto* tunnelLevel=banapig::test::requireChild<QComboBox>(tunnelPage,"tunnelLogLevelFilter");
        auto* tunnelEmpty=banapig::test::requireChild<QLabel>(tunnelPage,"tunnelLogEmptyState");
        QTRY_VERIFY(tunnelEmpty->isVisible()); QVERIFY(tunnelEmpty->text().contains("暂无日志"));
        window.navigate(proxyLogs); QCoreApplication::processEvents();
        auto* proxyPage=banapig::test::requireChild<ProxyLogsPage>(&window,"proxyLogsPage");
        auto* proxyView=banapig::test::requireChild<QPlainTextEdit>(proxyPage,"logView");
        auto* proxyLevel=banapig::test::requireChild<QComboBox>(proxyPage,"logLevelFilter");
        // 级别下拉只表达级别：5 项都是级别，不再混入 app/wireguard 之类的来源值。
        QStringList levelValues; for (int i=0;i<proxyLevel->count();++i) levelValues<<proxyLevel->itemData(i).toString();
        QCOMPARE(levelValues, QStringList({"all","debug","info","warning","error"}));
        controller.diagnostics()->append("core","level=debug proxy-debug");
        controller.diagnostics()->append("core","level=info proxy-info");
        controller.diagnostics()->append("core","level=warning proxy-warning");
        controller.diagnostics()->append("core","level=error proxy-error");
        controller.diagnostics()->append("wireguard","level=info tunnel-source-line");
        QTRY_VERIFY(proxyView->toPlainText().contains("proxy-debug"));
        QVERIFY(!proxyView->toPlainText().contains("tunnel-source-line"));
        const auto showsOnly=[&](const QString& filterValue,const QStringList& shown,const QStringList& hidden) {
            proxyLevel->setCurrentIndex(proxyLevel->findData(filterValue));
            const auto text=proxyView->toPlainText();
            for (const auto& value:shown) if (!text.contains(value)) return false;
            for (const auto& value:hidden) if (text.contains(value)) return false;
            return true;
        };
        QVERIFY(showsOnly("debug",{"proxy-debug"},{"proxy-info","proxy-warning","proxy-error"}));
        QVERIFY(showsOnly("info",{"proxy-info"},{"proxy-debug","proxy-warning","proxy-error"}));
        QVERIFY(showsOnly("warning",{"proxy-warning"},{"proxy-debug","proxy-info","proxy-error"}));
        QVERIFY(showsOnly("error",{"proxy-error"},{"proxy-debug","proxy-info","proxy-warning"}));
        // 切换级别不改变来源归属：隧道行永远不进代理页；切回「全部」调试行立即回来。
        QVERIFY(showsOnly("all",{"proxy-debug","proxy-info","proxy-warning","proxy-error"},{"tunnel-source-line"}));
        // 级别选择不写订阅：模型仍保留全部级别（不是"选了错误级就丢调试行"）。
        QVERIFY(controller.diagnostics()->lines().size()>=5);
        // 隧道页：选择任何具体级别都不再清空全部 WireGuard 行；未带级别标记的事件按信息级生效。
        window.navigate(tunnelLogs); QCoreApplication::processEvents();
        controller.diagnostics()->append("wireguard","tunnel-connected");
        controller.diagnostics()->append("wireguard","level=warning tunnel-warning");
        QTRY_VERIFY(tunnelView->toPlainText().contains("tunnel-connected"));
        QVERIFY(!tunnelView->toPlainText().contains("proxy-debug"));
        tunnelLevel->setCurrentIndex(tunnelLevel->findData("info"));
        QVERIFY(tunnelView->toPlainText().contains("tunnel-connected"));
        QVERIFY(!tunnelView->toPlainText().contains("tunnel-warning"));
        tunnelLevel->setCurrentIndex(tunnelLevel->findData("warning"));
        QVERIFY(!tunnelView->toPlainText().contains("tunnel-connected"));
        QVERIFY(tunnelView->toPlainText().contains("tunnel-warning"));
        tunnelLevel->setCurrentIndex(tunnelLevel->findData("all"));
        QVERIFY(tunnelView->toPlainText().contains("tunnel-connected"));
        // 两页状态独立：隧道页的级别与暂停不冻结代理页，代理页的级别选择也没被改写。
        window.navigate(proxyLogs); QCoreApplication::processEvents();
        QCOMPARE(proxyLevel->currentData().toString(),QString("all"));
        auto* tunnelPause=banapig::test::requireChild<QPushButton>(tunnelPage,"tunnelPauseLogs");
        QVERIFY(!tunnelPause->isChecked());
        window.navigate(tunnelLogs); QCoreApplication::processEvents();
        QTest::mouseClick(tunnelPause,Qt::LeftButton); QVERIFY(tunnelPause->isChecked());
        window.navigate(proxyLogs); QCoreApplication::processEvents();
        controller.diagnostics()->append("core","level=error proxy-after-tunnel-pause");
        QTRY_VERIFY(proxyView->toPlainText().contains("proxy-after-tunnel-pause"));
        QSignalSpy exited(&controller,&AppController::exitReady); controller.requestExit(); QTRY_COMPARE(exited.size(),1);
    }
    // P1.1b：对话框只兑现自己提交时记下的 OperationId；无关操作结束不得触发回调。
    void operationReceiptsKeepSourcesPrivateAndReentryOrdered() {
        const auto restore=qScopeGuard([]{Translation::instance().setLanguage("zh_CN");});
        QVERIFY(Translation::instance().setLanguage("en"));QStringList order;QList<Result> seen;OperationReceipts* channel=nullptr;
        OperationReceipts receipts([](QString text){return text.replace("PRIVATE","[redacted]");},
            [&](const Result& result,OperationId id){seen.append(result);order.append(id==OperationId::SettingsApply?"typed-first":"typed-next");if(id==OperationId::SettingsApply)channel->publish(Result::notice(localized("QPlatformTheme","Save")),OperationId::CoreStop);},
            [&](bool,const QString&,OperationId id){order.append(id==OperationId::SettingsApply?"legacy-first":"legacy-next");});channel=&receipts;
        auto failure=Result::fail(localized("RuntimeSettings","Could not save: %1").arg(QString("safe-%2")));failure.data.insert("code","BUSY");failure.data.insert("cancelled",true);failure.data.insert("source_yaml","PRIVATE");failure.data.insert("token","PRIVATE");
        receipts.publish(failure,OperationId::SettingsApply);QCOMPARE(order,QStringList({"typed-first","legacy-first","typed-next","legacy-next"}));QCOMPARE(seen.size(),2);QCOMPARE(seen[0].data.size(),2);QCOMPARE(seen[0].data.value("code").toString(),QString("BUSY"));QVERIFY(seen[0].data.value("cancelled").toBool());QVERIFY(!seen[0].data.contains("source_yaml"));
        const auto english=seen[0].messageText().render();failure.error="changed caller";failure.data={};QVERIFY(Translation::instance().setLanguage("zh_CN"));QVERIFY(seen[0].messageText().render()!=english);QCOMPARE(seen[1].messageText().render(),QString("保存"));
        auto secret=Result::fail(localized("RuntimeSettings","Could not save: %1").arg(QString("PRIVATE")));secret.data.insert("code","unregistered-private");secret.data.insert("cancelled","true");receipts.publish(secret,OperationId::CoreStart);const auto masked=seen.last();QVERIFY(masked.data.isEmpty());QVERIFY(!masked.messageText().render().contains("PRIVATE"));
        QVERIFY(Translation::instance().setLanguage("en"));QVERIFY(!masked.messageText().render().contains("PRIVATE"));QCOMPARE(seen[0].messageText().render(),english);
        QObject context;OperationClaim claim(OperationId::SettingsApply,&context);QVERIFY(!claim.onFinished(seen[0],OperationId::CoreStop));QVERIFY(claim.onFinished(seen[0],OperationId::SettingsApply));QVERIFY(!claim.active());
    }
    void operationReceiptDeliveryYieldsAndStopsAfterDestruction() {
        int typed=0,legacy=0;OperationReceipts* channel=nullptr;
        OperationReceipts receipts([](const QString& text){return text;},[&](const Result&,OperationId){if(++typed==1)for(int i=0;i<70;++i)channel->publish(Result::notice(QString::number(i)),OperationId::CoreStop);},[&](bool,const QString&,OperationId){++legacy;});channel=&receipts;
        receipts.publish(Result::notice(QString("first")),OperationId::CoreStart);QCOMPARE(typed,32);QCOMPARE(legacy,32);QTRY_COMPARE(typed,71);QCOMPARE(legacy,71);
        int destroyedTyped=0,destroyedLegacy=0;auto* owner=new QObject;auto* doomed=new OperationReceipts([](const QString& text){return text;},[&](const Result&,OperationId){++destroyedTyped;delete owner;owner=nullptr;},[&](bool,const QString&,OperationId){++destroyedLegacy;},owner);
        doomed->publish(Result::notice(QString("destroy")),OperationId::CoreStart);QCOMPARE(destroyedTyped,1);QCOMPARE(destroyedLegacy,0);QVERIFY(!owner);
        auto* scheduledOwner=new QObject;OperationReceipts* queued=nullptr;int queuedTyped=0;
        queued=new OperationReceipts([](const QString& text){return text;},[&](const Result&,OperationId){if(++queuedTyped==1)for(int i=0;i<70;++i)queued->publish(Result::notice(QString("queued")),OperationId::CoreStop);},[](bool,const QString&,OperationId){},scheduledOwner);
        queued->publish(Result::notice(QString("first")),OperationId::CoreStart);QCOMPARE(queuedTyped,32);delete scheduledOwner;QCoreApplication::processEvents();QCOMPARE(queuedTyped,32);
    }
    void operationClaimOnlyAdmitsItsOwnOperation() {
        QObject context,other; int calls=0; bool lastOk=false; QString lastMessage;
        OperationClaim claim(OperationId::CoreUpdate,&context,[&](bool ok,const QString& message) { ++calls; lastOk=ok; lastMessage=message; });
        QVERIFY(claim.active());
        QVERIFY(!claim.onFinished(true,"其它操作",OperationId::ProfileActivate));
        QCOMPARE(calls,0); QVERIFY(claim.active());
        QVERIFY(claim.onFinished(false,"自己的结果",OperationId::CoreUpdate));
        QCOMPARE(calls,1); QVERIFY(!lastOk); QCOMPARE(lastMessage,QString("自己的结果")); QVERIFY(!claim.active());
        QVERIFY(!claim.onFinished(true,"重复结果",OperationId::CoreUpdate)); QCOMPARE(calls,1);
        // 提交命令未标注归属时只接受无归属结果，仍拒绝其它操作带明确 id 的结果。
        claim.arm(OperationId::Unspecified,&context);
        QVERIFY(!claim.onFinished(true,"带归属",OperationId::SettingsApply)); QCOMPARE(calls,1);
        QVERIFY(claim.onFinished(true,"无归属",OperationId::Unspecified)); QCOMPARE(calls,2); QVERIFY(lastOk);
        // Unspecified 提交无法区分噪声回执与自己的结果：匹配后保持 armed，由调用方 disarm。
        QVERIFY(claim.active()); claim.disarm();
        // 上下文销毁（对话框关闭/嵌入任务移除）后自动失效。
        auto* temporary=new QObject; claim.arm(OperationId::Backup,temporary); QVERIFY(claim.active());
        delete temporary; QVERIFY(!claim.active()); QVERIFY(!claim.onFinished(true,"销毁后",OperationId::Backup)); QCOMPARE(calls,2);
        // finished 时显式 disarm 之后不再兑现。
        claim.arm(OperationId::Restore,&other); claim.disarm(); QVERIFY(!claim.onFinished(true,"关闭后",OperationId::Restore)); QCOMPARE(calls,2);
    }
};
QTEST_MAIN(UiTests)
#include "UiTests.moc"
