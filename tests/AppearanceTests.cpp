#include "ui/DialogDraftGuard.h"
#include "ui/ActionRow.h"
#include "ui/BrandWordmark.h"
#include "ui/FrostedMaterial.h"
#include "ui/SidebarLayout.h"
#include "ui/TaskSection.h"
#include "ui/SettingsGroup.h"
#include "ui/SettingsIcon.h"
#include "ui/WorkspaceSwitcher.h"
#include "ui/AppUpdateDialog.h"
#include <QProgressBar>
#include "SettingsTestActions.h"
#include "ui/ProfileTaskWindow.h"
#include "UiTestHelpers.h"
#include "app/AppController.h"
#include "app/AccessCheckSession.h"
#include "app/AccessCheckBatch.h"
#include "app/AppControllerTraffic.h"
#include "domain/Validation.h"
#include "TestPorts.h"
#include "ui/MainWindow.h"
#include "ui/OverviewTrafficPanel.h"
#include "ui/ProfileCardWidget.h"
#include "ui/UiTheme.h"
#include "ui/UiIcons.h"
#include "ui/WidgetStyle.h"
#include "ui/FormLayout.h"
#include "ui/WrapLayout.h"
#include "ui/TaskDialog.h"
#include "ui/TaskFooter.h"
#include "ui/WindowUiFactories.h"
#include "ui/ProxySwitch.h"
#include <QStyleOptionMenuItem>
#include <QStyleOptionSpinBox>
#include "ui/ViewIds.h"
#include "ui/ElidedLabel.h"
#include "ui/ImportDialog.h"
#include "ui/GuiHost.h"
#include "ui/HotkeysDialog.h"
#include "ui/WebsiteTargetsDialog.h"
#include "ui/TunDialog.h"
#include "ui/CoreUpdateDialog.h"
#include "ui/GeoDataDialog.h"
#include "ui/BackupDialog.h"
#include "ui/LocalBackupDialog.h"
#include "ui/RemoteBackupDialog.h"
#include "ui/ProxyBypassDialog.h"
#include "ui/ProtocolSettingsDialog.h"
#include "ui/TrayController.h"
#include "ui/DetailsDrawer.h"
#include "ui/ConnectionColumnsPopup.h"
#include "profile/ProfileStore.h"
#include "profile/WireGuardStore.h"
#include "common/AtomicFile.h"
#include "common/Translation.h"
#include "MockHttp.h"
#include <QAction>
#include <QtTest>
#include <algorithm>
#include <QListView>
#include <QListWidget>
#include <QComboBox>
#include <QFrame>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QPlainTextEdit>
#include <QTextEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QSpinBox>
#include <QStackedWidget>
#include <QTemporaryDir>
#include <QJsonDocument>
#include <QJsonArray>
#include <QCryptographicHash>
#include <QScreen>
#include <QAbstractItemView>
#include <cmath>
#include <QFontInfo>
#include <QTextLayout>
#include <QGlyphRun>
#include <QTableView>
#include <QTableWidget>
#include <QStackedWidget>
#include <QStatusBar>
#include <QToolButton>
#include <QBoxLayout>
#include <QDialogButtonBox>
#include <QMessageBox>
#include <QTabBar>
#include <QTabWidget>
#include <QListWidget>
#include "platform/GlobalHotkeys.h"
#include "profile/WebDavClient.h"
#include "profile/SubscriptionDownloader.h"

using namespace banapig;
namespace {
// UI-only fixtures never call the host platform or start a core.
class ReviewPlatform final : public PlatformServices {
public:
    int writes=0;bool normalProtocol=false;
    Result readUrlProtocol(const QString& path)override{return normalProtocol?Result{true,{},{{"enabled",false},{"exists",false},{"conflict",false}}}:PlatformServices::readUrlProtocol(path);}
    Result readProxy() override { return {true,{},{{"flags",1},{"server",""},{"bypass",""},{"pac",""}}}; }
    Result writeProxy(const QJsonObject&) override { ++writes; return Result::fail("UI fixture prohibits OS writes"); }
    QJsonObject proxyTarget(int) const override { return {}; }
    bool proxyEnabled(const QJsonObject&) const override { return false; }
    Result autoStart(bool,const QString&) override { ++writes; return Result::fail("UI fixture prohibits autostart writes"); }
    Result readAutoStart(const QString&) override { return {true,{},{{"enabled",false}}}; }
    Result seal(const QByteArray& in,QByteArray& out) override { out=in; return {}; }
    Result open(const QByteArray& in,QByteArray& out) override { out=in; return {}; }
    Result secureDirectory(const QString& path) override { return QDir().mkpath(path)?Result{}:Result::fail("mkdir"); }
    Result attachChild(qint64) override { return Result::fail("UI fixture prohibits child processes"); }
    Result ownsTcpPort(qint64,int) override { return Result::fail("No core in UI fixture"); }
};
double luminance(QColor color) { const auto channel=[](double x) { return x<=.04045?x/12.92:std::pow((x+.055)/1.055,2.4); }; return .2126*channel(color.redF())+.7152*channel(color.greenF())+.0722*channel(color.blueF()); }
double contrast(const char* foreground,const char* background) { const double a=luminance(QColor(foreground)),b=luminance(QColor(background)); return (qMax(a,b)+.05)/(qMin(a,b)+.05); }
// 取展开后样式表里某个选择器对应的声明块；找不到时返回空串，让断言给出可读失败。
QString styleRule(const QString& sheet,const QString& selector) {
    const int at=sheet.indexOf(selector);
    if (at<0) return {};
    const int open=sheet.indexOf('{',at);
    const int close=open<0?-1:sheet.indexOf('}',open);
    return open<0||close<0?QString{}:sheet.mid(open+1,close-open-1).trimmed();
}
int freePort() { return isolatedListenerPort(); }
void save(QWidget* widget,const QString& name) { const auto output=qEnvironmentVariable("BANAPIG_UI_SCREENSHOTS"); if (!output.isEmpty()) { QVERIFY(QDir().mkpath(output)); QVERIFY(widget->grab().save(output+"/"+name+".png")); } }
}
class AppearanceTests : public QObject {
    Q_OBJECT
private slots:
    void initTestCase() { QVERIFY(Translation::instance().setLanguage("zh_CN"));WidgetStyle::install(); }
    void cleanup() { UiIcons::Testing::clear(); UiTheme::setPreferences("system",100); UiTheme::applyAppearance(Qt::ColorScheme::Light); }
    void sharedComponentGeometryAndSamples(){
        for(const auto& theme:QStringList{"light","dark"})for(int scale:{100,120}){
            UiTheme::setPreferences(theme,scale);
            QWidget panel;auto* layout=new QVBoxLayout(&panel);layout->setAlignment(Qt::AlignTop);layout->setSpacing(UiTheme::Spacing2);
            auto* heading=new QLabel("控件与表单样本");UiTheme::applyTextRole(heading,UiTheme::TextRole::Section);layout->addWidget(heading);
            auto* row=new WrapLayout;layout->addLayout(row);
            auto* primary=WindowParts::button("保存",WindowParts::ButtonTier::Primary);row->addWidget(primary);
            auto* secondary=WindowParts::button("取消");row->addWidget(secondary);
            auto* quiet=WindowParts::button("详情",WindowParts::ButtonTier::Quiet);row->addWidget(quiet);
            auto* disabled=WindowParts::button("不可用");disabled->setEnabled(false);row->addWidget(disabled);
            auto* form=new FormLayout;layout->addLayout(form);
            auto* name=new QLineEdit("示例订阅");form->addField("名称",name);
            auto* route=new QComboBox;route->addItems({"自动","直连","系统代理"});form->addField("下载路径",route,FieldWidth::Medium);
            auto* period=new QSpinBox;period->setRange(1,720);period->setValue(12);period->setSuffix(" 小时");form->addField("更新周期",period,FieldWidth::Short);
            auto* longLabel=new QLabel("发生网络错误时保留上次成功版本");auto* retained=new QLineEdit("已启用");form->addRow(longLabel,retained);
            auto* toggles=new WrapLayout;auto* check=new QCheckBox("自动更新");check->setChecked(true);toggles->addWidget(check);auto* toggle=new WindowParts::ProxySwitch("系统代理");toggle->setChecked(true);toggles->addWidget(toggle);layout->addLayout(toggles);
            layout->addStretch();panel.resize(620,360);panel.show();QTest::qWait(40);
            QCOMPARE(primary->height(),secondary->height());QCOMPARE(primary->height(),name->height());
            QCOMPARE(primary->height(),UiTheme::controlHeight());
            QCOMPARE(name->geometry().left(),route->geometry().left());QCOMPARE(name->geometry().left(),period->geometry().left());
            QVERIFY(period->width()>=period->minimumSizeHint().width());
            QVERIFY(period->width()<=qRound(design::ShadowrocketStyle::shortFieldWidth*scale/100.0)+UiTheme::controlHeight());
            QVERIFY(longLabel->wordWrap());QVERIFY(longLabel->height()>=longLabel->fontMetrics().height()*2);
            QStyleOptionSpinBox option;option.initFrom(period);option.frame=true;option.buttonSymbols=period->buttonSymbols();option.stepEnabled=QAbstractSpinBox::StepUpEnabled|QAbstractSpinBox::StepDownEnabled;
            const auto up=period->style()->subControlRect(QStyle::CC_SpinBox,&option,QStyle::SC_SpinBoxUp,period),down=period->style()->subControlRect(QStyle::CC_SpinBox,&option,QStyle::SC_SpinBoxDown,period);
            QVERIFY(up.width()>=design::ShadowrocketStyle::icons.small);QVERIFY(down.right()<up.left());
            QTest::mouseClick(period,Qt::LeftButton,{},up.center());QCOMPARE(period->value(),13);QTest::mouseClick(period,Qt::LeftButton,{},down.center());QCOMPARE(period->value(),12);
            const auto* valueEditor=period->findChild<QLineEdit*>();QVERIFY(valueEditor);
            QVERIFY(valueEditor->width()>=valueEditor->fontMetrics().horizontalAdvance(period->text()));
            period->clearFocus();
            const auto identity=QString("dm24-%1-%2").arg(theme).arg(scale);save(&panel,identity+"-wide");
            const auto unchanged=disabled->grab().toImage();QTest::mouseMove(disabled,disabled->rect().center());QTest::qWait(10);QCOMPARE(disabled->grab().toImage(),unchanged);
            panel.resize(240,520);QTest::qWait(30);
            QVERIFY2(panel.width()<=240,"Shared form must not grow beyond the requested narrow viewport");
            QCOMPARE(form->rowWrapPolicy(),QFormLayout::WrapAllRows);
            QVERIFY2(longLabel->height()>=longLabel->heightForWidth(longLabel->width()),"A stacked label must fit its actual wrapped text, not just its widget bounds");
            for(int row=0;row<form->rowCount();++row){const auto* label=form->itemAt(row,QFormLayout::LabelRole);const auto* field=form->itemAt(row,QFormLayout::FieldRole);QVERIFY(label&&field);QVERIFY(label->widget()->geometry().bottom()<field->widget()->geometry().top());}
            for(auto* field:{static_cast<QWidget*>(name),static_cast<QWidget*>(route),static_cast<QWidget*>(period),static_cast<QWidget*>(retained)})QVERIFY(panel.rect().contains(field->geometry()));
            save(&panel,identity+"-narrow");
            QMenu menu;menu.addAction("更新全部订阅\tCtrl+Shift+U");auto* chosen=menu.addAction("当前配置");chosen->setCheckable(true);chosen->setChecked(true);menu.addMenu("更多操作")->addAction("详情");menu.addAction("不可用")->setEnabled(false);
            WidgetStyle::popupMenu(&menu,panel.mapToGlobal(QPoint(panel.width(),0)),true);QTest::qWait(20);save(&menu,identity+"-menu");
            QVERIFY(menu.actionGeometry(menu.actions().first()).height()>=menu.fontMetrics().height()+UiTheme::Spacing2);menu.close();
        }
    }
    void menuMeasurementIncludesEveryColumn(){
        QStyleOptionMenuItem item;item.font=UiTheme::bodyFont();item.text="更新全部订阅\tCtrl+Shift+U";item.menuHasCheckableItems=true;item.menuItemType=QStyleOptionMenuItem::SubMenu;
        const auto size=qApp->style()->sizeFromContents(QStyle::CT_MenuItem,&item,{},nullptr);
        const QFontMetrics fm(item.font);const auto parts=item.text.split('\t');
        const auto occupied=UiTheme::Spacing3+design::ShadowrocketStyle::icons.body+UiTheme::Spacing2+fm.horizontalAdvance(parts.first())+fm.horizontalAdvance(parts.last())+design::ShadowrocketStyle::menuShortcutGap+design::ShadowrocketStyle::menuEdgeInset+design::ShadowrocketStyle::icons.nav+UiTheme::Spacing1;
        QVERIFY(size.width()>=occupied);
        item.rect=QRect(QPoint(),size);item.state=QStyle::State_Enabled;item.checked=true;
        const auto frame=[&]{QImage image(size,QImage::Format_ARGB32_Premultiplied);image.fill(QColor(UiTheme::Surface));QPainter painter(&image);qApp->style()->drawControl(QStyle::CE_MenuItem,&item,&painter,nullptr);painter.end();return image;};
        QCOMPARE(frame().pixelColor(4,size.height()/2),QColor(UiTheme::Surface));
        item.state|=QStyle::State_Selected;QCOMPARE(frame().pixelColor(4,size.height()/2),QColor(UiTheme::Hover));
        item.state&=~QStyle::State_Enabled;QCOMPARE(frame().pixelColor(4,size.height()/2),QColor(UiTheme::Surface));
        QCOMPARE(taskWindowPosition(QSize(480,360),QRect(-1920,40,1920,1000),QPoint(-2100,900)),QPoint(-1920,680));
    }
    void interactionRowsUseOneStateContour(){
        const auto reset=qScopeGuard([]{UiTheme::setPreferences("system",100);});
        for(const auto& theme:QStringList{"light","dark"})for(int scale:{100,120}){
            UiTheme::setPreferences(theme,scale);QWidget panel;auto* layout=new QVBoxLayout(&panel);
            auto* first=new PrototypeUi::ActionRow("本地快照",UiIcons::Glyph::Folder,"未启用");first->setProperty("lastRow",true);
            auto* second=new PrototypeUi::ActionRow("WebDAV",UiIcons::Glyph::Folder,"未启用");second->setProperty("lastRow",true);
            auto* detail=new PrototypeUi::ActionRow("诊断",UiIcons::Glyph::Gauge,{},"出口 IP、地区与 ASN");detail->setProperty("lastRow",true);
            for(auto* row:{first,second,detail})layout->addWidget(row);panel.resize(680,240);panel.show();panel.activateWindow();QTest::qWait(50);
            const auto shot=[&](const QString& state){const auto output=qEnvironmentVariable("BANAPIG_UI_SCREENSHOTS");if(!output.isEmpty()){QDir().mkpath(output);QVERIFY(panel.grab().save(output+QString("/vi10-state-%1-%2-%3.png").arg(theme).arg(scale).arg(state)));}};
            QTest::mouseMove(&panel,QPoint(1,1));first->clearFocus();second->clearFocus();shot("rest");
            // Inject the Qt hover state explicitly: native cursor delivery is unavailable on locked desktops.
            first->setAttribute(Qt::WA_UnderMouse,true);first->update();QTest::qWait(20);shot("hover");
            const auto sample=[](QWidget* row){auto image=row->grab().toImage();return image.pixelColor(image.width()/2,image.height()/2);};
            QCOMPARE(sample(first),QColor(UiTheme::Hover));
            QTest::mousePress(first,Qt::LeftButton);QVERIFY(first->isDown());QCOMPARE(sample(first),QColor(UiTheme::Pressed));shot("pressed");QTest::mouseRelease(first,Qt::LeftButton);
            first->setEnabled(false);QTest::qWait(20);QVERIFY(sample(first)!=QColor(UiTheme::Hover));QVERIFY(!second->property("keyboardFocus").toBool());shot("disabled");first->setEnabled(true);first->setAttribute(Qt::WA_UnderMouse,false);
            QTest::mouseMove(&panel,QPoint(1,1));banapig::test::keyboardFocus(second);QTRY_VERIFY(second->property("keyboardFocus").toBool());shot("keyboard");
            QTest::mouseClick(first,Qt::LeftButton);QTRY_VERIFY(!first->property("keyboardFocus").toBool());QVERIFY(!second->property("keyboardFocus").toBool());shot("mouse");
        }
    }
    void updateEventsRefreshTheSharedPanelWithoutRestart(){
        QTemporaryDir root;AppController controller(root.path(),true);
        QSignalSpy init(&controller,&AppController::initialized),exit(&controller,&AppController::exitReady);
        controller.initialize();QTRY_COMPARE(init.size(),1);
        AppUpdateDialog panel(&controller);panel.show();
        controller.applicationUpdateAvailable("9.0.0");
        QCOMPARE(banapig::test::requireChild<QPushButton>(&panel,"checkApplicationUpdate")->text(),QString("下载并准备"));
        QVERIFY(banapig::test::requireChild<QLabel>(&panel,"appUpdateStatus")->text().contains("9.0.0"));
        auto& candidate=const_cast<QJsonObject&>(controller.appUpdateCandidate());
        candidate={{"version","9.0.0"},{"installed",true}};controller.applicationUpdatePrepared();
        QVERIFY(banapig::test::requireChild<QLabel>(&panel,"appUpdateStatus")->text().contains("重启后启用"));QCOMPARE(exit.size(),0);
        // Production installation kind comes from the executable; a portable panel never promises an automatic replacement.
        candidate={{"version","9.0.0"},{"path",root.filePath("ready.zip")}};QVERIFY(writeAtomic(candidate["path"].toString(),"fixture").ok);
        controller.applicationUpdatePrepared();
        QCOMPARE(banapig::test::requireChild<QPushButton>(&panel,"checkApplicationUpdate")->text(),QString("打开更新包"));QCOMPARE(exit.size(),0);
        save(&panel,"mu22-update-ready");
    }
    void applicationUpdateUsesOnePhaseAction(){
        const auto reset=qScopeGuard([]{UiTheme::setPreferences("system",100);});
        for(const auto& theme:QStringList{"light","dark"})for(int scale:{100,120}){
        UiTheme::setPreferences(theme,scale);
        QTemporaryDir root;AppController controller(root.path(),true);QSignalSpy initialized(&controller,&AppController::initialized);controller.initialize();QTRY_COMPARE(initialized.size(),1);
        AppUpdateDialog dialog(&controller);dialog.show();auto* action=dialog.findChild<QPushButton*>("checkApplicationUpdate");auto* progress=dialog.findChild<QProgressBar*>("appUpdateProgress");QVERIFY(action&&progress);QCOMPARE(action->text(),QString("检查更新"));QVERIFY(!progress->isVisible());QVERIFY(banapig::test::requireChild<QPushButton>(&dialog,"applicationReleaseNotes")->isVisible());
        auto& state=const_cast<AppState&>(controller.state());state.busy=true;emit controller.stateChanged();QVERIFY(!action->isEnabled());QTest::mouseClick(action,Qt::LeftButton);QCOMPARE(banapig::test::requireChild<QLabel>(&dialog,"appUpdateStatus")->text(),QString("尚未检查更新"));QVERIFY(!progress->isVisible());state.busy=false;emit controller.stateChanged();QVERIFY(action->isEnabled());
        // Cancel before processing network events: this exercises the real UI command without requiring a server response.
        action->click();QVERIFY(progress->isVisible());QVERIFY(!action->isEnabled());
        auto* cancel=banapig::test::requireChild<QPushButton>(&dialog,"cancelApplicationUpdate");QVERIFY(cancel->isVisible());
        dialog.layout()->activate();
        save(&dialog,QString("vi10-update-%1-%2-checking").arg(theme).arg(scale));
        cancel->click();QVERIFY(!progress->isVisible());QVERIFY(!cancel->isVisible());QVERIFY(action->isEnabled());
        QVERIFY(banapig::test::requireChild<QLabel>(&dialog,"appUpdateStatus")->text().contains("已取消"));
        dialog.layout()->activate();
        auto* notes=banapig::test::requireChild<QPushButton>(&dialog,"applicationReleaseNotes");
        QTRY_COMPARE(notes->geometry().left()-action->geometry().right()-1,UiTheme::Spacing2);
        save(&dialog,QString("vi10-update-%1-%2-cancelled").arg(theme).arg(scale));
        const auto path=root.path()+"/update.zip";QVERIFY(writeAtomic(path,"fixture").ok);auto& candidate=const_cast<QJsonObject&>(controller.appUpdateCandidate());candidate={{"version","9.0.0"},{"path",path}};
        AppUpdateDialog ready(&controller);ready.show();QCOMPARE(banapig::test::requireChild<QPushButton>(&ready,"checkApplicationUpdate")->text(),QString("打开更新包"));QVERIFY(!banapig::test::requireChild<QProgressBar>(&ready,"appUpdateProgress")->isVisible());
        save(&ready,QString("vi10-update-%1-%2-ready").arg(theme).arg(scale));
        }
    }
    void updateCandidateFailuresKeepARecoveryPath(){
        const auto reset=qScopeGuard([]{UiTheme::setPreferences("system",100);});
        for(const auto& theme:QStringList{"light","dark"})for(int scale:{100,120}){
            UiTheme::setPreferences(theme,scale);QTemporaryDir root;AppController controller(root.path(),true);
            QSignalSpy initialized(&controller,&AppController::initialized);controller.initialize();QTRY_COMPARE(initialized.size(),1);
            const auto path=root.path()+"/candidate.zip";QVERIFY(writeAtomic(path,"fixture").ok);
            auto& candidate=const_cast<QJsonObject&>(controller.appUpdateCandidate());candidate={{"version","9.0.0"},{"path",path}};
            bool accepted=false;int calls=0;QUrl requested;
            AppUpdateDialog dialog(&controller,nullptr,[&](const QUrl& url){++calls;requested=url;return accepted;});dialog.show();
            auto* action=banapig::test::requireChild<QPushButton>(&dialog,"checkApplicationUpdate");
            auto* status=banapig::test::requireChild<QLabel>(&dialog,"appUpdateStatus");
            auto* detail=banapig::test::requireChild<QLabel>(&dialog,"appUpdateDetail");
            action->click();QCOMPARE(calls,1);QCOMPARE(requested,QUrl::fromLocalFile(path));
            QCOMPARE(action->text(),QString("打开更新包"));QVERIFY(status->text().contains("重试"));QCOMPARE(detail->text(),path);
            QVERIFY(detail->textInteractionFlags().testFlag(Qt::TextSelectableByKeyboard));dialog.layout()->activate();
            save(&dialog,QString("m20-update-%1-%2-open-failed").arg(theme).arg(scale));
            accepted=true;action->click();QCOMPARE(calls,2);QVERIFY(status->text().contains("已准备好"));
            QVERIFY(QFile::remove(path));action->click();QCOMPARE(calls,2);QCOMPARE(action->text(),QString("检查更新"));QVERIFY(!detail->isVisible());
            QVERIFY(status->text().contains("不存在"));dialog.layout()->activate();save(&dialog,QString("m20-update-%1-%2-missing").arg(theme).arg(scale));
            QVERIFY(QDir().mkpath(path));AppUpdateDialog notAFile(&controller,nullptr,[&](const QUrl&){++calls;return false;});notAFile.show();QCOMPARE(calls,2);
            QCOMPARE(banapig::test::requireChild<QPushButton>(&notAFile,"checkApplicationUpdate")->text(),QString("检查更新"));
            accepted=false;banapig::test::requireChild<QPushButton>(&dialog,"applicationReleaseNotes")->click();
            QCOMPARE(calls,3);QVERIFY(status->text().contains("发行说明"));QVERIFY(requested.scheme()=="https");
        }
    }
    void standardInputsShareIconsAndChineseActions() {
        UiIcons::Testing::setScreenScalesOverride({1.0,2.0}); UiIcons::invalidate();
        QLineEdit input; input.setClearButtonEnabled(true); input.resize(320,UiTheme::MinimumTarget);
        input.setText("Banapig"); input.show(); input.setFocus(); QCoreApplication::processEvents();
        auto* clear=input.findChild<QAbstractButton*>(); QVERIFY(clear); QVERIFY(clear->isVisible());
        QVERIFY(clear->width()>=UiTheme::MinimumTarget); QVERIFY(clear->height()>=UiTheme::MinimumTarget);
        const auto live=input.style()->standardIcon(QStyle::SP_LineEditClearButton);
        QImage light;
        for(const auto scheme:{Qt::ColorScheme::Light,Qt::ColorScheme::Dark}) {
            UiTheme::applyAppearance(scheme); QCoreApplication::processEvents();
            for(const auto dpr:{1.0,2.0}) for(const auto mode:{QIcon::Normal,QIcon::Disabled}) {
                const auto actual=live.pixmap(QSize(18,18),dpr,mode);
                const auto expected=UiIcons::icon(UiIcons::Glyph::Close).pixmap(QSize(18,18),dpr,mode);
                QCOMPARE(actual.size(),expected.size()); QCOMPARE(actual.devicePixelRatio(),expected.devicePixelRatio());
                QCOMPARE(actual.toImage(),expected.toImage());
            }
            const auto image=live.pixmap(QSize(18,18),1.0).toImage();
            if(scheme==Qt::ColorScheme::Light)light=image;else QVERIFY(image!=light);
        }
        QTest::mouseClick(clear,Qt::LeftButton); QVERIFY(input.text().isEmpty()); QVERIFY(input.hasFocus());
        input.setText("copy me");input.selectAll();
        std::unique_ptr<QMenu> lineMenu(input.createStandardContextMenu());
        auto* copy=static_cast<QAction*>(nullptr);
        for(auto* action:lineMenu->actions()) { QVERIFY(!action->text().contains("Undo")); if(action->text().startsWith("复制"))copy=action; }
        QVERIFY(copy);copy->trigger();input.deselect();input.setCursorPosition(input.text().size());input.paste();QCOMPARE(input.text(),QString("copy mecopy me"));
        QTextEdit text; text.setPlainText("test"); std::unique_ptr<QMenu> textMenu(text.createStandardContextMenu());
        bool select=false;for(auto* action:textMenu->actions()){QVERIFY(!action->text().contains("Copy"));if(action->text().startsWith("全选"))select=true;}QVERIFY(select);
        QDialogButtonBox box(QDialogButtonBox::Ok|QDialogButtonBox::Cancel);
        QCOMPARE(box.button(QDialogButtonBox::Ok)->text(),QString("确定"));QCOMPARE(box.button(QDialogButtonBox::Cancel)->text(),QString("取消"));
        QCOMPARE(QCoreApplication::translate("BanapigUserData","&Copy"),QString("&Copy"));
    }
    void approvedBrandFramesAndUnifiedIconFamily() {
        // Regression: small tray art must be authored frames, not a shrunk large icon.
        const auto brand=TrayController::icon();
        for(const int size:{16,20,24,32,48,64,128,256}) {
            const QImage expected(QString(":/brand/banapig-icon-%1.png").arg(size));
            QVERIFY(!expected.isNull()); QCOMPARE(expected.size(),QSize(size,size));
            // Compare authored frames in the native pixmap representation: Windows may premultiply PNG alpha.
            const auto nativeExpected=QPixmap::fromImage(expected).toImage().convertToFormat(QImage::Format_ARGB32_Premultiplied);
            QCOMPARE(brand.pixmap(QSize(size,size),1.0).toImage().convertToFormat(QImage::Format_ARGB32_Premultiplied),nativeExpected);
        }
        // Header direction comes from sortIndicator, not the generic arrow state bit.
        const auto headerArrow=[](QStyleOptionHeader::SortIndicator direction) {
            QImage image(24,24,QImage::Format_ARGB32_Premultiplied);image.fill(Qt::transparent);
            QStyleOptionHeader option;option.rect=QRect(0,0,24,24);option.state=QStyle::State_Enabled;option.sortIndicator=direction;
            QPainter painter(&image);qApp->style()->drawPrimitive(QStyle::PE_IndicatorHeaderArrow,&option,&painter);painter.end();return image;
        };
        QVERIFY(headerArrow(QStyleOptionHeader::SortUp)!=headerArrow(QStyleOptionHeader::SortDown));
        const auto emptyArrow=headerArrow(QStyleOptionHeader::None);for(int y=0;y<24;++y)for(int x=0;x<24;++x)QCOMPARE(emptyArrow.pixelColor(x,y).alpha(),0);
        const QStringList names={QStringLiteral("Play"),QStringLiteral("Clear"),QStringLiteral("Clock"),QStringLiteral("Search"),QStringLiteral("Refresh"),QStringLiteral("Plus"),QStringLiteral("Folder"),QStringLiteral("Settings"),QStringLiteral("Copy"),QStringLiteral("Close"),QStringLiteral("Save"),QStringLiteral("Globe"),QStringLiteral("Info"),QStringLiteral("Home"),QStringLiteral("Chart"),QStringLiteral("List"),QStringLiteral("Route"),QStringLiteral("Rocket"),QStringLiteral("Gauge"),QStringLiteral("Locate"),QStringLiteral("Layers"),QStringLiteral("Sliders"),QStringLiteral("Check"),QStringLiteral("ChevronRight"),QStringLiteral("ChevronDown"),QStringLiteral("Moon"),QStringLiteral("More"),QStringLiteral("Import"),QStringLiteral("Sidebar"),QStringLiteral("Link"),QStringLiteral("WindowMinimize"),QStringLiteral("WindowMaximize"),QStringLiteral("WindowRestore"),QStringLiteral("ArrowRight"),QStringLiteral("ChevronUp"),QStringLiteral("ChevronLeft"),QStringLiteral("Pause"),QStringLiteral("Minus")};
        for(const auto scheme:{Qt::ColorScheme::Light,Qt::ColorScheme::Dark}) {
            UiTheme::applyAppearance(scheme);UiIcons::invalidate();
            QImage atlas(960,((names.size()+7)/8)*112,QImage::Format_ARGB32_Premultiplied);atlas.fill(QColor(UiTheme::Surface));
            QPainter page(&atlas);page.setFont(UiTheme::textFont(UiTheme::TextRole::Caption));
            for(int index=0;index<names.size();++index) {
                const auto glyph=static_cast<UiIcons::Glyph>(index);
                const auto icon=UiIcons::icon(glyph);const auto normal=icon.pixmap(QSize(24,24),1.0,QIcon::Normal).toImage();
                const auto disabled=icon.pixmap(QSize(24,24),1.0,QIcon::Disabled).toImage();
                QVERIFY(!normal.isNull());QVERIFY(normal!=disabled);
                int painted=0;
                for(int y=0;y<24;++y) for(int x=0;x<24;++x) {
                    const int alpha=normal.pixelColor(x,y).alpha();painted+=alpha>0;
                    if(x==0||y==0||x==23||y==23) QCOMPARE(alpha,0);
                }
                QVERIFY(painted>8);
                const int x=(index%8)*120,y=(index/8)*112;
                page.drawImage(x+12,y+18,normal);page.drawImage(x+48,y+18,disabled);
                UiIcons::tile(glyph).paint(&page,QRect(x+84,y+18,24,24));
                page.setPen(QColor(UiTheme::Ink));page.drawText(QRect(x+4,y+56,112,48),Qt::AlignHCenter|Qt::TextWordWrap,names[index]);
            }
            page.end();
            // Regression: More used to ignore Disabled and keep its normal ink.
            const auto more=UiIcons::icon(UiIcons::Glyph::More).pixmap(QSize(24,24),1.0,QIcon::Disabled).toImage();
            QCOMPARE(more.pixelColor(12,12).rgb(),QColor(UiTheme::Disabled).rgb());
            const auto output=qEnvironmentVariable("BANAPIG_UI_SCREENSHOTS");
            if(!output.isEmpty()) { QVERIFY(QDir().mkpath(output));QVERIFY(atlas.save(output+(scheme==Qt::ColorScheme::Dark?"/glyph-family-dark.png":"/glyph-family-light.png"))); }
        }
    }
    void categoryBadgesSeparateIdentityFromState() {
        using G=UiIcons::Glyph;using T=UiIcons::BadgeTone;
        for(const auto& theme:QStringList{"light","dark"}){
            UiTheme::setPreferences(theme,100);
            const QList<G> glyphs{G::TextSize,G::Window,G::WindowHidden,G::Tray,G::Keyboard,G::Archive,G::Cloud,G::Chip};
            const QStringList names{"TextSize","Window","Hidden","Tray","Keyboard","Archive","Cloud","Chip"};
            QImage atlas(640,120,QImage::Format_ARGB32_Premultiplied);atlas.fill(QColor(UiTheme::Surface));
            QPainter page(&atlas);page.setFont(UiTheme::textFont(UiTheme::TextRole::Caption));page.setPen(QColor(UiTheme::Ink));
            for(int i=0;i<glyphs.size();++i){
                const auto tone=i==0||i==7?T::Violet:i>=5?T::Teal:T::Neutral;
                const auto badge=UiIcons::badge(glyphs[i],tone);
                badge.paint(&page,QRect(i*80+28,12,24,24));badge.paint(&page,QRect(i*80+28,50,24,24),Qt::AlignCenter,QIcon::Disabled);
                page.drawText(QRect(i*80,88,80,24),Qt::AlignCenter,names[i]);
            }
            page.end();const auto output=qEnvironmentVariable("BANAPIG_UI_SCREENSHOTS");if(!output.isEmpty()){QDir().mkpath(output);QVERIFY(atlas.save(output+"/ns29-badges-"+theme+".png"));}
            const auto blue=UiIcons::badge(G::Cloud,T::Blue).pixmap(24,24).toImage();
            const auto teal=UiIcons::badge(G::Cloud,T::Teal).pixmap(24,24).toImage();
            QVERIFY(blue!=teal);QVERIFY(blue.pixelColor(0,0).alpha()==0);
            SettingsIcon icon(G::Cloud);icon.setCategory(G::Cloud,T::Teal);icon.show();
            const auto enabled=icon.pixmap().toImage();icon.setEnabled(false);
            QVERIFY(enabled!=icon.pixmap().toImage());icon.setEnabled(true);QCOMPARE(enabled,icon.pixmap().toImage());
            UiTheme::applyAppearance(theme=="dark"?Qt::ColorScheme::Dark:Qt::ColorScheme::Light,true);
            QVERIFY(UiIcons::badge(G::Cloud,T::Blue).pixmap(24,24).toImage()!=blue);
        }
        UiTheme::setPreferences("system",100);
    }
    void navigationAndSettingsHaveBoundedComfortableLayout() {
        QTemporaryDir data;auto platform=std::make_shared<ReviewPlatform>();platform->normalProtocol=true;AppController controller(data.path(),true,nullptr,platform);
        QSignalSpy initialized(&controller,&AppController::initialized);controller.initialize();QTRY_COMPARE(initialized.size(),1);
        MainWindow window(&controller);window.show();
        QSize wordmarkSize;
        for(const auto& theme:QStringList{"light","dark"})for(int scale:{100,120}){
            auto& preferences=const_cast<Settings&>(controller.settings());preferences.appearance=theme;preferences.textScale=scale;UiTheme::setPreferences(theme,scale);
            for(const auto size:{QSize(1440,900),QSize(1040,720),QSize(840,640)}){
                window.resize(size);window.navigate(Route{ViewIds::Settings});QTest::qWait(60);QCOMPARE(window.size(),size);
                auto* brand=banapig::test::requireChild<QLabel>(&window,"sidebarBrand");
                if(wordmarkSize.isEmpty())wordmarkSize=brand->pixmap().deviceIndependentSize().toSize();
                QCOMPARE(brand->pixmap().deviceIndependentSize().toSize(),wordmarkSize);
                for(const auto* name:{"settingsHotkeysSection","settingsTunSection"}){
                    auto* single=banapig::test::requireChild<QWidget>(&window,name);
                    QVERIFY(!single->findChild<QLabel*>("sectionTitle"));QVERIFY(!single->accessibleName().isEmpty());
                    auto* row=single->findChild<QWidget*>(QString::fromLatin1(name)=="settingsHotkeysSection"?"settingsHotkeysRow":"settingsTunRow");QVERIFY(row);
                    QVERIFY2(single->height()<=row->height()+2*(UiTheme::densitySpacing().cardPadding+UiTheme::BorderStroke),qPrintable(QString("single=%1 row=%2").arg(single->height()).arg(row->height())));
                }
                auto* root=banapig::test::requireChild<QWidget>(&window,"settingsRoot");
                for(auto* widget:root->findChildren<QWidget*>())if(auto* group=dynamic_cast<SettingsGroup*>(widget))if(auto* heading=group->heading()){
                    auto* card=group->findChild<QWidget*>("settingsGroupCard");QVERIFY(card);
                    QVERIFY(heading->geometry().bottom()<card->geometry().top());
                    QCOMPARE(heading->x(),UiTheme::densitySpacing().sections+UiTheme::Spacing1);
                    QCOMPARE(heading->font().weight(),UiTheme::EmphasisWeight);
                }
                QVERIFY(banapig::test::requireChild<QWidget>(&window,"settingsAppearanceRow")->findChild<QLabel*>("settingIcon")->property("categoryBadge").toBool());
                QCOMPARE(root->width(),qMin(root->parentWidget()->width(),design::ShadowrocketStyle::settingsContentMaximumWidth));
                auto* scroll=banapig::test::requireChild<QScrollArea>(&window,"settingsDirectoryScroll");QCOMPARE(scroll->horizontalScrollBar()->maximum(),0);
                scroll->verticalScrollBar()->setValue(0);QTest::qWait(20);
                save(&window,QString("ns28-settings-%1-%2-%3").arg(theme).arg(scale).arg(size.width()));
                auto* appearance=banapig::test::requireChild<QWidget>(&window,"settingsAppearanceRow");
                auto* entry=appearance->findChild<QLabel*>("directoryTitle");QVERIFY(entry);
                for(auto* row:root->findChildren<QWidget*>("settingRow")){
                    auto* title=row->findChild<QLabel*>("settingName");
                    if(title) QVERIFY(qAbs(title->mapTo(row,QPoint()).x()-entry->mapTo(appearance,QPoint()).x())<=1);
                }
                if(size.width()==1440){
                    int section=0;auto* directory=banapig::test::requireChild<QWidget>(&window,"settingsDirectory");
                    for(auto* group:directory->findChildren<QWidget*>(QString(),Qt::FindDirectChildrenOnly))if(dynamic_cast<SettingsGroup*>(group)){
                        scroll->ensureWidgetVisible(group,0,0);QTest::qWait(20);save(&window,QString("ns28-section-%1-%2-%3").arg(theme).arg(scale).arg(section++));
                    }
                }
                if(size.width()==1440&&scale==100){
                    scroll->verticalScrollBar()->setValue(0);QTest::qWait(20);
                    QTest::mouseMove(appearance,appearance->rect().center());QTest::qWait(20);
                    save(&window,"ns29-hover-"+theme);
                    auto* search=banapig::test::requireChild<QLineEdit>(&window,"settingsSearch");
                    search->setFocus();QTest::keyClick(search,Qt::Key_Tab);appearance->setFocus(Qt::TabFocusReason);QTest::qWait(20);
                    save(&window,"ns29-focus-"+theme);
                    search->setText("no-such-setting-ns29");QTest::qWait(20);save(&window,"ns29-search-empty-"+theme);
                    search->setText("WebDAV");QTest::qWait(20);save(&window,"ns29-search-results-"+theme);
                    QTest::keyClick(search,Qt::Key_Return);QTest::qWait(30);
                    auto* target=banapig::test::requireChild<QWidget>(&window,"settingsRemoteBackupPlan");
                    QVERIFY(target->isVisible());QVERIFY(SettingsGroup::owner(target)->isVisible());
                    save(&window,"ns29-search-located-"+theme);search->clear();scroll->verticalScrollBar()->setValue(0);
                }
                window.navigate(workspaceRoute(WorkspaceArea::Proxy,WorkspacePage::Run));QTest::qWait(30);
                save(&window,QString("ns28-navigation-%1-%2-%3").arg(theme).arg(scale).arg(size.width()));
            }
            window.resize(1040,720);auto* collapse=banapig::test::requireChild<QToolButton>(&window,"toggleSidebar");collapse->click();QTest::qWait(20);
            save(&window,QString("ns28-collapsed-%1-%2").arg(theme).arg(scale));collapse->click();
        }
        // The SVG adapter must render complete contours rather than silently using a font or an empty path.
        QImage image(318,92,QImage::Format_ARGB32_Premultiplied);image.fill(Qt::transparent);QPainter painter(&image);
        QVERIFY(paintBrandWordmark(painter,QRectF(0,0,318,92),QColor(UiTheme::Ink)));painter.end();
        int covered=0;for(int y=0;y<image.height();++y)for(int x=0;x<image.width();++x)covered+=image.pixelColor(x,y).alpha()>0;
        QVERIFY(covered>2000);QCOMPARE(platform->writes,0);
        UiTheme::setPreferences("system",100);
    }

    void selectedTunnelKeepsConnectControlWhenBlocked() {
        QTemporaryDir data;auto platform=std::make_shared<ReviewPlatform>();ProfileStore index(data.path(),platform);QVERIFY(index.load().result.ok);
        WireGuardStore store(data.path(),platform);
        const auto saved=store.saveCandidate("Office",QByteArray("[Interface]\nAddress=10.42.0.2/32\nPrivateKey=")+QByteArray(32,'a').toBase64()+"\n[Peer]\nPublicKey="+QByteArray(32,'b').toBase64()+"\nEndpoint=203.0.113.1:51820\nAllowedIPs=172.16.1.0/24\n");QVERIFY(saved.result.ok);
        AppController controller(data.path(),true,nullptr,platform);QSignalSpy initialized(&controller,&AppController::initialized);controller.initialize(false);QTRY_COMPARE(initialized.size(),1);
        MainWindow window(&controller);window.show();window.navigate(workspaceRoute(WorkspaceArea::Tunnel,WorkspacePage::Run));
        auto& state=const_cast<AppState&>(controller.state());state.proxy=ProxyState::Owned;
        auto* toggle=banapig::test::requireChild<QCheckBox>(&window,"tunnelWorkspaceToggle");
        auto* action=banapig::test::requireChild<QPushButton>(&window,"tunnelWorkspaceAction");
        for(const auto& theme:QStringList{"light","dark"})for(const int scale:{100,120}){
            // stateChanged reapplies Controller preferences; keep screenshot inputs at their real owner.
            auto& preferences=const_cast<Settings&>(controller.settings());preferences.appearance=theme;preferences.textScale=scale;
            UiTheme::setPreferences(theme,scale);window.resize(scale==120?840:1040,scale==120?560:720);
            for(const bool blocked:{false,true}){
                state.tunObserved=blocked;emit controller.stateChanged();QCoreApplication::processEvents();
                QVERIFY(toggle->isVisible());QCOMPARE(toggle->isEnabled(),!blocked);QVERIFY(!action->isVisible());
                const auto out=qEnvironmentVariable("BANAPIG_UI_SCREENSHOTS");if(!out.isEmpty()){QDir().mkpath(out);QVERIFY(window.grab().save(out+QString("/rt34-tunnel-%1-%2-%3.png").arg(theme).arg(scale).arg(blocked?"blocked":"ready")));}
            }
        }
        state.tunObserved=false;QCOMPARE(platform->writes,0);UiTheme::setPreferences("system",100);
    }

    void navigationReflectsObservedUseInsteadOfCoreReadiness() {
        QTemporaryDir data;auto platform=std::make_shared<ReviewPlatform>();
        AppController controller(data.path(),true,nullptr,platform);QSignalSpy initialized(&controller,&AppController::initialized);
        controller.initialize();QTRY_COMPARE(initialized.size(),1);
        MainWindow window(&controller);window.resize(1040,720);window.show();
        auto* proxy=banapig::test::requireChild<QToolButton>(&window,"proxyWorkspaceChoice");
        auto& state=const_cast<AppState&>(controller.state());state.core=CoreState::Running;state.ready=true;state.proxy=ProxyState::Disabled;
        emit controller.stateChanged();QCOMPARE(proxy->property("observedStatus").toString(),QString("未开启"));
        state.proxy=ProxyState::Owned;emit controller.stateChanged();QCOMPARE(proxy->property("observedStatus").toString(),QString("已开启"));
        window.navigate(Route{ViewIds::Settings});QVERIFY(!proxy->isVisible());
        window.navigate(workspaceRoute(WorkspaceArea::Proxy,WorkspacePage::Run));
        QVERIFY(proxy->isVisible());QCOMPARE(proxy->property("observedStatus").toString(),QString("已开启"));
        state.proxy=ProxyState::Disabled;state.tunObserved=true;emit controller.stateChanged();QCOMPARE(proxy->property("observedStatus").toString(),QString("已开启"));
        state.tunObserved=false;state.core=CoreState::Starting;emit controller.stateChanged();QCOMPARE(proxy->property("observedStatus").toString(),QString("正在连接"));
        state.core=CoreState::Failed;emit controller.stateChanged();QCOMPARE(proxy->property("observedStatus").toString(),QString("连接失败"));
        state.core=CoreState::Stopped;state.ready=false;state.proxy=ProxyState::Unknown;emit controller.stateChanged();QCOMPARE(proxy->property("observedStatus").toString(),QString("查看运行状态"));
        auto* settings=banapig::test::requireChild<QToolButton>(&window,"sidebarSettings");
        settings->click();
        settings->click();
        auto* dialog=banapig::test::requireChild<QDialog>(&window,"settingsWindow");
        QVERIFY(dialog->isVisible());
        QCOMPARE(window.currentRoute(),workspaceRoute(WorkspaceArea::Proxy,WorkspacePage::Run));
        dialog->reject();
        QCOMPARE(platform->writes,0);
    }

    void navigationStatusLightsStayVisibleAcrossSelectionAndTheme() {
        for(const auto scheme:{Qt::ColorScheme::Light,Qt::ColorScheme::Dark})for(const bool folded:{false,true}){
            UiTheme::applyAppearance(scheme,false);WorkspaceSwitcher selector;selector.setCollapsed(folded);selector.resize(folded?56:180,selector.height());selector.show();
            const std::array activity{WorkspaceActivity{"已开启",WorkspaceTone::Ready},WorkspaceActivity{"未连接",WorkspaceTone::Idle}};
            selector.setState(0,true,activity);QCoreApplication::processEvents();const auto on=selector.choice(0)->grab().toImage();
            selector.setState(0,true,{WorkspaceActivity{"未开启",WorkspaceTone::Idle},activity[1]});QCoreApplication::processEvents();QVERIFY(on!=selector.choice(0)->grab().toImage());
            selector.setState(1,true,activity);QCOMPARE(selector.choice(0)->property("observedStatus").toString(),QString("已开启"));
            const auto out=qEnvironmentVariable("BANAPIG_UI_SCREENSHOTS");if(!out.isEmpty()){QDir().mkpath(out);QVERIFY(selector.grab().save(out+QString("/ns32-lights-%1-%2.png").arg(scheme==Qt::ColorScheme::Dark?"dark":"light").arg(folded?"folded":"full")));}
            selector.setState(0,true,{WorkspaceActivity{"正在连接",WorkspaceTone::Busy},WorkspaceActivity{"连接失败",WorkspaceTone::Error}});
            if(!out.isEmpty())QVERIFY(selector.grab().save(out+QString("/ns32-progress-%1-%2.png").arg(scheme==Qt::ColorScheme::Dark?"dark":"light").arg(folded?"folded":"full")));
        }
    }

    void navigationColorsRespectRoleThemeAndAccessibility() {
        using Tone=UiIcons::NavigationTone;using Glyph=UiIcons::Glyph;
        for(const auto scheme:{Qt::ColorScheme::Light,Qt::ColorScheme::Dark}){
            UiTheme::applyAppearance(scheme,false);
            const auto icon=UiIcons::navigation(Glyph::Globe,Tone::Blue);
            const auto normal=icon.pixmap(24,24,QIcon::Normal,QIcon::Off).toImage();
            QVERIFY(normal!=UiIcons::navigation(Glyph::Globe,Tone::Violet).pixmap(24,24,QIcon::Normal,QIcon::Off).toImage());
            QVERIFY(normal!=icon.pixmap(24,24,QIcon::Normal,QIcon::On).toImage());
            QVERIFY(icon.pixmap(24,24,QIcon::Normal,QIcon::On).toImage()!=UiIcons::navigation(Glyph::Globe,Tone::Violet).pixmap(24,24,QIcon::Normal,QIcon::On).toImage());
            QCOMPARE(icon.pixmap(24,24,QIcon::Disabled,QIcon::Off).toImage(),UiIcons::navigation(Glyph::Globe,Tone::Violet).pixmap(24,24,QIcon::Disabled,QIcon::Off).toImage());
            const auto luminance=[](const QColor& color){const auto linear=[](double x){return x<=0.04045?x/12.92:std::pow((x+0.055)/1.055,2.4);};return .2126*linear(color.redF())+.7152*linear(color.greenF())+.0722*linear(color.blueF());};
            QImage atlas(360,240,QImage::Format_ARGB32_Premultiplied);atlas.fill(QColor(UiTheme::Surface));QPainter painter(&atlas);
            for(int role=0;role<6;++role){
                const auto palette=scheme==Qt::ColorScheme::Dark?design::ShadowrocketStyle::navigationInkDark:design::ShadowrocketStyle::navigationInkLight;
                const auto line=luminance(QColor(palette[role].normal));
                const auto surface=luminance(QColor(UiTheme::Sidebar));
                QVERIFY((qMax(line,surface)+.05)/(qMin(line,surface)+.05)>=3.0);
                for(int column=0;column<3;++column)UiIcons::navigation(Glyph::Globe,Tone(role)).paint(&painter,QRect(column*120+40,role*40+6,24,24),Qt::AlignCenter,column==2?QIcon::Disabled:QIcon::Normal,column==1?QIcon::On:QIcon::Off);
            }
            painter.end();const auto output=qEnvironmentVariable("BANAPIG_UI_SCREENSHOTS");if(!output.isEmpty()){QDir().mkpath(output);QVERIFY(atlas.save(output+(scheme==Qt::ColorScheme::Dark?"/ns31-colors-dark.png":"/ns31-colors-light.png")));}
            UiTheme::applyAppearance(scheme,true);
            QCOMPARE(UiIcons::navigation(Glyph::Globe,Tone::Blue).pixmap(24,24,QIcon::Normal,QIcon::Off).toImage(),UiIcons::navigation(Glyph::Globe,Tone::Violet).pixmap(24,24,QIcon::Normal,QIcon::Off).toImage());
            UiTheme::applyAppearance(scheme,false);QCOMPARE(UiIcons::navigation(Glyph::Globe,Tone::Blue).pixmap(24,24,QIcon::Normal,QIcon::Off).toImage(),normal);
        }
    }

    // Native composition is required: isolated button tests cannot see sidebar height contention.
    void navigationMaterialAndShortScreenBudget() {
        QTemporaryDir data; auto platform=std::make_shared<ReviewPlatform>();
        AppController controller(data.path(),true,nullptr,platform);
        QSignalSpy initialized(&controller,&AppController::initialized); controller.initialize(); QTRY_COMPARE(initialized.size(),1);
        MainWindow window(&controller);
        QCOMPARE(window.size(),QSize(design::ShadowrocketStyle::fullSidebarWindowWidth,design::ShadowrocketStyle::defaultWindowHeight));
        window.show();
        for(const auto& theme:QStringList{"light","dark"})for(int scale:{100,120}){
            auto& preferences=const_cast<Settings&>(controller.settings());preferences.appearance=theme;preferences.textScale=scale;
            UiTheme::setPreferences(theme,scale);
            for(const auto size:{QSize(840,560),QSize(960,660)})for(bool collapsed:{false,true}){
                window.resize(size); auto* toggle=banapig::test::requireChild<QToolButton>(&window,"toggleSidebar");
                if(window.findChild<QListWidget*>("navigation")->property("collapsedSidebar").toBool()!=collapsed)toggle->click();
                window.navigate(workspaceRoute(WorkspaceArea::Proxy,WorkspacePage::Run));QTest::qWait(30);
                auto* sidebar=banapig::test::requireChild<QWidget>(&window,"sidebar");
                auto* settings=banapig::test::requireChild<QToolButton>(&window,"sidebarSettings");
                const auto metrics=SidebarLayout::forHeight(window.height(),collapsed);
                int previousBottom=-1;
                for(const auto* name:{"workspaceRun","workspaceProfiles","workspaceConnections","workspaceTests","workspaceLogs"}){
                    auto* row=banapig::test::requireChild<QToolButton>(&window,name);QVERIFY(row->isVisible());
                    QCOMPARE(row->height(),metrics.rowHeight);
                    const auto origin=row->mapTo(sidebar,QPoint());QVERIFY(origin.y()>previousBottom);previousBottom=origin.y()+row->height()-1;
                }
                auto* traffic=banapig::test::requireChild<QToolButton>(&window,"sidebarTrafficDetails");
                QVERIFY(traffic->isVisible()&&traffic->isEnabled());
                if (size.width()==960&&scale==100&&!collapsed)
                    QVERIFY(banapig::test::requireChild<QLabel>(&window,"sidebarBrand")->isVisible());
                const auto trafficTop=traffic->mapTo(sidebar,QPoint()).y();
                const auto settingsTop=settings->mapTo(sidebar,QPoint()).y();
                QVERIFY(trafficTop>previousBottom);
                QVERIFY(settingsTop>=trafficTop+traffic->height()+UiTheme::Spacing2);
                QCOMPARE(traffic->height()==metrics.rowHeight,collapsed);
                QVERIFY(traffic->accessibleName().contains("流量"));
                QVERIFY(traffic->accessibleDescription().contains("今日"));
                QVERIFY(sidebar->rect().contains(settings->mapTo(sidebar,settings->rect().bottomRight())));
                save(&window,QString("ns30-navigation-%1-%2-%3-%4").arg(theme).arg(scale).arg(size.width()).arg(collapsed?"folded":"expanded"));
            }
            QImage plane(320,720,QImage::Format_ARGB32_Premultiplied);QPainter painter(&plane);
            FrostedMaterial::paint(painter,QRectF(plane.rect()),0,true);painter.end();
            QVERIFY(plane.pixelColor(10,10)!=plane.pixelColor(10,700));
            QVERIFY(FrostedMaterial::cachedBytes()<=2*design::ShadowrocketStyle::materialWidth*design::ShadowrocketStyle::materialHeight*4);
            UiTheme::applyAppearance(theme=="dark"?Qt::ColorScheme::Dark:Qt::ColorScheme::Light,true);
            QPainter contrast(&plane);FrostedMaterial::paint(contrast,QRectF(plane.rect()),0,true);contrast.end();
            QCOMPARE(plane.pixelColor(10,10),QColor(UiTheme::Sidebar));QCOMPARE(plane.pixelColor(10,700),QColor(UiTheme::Sidebar));
        }
        for(const auto glyph:{UiIcons::Glyph::Dashboard,UiIcons::Glyph::Pulse,UiIcons::Glyph::FileSliders,UiIcons::Glyph::Network,UiIcons::Glyph::Globe,UiIcons::Glyph::LogLines,UiIcons::Glyph::Settings}){
            const auto icon=UiIcons::navigation(glyph,UiIcons::NavigationTone::Blue);
            const QSize size(design::ShadowrocketStyle::navigationIconSize,design::ShadowrocketStyle::navigationIconSize);
            const auto off=icon.pixmap(size,QIcon::Normal,QIcon::Off).toImage();
            const auto on=icon.pixmap(size,QIcon::Normal,QIcon::On).toImage();
            QVERIFY(off!=on);QCOMPARE(off.pixelColor(0,0).alpha(),0);
            QVERIFY(icon.pixmap(size,QIcon::Disabled,QIcon::Off).toImage()!=off);
        }
        // A gear must contain teeth as well as its centre ring; an empty outline previously looked like a dot.
        QImage gear(48,48,QImage::Format_ARGB32_Premultiplied);gear.fill(Qt::transparent);QPainter painter(&gear);
        UiIcons::paint(painter,UiIcons::Glyph::Settings,QRectF(0,0,48,48),Qt::white);painter.end();
        int outer=0;for(int y=0;y<gear.height();++y)for(int x=0;x<gear.width();++x)if(y<12||y>36)outer+=gear.pixelColor(x,y).alpha()>0;
        QVERIFY(outer>30);QCOMPARE(platform->writes,0);UiTheme::setPreferences("system",100);
    }

    void brandSignatureAndNavigationFeedbackShareVi() {
        QTemporaryDir dir;
        auto platform=std::make_shared<ReviewPlatform>();
        AppController controller(dir.path(),true,nullptr,platform);
        QSignalSpy init(&controller,&AppController::initialized);
        controller.initialize();
        QTRY_COMPARE(init.size(),1);
        MainWindow window(&controller);
        window.resize(840,560);
        window.show();
        QApplication::setActiveWindow(&window);
        auto* navigation=window.findChild<QToolButton*>("workspaceRun");
        auto* settings=window.findChild<QToolButton*>("sidebarSettings");
        auto* toggle=window.findChild<QToolButton*>("toggleSidebar");
        auto* sidebar=window.findChild<QWidget*>("sidebar");
        auto* brand=window.findChild<QLabel*>("sidebarBrand");
        auto* content=window.findChild<QWidget*>("contentSurface");
        QVERIFY(navigation && settings && brand && toggle && sidebar && content);
        auto& preferences=const_cast<Settings&>(controller.settings());
        preferences.textScale=120;
        for (const auto& theme : {"light","dark"}) {
            preferences.appearance=theme;
            UiTheme::setPreferences(theme,120);
            QCoreApplication::processEvents();
            const int expandedSidebarWidth=sidebar->width();
            QCOMPARE(brand->font().weight(),UiTheme::EmphasisWeight);
            // 静态实例字体没有 wght 轴：品牌字统一用 DemiBold + 16pt，不再依赖可变轴。
    QCOMPARE(QFontInfo(brand->font()).family(), QFontInfo(UiTheme::bodyFont()).family());
    QCOMPARE(brand->font().pointSizeF(), design::ShadowrocketStyle::brandPoints * UiTheme::textScale() / 100.0);
            QCOMPARE(brand->font().pointSizeF(),19.2);
            const auto bounds=navigation->rect();
            QTest::mouseClick(navigation,Qt::LeftButton,{},QPoint(bounds.right()-5,bounds.center().y()));
            QTRY_VERIFY(!navigation->property("keyboardFocus").toBool());
            const auto includesFocus=[](const QImage& image) {
                const QColor focus(UiTheme::Focus);
                for (int y=0; y<qCeil(5*image.devicePixelRatio()); ++y)
                    for (int x=8; x<image.width()-8; ++x)
                        if (image.pixelColor(x,y)==focus || image.pixelColor(x,image.height()-1-y)==focus) return true;
                return false;
            };
            QTRY_VERIFY(!includesFocus(navigation->grab(bounds).toImage()));
            save(&window,QString("vi-%1-selected").arg(theme));
            settings->setFocus();
            QTest::keyClick(settings,Qt::Key_Tab);
            navigation->setFocus(Qt::TabFocusReason);
            QTRY_VERIFY(navigation->hasFocus());
            QTRY_VERIFY(navigation->property("keyboardFocus").toBool());
            QTRY_VERIFY(includesFocus(navigation->grab(bounds).toImage()));
            save(&window,QString("vi-%1-keyboard-focus").arg(theme));

            const auto togglePosition=toggle->mapTo(sidebar,QPoint());
            QVERIFY(togglePosition.x()>brand->parentWidget()->mapTo(sidebar,QPoint()).x());
            const auto settingsPosition=settings->mapTo(sidebar,QPoint());
            const int rowY=navigation->mapTo(sidebar,QPoint()).y();
            toggle->setFocus();
            QTest::keyClick(toggle,Qt::Key_Space);
            QTRY_COMPARE(sidebar->width(),design::ShadowrocketStyle::collapsedSidebarWidth);
            QTRY_COMPARE(content->x(),sidebar->width());
            QVERIFY(toggle->hasFocus());
            QVERIFY(toggle->isVisible() && settings->isVisible() && navigation->isVisible());
            QVERIFY(!brand->isVisible());
            QTRY_COMPARE(toggle->mapTo(sidebar,QPoint()).x(),(sidebar->width()-toggle->width())/2);
            QVERIFY(sidebar->rect().contains(toggle->mapTo(sidebar,toggle->rect().topLeft())));
            QCOMPARE(settings->mapTo(sidebar,QPoint()),settingsPosition);
            const int brandDelta=SidebarLayout::forHeight(window.height(),true).brandHeight-SidebarLayout::forHeight(window.height(),false).brandHeight;
            QCOMPARE(navigation->mapTo(sidebar,QPoint()).y(),rowY+brandDelta);
            QCOMPARE(navigation->height(),SidebarLayout::forHeight(window.height(),true).rowHeight);
            QCOMPARE(navigation->toolTip(),navigation->text());
            const int contentLeft=content->x();
            save(&window,QString("vi-%1-collapsed").arg(theme));
            window.navigate(Route{ViewIds::Profiles});
            navigation->setFocus(Qt::TabFocusReason);
            QTest::keyClick(navigation,Qt::Key_Space);
            QCOMPARE(window.currentRoute(),workspaceRoute(WorkspaceArea::Proxy,WorkspacePage::Run));
            window.setPage(7);
            QCOMPARE(content->x(),contentLeft);
            settings->click();
            auto* dialog=banapig::test::requireChild<QDialog>(&window,"settingsWindow");
            QVERIFY(dialog->isVisible());
            QCOMPARE(window.currentRoute(),fromLegacyPage(7));
            QCOMPARE(content->x(),contentLeft);
            const auto previousSize=dialog->size();
            dialog->resize(dialog->minimumSize());
            const auto* search=banapig::test::requireChild<QLineEdit>(dialog,"settingsSearch");
            QTRY_VERIFY(dialog->rect().contains(search->mapTo(dialog,search->rect().bottomRight())));
            save(dialog,QString("settings-window-%1-narrow").arg(theme));
            dialog->resize(previousSize);
            dialog->reject();
            window.hide();
            window.show();
            QVERIFY(navigation->isVisible() && !settings->isChecked());
            QCOMPARE(sidebar->width(),design::ShadowrocketStyle::collapsedSidebarWidth);
            QCOMPARE(content->x(),contentLeft);
            window.activateWindow();
            QApplication::setActiveWindow(&window);

            toggle->click();
            QTRY_COMPARE(sidebar->width(),expandedSidebarWidth);
            QVERIFY(sidebar->width()<=UiTheme::SidebarWidth);
            QTRY_COMPARE(content->x(),sidebar->width());
            QVERIFY(navigation->isVisible());
            QCOMPARE(window.currentRoute(),fromLegacyPage(7));
            QTRY_COMPARE(toggle->mapTo(sidebar,QPoint()),togglePosition);
            QCOMPARE(settings->mapTo(sidebar,QPoint()),settingsPosition);
            window.navigate(Route{ViewIds::Home});
        }
        const auto route=window.currentRoute().view;
        int previousWidth=0;
        for (int width=design::ShadowrocketStyle::fullSidebarWindowWidth-4;
             width<=design::ShadowrocketStyle::fullSidebarWindowWidth+4;++width) {
            window.resize(width,560);
            QCoreApplication::processEvents();
            if (previousWidth) QVERIFY(sidebar->width()-previousWidth>=0 && sidebar->width()-previousWidth<=1);
            previousWidth=sidebar->width();
            QCOMPARE(content->x(),previousWidth);
            for (const int page : {0,1,4,6,0}) {
                window.setPage(page);
                QCoreApplication::processEvents();
                QCOMPARE(window.width(),width);
                QCOMPARE(sidebar->width(),previousWidth);
                QCOMPARE(content->x(),previousWidth);
            }
        }
        window.resize(1040,720);
        QTRY_COMPARE(sidebar->width(),UiTheme::SidebarWidth);
        QTRY_COMPARE(content->x(),sidebar->width());
        QVERIFY(sidebar->rect().contains(navigation->mapTo(sidebar,navigation->rect().bottomRight())));
        save(&window,"vi-sidebar-wide");
        QCOMPARE(window.currentRoute().view,route);
        const bool navigationSelected=navigation->isChecked();
        settings->click();
        window.openSettingsTask("update");
        QCOMPARE(navigation->isChecked(),navigationSelected);
        // P2.3：关于/更新合并为一个目录入口；旧独立关于窗与更新窗删除。
        QVERIFY(!window.findChild<QPushButton*>("settingsAboutRow"));
        QVERIFY(!window.findChild<QPushButton*>("settingsAppUpdateRow"));
        QVERIFY(!window.findChild<QPushButton*>("settingsUpdateRow"));
        auto* update=banapig::test::requireChild<QWidget>(&window,"settingsUpdateSection");QVERIFY(update->isVisible());
        QVERIFY(banapig::test::requireChild<QLabel>( &window,"aboutVersion")->isVisible());
        QVERIFY(!window.findChild<QLabel*>("aboutBrand"));
        const auto* mainMark=brand->parentWidget()->findChild<QLabel*>("brandMark");
        QVERIFY(mainMark&&!mainMark->pixmap().isNull());QCOMPARE(mainMark->width(),design::ShadowrocketStyle::sidebarBrandIcon);
        banapig::test::requireChild<QScrollArea>( &window,"settingsDirectoryScroll")->ensureWidgetVisible(update);
        save(banapig::test::requireChild<QDialog>(&window,"settingsWindow"),"vi-dark-about");
    }
    void integratedWindowShellFollowsState() {
        QTemporaryDir dir; auto platform=std::make_shared<ReviewPlatform>();
        AppController controller(dir.path(),true,nullptr,platform); QSignalSpy init(&controller,&AppController::initialized);
        controller.initialize(); QTRY_COMPARE(init.size(),1);
        MainWindow window(&controller); window.show(); QVERIFY(QTest::qWaitForWindowExposed(&window));
        auto* minimize=banapig::test::requireChild<QToolButton>(&window,"windowMinimize");
        auto* maximize=banapig::test::requireChild<QToolButton>(&window,"windowMaximize");
        auto* close=banapig::test::requireChild<QToolButton>(&window,"windowClose");
        for (auto* button:{minimize,maximize,close}) {
            QVERIFY(!button->accessibleName().isEmpty()); QVERIFY(button->text().isEmpty()); QVERIFY(!button->icon().isNull());
        }
#ifdef Q_OS_WIN
        QVERIFY(window.windowFlags()&Qt::FramelessWindowHint);
        QVERIFY(minimize->isVisible()&&maximize->isVisible()&&close->isVisible());
        QVERIFY(!window.findChild<QWidget*>("settingsWindowChromeRow"));
        const auto restoredSize=window.size();
        const auto maximizeIcon=maximize->icon().pixmap(16,16).toImage();
        maximize->click(); QTRY_VERIFY(window.isMaximized());
        QCOMPARE(maximize->accessibleName(),QString("还原窗口"));
        QVERIFY(maximize->icon().pixmap(16,16).toImage()!=maximizeIcon);
        maximize->click(); QTRY_VERIFY(!window.isMaximized()); QCOMPARE(window.size(),restoredSize);
        QCOMPARE(maximize->accessibleName(),QString("最大化"));
        minimize->click(); QTRY_VERIFY(window.isMinimized());
        window.showNormal(); QTRY_VERIFY(!window.isMinimized());
        auto* title=banapig::test::requireChild<QLabel>(&window,"topbarTitle");
        QTest::mouseDClick(title,Qt::LeftButton); QTRY_VERIFY(window.isMaximized());
        QTest::mouseDClick(title,Qt::LeftButton); QTRY_VERIFY(!window.isMaximized());
        auto legacy=controller.settings(); legacy.windowChrome="native"; controller.updateSettings(legacy);
        QTRY_VERIFY(!controller.state().busy);
        QVERIFY(window.windowFlags()&Qt::FramelessWindowHint); QVERIFY(minimize->isVisible());
        save(&window,"window-chrome-integrated");
#else
        QVERIFY(!(window.windowFlags()&Qt::FramelessWindowHint)); QVERIFY(!minimize->isVisible());
#endif
        QCOMPARE(platform->writes,0);
    }
    // W3/W4/W6：brand/primary/focus 必须是三个不同色且各自达标；主按钮焦点统一 @Focus；
    // 暗色 artwork 底按明暗取值、selection 与 hover 可区分；分隔线与页签选中对比可感知。
    void colourRolesAreDistinct() {
        for (const bool dark : {false, true}) for (const bool high : {false, true}) {
            UiTheme::applyAppearance(dark ? Qt::ColorScheme::Dark : Qt::ColorScheme::Light, high);
            const QColor brand(UiTheme::Brand), primary(UiTheme::Primary), focus(UiTheme::Focus);
            QVERIFY2(brand != primary, "brand 与 primary 同值");
            QVERIFY2(primary != focus, "primary 与 focus 同值");
            QVERIFY2(brand != focus, "brand 与 focus 同值");
            QVERIFY2(contrast(UiTheme::OnPrimary,UiTheme::Primary)>=4.5,
                     qUtf8Printable(QString("onPrimary/primary %1").arg(contrast(UiTheme::OnPrimary,UiTheme::Primary))));
            QVERIFY2(contrast(UiTheme::Focus,UiTheme::Window)>=3.0,
                     qUtf8Printable(QString("focus/window %1").arg(contrast(UiTheme::Focus,UiTheme::Window))));
            QVERIFY2(contrast(UiTheme::Brand,UiTheme::Selection)>=4.5,
                     qUtf8Printable(QString("brand/selection %1").arg(contrast(UiTheme::Brand,UiTheme::Selection))));
            const auto sheet=UiTheme::styleSheet();
            // VI14.13: selected tabs use the white content surface; the structural
            // border and label distinguish selection without a dark grey trough.
            const auto tab=styleRule(sheet,QStringLiteral("QTabBar::tab:selected"));
            QVERIFY(tab.contains(QStringLiteral("background: ")+QColor(UiTheme::Surface).name()));
            QVERIFY(tab.contains(QStringLiteral("1px solid ")+QColor(UiTheme::Border).name()));
            // W3：主按钮焦点统一 @Focus，不再用 @OnPrimary 特判。
            const auto primaryFocus=styleRule(sheet,QStringLiteral("QPushButton[primary=\"true\"][keyboardFocus=\"true\"]:focus:enabled"));
            QVERIFY2(primaryFocus.contains(QStringLiteral("border-color: ")+QColor(UiTheme::Focus).name()),
                     qUtf8Printable("主按钮焦点必须用 @Focus："+primaryFocus));
            QVERIFY2(!primaryFocus.contains(QColor(UiTheme::OnPrimary).name()),
                     "主按钮焦点不得再用 @OnPrimary 特判");
            // W4：artwork 底按明暗取值，不得在暗色出现亮块；暗色 selection 与 hover 可区分。
            QCOMPARE(QColor(UiTheme::ArtworkSurface),QColor(high?(dark?"#2b2b30":"#f2f3f6"):(dark?"#30302d":"#f4f4f1")));
            QVERIFY2(contrast(UiTheme::ArtworkSurface,UiTheme::Surface)<=1.5,
                     qUtf8Printable(QString("artwork/surface %1 形成亮块").arg(contrast(UiTheme::ArtworkSurface,UiTheme::Surface))));
            if (!high) {
                QCOMPARE(QColor(UiTheme::Selection),QColor(dark?"#464642":"#e1e2dd"));
                QCOMPARE(QColor(UiTheme::Separator),QColor(dark?"#383835":"#e9e9e5"));
            }
            if (dark) {
                // 旧 #2b4257 与 hover 的对比只有 1.19，太接近；新 #26496b 为 1.32。
                QVERIFY2(contrast(UiTheme::Selection,UiTheme::Hover)>=1.25,
                         qUtf8Printable(QString("selection/hover %1 不可区分").arg(contrast(UiTheme::Selection,UiTheme::Hover))));
            }
        }
        UiTheme::applyAppearance(Qt::ColorScheme::Light, false);
    }
    // W5：导航徽标与选中文字只用一个品牌强调色，不再按页面类别取 Success/Warning。
    void navigationBadgesShareOneAccent() {
        QTemporaryDir dir; auto platform=std::make_shared<ReviewPlatform>();
        AppController controller(dir.path(),true,nullptr,platform);
        QSignalSpy initialized(&controller,&AppController::initialized);
        controller.initialize(); QTRY_COMPARE(initialized.size(),1);
        MainWindow window(&controller); window.resize(1040,720); window.show(); QTest::qWait(30);
        auto* home=banapig::test::requireChild<QToolButton>(&window,"workspaceRun");
        auto* sidebar=banapig::test::requireChild<QWidget>(&window,"sidebar");
        UiTheme::applyAppearance(Qt::ColorScheme::Light);
        window.navigate(workspaceRoute(WorkspaceArea::Proxy,WorkspacePage::Run));
        QCoreApplication::processEvents();
        const auto location=home->mapTo(sidebar,QPoint(home->width()-UiTheme::Spacing2,home->height()/2));
        const auto selected=sidebar->grab().toImage();
        const auto dpr=selected.devicePixelRatio();
        const QPoint pixel(qRound(location.x()*dpr),qRound(location.y()*dpr));
        QCOMPARE(selected.pixelColor(pixel),QColor(design::ShadowrocketStyle::navigationLight.selection));
        window.navigate(Route{ViewIds::Settings});
        QCoreApplication::processEvents();
        const auto idle=sidebar->grab().toImage();
        QImage expected(idle.size(),QImage::Format_ARGB32_Premultiplied); expected.setDevicePixelRatio(dpr);
        QPainter painter(&expected); FrostedMaterial::paint(painter,QRectF(sidebar->rect()),0,true); painter.end();
        QCOMPARE(idle.pixelColor(pixel),expected.pixelColor(pixel));
    }

    // 侧栏选中态：一个路由只点亮一个维度、一个页面项；P2.4 起旧配置键也落到工作区配置项。
    void workspaceSidebarHighlightsExactlyOnePage() {
        QTemporaryDir dir; auto platform=std::make_shared<ReviewPlatform>();
        AppController controller(dir.path(),true,nullptr,platform);
        QSignalSpy initialized(&controller,&AppController::initialized);
        controller.initialize(); QTRY_COMPARE(initialized.size(),1);
        MainWindow window(&controller); window.resize(1040,720); window.show(); QTest::qWait(30);
        auto* proxyChoice=window.findChild<QToolButton*>("proxyWorkspaceChoice");
        auto* tunnelChoice=window.findChild<QToolButton*>("tunnelWorkspaceChoice");
        QVERIFY(proxyChoice&&tunnelChoice);
        const std::array<QString,6> names{"workspaceRun","workspaceMembers","workspaceProfiles",
            "workspaceConnections","workspaceTests","workspaceLogs"};
        const auto checkedPages=[&] {
            QStringList checked;
            for (const auto& name:names) {
                auto* button=window.findChild<QToolButton*>(name);
                if (button&&button->isChecked()) checked<<name;
            }
            return checked;
        };
        struct Case { Route route; QStringList pages; bool proxy; bool tunnel; };
        const auto proxyRoute=[](int view) { return Route{view,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Proxy}; };
        const auto tunnelRoute=[](int view) { return Route{view,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Tunnel}; };
        const QList<Case> cases{
            {workspaceRoute(WorkspaceArea::Proxy,WorkspacePage::Run),{"workspaceRun"},true,false},
            // 2026-11-30：代理成员页并入运行页——旧 Members 路由点亮「运行」，成员槽只服务隧道。
            {workspaceRoute(WorkspaceArea::Proxy,WorkspacePage::Members),{"workspaceRun"},true,false},
            {proxyRoute(ViewIds::ProxyProfiles),{"workspaceProfiles"},true,false},
            {proxyRoute(ViewIds::ProxyConnections),{"workspaceConnections"},true,false},
            {proxyRoute(ViewIds::ProxyTests),{"workspaceTests"},true,false},
            {proxyRoute(ViewIds::ProxyLogs),{"workspaceLogs"},true,false},
            {workspaceRoute(WorkspaceArea::Tunnel,WorkspacePage::Run),{"workspaceRun"},false,true},
            {workspaceRoute(WorkspaceArea::Tunnel,WorkspacePage::Members),{"workspaceRun"},false,true},
            {tunnelRoute(ViewIds::TunnelProfiles),{"workspaceProfiles"},false,true},
            {tunnelRoute(ViewIds::TunnelLogs),{"workspaceLogs"},false,true},
            // 影子配置页已退役：旧键 view:profiles 归一化到两个配置页，因此点亮对应工作区的「配置」项。
            {Route{ViewIds::Profiles},{"workspaceProfiles"},true,false},
            {Route{ViewIds::Profiles,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Proxy},{"workspaceProfiles"},true,false},
            {Route{ViewIds::Profiles,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Tunnel},{"workspaceProfiles"},false,true},
            {Route{ViewIds::Rules},{},false,false},
            {Route{ViewIds::Settings},{},false,false},
            {Route{ViewIds::Overview},{},false,false},
        };
        for (const auto& entry:cases) {
            window.navigate(entry.route); QCoreApplication::processEvents();
            QVERIFY2(checkedPages()==entry.pages,
                     qPrintable(QStringLiteral("view=%1 area=%2 pages=%3")
                         .arg(entry.route.view).arg(int(entry.route.area)).arg(checkedPages().join(','))));
            const bool home=entry.pages==QStringList{"workspaceRun"};
            const bool runSurface=entry.route.view==ViewIds::Home||entry.route.view==ViewIds::Tunnel;
            QCOMPARE(proxyChoice->isVisible(),runSurface);
            QCOMPARE(tunnelChoice->isVisible(),runSurface);
            if (home) {
                QCOMPARE(proxyChoice->isChecked(),entry.proxy);
                QCOMPARE(tunnelChoice->isChecked(),entry.tunnel);
            }
        }
        // 旧键落点：解析出的路由仍要落到正确的页面项。
        const QList<QPair<QString,QStringList>> legacy{
            // 2026-11-30：view:home@nodes 归一化到运行页（节点区在运行页内）；隧道的 @nodes 仍是 Peer。
            {"view:home@nodes",{"workspaceRun"}},
            {"view:proxynodes",{"workspaceRun"}},
            {"view:tunnel@nodes",{"workspaceRun"}},
            {"view:profiles@proxy",{"workspaceProfiles"}},
            {"view:profiles@tunnel",{"workspaceProfiles"}},
            {"view:data",{}},
            {"data:traffic",{}},
            {"data:connections",{"workspaceConnections"}},
            {"data:tests",{"workspaceTests"}},
            {"data:logs",{"workspaceLogs"}},
            {"data:logs@tunnel",{"workspaceLogs"}},
        };
        for (const auto& entry:legacy) {
            const auto parsed=routeFromKey(entry.first);
            QVERIFY2(parsed.has_value(),qPrintable(entry.first));
            window.navigate(*parsed); QCoreApplication::processEvents();
            QVERIFY2(checkedPages()==entry.second,
                     qPrintable(QStringLiteral("key=%1 pages=%2").arg(entry.first,checkedPages().join(','))));
        }
    }

    // 总览装配：流量面板随采样信号刷新、空态/运行态可区分、只读、840×560 不横向滚动，
    // 并证明离开总览后采样继续（面板不是采样的可见性门控）。
    void overviewTrafficPanelIsWiredReadOnly() {
        // 空态一：两条链路都没启动 → 「未启动」，且面板里没有任何可发命令的按钮。
        {
            QTemporaryDir emptyDir; auto emptyPlatform=std::make_shared<ReviewPlatform>();
            AppController emptyController(emptyDir.path(),true,nullptr,emptyPlatform);
            QSignalSpy emptyInit(&emptyController,&AppController::initialized);
            emptyController.initialize(); QTRY_COMPARE(emptyInit.size(),1);
            MainWindow emptyWindow(&emptyController); emptyWindow.resize(840,560); emptyWindow.show(); QTest::qWait(20);
            emptyWindow.navigate(Route{ViewIds::Overview}); QCoreApplication::processEvents();
            auto* emptyPanel=dynamic_cast<OverviewTrafficPanel*>(
                emptyWindow.findChild<QFrame*>("overviewTrafficPanel"));
            QVERIFY(emptyPanel);
            QCOMPARE(emptyPanel->emptyState(),OverviewTrafficPanel::EmptyState::NotStarted);
            QVERIFY(banapig::test::requireChild<QLabel>( emptyPanel,"trafficEmptyState")->text().contains("暂无流量"));
            QVERIFY(emptyPanel->findChildren<QAbstractButton*>().isEmpty());
        }
        QTemporaryDir dir; auto platform=std::make_shared<ReviewPlatform>();
        AppController controller(dir.path(),true,nullptr,platform);
        // 运行中的隧道观测：tunnelLink() 必须投影为 Running，第二条序列才可能成立。
        controller.configureWireGuardObservationForTests(QJsonObject{
            {"active",true},{"cleanup_pending",false},{"phase",""},{"error",""},{"connect_block",""},
            {"profile_id","tunnel-1"},{"dns_configured",false},{"mtu",1420},{"routes",QJsonArray{}},
            {"observation",QJsonObject{{"peers",QJsonArray{QJsonObject{
                {"peer_id",1},{"last_handshake","2026-11-25T00:00:00Z"},
                {"rx_bytes","0"},{"tx_bytes","0"}}}}}}});
        QSignalSpy initialized(&controller,&AppController::initialized);
        QSignalSpy operations(&controller,&AppController::operationStarted);
        controller.initialize(); QTRY_COMPARE(initialized.size(),1);
        MainWindow window(&controller); window.resize(840,560); window.show(); QTest::qWait(30);
        window.navigate(Route{ViewIds::Overview}); QCoreApplication::processEvents();
        auto* panelFrame=window.findChild<QFrame*>("overviewTrafficPanel");
        auto* scroll=window.findChild<QScrollArea*>("overviewScroll");
        auto* panel=panelFrame?dynamic_cast<OverviewTrafficPanel*>(panelFrame):nullptr;
        QVERIFY(panel&&scroll);
        QVERIFY(panel->isVisible());
        // 未启动（代理未运行、隧道运行中但还没有采样）：空态文案 + 不画曲线。
        QCOMPARE(panel->emptyState(),OverviewTrafficPanel::EmptyState::AwaitingSample);
        QVERIFY(panel->findChildren<QAbstractButton*>().isEmpty());
        auto* empty=panel->findChild<QLabel*>("trafficEmptyState");
        QVERIFY(empty);QVERIFY(window.findChild<QWidget*>("overviewTrafficChart")->isVisible());
        QVERIFY(empty->text().contains("等待"));
        // 840×560：纵向滚动承载，横向既不滚动也不溢出。
        QCOMPARE(scroll->horizontalScrollBar()->maximum(),0);
        QVERIFY2(scroll->widget()->minimumSizeHint().width()<=scroll->viewport()->width(),
                 qPrintable(QStringLiteral("surface min %1 > viewport %2")
                     .arg(scroll->widget()->minimumSizeHint().width()).arg(scroll->viewport()->width())));
        // 代理运行 + 两次采样：第一次只建基准（等待采样），第二次起两条序列各自出现。
        auto& state=const_cast<AppState&>(controller.state());
        state.core=CoreState::Running; state.ready=true;
        emit controller.stateChanged();
        QCoreApplication::processEvents();
        QCOMPARE(panel->emptyState(),OverviewTrafficPanel::EmptyState::AwaitingSample);
        QVERIFY(empty->text().contains("等待"));
        QVERIFY(controller.tunnelLink().has_value());
        QCOMPARE(controller.tunnelLink()->session,LinkSession::Running);
        const auto now=QDateTime::currentDateTime();
        TrafficRawSample raw;
        raw.proxy=TrafficProxySample{true,1024,4096};
        raw.tunnel.available=true;
        raw.tunnel.peers={{1,2048,1024}};
        controller.applyTrafficSampleForTests(raw,now);
        QCoreApplication::processEvents();
        QCOMPARE(panel->emptyState(),OverviewTrafficPanel::EmptyState::AwaitingSample);
        raw.proxy=TrafficProxySample{true,2048,8192};
        raw.tunnel.peers={{1,4096,2048}};
        controller.applyTrafficSampleForTests(raw,now.addSecs(2));
        QCoreApplication::processEvents();
        QCOMPARE(panel->emptyState(),OverviewTrafficPanel::EmptyState::Ready);
        QVERIFY(panel->hasSeries(TrafficLink::Proxy));
        QVERIFY(panel->hasSeries(TrafficLink::Tunnel));
        // 两条序列独立计账：代理与隧道各自累计，不存在合计数。
        const auto snapshot=controller.trafficSnapshot();
        QCOMPARE(snapshot.proxy.todayUp,2048LL);
        QCOMPARE(snapshot.proxy.todayDown,8192LL);
        QCOMPARE(snapshot.tunnel.todayDown,4096LL);
        QCOMPARE(snapshot.tunnel.todayUp,2048LL);
        QVERIFY(banapig::test::requireChild<QLabel>( panel,"trafficProxyToday")->text().contains("今日"));
        auto* sidebarRates=banapig::test::requireChild<QToolButton>(&window,"sidebarTrafficDetails");
        QVERIFY(sidebarRates->accessibleDescription().contains("2.0 KiB"));
        QVERIFY(sidebarRates->accessibleDescription().contains("8.0 KiB"));
        auto* sidebar=banapig::test::requireChild<QWidget>(&window,"sidebar");
        save(sidebar,"sidebar-live-traffic");
        QCOMPARE(operations.size(),0);
        // 离开总览后采样继续：样本与面板序列都不因可见性停止。
        const int proxySamples=panel->sampleCount(TrafficLink::Proxy);
        window.navigate(Route{ViewIds::Settings}); QCoreApplication::processEvents();
        raw.proxy=TrafficProxySample{true,4096,16384};
        raw.tunnel.peers={{1,8192,4096}};
        controller.applyTrafficSampleForTests(raw,now.addSecs(4));
        QCoreApplication::processEvents();
        const int afterTick=panel->sampleCount(TrafficLink::Proxy);
        QVERIFY(afterTick>proxySamples);
        save(sidebar,"sidebar-instrument-live");
        // 复核③：非采样信号不得追加伪样本——路由切换与状态变化只刷新展示。
        window.navigate(Route{ViewIds::Overview}); QCoreApplication::processEvents();
        QCOMPARE(panel->sampleCount(TrafficLink::Proxy),afterTick);
        emit controller.stateChanged(); QCoreApplication::processEvents();
        QCOMPARE(panel->sampleCount(TrafficLink::Proxy),afterTick);
        window.navigate(Route{ViewIds::Settings}); window.navigate(Route{ViewIds::Overview});
        QCoreApplication::processEvents();
        QCOMPARE(panel->sampleCount(TrafficLink::Proxy),afterTick);
        // 只有真实采样 tick 才增加序列样本。
        raw.proxy=TrafficProxySample{true,8192,32768};
        controller.applyTrafficSampleForTests(raw,now.addSecs(6));
        QCoreApplication::processEvents();
        QCOMPARE(panel->sampleCount(TrafficLink::Proxy),afterTick+1);
        QVERIFY(panel->hasSeries(TrafficLink::Tunnel));
        UiTheme::applyAppearance(Qt::ColorScheme::Dark); QCoreApplication::processEvents();
        int swatches=0;
        for (auto* widget:panel->findChildren<QWidget*>()) {
            if (widget->accessibleName()!=QStringLiteral("实线圆点") && widget->accessibleName()!=QStringLiteral("点划线方点")) continue;
            const auto colors=UiTheme::overviewColors();
            const auto expected=QColor(widget->accessibleName()==QStringLiteral("实线圆点")?colors.proxy:colors.tunnel);
            const auto image=widget->grab().toImage(); bool found=false;
            for (int y=0;y<image.height();++y) for (int x=0;x<image.width();++x) found|=image.pixelColor(x,y)==expected;
            QVERIFY2(found,"流量图例必须随主题使用 Banapig 链路配色"); ++swatches;
        }
        QCOMPARE(swatches,2);
        // 真实首页消费者：完整两分钟、有不同波形的双链路，时间轴与绘图面积一起验。
        for(int i=2;i<=60;++i){raw.proxy.uploadTotal+=1024*(1+i%5);raw.proxy.downloadTotal+=2048*(1+i%7);raw.tunnel.peers={{1,8192LL+i*3072LL+(i%4)*256,4096LL+i*1024LL}};controller.applyTrafficSampleForTests(raw,now.addSecs(i*2));}
        for(const auto& theme:QStringList{"light","dark"})for(int scale:{100,120})for(const auto size:{QSize(840,560),QSize(1440,900)}){
            auto& preferences=const_cast<Settings&>(controller.settings());preferences.appearance=theme;preferences.textScale=scale;
            UiTheme::setPreferences(theme,scale);window.resize(size);window.navigate(Route{ViewIds::Overview});QTest::qWait(60);
            auto* chart=dynamic_cast<OverviewTrafficChart*>(banapig::test::requireChild<QWidget>(&window,"overviewTrafficChart"));QVERIFY(chart);QVERIFY(chart->plotRect().height()>=UiTheme::RowControl*2);
            QCOMPARE(chart->accessibleDescription(),banapig::test::requireChild<QLabel>(&window,"trafficSampledAt")->text());
            if(scroll->verticalScrollBar()->maximum()>0){const auto output=qEnvironmentVariable("BANAPIG_UI_SCREENSHOTS");if(!output.isEmpty())window.grab().save(output+QString("/dual-overflow-%1-%2-%3.png").arg(theme).arg(scale).arg(size.width()));}
            QCOMPARE(scroll->horizontalScrollBar()->maximum(),0);if(size.height()>=720)QCOMPARE(scroll->verticalScrollBar()->maximum(),0);
            QVERIFY(panel->hasSeries(TrafficLink::Proxy));QVERIFY(panel->hasSeries(TrafficLink::Tunnel));
            for(auto* label:window.findChildren<QLabel*>())if(label->isVisible())QVERIFY2(!label->text().contains("未确认"),qPrintable(label->text()));
            for(const auto name:{"trafficProxyToday","trafficTunnelToday","overviewProxyStatus","overviewTunnelStatus"}){
                auto* text=banapig::test::requireChild<QLabel>(&window,name);if(text->isVisible())QVERIFY2(text->width()>=text->fontMetrics().horizontalAdvance(text->text()),name);
            }
            if(const auto output=qEnvironmentVariable("BANAPIG_UI_SCREENSHOTS");!output.isEmpty()){QDir().mkpath(output);QVERIFY(window.grab().save(output+QString("/overview-dual-traffic-%1-%2-%3.png").arg(theme).arg(scale).arg(size.width())));}
        }
        QCOMPARE(operations.size(),0);
    }

    void overviewComfortableCompositionHasBoundedDensity() {
        QTemporaryDir data;auto platform=std::make_shared<ReviewPlatform>();
        AppController controller(data.path(),true,nullptr,platform);QSignalSpy initialized(&controller,&AppController::initialized);
        controller.initialize();QTRY_COMPARE(initialized.size(),1);
        MainWindow window(&controller);window.navigate(Route{ViewIds::Overview});window.show();
        for(const auto& theme:QStringList{"light","dark"})for(int scale:{100,120}){
            auto& preferences=const_cast<Settings&>(controller.settings());preferences.appearance=theme;preferences.textScale=scale;UiTheme::setPreferences(theme,scale);
            for(const auto size:{QSize(1440,900),QSize(1040,720),QSize(840,560),QSize(1640,1000)}){
                window.resize(size);QTest::qWait(80);
                auto* scroll=banapig::test::requireChild<QScrollArea>(&window,"overviewScroll");
                auto* composition=banapig::test::requireChild<QWidget>(&window,"overviewComposition");
                auto* banner=banapig::test::requireChild<QWidget>(&window,"overviewBanner");
                save(&window,QString("ov27-%1-%2-%3").arg(theme).arg(scale).arg(size.width()));
                QVERIFY(composition->width()<=UiTheme::RowControl*40);
                QVERIFY(banner->height()>=UiTheme::RowControl*2);
                if(size.height()>=720)QCOMPARE(scroll->verticalScrollBar()->maximum(),0);
                qInfo("OV27 %s %d%%: actual=%dx%d viewport=%dx%d content=%d gap=%d banner=%d scroll=%d",qPrintable(theme),scale,window.width(),window.height(),scroll->viewport()->width(),scroll->viewport()->height(),composition->width(),composition->layout()->spacing(),banner->height(),scroll->verticalScrollBar()->maximum());
                if(size.width()==1440){
                    auto* card=banapig::test::requireChild<QWidget>(&window,"overviewProxyCard");
                    QVERIFY(card->layout()->contentsMargins().left()>=UiTheme::Spacing3);
                    QVERIFY(composition->layout()->spacing()>=UiTheme::Spacing4);
                }
                QMap<int,int> rows;
                for(auto* card:window.findChildren<QWidget*>())if(card->isVisible()&&card->objectName().startsWith("overviewAccessCard_")){
                    rows[card->mapTo(composition,QPoint()).y()]++;
                    QVERIFY(card->rect().contains(card->childrenRect()));
                }
                if(rows.size()>1){int minimum=100,maximum=0;for(int count:rows){minimum=qMin(minimum,count);maximum=qMax(maximum,count);}QVERIFY(maximum-minimum<=1);}
            }
        }
    }

    // P4.2：总览在 840×560 与 120% 字号下必须重排而不是横向溢出：状态卡在窄内容宽度
    // 上下堆叠、状态文本按 Elide 收缩；100%/120% × 明/暗 × 840/1440 四档几何一致。
    void overviewCardsReflowAndElideAtNarrowWidths() {
        QTemporaryDir data; auto platform=std::make_shared<ReviewPlatform>();
        AppController controller(data.path(),true,nullptr,platform);
        QSignalSpy initialized(&controller,&AppController::initialized);
        controller.initialize(); QTRY_COMPARE(initialized.size(),1);
        MainWindow window(&controller); window.show();
        for (const auto& theme:QStringList{"light","dark"}) for (const int scale:{100,120}) {
            UiTheme::setPreferences(theme,scale);
            for (const auto size:{QSize(840,560),QSize(1440,900)}) {
                window.resize(size); window.navigate(Route{ViewIds::Overview});
                QCoreApplication::processEvents(); QTest::qWait(40);
                auto* scroll=banapig::test::requireChild<QScrollArea>(&window,"overviewScroll");
                QCOMPARE(scroll->horizontalScrollBar()->maximum(),0);
                if(scroll->verticalScrollBar()->maximum()>0){const auto output=qEnvironmentVariable("BANAPIG_UI_SCREENSHOTS");if(!output.isEmpty()){QDir().mkpath(output);window.grab().save(output+QString("/overflow-%1-%2-%3.png").arg(theme).arg(scale).arg(size.width()));}}
                if(size.height()>=720)QCOMPARE(scroll->verticalScrollBar()->maximum(),0);
                auto* trend=dynamic_cast<OverviewTrafficChart*>(banapig::test::requireChild<QWidget>(&window,"overviewTrafficChart"));
                QVERIFY(trend->isVisible());QVERIFY(trend->plotRect().height()>=UiTheme::RowControl*2);
                auto* legend=banapig::test::requireChild<QLabel>(&window,"trafficProxyLegend");
                QVERIFY(trend->mapTo(scroll->widget(),QPoint()).y()>legend->mapTo(scroll->widget(),legend->rect().bottomLeft()).y());
                QVERIFY2(scroll->widget()->minimumSizeHint().width()<=scroll->viewport()->width(),
                         qPrintable(QStringLiteral("%1/%2 %3: surface min %4 > viewport %5").arg(theme).arg(scale).arg(size.width())
                             .arg(scroll->widget()->minimumSizeHint().width()).arg(scroll->viewport()->width())));
                auto* cards=window.findChild<QBoxLayout*>("overviewCards"); QVERIFY(cards);
                // 短屏按内容预算并排，为独立绘图区保留高度。
                QCOMPARE(cards->direction(),QBoxLayout::LeftToRight);
                // 状态文本必须可 Elide：ElidedLabel + 忽略水平尺寸，长状态不撑破卡片。
                for (const auto* name:{"overviewProxyStatus","overviewTunnelStatus"}) {
                    auto* status=banapig::test::requireChild<QLabel>(&window,name);
                    QVERIFY2(dynamic_cast<ElidedLabel*>(status)!=nullptr,qPrintable(QStringLiteral("%1 不是 ElidedLabel").arg(name)));
                    QCOMPARE(status->sizePolicy().horizontalPolicy(),QSizePolicy::Preferred);
                    QCOMPARE(status->minimumSizeHint().width(),0);
                }
                auto* surface=scroll->widget();
                const auto inside=[](QWidget* parent,QWidget* child) {
                    return parent->rect().contains(QRect(child->mapTo(parent,QPoint()),child->size()));
                };
                const QList<QPair<const char*,const char*>> cardActions{
                    {"overviewProxyCard","overviewProxyAction"},{"overviewTunnelCard","overviewTunnelAction"}};
                for (const auto& entry:cardActions) {
                    auto* card=banapig::test::requireChild<QWidget>(&window,entry.first);
                    QVERIFY(card->isVisible());
                    QVERIFY2(inside(surface,card),qPrintable(QStringLiteral("%1 %2 超出 surface %3").arg(QString::fromLatin1(entry.first),QString::number(size.width()),QString::number(surface->width()))));
                    QVERIFY(card->width()<=surface->width());
                    auto* action=banapig::test::requireChild<QPushButton>(card,entry.second);
                    QVERIFY(action->isVisible());
                    QVERIFY2(inside(card,action),qPrintable(QStringLiteral("%1 的 %2 被挤出卡片").arg(QString::fromLatin1(entry.first),QString::fromLatin1(entry.second))));
                }
                auto* toggle=banapig::test::requireChild<QCheckBox>(&window,"overviewProxyToggle");
                QVERIFY(toggle->isHidden());
                auto* action=banapig::test::requireChild<QPushButton>(&window,"overviewProxyAction");
                QVERIFY(action->property("opensImport").toBool());
                const auto output=qEnvironmentVariable("BANAPIG_UI_SCREENSHOTS");
                if(!output.isEmpty()){
                    QCOMPARE(UiTheme::isDark(),theme=="dark");QCOMPARE(UiTheme::textScale(),scale);
                    QDir().mkpath(output);QVERIFY(window.grab().save(output+QString("/overview-control-%1-%2-%3.png").arg(theme).arg(scale).arg(size.width())));
                }
            }
        }
        // 真实页面状态夹具：观察态变化不会启动内核、接管系统或发起采样。
        auto& profiles=const_cast<QVector<Profile>&>(controller.profiles());
        Profile proxy;proxy.id="overview-proxy";proxy.name="示例订阅";proxy.active="review";profiles.append(proxy);
        auto& app=const_cast<AppState&>(controller.state());app.activeProfile=proxy.id;app.core=CoreState::Running;app.ready=true;app.busy=false;
        app.mode="global";const auto currentNode=QString("日本01 · Mieru");
        auto& proxies=const_cast<QJsonObject&>(controller.proxies());proxies={{"GLOBAL",QJsonObject{{"type","Selector"},{"all",QJsonArray{currentNode}},{"now",currentNode}}},{currentNode,QJsonObject{{"type","Mieru"}}}};
        emit const_cast<HomeNodeProbe*>(controller.homeProbe())->measured(currentNode,37,{});
        auto& metrics=const_cast<QJsonObject&>(controller.homeMetrics()->snapshot());metrics={{"core_working_set",64.0*1024*1024},{"active_count",12}};emit const_cast<HomeMetrics*>(controller.homeMetrics())->changed();
        TrafficRawSample raw;raw.proxy={true,1000,2000};const auto sampled=QDateTime::currentDateTime();controller.applyTrafficSampleForTests(raw,sampled);raw.proxy={true,3048,6096};controller.applyTrafficSampleForTests(raw,sampled.addSecs(2));

        for(int i=2;i<10;++i){raw.proxy.uploadTotal+=1024*(i%3+1);raw.proxy.downloadTotal+=2048*(i%4+1);controller.applyTrafficSampleForTests(raw,sampled.addSecs(i*2));}
        for(const auto& theme:QStringList{"light","dark"}){
            // stateChanged会重读Controller偏好；夹具必须同步真实来源，不能仅改全局颜色后错标截图。
            auto& preferences=const_cast<Settings&>(controller.settings());preferences.appearance=theme;preferences.textScale=120;
            UiTheme::setPreferences(theme,120);window.resize(1440,900);
            // 目标编辑会按设计撤销旧缓存；每个主题重新注入本主题的独立已测证据。
            app.activeProfile=proxy.id;auto& metrics=const_cast<QJsonObject&>(controller.homeMetrics()->snapshot());metrics={{"core_working_set",64.0*1024*1024},{"active_count",12}};emit const_cast<HomeMetrics*>(controller.homeMetrics())->changed();
            emit const_cast<HomeNodeProbe*>(controller.homeProbe())->measured(currentNode,37,{});
            for(const auto observed:{ProxyState::Owned,ProxyState::External,ProxyState::Unknown}){
                app.proxy=observed;emit controller.stateChanged();QTest::qWait(20);
                auto* toggle=banapig::test::requireChild<QCheckBox>(&window,"overviewProxyToggle");
                QCOMPARE(toggle->isChecked(),observed==ProxyState::Owned);
                if(toggle->isVisible()){
                    auto* card=banapig::test::requireChild<QWidget>(&window,"overviewProxyCard");
                    auto* action=banapig::test::requireChild<QPushButton>(card,"overviewProxyAction");
                    const auto toggleBounds=QRect(toggle->mapTo(card,QPoint()),toggle->size());
                    const auto actionBounds=QRect(action->mapTo(card,QPoint()),action->size());
                    QVERIFY(card->rect().contains(toggleBounds));
                    QVERIFY(!actionBounds.intersects(toggleBounds));
                    QVERIFY(qAbs(actionBounds.center().y()-toggleBounds.center().y())<=1);
                }
                QCOMPARE(UiTheme::isDark(),theme=="dark");QCOMPARE(UiTheme::textScale(),120);
                save(&window,QString("overview-observed-%1-%2").arg(theme).arg(int(observed)));
            }
            for(int scale:{100,120}){
                preferences.textScale=scale;UiTheme::setPreferences(theme,scale);window.resize(1040,720);
                for(const auto observed:{ProxyState::Disabled,ProxyState::External}){
                    app.proxy=observed;emit controller.stateChanged();QTest::qWait(60);
                    for(const auto* name:{"overviewProxyStatus","overviewTunnelStatus"}){auto* text=banapig::test::requireChild<QLabel>(&window,name);if(text->isVisible())QVERIFY2(text->width()>=text->fontMetrics().horizontalAdvance(text->text()),name);}
                    auto* title=banapig::test::requireChild<QWidget>(&window,"overviewProxyCard")->findChild<QLabel*>("sectionTitle");QVERIFY(title);QVERIFY(title->width()>=title->fontMetrics().horizontalAdvance(title->text()));
                    QCOMPARE(banapig::test::requireChild<QScrollArea>(&window,"overviewScroll")->verticalScrollBar()->maximum(),0);
                    save(&window,QString("overview-middle-%1-%2-%3").arg(theme).arg(scale).arg(int(observed)));
                }
            }
            preferences.textScale=120;UiTheme::setPreferences(theme,120);app.proxy=ProxyState::Unknown;emit controller.stateChanged();
            window.resize(840,560);QTest::qWait(30);
            auto* node=banapig::test::requireChild<QLabel>(&window,"overviewCurrentNodeName");
            auto* delay=banapig::test::requireChild<QLabel>(&window,"overviewCurrentNodeDelay");
            auto* test=banapig::test::requireChild<QPushButton>(&window,"overviewCurrentNodeTest");
            auto* card=banapig::test::requireChild<QWidget>(&window,"overviewProxyCard");
            QCOMPARE(node->text(),currentNode);QCOMPARE(delay->text(),QString("37 ms"));
            for(auto* item:QList<QWidget*>{node,delay,test}){
                QVERIFY(card->rect().contains(QRect(item->mapTo(card,QPoint()),item->size())));
                QVERIFY(item->isVisible());
            }
            QVERIFY(node->width()>=node->fontMetrics().horizontalAdvance(currentNode));
            auto* overviewScroll=banapig::test::requireChild<QScrollArea>(&window,"overviewScroll");
            save(&window,"overview-node-narrow-"+theme);
            QCOMPARE(overviewScroll->verticalScrollBar()->maximum(),0);
            QVERIFY(Translation::instance().setLanguage("en"));
            auto* traffic=banapig::test::requireChild<QWidget>(&window,"overviewTrafficPanel");
            auto* heading=banapig::test::requireChild<QLabel>(traffic,"sectionTitle");
            QTRY_COMPARE(heading->text(),QString("Traffic trend"));
            QTRY_VERIFY(heading->contentsRect().width()>=heading->fontMetrics().horizontalAdvance(heading->text()));
            save(&window,"overview-node-narrow-en-"+theme);
            const auto horizontalOverflow=overviewScroll->horizontalScrollBar()->maximum();
            const auto verticalOverflow=overviewScroll->verticalScrollBar()->maximum();
            QVERIFY(Translation::instance().setLanguage("zh_CN"));
            QCOMPARE(horizontalOverflow,0);QCOMPARE(verticalOverflow,0);
            window.resize(1440,900);
            auto* access=const_cast<AccessCheckSession*>(controller.connectivity()->accessCheck()->session("google"));
            auto& evidence=const_cast<AccessCheckResult&>(access->result());
            for(const auto outcome:{AccessCheckOutcome::Available,AccessCheckOutcome::ProxyOff,AccessCheckOutcome::Unavailable}){
                evidence.target={"google","Google","https://www.google.com/generate_204","G"};evidence.phase=AccessCheckPhase::Finished;evidence.outcome=outcome;evidence.elapsedMs=42;
                emit access->changed();QTest::qWait(20);
                auto* result=banapig::test::requireChild<QLabel>(&window,"overviewAccessDelay_google");QCOMPARE(result->text(),outcome==AccessCheckOutcome::Available?QString("42 ms"):QString("失败"));
                save(&window,QString("overview-access-%1-%2").arg(theme).arg(int(outcome)));
            }
            access->cancel();
            window.resize(840,560);evidence.target={"google","Google","https://www.google.com/generate_204","G"};evidence.phase=AccessCheckPhase::Finished;evidence.outcome=AccessCheckOutcome::ProxyOff;emit access->changed();
            banapig::test::requireChild<QPushButton>(&window,"overviewAccessTarget_google")->click();QTest::qWait(20);
            auto* detail=window.findChild<QDialog*>("overviewAccessDetails");QVERIFY(detail);QVERIFY(detail->isVisible());QVERIFY(detail->window()->width()<window.width());QVERIFY(detail->window()->height()<window.height());save(detail->window(),"overview-access-recovery-"+theme);detail->reject();
            QJsonArray custom;for(int i=0;i<24;++i)custom.append(QJsonObject{{"id","custom-"+QString::number(i)},{"name","自定义"+QString::number(i)},{"url","https://example.org/"}});
            controller.updateWebsiteTargets(custom);QTRY_COMPARE(controller.connectivity()->accessCheck()->targets().size(),24);QTest::qWait(40);
            QVERIFY(overviewScroll->widget()->height()>=overviewScroll->viewport()->height());
            const auto visibleTargets=[&]{
                QStringList ids;
                for(int i=0;i<24;++i){
                    auto* item=window.findChild<QWidget*>("overviewAccessCard_custom-"+QString::number(i));
                    if(item&&item->isVisible()) ids.append(QString::number(i));
                }
                return ids;
            };
            QCOMPARE(visibleTargets(),QStringList({"0","1","2","3","4","5"}));
            save(&window,"overview-custom-pagination-"+theme);
            QPushButton* next=nullptr;
            for(auto* button:window.findChildren<QPushButton*>())if(button->accessibleName()=="下一页网站"){next=button;break;}
            QVERIFY(next);
            next->click();
            QTRY_COMPARE(visibleTargets(),QStringList({"6","7","8","9","10","11"}));
            save(&window,"overview-custom-page-two-"+theme);
            next->click();next->click();
            QTRY_COMPARE(visibleTargets(),QStringList({"18","19","20","21","22","23"}));
            controller.updateWebsiteTargets({});QTRY_COMPARE(controller.connectivity()->accessCheck()->targets().size(),12);
        }
        app.proxy=ProxyState::Disabled;app.ready=false;app.core=CoreState::Stopped;emit controller.stateChanged();
        QCOMPARE(platform->writes,0);
        auto& preferences=const_cast<Settings&>(controller.settings());preferences.appearance="system";preferences.textScale=100;
        UiTheme::setPreferences("system",100);
    }
    void semanticContrastAndArtwork() {
        for (const auto scheme:{Qt::ColorScheme::Light,Qt::ColorScheme::Dark}) for (bool high:{false,true}) {
            UiTheme::applyAppearance(scheme,high);
            const bool dark=scheme==Qt::ColorScheme::Dark;
            QCOMPARE(QColor(UiTheme::Window),QColor(high?(dark?"#1c1c1e":"#ffffff"):(dark?"#191919":"#f5f5f4")));
            QCOMPARE(QColor(UiTheme::Sidebar),QColor(high?(dark?"#171719":"#f3f4f6"):(dark?"#222222":"#fafaf9")));
            QCOMPARE(QColor(UiTheme::Surface),QColor(high?(dark?"#252527":"#f6f6f8"):(dark?"#292929":"#ffffff")));
            if (!high) {
                QCOMPARE(QColor(UiTheme::Brand),QColor(dark?"#92c2ff":"#005bbb"));
                QCOMPARE(QColor(UiTheme::Selection),QColor(dark?"#464642":"#e1e2dd"));
            }
            // Apple 色彩规范：装饰分隔线必须比结构边框更淡，且两槽不能同值。
        QVERIFY2(QColor(UiTheme::Separator) != QColor(UiTheme::Border), "separator 与 border 同色");
        QVERIFY2(contrast(UiTheme::Border, UiTheme::Window) > contrast(UiTheme::Separator, UiTheme::Window),
                 "分隔线应比结构边框更淡");
        for (const auto foreground:{UiTheme::Ink,UiTheme::Secondary,UiTheme::Brand,UiTheme::Success,UiTheme::Warning,UiTheme::Error}) for (const auto background:{UiTheme::Surface,UiTheme::Window,UiTheme::Sidebar}) QVERIFY2(contrast(foreground,background)>=4.5,qUtf8Printable(QString("%1 on %2: %3").arg(foreground,background).arg(contrast(foreground,background))));
            QVERIFY(contrast(UiTheme::OnPrimary,UiTheme::Primary)>=4.5); QVERIFY(contrast(UiTheme::Ink,UiTheme::Selection)>=4.5);
            QVERIFY(contrast(UiTheme::OnPrimary,UiTheme::PrimaryPressed)>=4.5);
            QVERIFY(contrast(UiTheme::Brand,UiTheme::Selection)>=4.5);
            // 高对比是第四套并行取值：表面分级、焦点环、选中底与开关轨道都必须单独达标，
            // 不能只靠加深边框（分层设计 6.3 规则 3）。
            QVERIFY2(contrast(UiTheme::Focus,UiTheme::Window)>=3.0,qUtf8Printable(QString("focus/canvas %1 (%2)").arg(contrast(UiTheme::Focus,UiTheme::Window)).arg(high?"high":"normal")));
            QVERIFY2(contrast(UiTheme::Ink,UiTheme::Hover)>=4.5,qUtf8Printable(QString("ink/hover %1").arg(contrast(UiTheme::Ink,UiTheme::Hover))));
        // 输入框与可交互边界的静止边使用 outline 级取值（Track 承担该角色），
        // 四套外观下都必须 ≥3:1；装饰性 Border 不承担该义务。
        QVERIFY2(contrast(UiTheme::Track,UiTheme::Surface)>=3.0,
                 qUtf8Printable(QString("track/surface %1 (%2)").arg(contrast(UiTheme::Track,UiTheme::Surface)).arg(high?"high":"normal")));
            if (high) {
                QVERIFY(contrast(UiTheme::Border,UiTheme::Surface)>=3.0);
                QVERIFY(contrast(UiTheme::Track,UiTheme::Surface)>=3.0);
                QVERIFY(contrast(UiTheme::Ink,UiTheme::Selection)>=4.5);
            }
            if (dark) for (const auto& id:QStringList{"chatgpt","github","x"}) {
                const auto image=UiIcons::service(id).pixmap(24,24).toImage(); int inkPixels=0;
                for (int y=0;y<image.height();++y) for (int x=0;x<image.width();++x) inkPixels+=image.pixelColor(x,y)==QColor(UiTheme::Ink);
                QVERIFY2(inkPixels>10,qPrintable(id+" 单色标志在深色底上不可辨"));
            }
            if (!high) {
                const auto& headings=dark?design::ShadowrocketStyle::headingColorsDark:design::ShadowrocketStyle::headingColorsLight;
                for (const auto* color:headings) QVERIFY2(contrast(color,UiTheme::Window)>=4.5,"分类标题与页面底色对比不足");
            }
            QCOMPARE(QApplication::palette().color(QPalette::Window),QColor(UiTheme::Window)); QVERIFY(!UiTheme::styleSheet().contains('@'));
        }
        QFile manifest(QStringLiteral(BANAPIG_SOURCE_DIR "/resources/services/manifest.json")); QVERIFY(manifest.open(QIODevice::ReadOnly)); const auto files=QJsonDocument::fromJson(manifest.readAll()).object().value("files").toArray(); QCOMPARE(files.size(),12);
        QSet<QString> unique;
        for (const auto& entry:files) { const auto object=entry.toObject(); const auto id=object.value("id").toString(); QVERIFY(!unique.contains(id)); unique.insert(id); QVERIFY(!UiIcons::service(id).isNull()); QFile asset(":/services/"+id+".png"); QVERIFY(asset.open(QIODevice::ReadOnly)); QCOMPARE(QString::fromLatin1(QCryptographicHash::hash(asset.readAll(),QCryptographicHash::Sha256).toHex()),object.value("sha256").toString()); QImage image; QVERIFY(image.loadFromData(asset.seek(0)?asset.readAll():QByteArray{})); QCOMPARE(image.size(),QSize(96,96)); }
        QVERIFY(!UiIcons::service("not-a-service").isNull());
        QVERIFY(UiIcons::service("not-a-service").pixmap(24,24).toImage()!=UiIcons::service("youtube").pixmap(24,24).toImage());
    }
    // W1：内容区卡片必须重新长出 1px 结构边框；@PanelBorder/@SummaryBorder 不得再回落 none/transparent。
    void cardPanelsKeepStructuralBorder() {
        for (const auto scheme:{Qt::ColorScheme::Light,Qt::ColorScheme::Dark}) for (bool high:{false,true}) {
            UiTheme::applyAppearance(scheme,high);
            const bool dark=scheme==Qt::ColorScheme::Dark;
            const QString sheet=UiTheme::styleSheet();
            const QString border=QString::fromLatin1(UiTheme::Border);
            if (!high) QCOMPARE(border,QString(dark?"#454541":"#deded9"));
            QVERIFY2(!sheet.contains(QStringLiteral("QFrame#panel { border: none; }")),
                     "QFrame#panel 不得再用 border:none 盖掉结构边框");
            for (const auto& selector:{QStringLiteral("QFrame#panel"),QStringLiteral("QFrame[summaryCard=\"true\"]"),
                     QStringLiteral("QFrame#homeControlCard"),QStringLiteral("QFrame#settingsGroup"),
                     QStringLiteral("QFrame#trafficChart"),QStringLiteral("QFrame[surfaceRole=\"card\"]"),
                     QStringLiteral("QFrame#profileImportGroup"),QStringLiteral("QFrame#overview"),
                     QStringLiteral("QFrame#proxyReadStatus")}) {
                const auto rule=styleRule(sheet,selector);
                QVERIFY2(!rule.isEmpty(),qUtf8Printable(selector+" 缺少样式规则"));
                const auto expected=border;
                QVERIFY2(rule.contains(QStringLiteral("1px solid ")+expected),qPrintable(selector+" surface boundary "+rule));
            }
            // 像素级：真实 QFrame#panel 的左缘必须落在 Border 上，而非退回卡片底色。
            QFrame panel; panel.setObjectName("panel"); panel.setAttribute(Qt::WA_StyledBackground,true);
            panel.resize(120,60); panel.show(); QCoreApplication::processEvents();
            const QImage image=panel.grab().toImage();
            QCOMPARE(image.pixelColor(0,image.height()/2),QColor(UiTheme::Border));
            panel.hide();
        }
    }
    // VI §11：4/10/16/20；自绘与QSS共用角色，内片由外角减内距推导。
    void summaryMarksKeepRoundedCorners() {
        for(const auto& theme:QStringList{"light","dark"}) {
            UiTheme::setPreferences(theme,100);
            QFrame host;UiTheme::applySurface(&host,UiTheme::SurfaceRole::Panel);host.resize(90,90);
            QLabel mark(&host);mark.setObjectName("summaryMarkProbe");mark.setProperty("summaryMark",true);mark.setGeometry(24,24,28,28);
            host.show();QCoreApplication::processEvents();const auto image=host.grab().toImage();
            // QLabel::grab alone fills its own Window palette behind the corner.
            // Inspect the actual parent composition, as seen in the full page.
            const qreal dpr=image.devicePixelRatio();const QColor fill(UiTheme::Control);
            QCOMPARE(image.pixelColor(qRound((mark.x()+mark.width()/2)*dpr),qRound((mark.y()+mark.height()/2)*dpr)),fill);
            QVERIFY2(image.pixelColor(qRound(mark.x()*dpr),qRound(mark.y()*dpr))!=fill,"Small identity surfaces must not fall back to square corners");
        }
        UiTheme::setPreferences("system",100);
    }
    void cardRadiusUsesMenuTierAndNests() {
        namespace style=design::ShadowrocketStyle;
        QCOMPARE(style::radius.small,4); QCOMPARE(style::radius.control,8);
        QCOMPARE(style::radius.menu,12); QCOMPARE(style::radius.panel,16);
        UiTheme::applyAppearance(Qt::ColorScheme::Light);
        const QString sheet=UiTheme::styleSheet();
        const auto ruleRadius=[&](const QString& selector) {
            const auto rule=styleRule(sheet,selector);
            QRegularExpression radius(QStringLiteral("border-radius:\\s*(\\d+)"));
            const auto match=radius.match(rule);
            return match.hasMatch()?match.captured(1).toInt():-1;
        };
        for (const auto& selector:{QStringLiteral("QStackedWidget#nodeViews"),QStringLiteral("QFrame#panel"),
                 QStringLiteral("QFrame[summaryCard=\"true\"]"),QStringLiteral("QFrame#homeControlCard"),
                 QStringLiteral("QFrame#settingsGroup"),QStringLiteral("QFrame#trafficChart"),
                 QStringLiteral("QFrame[surfaceRole=\"card\"]"),QStringLiteral("QFrame#profileImportGroup"),
                 QStringLiteral("QFrame#overview"),QStringLiteral("QFrame#proxyReadStatus"),
                 QStringLiteral("QFrame#remoteProfileGroup")})
            QCOMPARE(ruleRadius(selector),style::radius.menu);
        QCOMPARE(UiTheme::nestedRadius(UiTheme::CardRadius,UiTheme::SpacingHairline),10);
        QCOMPARE(UiTheme::nestedRadius(UiTheme::SmallRadius,UiTheme::Spacing2),0);
        QCOMPARE(UiTheme::PopupRadius,UiTheme::CardRadius);
        QCOMPARE(UiTheme::BorderStroke,qreal(1)); QCOMPARE(UiTheme::IconStroke,qreal(1.7));
        QCOMPARE(UiTheme::EmphasisStroke,qreal(2));
        // 列表是卡片内层，圆角必须 ≤ 外角。
        QVERIFY2(ruleRadius(QStringLiteral("QListView#nodeList"))<=style::radius.menu,"内层列表圆角不得大于卡片外角");
        // 委托与自绘控件里的 5/6 圆角全部落回 8。
        for (const auto& name:{"NodeCardDelegate.h","NodeRowDelegate.h","PrototypeUi.h","ProfileCardWidget.cpp",
                 "ProxyEditorDialog.cpp","MainWindowWorkspaces.cpp","WidgetStyle.cpp"}) {
            QFile file(QStringLiteral(BANAPIG_SOURCE_DIR "/src/ui/")+name);
            QVERIFY2(file.open(QIODevice::ReadOnly|QIODevice::Text),qPrintable(name));
            const auto text=QString::fromUtf8(file.readAll());
            QVERIFY2(!text.contains(QStringLiteral(",5,5")),qPrintable(QString(name)+" 仍有 5px 圆角"));
            QVERIFY2(!text.contains(QStringLiteral(",6,6")),qPrintable(QString(name)+" 仍有 6px 圆角"));
        }
        // 区域页签现为细指示线，不再有嵌套轨道；真实归属/折叠由 navigationShellKeepsHierarchyAcrossWidths 验证。

    }
    void themeChangesPreserveDraftAndPopupFirstFrame() {
        QTemporaryDir dir; AppController controller(dir.path(),true,nullptr,std::make_shared<ReviewPlatform>()); QSignalSpy init(&controller,&AppController::initialized); controller.initialize(); QTRY_COMPARE(init.size(),1); MainWindow window(&controller); window.show(); window.setPage(6); QCOMPARE(window.page(),6); QVERIFY(banapig::test::openRuntimeSettings(window)); auto* port=window.findChild<QSpinBox*>("mixedPort"); const int draft=port->value()+1; port->setValue(draft);
        TrayController tray(&controller); auto* trayIcon=tray.findChild<QSystemTrayIcon*>(); QVERIFY(trayIcon); auto* menu=trayIcon->contextMenu();
        for (const auto scheme:{Qt::ColorScheme::Light,Qt::ColorScheme::Dark}) {
            UiTheme::applyAppearance(scheme); QCoreApplication::processEvents(); QCOMPARE(port->value(),draft); QCOMPARE(controller.settings().mixedPort,draft-1); QCOMPARE(window.page(),6); QVERIFY(DialogDraftGuard::hasDrafts(&window));
            menu->popup(QPoint(180,100)); QTRY_VERIFY(menu->isVisible()); const auto before=menu->geometry();
            for (int wait:{0,16,160}) { if (wait) QTest::qWait(wait); const auto frame=menu->grab().toImage(); QCOMPARE(frame.pixelColor(0,0).alpha(),0); QCOMPARE(menu->geometry(),before); } save(menu,scheme==Qt::ColorScheme::Dark?"tray-dark":"tray-light"); menu->hide();
            auto* combo=window.findChild<QComboBox*>("startupPage"); combo->showPopup(); QTRY_VERIFY(combo->view()->isVisible()); QCOMPARE(combo->view()->window()->grab().toImage().pixelColor(0,0).alpha(),0); save(combo->view()->window(),scheme==Qt::ColorScheme::Dark?"combo-dark":"combo-light"); QTest::keyClick(combo->view(),Qt::Key_Escape); QTRY_VERIFY(!combo->view()->isVisible()); QCOMPARE(port->value(),draft);
        }
        window.setPage(5); auto* logs=window.findChild<QPlainTextEdit*>("logView");
        for (int i=0;i<150;++i) controller.diagnostics()->append("core",QString("read-history-%1").arg(i));
        QTRY_VERIFY(logs->verticalScrollBar()->maximum()>10);
        auto cursor=logs->textCursor(); cursor.setPosition(20); cursor.setPosition(30,QTextCursor::KeepAnchor); logs->setTextCursor(cursor); logs->verticalScrollBar()->setValue(10); const auto selection=logs->textCursor().selectedText();
        for (const auto scheme:{Qt::ColorScheme::Light,Qt::ColorScheme::Dark}) { UiTheme::applyAppearance(scheme); QCoreApplication::processEvents(); QCOMPARE(logs->textCursor().selectedText(),selection); QCOMPARE(logs->verticalScrollBar()->value(),10); }
        QSignalSpy exit(&controller,&AppController::exitReady); controller.requestExit(); QTRY_COMPARE(exit.size(),1);
    }
    void integratedWindowHasVisibleEdge(){
#ifdef Q_OS_WIN
        QTemporaryDir data;AppController c(data.path(),true,nullptr,std::make_shared<ReviewPlatform>());QSignalSpy init(&c,&AppController::initialized);c.initialize();QTRY_COMPARE(init.size(),1);MainWindow w(&c);w.navigate(Route{ViewIds::Overview});w.resize(1040,720);w.show();QTest::qWait(20);auto* edge=w.findChild<QWidget*>("windowOutline");QVERIFY(edge&&edge->isVisible());QVERIFY(edge->testAttribute(Qt::WA_TransparentForMouseEvents));auto im=w.grab().toImage();QVERIFY(im.pixelColor(im.width()/2,0)!=QColor(UiTheme::Window));QVERIFY(im.pixelColor(0,0)!=im.pixelColor(im.width()/2,0));
        if(QGuiApplication::platformName()=="windows")QVERIFY(edge->property("nativeRoundedCorners").toBool());
        auto* topbar=w.findChild<QWidget*>("topbar");auto* brand=w.findChild<QWidget*>("sidebarBrandHeader");auto* nav=w.findChild<QToolButton*>("workspaceRun");QVERIFY(topbar&&brand&&nav);QCOMPARE(topbar->height(),UiTheme::TopbarHeight);QVERIFY(brand->y()>=design::ShadowrocketStyle::sidebarTopInset);QVERIFY(brand->height()>=design::ShadowrocketStyle::sidebarBrandHeight);QVERIFY(nav->mapTo(brand->parentWidget(),QPoint()).y()>=brand->geometry().bottom()+SidebarLayout::forHeight(w.height(),false).brandGap);QCOMPARE(design::ShadowrocketStyle::windowCornerRadius,UiTheme::ControlRadius);
        save(&w,"rounded-window-light");w.showMaximized();QTest::qWait(20);auto maximized=w.grab().toImage();QVERIFY(maximized.pixelColor(maximized.width()/2,0)!=im.pixelColor(im.width()/2,0));w.showNormal();QTest::qWait(20);QVERIFY(w.grab().toImage().pixelColor(im.width()/2,0)!=QColor(UiTheme::Window));
#endif
    }
    void viShapeWorkspaceMatrix() {
        QTemporaryDir root;auto platform=std::make_shared<ReviewPlatform>();
        AppController controller(root.path(),true,nullptr,platform);QSignalSpy initialized(&controller,&AppController::initialized);
        controller.initialize();QTRY_COMPARE(initialized.size(),1);
        MainWindow window(&controller);window.show();
        const QList<Route> routes{Route{ViewIds::Overview},workspaceRoute(WorkspaceArea::Proxy,WorkspacePage::Run),
            Route{ViewIds::ProxyProfiles,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Proxy},Route{ViewIds::Rules},
            Route{ViewIds::ProxyConnections,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Proxy},
            Route{ViewIds::ProxyTests,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Proxy},workspaceRoute(WorkspaceArea::Proxy,WorkspacePage::Logs),
            workspaceRoute(WorkspaceArea::Tunnel,WorkspacePage::Run),workspaceRoute(WorkspaceArea::Tunnel,WorkspacePage::Members),
            Route{ViewIds::TunnelProfiles,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Tunnel},
            workspaceRoute(WorkspaceArea::Tunnel,WorkspacePage::Logs),Route{ViewIds::Settings}};
        for(const auto& theme:QStringList{"light","dark"})for(bool narrow:{false,true}) {
            UiTheme::setPreferences(theme,narrow?120:100);window.resize(narrow?QSize(840,620):QSize(1180,810));
            for(int i=0;i<routes.size();++i) {
                window.navigate(routes[i]);QCoreApplication::processEvents();
                QCOMPARE(window.currentRoute().view,routes[i].view);
                save(&window,QString("shape-%1-%2-route-%3").arg(theme).arg(narrow?120:100).arg(i));
            }
        }
        UiTheme::setPreferences("system",100);
    }

    void allPagesAndDialogsAcrossAppearances() {
        QTemporaryDir dir; AppController controller(dir.path(),true,nullptr,std::make_shared<ReviewPlatform>()); QSignalSpy init(&controller,&AppController::initialized); controller.initialize(); QTRY_COMPARE(init.size(),1); MainWindow window(&controller); window.setScreen(QGuiApplication::primaryScreen()); window.move(QGuiApplication::primaryScreen()->availableGeometry().topLeft()+QPoint(20,20)); window.show();
        const auto font=banapig::test::requireChild<QLabel>(&window,"websiteName")->font();
        QStringList families;
        // Offscreen QPA has dummy font engines without family metadata. Shape
        // and inspect real platform faces only in the native Windows run.
        if (QGuiApplication::platformName()=="windows") {
            QTextLayout text(QStringLiteral("设置中文 YouTube"),font); text.beginLayout(); text.createLine(); text.endLayout();
            for (const auto& run:text.glyphRuns()) { const auto raw=run.rawFont(); if (raw.isValid() && !families.contains(raw.familyName())) families.append(raw.familyName()); }
            QVERIFY2(families.contains(QFontInfo(UiTheme::bodyFont()).family(),Qt::CaseInsensitive),qUtf8Printable(families.join(',')));
        }
        const auto output=qEnvironmentVariable("BANAPIG_UI_SCREENSHOTS"); if (!output.isEmpty()) { QDir().mkpath(output); QVERIFY(writeAtomic(output+"/appearance-context.json",QJsonDocument(QJsonObject{{"device_pixel_ratio",window.devicePixelRatioF()},{"platform",QGuiApplication::platformName()},{"font_requested",font.family()},{"font_resolved",QFontInfo(font).family()},{"glyph_families",QJsonArray::fromStringList(families)}}).toJson()).ok); }
        for (const auto scheme:{Qt::ColorScheme::Light,Qt::ColorScheme::Dark}) for (const auto size:{QSize(840,560),QSize(940,620),QSize(1180,810)}) {
            UiTheme::applyAppearance(scheme); window.resize(size);
            for (int page=0;page<8;++page) {
                window.setPage(page); QCoreApplication::processEvents();
                if (page==4) {
                    auto* view=window.findChild<QTableView*>("connectionsTable");
                    auto* label=view->viewport()->findChild<QLabel*>("emptyState");
                    auto* action=view->viewport()->findChild<QPushButton*>("emptyStateAction");
                    QVERIFY(label && action && label->isVisible() && action->isVisible());
                    QVERIFY2(action->geometry().top()-label->geometry().bottom()<=12,
                        qPrintable(QString("empty-state gap: %1").arg(action->geometry().top()-label->geometry().bottom())));
                    QVERIFY(label->y()<=16);
                    QCOMPARE(label->x(),action->x());
                }
                save(&window,QString("%1-%2x%3-page-%4").arg(scheme==Qt::ColorScheme::Dark?"dark":"light").arg(size.width()).arg(size.height()).arg(page));
            }
            for (auto* scroll:window.findChildren<QScrollArea*>()) {
                // 只检查当前布局过的可见页面：隐藏页面的滚动范围来自上一次布局，
                // 不能作为 840 宽度的证据（总览的可见宽度由专门用例覆盖）。
                if (!scroll->isVisible()) continue;
                QVERIFY2(scroll->horizontalScrollBar()->maximum()==0,qUtf8Printable(QString("%1 at %2: %3 px")
                    .arg(scroll->objectName()).arg(size.width()).arg(scroll->horizontalScrollBar()->maximum())));
            }
            window.setPage(0); QVERIFY(!window.findChild<QWidget*>("homeOnboarding")); QVERIFY(banapig::test::requireChild<QWidget>(&window,"homeControlCard")->isVisible());
            // 首页六卡已删除（U08 H2）：控制区与节点列表都不应越出窗口。
            for (auto* widget:QList<QWidget*>{window.findChild<QWidget*>("homeControlCard")}) if (widget && widget->isVisible()) QVERIFY(window.rect().contains(widget->mapTo(&window,widget->rect().bottomRight())));
        }
        ImportDialog dialog(&window); dialog.show(); for (const auto scheme:{Qt::ColorScheme::Light,Qt::ColorScheme::Dark}) { UiTheme::applyAppearance(scheme); QCoreApplication::processEvents(); QCOMPARE(banapig::test::requireChild<QLineEdit>(&dialog,"subscriptionUrl")->font().pointSizeF(),UiTheme::BodyPoints); save(&dialog,scheme==Qt::ColorScheme::Dark?"import-dark":"import-light"); }
        UiTheme::applyAppearance(Qt::ColorScheme::Light,true); window.setPage(6); save(&window,"contrast-light"); UiTheme::applyAppearance(Qt::ColorScheme::Dark,true); save(&window,"contrast-dark");
        QSignalSpy exit(&controller,&AppController::exitReady); controller.requestExit(); QTRY_COMPARE(exit.size(),1);
    }
    void groupedSettingsAndPopulatedPagesRemainUsable() {
        QTemporaryDir dir; auto platform=std::make_shared<ReviewPlatform>();
        AppController controller(dir.path(),true,nullptr,platform); QSignalSpy init(&controller,&AppController::initialized);
        controller.initialize(); QTRY_COMPARE(init.size(),1);
        Profile profile; profile.id=newId(); profile.name="日常网络"; profile.sourceType="file"; profile.candidate=newId(); profile.active=profile.candidate; profile.updated="2026-10-28T00:00:00Z";
        const_cast<QVector<Profile>&>(controller.profiles()).append(profile);
        auto& state=const_cast<AppState&>(controller.state()); state.activeProfile=profile.id; state.core=CoreState::Running; state.ready=true; state.mode="rule"; state.proxy=ProxyState::Owned;
        QJsonArray members{"香港 · 日常","日本 · 备用","新加坡 · 工作","美国 · 长名称节点用于检查省略与完整提示","DIRECT"};
        for (int i=0;i<36;++i) members.append(QString("日本 · 测试节点 %1").arg(i,2,10,QChar('0')));
        QJsonObject proxies{{"日常选择",QJsonObject{{"type","Selector"},{"all",members},{"now",members[0]}}},{"DIRECT",QJsonObject{{"type","Direct"}}}};
        for (const auto& member:members) if (member!="DIRECT") proxies[member.toString()]=QJsonObject{{"type","Shadowsocks"}};
        const_cast<QJsonObject&>(controller.proxies())=proxies;
        controller.proxiesChanged();
        MockHttp api; QVERIFY(listenIsolated(api));
        api.handler=[proxies](const QByteArray& request) {
            if (request.contains("/connections")) return HttpResponse{200,"{\"connections\":[],\"uploadTotal\":2048,\"downloadTotal\":8192}"};
            if (request.contains("/rules")) return HttpResponse{200,"{\"rules\":[{\"type\":\"Match\",\"payload\":\"\",\"proxy\":\"日常选择\"}]}"};
            if (request.contains("/proxies")) return HttpResponse{200,QJsonDocument(QJsonObject{{"proxies",proxies}}).toJson()};
            return HttpResponse{200,"{}"};
        };
        controller.findChild<MihomoClient*>()->configure(api.serverPort(),"UI fixture");
        MainWindow window(&controller); window.show();
        TrayController tray(&controller); tray.measureMenuPreparation();
        auto* trayRoot=tray.findChild<QSystemTrayIcon*>()->contextMenu();
        auto* quickGroup=trayRoot->findChild<QMenu*>();
        for (auto* menu:trayRoot->findChildren<QMenu*>()) if (menu->property("groupName").toString()=="日常选择") quickGroup=menu;
        QVERIFY(quickGroup && quickGroup->property("groupName").toString()=="日常选择");
        banapig::test::requireChild<QAction>( trayRoot,"trayAutoTestGroups")->setChecked(false);
        quickGroup->popup(QPoint(100,100)); QTRY_VERIFY(quickGroup->isVisible());
        QVERIFY2(quickGroup->actions().size()<=20,"A large group must not expand into a screen-sized tray menu");
        quickGroup->hide();
        QVERIFY(window.findChild<QPushButton*>("settingsRuntimeRow")); const int original=controller.settings().mixedPort;
        auto& settings=const_cast<Settings&>(controller.settings());
        for (int scale:{100,120}) for (const auto scheme:{Qt::ColorScheme::Light,Qt::ColorScheme::Dark}) {
            settings.appearance=scheme==Qt::ColorScheme::Dark?"dark":"light"; settings.textScale=scale;
            UiTheme::setPreferences(settings.appearance,scale);
            for (const auto size:{QSize(840,560),QSize(940,620),QSize(1440,810)}) {
                window.resize(size);
                for (int page=0;page<8;++page) {
                    window.setPage(page); QCoreApplication::processEvents(); QTest::qWait(20);
                    QCOMPARE(window.size(),size);
                    if (page==0) {
                        auto* brand=window.findChild<QLabel*>("sidebarBrand"); QVERIFY(brand);
                        QVERIFY2(brand->contentsRect().width()>=brand->fontMetrics().horizontalAdvance(brand->text()),
                            qUtf8Printable(QString("brand at %1%, window %2: available %3, required %4")
                                .arg(scale).arg(size.width()).arg(brand->contentsRect().width()).arg(brand->fontMetrics().horizontalAdvance(brand->text()))));
                        auto* control=window.findChild<QWidget*>("homeControlCard"); QVERIFY(control);
                        const auto rows=control->findChildren<QWidget*>("homeControlRow"); QCOMPARE(rows.size(),1);
                        auto* route=control->findChild<QWidget*>("homeRouteRow"); QVERIFY(route);
                        // The runtime bar and the route menu button use different control tiers; keep them in the same compact band.
                        if (route->isVisible()) QVERIFY(qAbs(rows[0]->height()-route->height())<=6);
                    }
                    save(&window,QString("filled-%1-%2-%3x%4-page-%5").arg(settings.appearance).arg(scale).arg(size.width()).arg(size.height()).arg(page));
                    if (page==2) {
                        // H3：显示方式收进「更多 › 显示方式」；这里直接用公开入口切换。
                        window.setMemberView(1); QCoreApplication::processEvents();
                        if (scale==100) QTRY_COMPARE(banapig::test::requireChild<QListView>(&window,"nodeCards")->gridSize().height(),UiTheme::NodeCardHeight);
                        save(&window,QString("cards-%1-%2-%3").arg(settings.appearance).arg(scale).arg(size.width())); window.setMemberView(0);
                    }
                    for (auto* scroll:window.findChildren<QScrollArea*>()) {
                        if (!scroll->isVisible()) continue; // A hidden popup has not been measured against its anchor yet.
                        if (scroll->horizontalScrollBar()->maximum()!=0) {
            auto* content=scroll->widget(); QStringList dbg;
            dbg << QStringLiteral("viewport=%1 content=%2 min=%3").arg(scroll->viewport()->width()).arg(content?content->width():-1).arg(content?content->minimumSizeHint().width():-1);
            if (content) for (auto* child:content->findChildren<QWidget*>()) {
                if (!child->isVisible()) continue;
                if (child->minimumSizeHint().width()>scroll->viewport()->width())
                    dbg << QStringLiteral("%1 min=%2 geom=%3,%4 %5x%6").arg(child->objectName().isEmpty()?QString(child->metaObject()->className()):child->objectName()).arg(child->minimumSizeHint().width()).arg(child->x()).arg(child->y()).arg(child->width()).arg(child->height());
            }
            qInfo().noquote() << "OVERFLOW-DETAIL " + dbg.join(" | ");
        }
        QVERIFY2(scroll->horizontalScrollBar()->maximum()==0,qUtf8Printable(QString("scheme=%0 page=%1 scale=%2 size=%3x%4 scroll=%5 overflow=%6")
                            .arg(settings.appearance).arg(page).arg(scale).arg(size.width()).arg(size.height()).arg(scroll->objectName()).arg(scroll->horizontalScrollBar()->maximum())));
                    }
                    // Each visible button must fit its layout parent; controls may scroll vertically.
                    for (auto* button:window.findChildren<QAbstractButton*>()) {
                        if (!button->isVisible()||button->window()!=&window||button->parentWidget()->inherits("QAbstractItemView")) continue;
                        QVERIFY2(button->parentWidget()->rect().contains(button->geometry()),qUtf8Printable(QString("page %1 %2 %3 %4 parent %5 rect %6,%7 %8x%9 in %10x%11").arg(page).arg(button->metaObject()->className()).arg(button->objectName()).arg(button->text()).arg(button->parentWidget()->metaObject()->className()).arg(button->x()).arg(button->y()).arg(button->width()).arg(button->height()).arg(button->parentWidget()->width()).arg(button->parentWidget()->height())));
                    }
                }
                window.setPage(6); auto* scroll=window.findChild<QScrollArea*>("settingsDirectoryScroll");
                // 三个普通偏好分区共享根滚动面，分类仅负责定位。
                QVERIFY(scroll);
                QVERIFY(!window.findChild<QTabBar*>("settingsCategories"));
                // U10：设置单列随内容视口展开，不产生横向滚动。
                QVERIFY(banapig::test::requireChild<QWidget>(&window,"settingsDirectory")->width()<=banapig::test::requireChild<QScrollArea>(&window,"settingsDirectoryScroll")->viewport()->width());
                // 三组按顺序取自属性 settingsGroup = general/network/core（K8 的卡片命名）。
                QList<QWidget*> groups; for (const auto& name:{"general","network","core"}) for (auto* card:window.findChildren<QWidget*>("settingsGroup")) if (card->property("settingsGroup").toString()==name) { groups.append(card); break; }
                QVERIFY2(groups.size()==3,qUtf8Printable(QString("groups %1").arg(groups.size())));
                for (int index=0;index<3;++index) {
                    window.navigate(Route{ViewIds::Settings,index}); QCoreApplication::processEvents();
                    auto* card=groups.value(index); QVERIFY2(card,qUtf8Printable(QString("settings group %1").arg(index)));
                    QVERIFY(!card->isHidden());
                    auto* owner=scroll;
                    QVERIFY(owner->isVisible()); QCOMPARE(owner->horizontalScrollBar()->maximum(),0);
                    { QVERIFY(banapig::test::requireChild<QScrollArea>( &window,"settingsDirectoryScroll")->isVisible()); QVERIFY(banapig::test::requireChild<QLineEdit>( &window,"settingsSearch")->isVisible()); }
                    QVERIFY(!window.findChild<QPushButton*>("applySettings")); save(&window,QString("settings-category-%1-%2-%3-%4").arg(index).arg(settings.appearance).arg(scale).arg(size.width()));
                }
                scroll->verticalScrollBar()->setValue(0); QCOMPARE(controller.settings().mixedPort,original);
            }
        }
        // Measure the column popup after it is anchored; hidden intermediate geometry is not page overflow.
        UiTheme::setPreferences("light",120); window.resize(840,560); window.setPage(4); QCoreApplication::processEvents();
        banapig::test::requireChild<QToolButton>(&window,"connectionColumns")->click();
        auto* columnScroll=window.findChild<QScrollArea*>("connectionColumnScroll"); QVERIFY(columnScroll);
        QTRY_VERIFY(columnScroll->isVisible()); QCOMPARE(columnScroll->horizontalScrollBar()->maximum(),0);
        banapig::test::requireChild<QWidget>(&window,"connectionColumnsPopup")->close();
        // Search in the scrolling catalog must reveal its row without applying the draft.
        window.setPage(6); auto* search=window.findChild<QLineEdit*>("settingsSearch"); QVERIFY(search->isVisible()); search->setText("全局快捷键"); QTest::keyClick(search,Qt::Key_Return); QCoreApplication::processEvents();
        auto* control=window.findChild<QWidget*>("settingsHotkeysRow"); auto* scroll=window.findChild<QScrollArea*>("settingsDirectoryScroll");
        QVERIFY(scroll->viewport()->rect().intersects(QRect(control->mapTo(scroll->viewport(),QPoint()),control->size())));
        QCOMPARE(controller.settings().mixedPort,original); QCOMPARE(platform->writes,0);
        window.activateWindow(); QApplication::setActiveWindow(&window); window.setPage(2);
        // H3：排序收进「更多」菜单；键盘焦点样式改用标题行的订阅下拉验证（同一条 QSS 规则）。
        auto* sort=window.findChild<QToolButton*>("browseGroup"); QVERIFY(sort); banapig::test::keyboardFocus(sort); QCoreApplication::processEvents(); QVERIFY(sort->property("keyboardFocus").toBool());
        sort->clearFocus(); sort->setFocus(Qt::MouseFocusReason); QCoreApplication::processEvents(); QVERIFY(!sort->property("keyboardFocus").toBool());
        auto* submit=window.findChild<QPushButton*>("manageCoreUpdate"); window.setPage(6); window.navigate(Route{ViewIds::Settings,1}); submit->setEnabled(true); const auto released=submit->grab().toImage();
        QTest::mousePress(submit,Qt::LeftButton); QVERIFY(submit->grab().toImage()!=released); QTest::mouseRelease(submit,Qt::LeftButton,Qt::NoModifier,QPoint(-2,-2));
        const auto area=window.centralWidget()->geometry(); banapig::test::deliverReceiptFixture(controller,false,"验证错误："+QString(2048,QChar(0x6d4b))); QCoreApplication::processEvents(); QCOMPARE(window.centralWidget()->geometry(),area);
        window.hide(); QVERIFY(!controller.connectionsVisible()); QVERIFY(controller.connections().isEmpty());
        state.core=CoreState::Stopped; state.ready=false;
        { GuiHost host(&controller,true); // 2026-11-30：旧入口 2 现落到运行页（节点信息在运行页内），回显编号 0。
        host.show(2); QTRY_VERIFY(host.window()); QPointer<MainWindow> old=host.window(); old->close(); QTRY_VERIFY(old.isNull()); host.show(2); QTRY_VERIFY(host.window()); QCOMPARE(host.window()->page(),0); QCOMPARE(host.window()->currentRoute().anchor,HomeAnchor::Control); host.dispose(); }
        QCOMPARE(platform->writes,0); settings.appearance="system"; settings.textScale=100; UiTheme::setPreferences("system",100);
    }
    // P2.7：840×560 + 120% 下，三个弹层都必须夹在屏幕内，且页脚动作不被高度上限裁掉。
    void popupShellsStayInsideNarrowScreen() {
        QTemporaryDir dir;
        AppController controller(dir.path(),true);
        QSignalSpy init(&controller,&AppController::initialized); controller.initialize(); QTRY_COMPARE(init.size(),1);
        Profile profile; profile.id=newId(); profile.name="日常网络"; profile.sourceType="file";
        profile.candidate=newId(); profile.active=profile.candidate; profile.updated="2026-10-28T00:00:00Z";
        const_cast<QVector<Profile>&>(controller.profiles()).append(profile);
        auto& state=const_cast<AppState&>(controller.state());
        state.activeProfile=profile.id; state.ready=true; state.core=CoreState::Running; state.proxy=ProxyState::Owned;
        auto& proxies=const_cast<QJsonObject&>(controller.proxies());
        proxies={{"香港 01",QJsonObject{{"type","ss"}}},{"日本 02",QJsonObject{{"type","trojan"}}},
                 {"手动组",QJsonObject{{"type","Selector"},{"all",QJsonArray{"香港 01","日本 02"}},{"now","香港 01"}}}};
        controller.proxiesChanged();
        MainWindow window(&controller); window.resize(840,560); window.show(); window.setPage(0);
        UiTheme::setPreferences("system",120); QCoreApplication::processEvents();
        auto* screen=window.screen(); QVERIFY(screen);
        const QRect available=screen->availableGeometry();
        // 弹层夹取的同一定义：外框完整落在可用区内，宽度不超过 min(460, 可用宽)。
        // 460 是 ADR 0024 给弹层的总体宽度预算；具体 token（PopupMaxWidth / ColumnsPopupWidth）更严格。
        const auto assertClamped=[&](QWidget* popup,const char* what) {
            QVERIFY2(available.contains(popup->geometry()),
                     qUtf8Printable(QStringLiteral("%1 越出可用区：%2,%3 %4x%5 / available %6x%7")
                         .arg(QString::fromUtf8(what)).arg(popup->x()).arg(popup->y())
                         .arg(popup->width()).arg(popup->height())
                         .arg(available.width()).arg(available.height())));
            QVERIFY2(popup->width()<=qMin(460,available.width()),
                     qUtf8Printable(QStringLiteral("%1 宽度 %2 超过 min(460, available=%3)")
                         .arg(QString::fromUtf8(what)).arg(popup->width()).arg(available.width())));
        };
        auto* browse=window.findChild<QToolButton*>("browseGroup"); QVERIFY(browse); QVERIFY(browse->isVisible());
        browse->click();
        auto* picker=window.findChild<QWidget*>("groupPickerPopup"); QVERIFY(picker); QTRY_VERIFY(picker->isVisible());
        assertClamped(picker,"策略组弹层");
        QVERIFY2(picker->width()<=UiTheme::PopupMaxWidth,"策略组弹层宽度必须受 token 限制");
        picker->close();
        QTRY_VERIFY(!picker->isVisible());
        // 关闭带 WA_DeleteOnClose 的弹层后让位：紧接着在同一事件循环里开第二个弹层，
        // 平台插件可能仍把第一个当活动弹层，导致后开的被判为重复而收起。
        QTest::qWait(100);
        auto* filterAction=window.findChild<QAction*>("nodeFilterAction"); QVERIFY(filterAction); filterAction->trigger();
        auto* panel=window.findChild<QWidget*>("nodeFilterPopup"); QVERIFY(panel); QTRY_VERIFY(panel->isVisible());
        assertClamped(panel,"筛选弹层");
        auto* reset=panel->findChild<QPushButton*>("resetNodeFilters"); QVERIFY(reset); QVERIFY(reset->isVisible());
        const QPoint footer=reset->mapTo(panel,QPoint(0,0));
        QVERIFY2(footer.y()+reset->height()<=panel->height(),"筛选弹层页脚动作被裁切");
        QTest::keyClick(panel,Qt::Key_Escape); QTRY_VERIFY(!panel->isVisible());
        // 连接列弹层用独立宽度 token：它不随内容膨胀，窄屏下仍被壳夹进可用区。
        // 锚点贴右缘，横向夹取才有意义（右对齐弹层会越过 left 边界）。
        QWidget columnAnchor; columnAnchor.resize(160,32);
        columnAnchor.move(available.right()-UiTheme::Spacing2,300); columnAnchor.show();
        ConnectionColumnsPopup columns(&columnAnchor);
        columns.setAttribute(Qt::WA_DeleteOnClose,false);
        columns.addColumn(1,QStringLiteral("网络"),true,false);
        columns.openBelow(&columnAnchor); QTRY_VERIFY(columns.isVisible());
        assertClamped(&columns,"连接列弹层");
        QCOMPARE(columns.width(),UiTheme::ColumnsPopupWidth);
        columns.close();
        window.hide();
    }
    // 2026-11-30：抽屉的宽/窄两种模式是公式而不是像素巧合：内容区宽 >= 860 取 side，
    // 少 1 像素落 page；两种模式的宽度、x 与右边距都必须由 token 推导。
    void drawerGeometryFollowsBreakpointFormulas() {
        QWidget host;
        auto* pages=new QStackedWidget(&host);
        pages->setObjectName("mainPages"); pages->addWidget(new QWidget);
        host.resize(UiTheme::DrawerStackBreakpoint+2*UiTheme::ContentInset,640);
        host.show();
        WindowParts::DetailsDrawer drawer(&host);
        const auto margins=[pages] { return pages->contentsMargins(); };
        // 边界值 860 取 side：宽度是 token，x 由「宿主宽 - 内距 - 宽度」得到，右边距恒为内距。
        drawer.open(); QTRY_VERIFY(drawer.isVisible());
        QCOMPARE(drawer.property("inspectorMode").toString(),QStringLiteral("side"));
        QCOMPARE(drawer.width(),UiTheme::DrawerWidth);
        QCOMPARE(drawer.x(),host.width()-UiTheme::ContentInset-UiTheme::DrawerWidth);
        QCOMPARE(drawer.x()+drawer.width()+UiTheme::ContentInset,host.width());
        QCOMPARE(drawer.y(),UiTheme::TopbarHeight+UiTheme::ContentInset);
        QCOMPARE(drawer.height(),host.height()-drawer.y()-UiTheme::ContentInset-UiTheme::DrawerBottomInset);
        QVERIFY(pages->isVisible());
        QCOMPARE(margins().right(),UiTheme::DrawerWidth+2*UiTheme::ContentInset);
        drawer.closeDrawer();
        // 窄 1 像素落 page：抽屉铺满内容区，页面宿主隐藏并恢复原边距。
        host.resize(UiTheme::DrawerStackBreakpoint-1+2*UiTheme::ContentInset,640);
        drawer.open(); QTRY_VERIFY(drawer.isVisible());
        QCOMPARE(drawer.property("inspectorMode").toString(),QStringLiteral("page"));
        QCOMPARE(drawer.width(),host.width()-2*UiTheme::ContentInset);
        QCOMPARE(drawer.x(),UiTheme::ContentInset);
        QCOMPARE(drawer.x()+drawer.width()+UiTheme::ContentInset,host.width());
        QCOMPARE(drawer.y(),UiTheme::TopbarHeight+UiTheme::ContentInset);
        QVERIFY(pages->isHidden());
        QCOMPARE(margins().right(),UiTheme::ContentInset);
        drawer.closeDrawer();
    }
    void toolWindowsKeepActionsAndDraftsAccessible() {
        QTemporaryDir dir; auto platform=std::make_shared<ReviewPlatform>();
        AppController controller(dir.path(),true,nullptr,platform); QSignalSpy init(&controller,&AppController::initialized); controller.initialize(); QTRY_COMPARE(init.size(),1);
        for (int scale:{100,120}) for (const auto& appearance:QStringList{"light","dark"}) {
            UiTheme::setPreferences(appearance,scale);
            QList<QDialog*> dialogs{new ImportDialog,new HotkeysDialog(&controller),new WebsiteTargetsDialog(&controller),new TunDialog(&controller),new CoreUpdateDialog(&controller),new GeoDataDialog(&controller),new BackupDialog(&controller,false),new BackupDialog(&controller,true),new LocalBackupDialog(&controller),new RemoteBackupDialog(&controller),new ProxyBypassDialog(&controller),new ProtocolSettingsDialog(&controller)};
            for (auto* dialog:dialogs) {
                dialog->setAttribute(Qt::WA_DeleteOnClose,false); dialog->show(); QCoreApplication::processEvents(); QTest::qWait(20);
                if (auto* import=qobject_cast<ImportDialog*>(dialog)) {
                    auto* source=import->findChild<QComboBox*>("importMode"); auto* scroll=import->findChild<QScrollArea*>("importScroll");
                    for (int tab:{0,1,2,0}) { source->setCurrentIndex(tab); QCoreApplication::processEvents(); }
                    auto* name=import->findChild<QLineEdit*>("subscriptionName"); const QRect field(name->mapTo(scroll->viewport(),QPoint()),name->size()); QVERIFY2(scroll->viewport()->rect().contains(field),"URL import name must be visible without scrolling");
                }
                if(dialog->objectName()=="backupDialog") {
                    auto* scroll=dialog->findChild<QScrollArea*>("backupScroll");QVERIFY(scroll);
                    QCOMPARE(scroll->verticalScrollBar()->maximum(),0);
                }
                QJsonArray fontRows;
                const auto family=QFontInfo(UiTheme::bodyFont()).family();
                for (auto* widget:dialog->findChildren<QWidget*>()) {
                    if (!widget->isVisible()) continue;
                    const QFontInfo info(widget->font());
                    QVERIFY2(info.fixedPitch()||info.family()==family,qPrintable(dialog->objectName()+"/"+widget->objectName()+" font "+info.family()));
                    bool allowed=false;
                    for (const auto tier:{UiTheme::BodyPoints,UiTheme::CaptionPoints,UiTheme::SectionPoints,UiTheme::DialogPoints,UiTheme::TitlePoints,UiTheme::ValuePoints})
                        if (qAbs(widget->font().pointSizeF()-tier*scale/100.0)<0.02) allowed=true;
                    QVERIFY2(widget->font().pointSizeF()<=0||allowed,qPrintable(dialog->objectName()+"/"+widget->objectName()+" points "+QString::number(widget->font().pointSizeF())));
                    fontRows.append(QJsonObject{{"object",widget->objectName()},{"family",info.family()},{"points",widget->font().pointSizeF()},{"weight",int(widget->font().weight())}});
                }
                if (const auto output=qEnvironmentVariable("BANAPIG_UI_SCREENSHOTS"); !output.isEmpty()) {
                    QFile report(output+QString("/tool-font-%1-%2-%3.json").arg(appearance).arg(scale).arg(dialog->objectName()));
                    QVERIFY(report.open(QIODevice::WriteOnly)); report.write(QJsonDocument(fontRows).toJson());
                }
                save(dialog,QString("tool-%1-%2-%3").arg(appearance).arg(scale).arg(dialog->objectName()));
                for (auto* scroll:dialog->findChildren<QScrollArea*>()) QCOMPARE(scroll->horizontalScrollBar()->maximum(),0);
                for (auto* box:dialog->findChildren<QDialogButtonBox*>()) for (auto* button:box->buttons()) if (button->isVisible()) {
                    QVERIFY2(box->rect().contains(button->geometry()),qUtf8Printable(dialog->objectName()+" "+button->text()));
                    QVERIFY2(dialog->rect().contains(button->mapTo(dialog,button->rect().bottomRight())),qUtf8Printable(dialog->objectName()+" "+button->text()));
                }
                dialog->hide(); delete dialog;
            }
        }
        QCOMPARE(platform->writes,0); UiTheme::setPreferences("system",100);
    }
    void quietDefaultsKeepErrorsDraftsAndHelp() {
        QTemporaryDir dir; auto platform=std::make_shared<ReviewPlatform>();
        AppController controller(dir.path(),true,nullptr,platform); QSignalSpy initialized(&controller,&AppController::initialized),operations(&controller,&AppController::operationFinished);
        controller.initialize(); QTRY_COMPARE(initialized.size(),1); MainWindow window(&controller); window.show(); QCoreApplication::processEvents();
        auto* message=window.findChild<QLabel*>("operationMessage"); auto* details=window.findChild<QToolButton*>("statusDetails");
        // K5：控制卡不再随订阅出现/消失——没有订阅时三行显示「尚未连接 / 规则模式 / 尚未测试」，
        // 空态由这三行自己承担，不再整卡替换。
        QVERIFY(message->text().isEmpty()); QVERIFY(!details->isVisible()); QVERIFY(banapig::test::requireChild<QFrame>(&window,"homeControlCard")->isVisible());
        QCOMPARE(banapig::test::requireChild<QLabel>(&window,"homeTakeoverStatus")->text(),QString("未开启系统代理"));
        window.setPage(6); QVERIFY(banapig::test::openRuntimeSettings(window)); auto* port=window.findChild<QSpinBox*>("mixedPort"); QVERIFY(!DialogDraftGuard::hasDrafts(&window));
        port->setValue(port->value()+1); QVERIFY(DialogDraftGuard::hasDrafts(&window));
        const auto geometry=window.centralWidget()->geometry();
        controller.operationStarted(Result::notice("正在导入…")); QVERIFY(details->isVisible());
        const QString error="配置校验失败 · "+QString(1024,QChar(0x6d4b)); banapig::test::deliverReceiptFixture(controller,false,error);
        auto* alarm=banapig::test::requireChild<QLabel>(&window,"operationAlarm");
        QCOMPARE(alarm->toolTip(),error); QVERIFY(alarm->isVisible()); QVERIFY(message->text().isEmpty());
        window.setPage(5); QCoreApplication::processEvents(); QCOMPARE(alarm->toolTip(),error); QVERIFY(alarm->isVisible());
        banapig::test::deliverReceiptFixture(controller,true,"已完成"); QTRY_VERIFY_WITH_TIMEOUT(message->text().isEmpty(),4500); QVERIFY(!details->isVisible()); QCOMPARE(window.centralWidget()->geometry(),geometry);
        window.setPage(6); QVERIFY(DialogDraftGuard::hasDrafts(&window));
        auto* dialog=new ProtocolSettingsDialog(&controller,&window); dialog->show(); QCoreApplication::processEvents();
        // A simple association row explains the action at its control, without a tutorial panel.
        QVERIFY(!dialog->findChild<QToolButton*>("contextHelp"));const int before=operations.size();
        auto* enable=dialog->findChild<QPushButton*>("enableUrlProtocol");QVERIFY(enable);
        QVERIFY(enable->toolTip().contains("确认后才下载"));QVERIFY(!dialog->findChild<QLabel*>("contextExplanation"));
        dialog->hide();delete dialog;QCOMPARE(operations.size(),before);QCOMPARE(platform->writes,0);
    }
    void semanticContentSurfacesStayConsistent() {
        QTemporaryDir dir;auto platform=std::make_shared<ReviewPlatform>();AppController controller(dir.path(),true,nullptr,platform);
        QSignalSpy initialized(&controller,&AppController::initialized);controller.initialize();QTRY_COMPARE(initialized.size(),1);
        MainWindow window(&controller);window.show();window.navigate(Route{ViewIds::Settings});
        for(const auto& theme:{QString("light"),QString("dark")}) {
            UiTheme::setPreferences(theme,100);QCoreApplication::processEvents();
            const QColor canvas(UiTheme::Window),sidebar(UiTheme::Sidebar),surface(UiTheme::Surface);
            if(theme=="light"){QVERIFY(canvas.lightness()<sidebar.lightness());QVERIFY(sidebar.lightness()<surface.lightness());}
            else {QVERIFY(canvas.lightness()<surface.lightness());}
            auto* directory=window.findChild<QWidget*>("settingsDirectory");int compared=0;
            for(auto* card:directory->findChildren<QFrame*>()) {
                if(card->property("surfaceRole").toString()!="card"&&card->objectName()!="prototypeGroup"&&card->objectName()!="settingsGroup")continue;
                if(!card->isVisible()||card->width()<UiTheme::MinimumTarget||card->height()<UiTheme::MinimumTarget)continue;
                const auto image=card->grab().toImage();const auto actual=image.pixelColor(image.width()/2,qRound(UiTheme::Spacing1*image.devicePixelRatio()));
                QCOMPARE(actual,surface);++compared;
            }
            QVERIFY(compared>=6);save(&window,"settings-surfaces-"+theme);
        }
        UiTheme::setPreferences("system",100);
    }
    void taskEntryPointsAndSettingsStayCoherent() {
        QTemporaryDir dir; auto platform=std::make_shared<ReviewPlatform>(); AppController controller(dir.path(),true,nullptr,platform);
        QSignalSpy initialized(&controller,&AppController::initialized),operations(&controller,&AppController::operationFinished); controller.initialize(); QTRY_COMPARE(initialized.size(),1);
        MainWindow window(&controller); window.show();
        window.navigate(Route{ViewIds::Settings});
        for(const auto* control:{"appearancePreference","textScalePreference"}) {
            auto* combo=window.findChild<QComboBox*>(control);QVERIFY(combo);QVERIFY(combo->isHidden());
        }
        QVERIFY(!window.findChild<QPushButton*>("settingsStartupRow"));
        QVERIFY(banapig::test::requireChild<QCheckBox>( &window,"silentStart")->isVisible()); QCoreApplication::processEvents();
        for(const auto* control:{"appearancePreference","textScalePreference"})QVERIFY(!window.findChild<QComboBox*>(control)->isVisible());
        save(&window,"settings-startup-no-floating-controls");
        window.navigate(Route{ViewIds::Overview});
        auto* settingsNav=banapig::test::requireChild<QToolButton>(&window,"sidebarSettings");
        QVERIFY(!window.findChild<QTabBar*>("sectionNavigation"));
        const int homePage=0, profilesPage=1, rulesPage=3, logsPage=5;
        QCOMPARE(banapig::test::requireChild<QLabel>(&window,"overviewProxyEndpoint")->text(),QString("监听状态待确认"));
        QCOMPARE(banapig::test::requireChild<QLabel>(&window,"overviewTunnelProfile")->text(),QString("还没有配置"));
        auto* overview=window.findChild<QWidget*>("workspaceOverview");
        QVERIFY(!overview->findChild<QLabel*>("overviewDirectStatus"));
        QVERIFY(banapig::test::requireChild<QFrame>(&window,"overviewTrafficPanel")->toolTip().contains("直连"));
        save(&window,"overview-empty");
        auto* homeScroll=window.findChild<QScrollArea*>("homeScroll");
        auto* runCard=window.findChild<QWidget*>("homeControlCard");
        QVERIFY(homeScroll&&runCard);
        window.navigate(workspaceRoute(WorkspaceArea::Proxy,WorkspacePage::Run));
        QTRY_VERIFY(runCard->isVisible());
        QTRY_COMPARE(runCard->mapTo(homeScroll->viewport(),QPoint()).y(),0);
        auto* local=runCard->findChild<QWidget*>("mihomoHomeSection");
        auto* localStatus=runCard->findChild<QLabel*>("localProxyStatus");
        QVERIFY(localStatus&&!localStatus->isVisible());
        auto* runtimeBar=banapig::test::requireChild<QWidget>(runCard,"connectionRuntimeBar");
        auto* emptyImport=banapig::test::requireChild<QPushButton>(runtimeBar,"homeSetupAction");
        QVERIFY(!local->isVisible());
        QVERIFY(emptyImport->isVisible()&&emptyImport->menu());
        QVERIFY(!banapig::test::requireChild<QWidget>(&window,"homeRouteRow")->isVisible());
        save(&window,"proxy-no-config");
        // 2026-11-30：节点信息在运行页内，不再有独立节点页；无配置时运行页给出唯一的导入空态。
        window.navigate(workspaceRoute(WorkspaceArea::Proxy,WorkspacePage::Members));
        QCoreApplication::processEvents();
        QCOMPARE(window.currentRoute().view,int(ViewIds::Home));
        QVERIFY(runCard->isVisible());
        QVERIFY(!window.findChild<QWidget*>("proxyNodesPage"));
        QVERIFY(!banapig::test::requireChild<QWidget>(&window,"nodeSection")->isVisible());
        auto* runEmpty=window.findChild<QWidget*>("prototypeHomeEmpty");
        QVERIFY(runEmpty&&runEmpty->isVisible());
        save(&window,"proxy-run-no-config");
        auto* setupAction=banapig::test::requireChild<QPushButton>(&window,"homeSetupAction");
        QVERIFY(setupAction->isVisible());
        QCOMPARE(setupAction->text(),QString("导入配置"));
        QVERIFY(setupAction->menu());
        setupAction->menu()->actions().first()->trigger();
        QCOMPARE(window.currentRoute().view,int(ViewIds::Profiles));
        QTRY_VERIFY(banapig::test::requireChild<QLineEdit>(&window,"proxyProfileImportInput")->isVisible());
        window.navigate(workspaceRoute(WorkspaceArea::Proxy,WorkspacePage::Members));
        QCoreApplication::processEvents();
        QVERIFY(runCard->isVisible());
        QCOMPARE(window.currentRoute().area,WorkspaceArea::Proxy);
        // 旧成员路由归一化到运行页；旧整数 2（节点入口）同样落到运行页。
        QCOMPARE(window.currentRoute().view,int(ViewIds::Home));
        QCOMPARE(window.currentRoute().anchor,HomeAnchor::Control);
        window.setPage(2);
        QCOMPARE(window.currentRoute().view,int(ViewIds::Home));
        QCOMPARE(window.currentRoute().anchor,HomeAnchor::Control);
        // W3：连接/网站测试/日志三个独立页的空态都贴着视口顶部（流量面板改由总览承载）。
        window.navigate(Route{ViewIds::ProxyConnections,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Proxy});
        auto* table=window.findChild<QTableView*>("connectionsTable");
        auto* connectionReason=table->findChild<QLabel*>("emptyState");
        QTRY_VERIFY(connectionReason->isVisible()&&connectionReason->y()<=16);
        window.navigate(Route{ViewIds::ProxyTests,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Proxy});
        auto* testReason=window.findChild<QLabel*>("websiteSetupReason");
        QVERIFY(testReason->isVisible()&&testReason->alignment().testFlag(Qt::AlignLeft));
        window.navigate(workspaceRoute(WorkspaceArea::Proxy,WorkspacePage::Logs));
        auto* logReason=window.findChild<QLabel*>("logEmptyState");
        QTRY_VERIFY(logReason->isVisible()&&logReason->y()<=16);
        save(&window,"proxy-logs-empty");
        // 清空是独立空态：仍贴视口顶部，新行到达后立即让位给正文。
        auto* clearLogs=window.findChild<QAction*>("clearLogView"); QVERIFY(clearLogs);
        clearLogs->trigger();
        QTRY_VERIFY(logReason->isVisible()&&logReason->text().contains("视图已清空")&&logReason->y()<=16);
        controller.diagnostics()->append("core","appearance-after-clear");
        QTRY_VERIFY(!logReason->isVisible());
        // 隧道页同一契约：未连接空态贴顶，不靠空白面板表达状态。
        window.navigate(workspaceRoute(WorkspaceArea::Tunnel,WorkspacePage::Logs));
        auto* tunnelReason=window.findChild<QLabel*>("tunnelLogEmptyState");
        QTRY_VERIFY(tunnelReason->isVisible()&&tunnelReason->text().contains("暂无日志")&&tunnelReason->y()<=16);
        // 配置不再是独立一级入口：代理配置由工作区页面项进入。
        window.navigate(workspaceRoute(WorkspaceArea::Proxy,WorkspacePage::Run));
        auto* profilesPageButton=window.findChild<QToolButton*>("workspaceProfiles"); QVERIFY(profilesPageButton);
        profilesPageButton->click(); QCOMPARE(window.currentRoute().view,int(ViewIds::ProxyProfiles)); QCOMPARE(window.page(),profilesPage);
        window.setPage(rulesPage); QCOMPARE(window.currentRoute().view,int(ViewIds::Rules));
        // W3：流量键落到总览（W4 接图表）；日志键落到代理日志页。
        window.navigate(workspaceRoute(WorkspaceArea::Proxy,WorkspacePage::Traffic));
        QCOMPARE(window.currentRoute().view,int(ViewIds::Overview));
        window.setPage(logsPage); QCOMPARE(window.currentRoute().view,int(ViewIds::ProxyLogs)); QCOMPARE(window.currentRoute().area,WorkspaceArea::Proxy);
        settingsNav->click();
        auto* settingsDialog=banapig::test::requireChild<QDialog>(&window,"settingsWindow");
        QVERIFY(settingsDialog->isVisible());
        QCOMPARE(window.currentRoute().view,int(ViewIds::ProxyLogs));
        QCOMPARE(window.page(),logsPage);
        settingsDialog->reject();
        banapig::test::requireChild<QToolButton>(&window,"workspaceRun")->click(); QCOMPARE(window.page(),homePage); QVERIFY(!settingsNav->isChecked()); window.navigate(Route{ViewIds::Home});
        auto* homeNav=banapig::test::requireChild<QToolButton>(&window,"workspaceRun");
        homeNav->setFocus(Qt::TabFocusReason);
        QTest::keyClick(homeNav,Qt::Key_Space);
        QCOMPARE(window.currentRoute().view,int(ViewIds::Home));
        // 首页空态由节点区引导；连接页按缺失条件只给一处空态动作。
        QVERIFY(!window.findChild<QPushButton*>("homeNextStep")); QCOMPARE(banapig::test::requireChild<QLabel>(&window,"homeTakeoverStatus")->text(),QString("未开启系统代理"));
        // K5：抽屉与代理总开关按钮都已删除，首屏的代理入口就是控制区第一行的行尾开关。
        QVERIFY(!window.findChild<QPushButton*>("homeProxySwitch"));
        // 工作区模型：代理运行页用 proxyWorkspaceToggle 承担接管开关，legacy systemProxy 只在旧全局形态出现。
        // 无配置时由空态提供唯一导入动作。
        QVERIFY(!banapig::test::requireChild<QPushButton>(&window,"mihomoLocalHomeToggle")->isVisible());
        QVERIFY(banapig::test::requireChild<QPushButton>(&window,"homeSetupAction")->isVisible());
        // No configuration: the contextual empty-state action is the sole
        // import entry; the global + appears once there is content to browse.
        QVERIFY(!banapig::test::requireChild<QToolButton>(&window,"toolbarAdd")->isVisible());
        auto* homeEmpty=window.findChild<QWidget*>("prototypeHomeEmpty"); QVERIFY(homeEmpty&&homeEmpty->isVisible());
        window.setPage(3); QVERIFY(banapig::test::requireChild<QWidget>(&window,"rulesNoProfile")->isVisible());
        QVERIFY(!banapig::test::requireChild<QWidget>(&window,"rulesReadOnlySurface")->isVisible());
        banapig::test::requireChild<QPushButton>(&window,"rulesImportProfile")->click();
        QCOMPARE(window.currentRoute().view,int(ViewIds::Profiles));
        auto* quickImport=window.findChild<QLineEdit*>("proxyProfileImportInput"); QTRY_VERIFY(quickImport->isVisible());
        QVERIFY(!window.findChild<ImportDialog*>());
        window.navigate(Route{ViewIds::Home});
        auto* homeSetup=homeEmpty->findChild<QPushButton*>(); QVERIFY(homeSetup&&homeSetup->menu()); homeSetup->menu()->actions().first()->trigger(); QTRY_VERIFY(quickImport->isVisible()); QVERIFY(!window.findChild<ImportDialog*>()); QCOMPARE(operations.size(),0); QVERIFY(!banapig::test::requireChild<QAction>(&window,"nodePreferences")->isEnabled()); QVERIFY(!banapig::test::requireChild<QPushButton>(&window,"ruleProviders")->isEnabled());
        auto& state=const_cast<AppState&>(controller.state()); state.busy=true; controller.stateChanged(); QVERIFY(!banapig::test::requireChild<QAction>(&window,"exportDiagnostics")->isEnabled()); state.busy=false; controller.stateChanged(); QVERIFY(banapig::test::requireChild<QAction>(&window,"exportDiagnostics")->isEnabled());
        // 无配置时连接页从同一空态动作进入配置，不再重复显示顶端跳转按钮。
        QVERIFY(!window.findChild<QPushButton*>("nodeNextStep"));
        window.setPage(4); QVERIFY(!window.findChild<QPushButton*>("connectionNextStep"));
        auto* connectionEmpty=banapig::test::requireChild<QTableView>(&window,"connectionsTable")->viewport()->findChild<QPushButton*>("emptyStateAction");
        QVERIFY(connectionEmpty&&connectionEmpty->isVisible()); QCOMPARE(connectionEmpty->text(),QString("导入配置"));
        QVERIFY(connectionEmpty->property("primary").toBool());
        connectionEmpty->click(); QCOMPARE(window.page(),1);
        window.setPage(7); auto* websiteNext=window.findChild<QPushButton*>("websiteNextStep"); QVERIFY(websiteNext->isVisible()); QCOMPARE(websiteNext->text(),QString("导入配置")); QVERIFY(websiteNext->property("primary").toBool()); websiteNext->click(); QCOMPARE(window.page(),1);
          // A running core can be unready while its API is being confirmed. Do not offer a second start.
          state.activeProfile="pending-profile"; state.core=CoreState::Running; state.ready=false; controller.stateChanged();
          window.setPage(7); QVERIFY(!websiteNext->isVisible()); QVERIFY(!banapig::test::requireChild<QLabel>(&window,"websiteProgress")->text().contains("正在准备测试"));QVERIFY(!window.findChild<QPushButton*>("websiteStartCore")); // 未请求测试，不伪造准备进度
          window.setPage(4); QVERIFY(!connectionEmpty->isVisible());
          state.core=CoreState::Stopped; controller.stateChanged();
          window.setPage(7); QVERIFY(!websiteNext->isVisible());
          window.setPage(4); QVERIFY(!connectionEmpty->isVisible());
          state.activeProfile.clear(); controller.stateChanged();
        // K8：设置没有分类页签，三组同屏；这里改端口再「放弃修改」，验证动作条出现与回滚。
        window.setPage(6); QVERIFY(banapig::test::openRuntimeSettings(window)); auto* port=window.findChild<QSpinBox*>("mixedPort"); const int original=port->value();
        auto* search=window.findChild<QLineEdit*>("settingsSearch"); search->setText("本地端口"); QTest::keyClick(search,Qt::Key_Return); QCoreApplication::processEvents(); QVERIFY(port->isVisible()); QCOMPARE(port->value(),original);
        QVERIFY(search->isVisible());
        search->setText("WebDAV"); QTest::keyClick(search,Qt::Key_Return);
        auto* webdav=window.findChild<QWidget*>("settingsRemoteBackupPlan");
        QVERIFY(webdav && webdav->isVisible());
        QCOMPARE(port->value(),original);
        for (auto* back:window.findChildren<QPushButton*>("taskBack")) if (back->isVisible()) { back->click(); break; }
        QVERIFY(search->isVisible());
        banapig::test::requireChild<QDialog>(&window,"runtimeSettingsDialog")->reject();
        QTRY_VERIFY(window.findChildren<ProfileTaskWindow*>().isEmpty());
        search->setText("DNS"); QTest::keyClick(search,Qt::Key_Return); QCOMPARE(window.page(),6);
        QVERIFY(banapig::test::requireChild<QWidget>( &window,"settingsDnsSection")->isVisible());
        QVERIFY(!window.findChild<QDialog*>("dnsDialog"));
        QVERIFY(!window.findChild<QPushButton*>("configureDns")); QVERIFY(!window.findChild<QPushButton*>("openOutboundFromSettings")); QVERIFY(!window.findChild<QPushButton*>("proxyManagement"));
        // K7：远程和本地使用同一张卡片网格；卡片激活配置，就近菜单进入内容工作区。
        Profile first; first.id=newId(); first.name="订阅甲"; first.sourceType="url"; first.source="https://example.test/a"; first.candidate=newId(); Profile second=first; second.id=newId(); second.name="订阅乙"; const_cast<QVector<Profile>&>(controller.profiles())={first,second}; controller.profilesChanged();
        window.navigate(workspaceRoute(WorkspaceArea::Proxy,WorkspacePage::Members));
        QCoreApplication::processEvents();
        QVERIFY(runCard->isVisible());
        auto* chooseAction=banapig::test::requireChild<QPushButton>(&window,"mihomoLocalHomeToggle");
        QVERIFY(chooseAction->isVisible());
        QCOMPARE(chooseAction->text(),QString("选择配置"));
        chooseAction->click();
        QCOMPARE(window.currentRoute().view,int(ViewIds::Profiles));
        auto* cards=window.findChild<QListView*>("proxyProfileList"); QVERIFY(cards);
        QTRY_COMPARE(cards->model()->rowCount(),2);
        QTest::mouseClick(qobject_cast<ProfileCardWidget*>(cards->indexWidget(cards->model()->index(0,0)))->button(ProfileCardWidget::Action::Menu),Qt::LeftButton);
        auto* cardMenu=window.findChild<QMenu*>("profileContextMenu"); QVERIFY(cardMenu);
        cardMenu->hide(); cardMenu->actions().first()->trigger(); QCoreApplication::processEvents();
        const auto workspaces=window.findChildren<QWidget*>("taskWorkspace");
        QVERIFY(std::any_of(workspaces.cbegin(),workspaces.cend(),[](auto* workspace) { return workspace->isVisible(); }));
        QPointer<ProfileTaskWindow> task=window.findChild<ProfileTaskWindow*>();QVERIFY(task);task->close();QTRY_VERIFY(task.isNull());
        window.navigate(Route{ViewIds::ProxyProfiles}); QTRY_VERIFY(quickImport->isVisible()); banapig::test::requireChild<QPushButton>(&window,"importSubscription")->click(); QTRY_VERIFY(window.findChild<ImportDialog*>()); auto* import=window.findChild<ImportDialog*>();
        QVERIFY(import->isWindow()); QVERIFY(import->isVisible()); QVERIFY(quickImport->isVisible());
        QVERIFY(cards->isVisible()); QCOMPARE(import->parentWidget(),static_cast<QWidget*>(&window));
        QVERIFY(window.isAncestorOf(quickImport));
        QVERIFY(window.findChildren<ProfileTaskWindow*>().isEmpty());
        auto* submit=banapig::test::requireChild<QPushButton>(import,"importSubmit");
        QVERIFY(import->rect().contains(submit->mapTo(import,QPoint(0,0))));
        const auto originalSize=window.size();
        window.resize(window.minimumSize()); QCoreApplication::processEvents();
        QVERIFY(cards->height()>UiTheme::MinimumTarget);
        QVERIFY(import->layout()->contentsMargins().left()>0);
        QTRY_VERIFY(cards->viewport()->rect().contains(cards->visualRect(cards->model()->index(0,0))));
        QVERIFY(import->rect().contains(submit->mapTo(import,submit->rect().bottomRight())));
        save(&window,"proxy-inline-import-minimum");
        window.resize(1400,900); QCoreApplication::processEvents(); save(&window,"proxy-inline-import-wide");
        auto* source=banapig::test::requireChild<QLineEdit>(import,"subscriptionUrl");
        source->setText("https://example.test/retained-draft");
        window.navigate(Route{ViewIds::Overview}); window.navigate(Route{ViewIds::ProxyProfiles});
        QVERIFY(import->isVisible()); QCOMPARE(source->text(),QString("https://example.test/retained-draft"));
        window.resize(originalSize);
        Profile added=first; added.id=newId(); added.name="新增订阅"; const_cast<QVector<Profile>&>(controller.profiles()).append(added); controller.profilesChanged(); import->done(QDialog::Accepted); QCOMPARE(window.page(),1);
        QTRY_VERIFY(!window.findChild<ImportDialog*>()); QTRY_VERIFY(quickImport->isVisible());
        banapig::test::requireChild<QPushButton>(&window,"importSubscription")->click();
        auto* cancelled=window.findChild<ImportDialog*>(); QVERIFY(cancelled); cancelled->reject();
        QTRY_VERIFY(!window.findChild<ImportDialog*>()); QTRY_VERIFY(quickImport->isVisible());
        QCOMPARE(window.page(),1);
        QCOMPARE(operations.size(),0); QCOMPARE(platform->writes,0);
    }
    void ruleListAndHomeSelectionRequireExplicitApply() {
        QTemporaryDir dir; auto platform=std::make_shared<ReviewPlatform>(); ProfileStore store(dir.path(),platform); QVERIFY(store.load().result.ok);
        Settings settings; settings.startCore=false; settings.desiredProxy=false; Profile profile; profile.id=newId(); profile.name="任务测试"; profile.sourceType="file";
        auto prepared=store.prepare(profile,"proxies: [{name: Node A, type: http, server: 127.0.0.1, port: 1080}, {name: Node B, type: http, server: 127.0.0.1, port: 1081}]\nproxy-groups: [{name: Test, type: select, proxies: [Node A, Node B]}]\nrules: ['MATCH,Test']\n",settings,19090,QString(64,'a')); QVERIFY(prepared.result.ok); prepared.profile.active=prepared.profile.candidate; settings.activeProfile=profile.id; prepared.profile.customRules={"DOMAIN-SUFFIX,old.example,DIRECT"}; QVERIFY(store.save(settings,{prepared.profile}).ok);
        AppController controller(dir.path(),true,nullptr,platform); QSignalSpy initialized(&controller,&AppController::initialized),operations(&controller,&AppController::operationFinished); controller.initialize(); QTRY_COMPARE(initialized.size(),1);
        auto& state=const_cast<AppState&>(controller.state()); state.core=CoreState::Running; state.ready=true; state.activeProfile=profile.id; state.mode="rule";
        QJsonObject proxies{{"Test",QJsonObject{{"type","Selector"},{"all",QJsonArray{"Node A","Node B"}},{"now","Node A"}}},{"Node A",QJsonObject{{"type","Http"}}},{"Node B",QJsonObject{{"type","Http"}}}}; const_cast<QJsonObject&>(controller.proxies())=proxies;
        MockHttp api; QVERIFY(listenIsolated(api)); int writes=0; api.handler=[&](const QByteArray& request) { if (request.startsWith("PUT /proxies/")) { ++writes; auto group=proxies["Test"].toObject(); group["now"]=QJsonDocument::fromJson(request.mid(request.indexOf("\r\n\r\n")+4)).object().value("name"); proxies["Test"]=group; } if (request.startsWith("GET /proxies/Test ")) return HttpResponse{200,QJsonDocument(proxies["Test"].toObject()).toJson()}; if (request.contains("/proxies")) return HttpResponse{200,QJsonDocument(QJsonObject{{"proxies",proxies}}).toJson()}; return HttpResponse{200,"{}"}; }; controller.findChild<MihomoClient*>()->configure(api.serverPort(),"UI fixture");
        // H3：首页节点区是行列表，单击成员即生效（ADR 0048），没有「切换节点」提交按钮。
        MainWindow window(&controller); window.show(); window.setPage(0);
        auto* rows=window.findChild<QListView*>("nodeList"); QVERIFY(rows); auto* model=rows->model();
        QTRY_VERIFY(model->rowCount()>=3);   // 组头 + Node A + Node B
        int target=-1; for (int row=0;row<model->rowCount();++row) if (model->data(model->index(row,0),Qt::DisplayRole).toString()=="Node B") target=row;
        QVERIFY(target>0); QCOMPARE(writes,0); QCOMPARE(operations.size(),0);
        QCOMPARE(controller.proxies()["Test"].toObject()["now"].toString(),QString("Node A"));
        QTest::mouseClick(rows->viewport(),Qt::LeftButton,{},rows->visualRect(model->index(target,0)).center());
        QTRY_COMPARE(writes,1); QTRY_COMPARE(operations.size(),1); QVERIFY(operations.last()[0].toBool());
        QCOMPARE(controller.proxies()["Test"].toObject()["now"].toString(),QString("Node B"));
        QVERIFY(!window.findChild<QPushButton*>("homeSwitchNode"));
        window.setPage(3); QCoreApplication::processEvents();
        QCOMPARE(window.currentRoute().view,int(ViewIds::Rules));
        auto* tabs=window.findChild<QTabWidget*>("rulesTabs"); QVERIFY(tabs);
        QCOMPARE(tabs->currentIndex(),1);
        QVERIFY(!window.findChild<QPlainTextEdit*>("customRulesEditor"));
        QVERIFY(!window.findChild<QPushButton*>("saveCustomRules"));
        QVERIFY(!window.findChild<QPushButton*>("addCustomRule"));
        QVERIFY(!window.findChild<QPushButton*>("advancedRules"));
        QVERIFY(!window.findChild<QToolButton*>("ruleTextMode"));
        QVERIFY(!window.findChild<QLabel*>("rulesEditHint"));
        // P2.1：只读镜像展示订阅已保存的优先规则；页面不提供任何就地写入。
        tabs->setCurrentIndex(0); QCoreApplication::processEvents();
        auto* list=window.findChild<QTableWidget*>("customRulesList"); QVERIFY(list); QTRY_COMPARE(list->rowCount(),1);
        QCOMPARE(list->item(0,0)->text(),QString("前置"));
        QCOMPARE(list->item(0,1)->text(),QString("域名后缀 · DOMAIN-SUFFIX"));
        QCOMPARE(list->item(0,2)->text(),QString("old.example"));
        QCOMPARE(list->editTriggers(),QAbstractItemView::NoEditTriggers);
        window.setPage(1); window.setPage(3); QCoreApplication::processEvents();
        QCOMPARE(list->rowCount(),1); QCOMPARE(list->item(0,2)->text(),QString("old.example"));
        QCOMPARE(controller.profiles().first().customRules,QStringList{"DOMAIN-SUFFIX,old.example,DIRECT"});
        auto automatic=controller.proxies()["Test"].toObject(); automatic["type"]="URLTest"; automatic["fixed"]=""; const_cast<QJsonObject&>(controller.proxies())["Test"]=automatic; controller.proxiesChanged(); window.setPage(2);
        // 提交条已取消（ADR 0048）：自动组行内没有「切换/固定」按钮，只由 automaticAction 表达固定状态。
        QVERIFY(!window.findChild<QPushButton*>("chooseMember")); auto* restore=window.findChild<QAction*>("automaticAction"); QVERIFY(restore); QVERIFY(!restore->isEnabled()); QCOMPARE(restore->text(),QString("自动选择中"));
        automatic["fixed"]="Node B"; const_cast<QJsonObject&>(controller.proxies())["Test"]=automatic; controller.proxiesChanged(); QVERIFY(restore->isEnabled()); QCOMPARE(restore->text(),QString("恢复自动选择")); QCOMPARE(writes,1); QCOMPARE(platform->writes,0);
    }
    void websiteResponseCardsUseRealFixtureAndButtons() {
        QTemporaryDir dir; MockHttp proxy; QVERIFY(listenIsolated(proxy)); proxy.handler=[](const QByteArray& request) { if (request.startsWith("CONNECT")) { HttpResponse r; r.tunnel=true; return r; } const bool blocked=request.contains("chatgpt.com"),slow=request.contains("netflix.com"); return HttpResponse{blocked?403:204,{},slow?5300:45}; };
        ProfileStore store(dir.path(),createPlatformServices()); QVERIFY(store.load().result.ok); Settings settings; settings.startCore=false; settings.desiredProxy=false; settings.mixedPort=freePort(); settings.corePath=QString(BANAPIG_SOURCE_DIR)+"/cores/mihomo.exe"; QVERIFY(store.save(settings,{}).ok);
        const auto yaml=QString("proxies:\n  - {name: 'JP 日本 测试节点', type: http, server: 127.0.0.1, port: %1}\nproxy-groups:\n  - {name: 默认节点, type: select, proxies: ['JP 日本 测试节点', DIRECT]}\nrules: [\"MATCH,DIRECT\"]\n").arg(proxy.serverPort()).toUtf8(); const auto path=dir.path()+"/source.yaml"; QVERIFY(writeAtomic(path,yaml).ok);
        auto targets=WebsiteTests::defaults(); for (auto& target:targets) target.url.replace("https://","http://");
        AppController controller(dir.path(),true,nullptr,{},targets); QSignalSpy init(&controller,&AppController::initialized),finished(&controller,&AppController::operationFinished),delays(&controller,&AppController::nodeDelay); controller.initialize(); QTRY_COMPARE(init.size(),1); controller.importFile("本地渲染夹具",path); QTRY_COMPARE(finished.size(),1); QVERIFY(finished.last()[0].toBool()); controller.activateProfile(controller.profiles().first().id); QTRY_COMPARE_WITH_TIMEOUT(finished.size(),2,15000); QVERIFY2(finished.last()[0].toBool(),qUtf8Printable(finished.last()[1].toString()));
        MainWindow window(&controller); window.resize(1180,810); window.show(); window.setPage(7); auto* start=window.findChild<QPushButton*>("startWebsiteTests"); QTRY_VERIFY(start->isEnabled()); QVERIFY(!start->icon().isNull()); const auto actionRect=start->geometry(); QTest::mouseClick(start,Qt::LeftButton); QVERIFY(controller.websiteTests()->running()); QVERIFY(!controller.state().busy); QCOMPARE(start->text(),QString("停止测试")); QVERIFY(start->isEnabled()); QCoreApplication::processEvents(); QCOMPARE(start->geometry(),actionRect);
        UiTheme::applyAppearance(Qt::ColorScheme::Dark); QVERIFY(controller.websiteTests()->running()); QVERIFY(!controller.state().busy);
        QTRY_VERIFY_WITH_TIMEOUT(!controller.websiteTests()->running(),8000); QCOMPARE(controller.websiteTests()->result("chatgpt").status,WebsiteResult::Responded); QCOMPARE(controller.websiteTests()->result("netflix").status,WebsiteResult::Failed); QCOMPARE(delays.size(),0); QVERIFY(!banapig::test::requireChild<QLabel>(&window,"lastWebsiteTest")->text().isEmpty());
        for (const auto scheme:{Qt::ColorScheme::Light,Qt::ColorScheme::Dark}) { UiTheme::applyAppearance(scheme); QCoreApplication::processEvents(); save(&window,scheme==Qt::ColorScheme::Dark?"website-results-dark":"website-results-light"); }
        QPushButton* single=nullptr; for (auto* button:window.findChildren<QPushButton*>("testWebsite")) if (button->property("targetId").toString()=="google") single=button; QVERIFY(single); const auto other=controller.websiteTests()->result("github").measured; QTest::mouseClick(single,Qt::LeftButton); QTRY_VERIFY(!controller.websiteTests()->running()); QCOMPARE(controller.websiteTests()->result("github").measured,other);
        QTest::mouseClick(window.findChild<QPushButton*>("clearWebsiteTests"),Qt::LeftButton); QVERIFY(controller.websiteTests()->node().isEmpty());
        window.setPage(0);
        // K2：路由方式改为整行点击弹出浮层菜单，行内不再有分段按钮；键盘焦点样式用行本身验证。
        QPushButton* mode=window.findChild<QPushButton*>("homeRouteRow"); QVERIFY(mode && mode->isEnabled());
        mode->clearFocus(); mode->setFocus(Qt::MouseFocusReason); QCoreApplication::processEvents(); const auto mouse=mode->grab().toImage(); mode->clearFocus(); banapig::test::keyboardFocus(mode); QCoreApplication::processEvents(); QVERIFY(mode->property("keyboardFocus").toBool()); QVERIFY(mode->grab().toImage()!=mouse);
        QSignalSpy exit(&controller,&AppController::exitReady); controller.requestExit(); QTRY_COMPARE(exit.size(),1);
    }
};
QTEST_MAIN(AppearanceTests)
#include "AppearanceTests.moc"
