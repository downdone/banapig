// D1 语言往返：WireGuard 默认名只在创建配置时按当前语言生成；
// 既有配置名是用户数据，切换语言或再次进入都不能回译、改写。
// 夹具复用 MainWindow 既有的「粘贴配置 → 预览 / 详情 → 替换」入口与 AppController，
// 不新增产品 API；断言只覆盖稳定事实（名称、控件身份、命令/平台写入计数）。
#include "UiTestHelpers.h"
#include "LanguageRoundTrip.h"
#include "app/AppController.h"
#include "platform/GlobalHotkeys.h"
#include "profile/WebDavClient.h"
#include "common/Translation.h"
#include "platform/PlatformServices.h"
#include "profile/WireGuardStore.h"
#include "ui/MainWindow.h"
#include "ui/ViewIds.h"
#include "ui/WidgetStyle.h"

#include <QCoreApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileInfo>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPointer>
#include <QPushButton>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>
#include <memory>

namespace {
using namespace banapig;

// 与 ConnectionViewTests 相同的平台替身：测试内绝不触碰系统代理/自启动。
class LanguageTestPlatform final : public PlatformServices {
public:
    int writes=0;
    Result readProxy() override { return {true,{},{{"flags",1},{"server",""},{"bypass",""},{"pac",""}}}; }
    Result writeProxy(const QJsonObject&) override { ++writes; return Result::fail("prohibited"); }
    QJsonObject proxyTarget(int) const override { return {}; }
    bool proxyEnabled(const QJsonObject&) const override { return false; }
    Result autoStart(bool,const QString&) override { ++writes; return Result::fail("prohibited"); }
    Result readAutoStart(const QString&) override { return {true,{},{{"enabled",false}}}; }
    Result seal(const QByteArray& in,QByteArray& out) override { out=in; return {}; }
    Result open(const QByteArray& in,QByteArray& out) override { out=in; return {}; }
    Result secureDirectory(const QString& path) override { return QDir().mkpath(path)?Result{}:Result::fail("mkdir"); }
    Result attachChild(qint64) override { return {}; }
    Result ownsTcpPort(qint64,int) override { return {}; }
};

const QByteArray& wireGuardSource() {
    static const QByteArray source=QByteArray("[Interface]\nAddress=10.42.0.2/32\nPrivateKey=")
        +QByteArray(32,'a').toBase64()
        +"\n[Peer]\nPublicKey="+QByteArray(32,'b').toBase64()
        +"\nEndpoint=192.0.2.1:51820\nAllowedIPs=10.42.0.0/16\n";
    return source;
}

struct PastePreview {
    QPointer<QDialog> editor;
    QPointer<QDialog> preview;
    QPointer<QLineEdit> name;
};

// 走产品既有入口：点击给定的粘贴按钮 → 注入配置 → 预览 → 返回预览里的名称控件。
bool openPastePreview(MainWindow& window,QPushButton* entry,PastePreview& flow) {
    if(!entry) return false;
    entry->click();
    if(!QTest::qWaitFor([&] { flow.editor=window.findChild<QDialog*>("wireGuardPaste"); return flow.editor!=nullptr; })) return false;
    auto* draft=flow.editor->findChild<QPlainTextEdit*>();
    if(!draft) return false;
    draft->setPlainText(QString::fromUtf8(wireGuardSource()));
    auto* buttons=flow.editor->findChild<QDialogButtonBox*>();
    if(!buttons||!buttons->button(QDialogButtonBox::Ok)) return false;
    buttons->button(QDialogButtonBox::Ok)->click();
    if(!QTest::qWaitFor([&] { flow.preview=window.findChild<QDialog*>("wireGuardImportPreview"); return flow.preview!=nullptr; })) return false;
    flow.name=flow.preview->findChild<QLineEdit*>();
    if(!flow.name) return false;
    // 等异步解析落地（Save 可用）再读名并关闭，避免取消与回调竞态重开预览。
    auto* previewButtons=flow.preview->findChild<QDialogButtonBox*>();
    auto* save=previewButtons?previewButtons->button(QDialogButtonBox::Save):nullptr;
    return save&&QTest::qWaitFor([&] { return save->isEnabled(); });
}

// 取消预览并关闭编辑器；清空草稿避免草稿守卫拦截测试收尾。
void closePastePreview(MainWindow& window,PastePreview& flow) {
    if(flow.preview) flow.preview->reject();
    if(flow.editor) {
        if(auto* draft=flow.editor->findChild<QPlainTextEdit*>()) draft->clear();
        flow.editor->reject();
    }
    const bool closed=QTest::qWaitFor([&] {
        return !window.findChild<QDialog*>("wireGuardPaste")
            && !window.findChild<QDialog*>("wireGuardImportPreview");
    });
    Q_UNUSED(closed);
    flow=PastePreview{};
}

QPushButton* tunnelPasteEntry(MainWindow& window) {
    return banapig::test::requireChild<QPushButton>(&window,"tunnelProfilePaste");
}

QPushButton* replacePasteEntry(MainWindow& window) {
    return banapig::test::requireChild<QPushButton>(&window,"wireGuardReplacePaste");
}
} // namespace

using namespace banapig;

class WireGuardProfileTests final : public QObject {
    Q_OBJECT
private slots:
    void initTestCase() {
        QVERIFY(Translation::instance().setLanguage("zh_CN"));
        WidgetStyle::install();
    }

    // 新建（粘贴空路径）的默认名等于创建时语言的同一目录项；预览不保存、不写平台。
    void wireGuardNewDefaultNameUsesCreationLanguage() {
        banapig::test::LanguageRoundTrip guard;
        QTemporaryDir data; QVERIFY(data.isValid());
        auto platform=std::make_shared<LanguageTestPlatform>();
        AppController controller(data.path(),true,nullptr,platform);
        QSignalSpy initialized(&controller,&AppController::initialized);
        controller.initialize(false); QTRY_COMPARE(initialized.size(),1);
        MainWindow window(&controller); window.resize(1040,720); window.show();
        window.navigate(Route{ViewIds::TunnelProfiles,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Tunnel});
        QCoreApplication::processEvents();
        QSignalSpy finished(&controller,&AppController::operationFinished);

        QString englishName;
        {
            QVERIFY(Translation::instance().setLanguage("en"));
            PastePreview flow;
            QVERIFY2(openPastePreview(window,tunnelPasteEntry(window),flow),"无法进入新建粘贴预览（en）");
            englishName=flow.name->text();
            QCOMPARE(englishName,QCoreApplication::translate("TunnelProfiles","WireGuard tunnel"));
            QVERIFY(!flow.name->isReadOnly());
            closePastePreview(window,flow);
        }
        {
            QVERIFY(Translation::instance().setLanguage("zh_CN"));
            PastePreview flow;
            QVERIFY2(openPastePreview(window,tunnelPasteEntry(window),flow),"无法进入新建粘贴预览（zh_CN）");
            QCOMPARE(flow.name->text(),QCoreApplication::translate("TunnelProfiles","WireGuard tunnel"));
            // 两种语言的默认名不同，才能证明取的是“创建时语言”而不是固定字面量。
            QVERIFY2(flow.name->text()!=englishName,"默认名没有随创建语言变化");
            closePastePreview(window,flow);
        }
        QCOMPARE(finished.size(),0);
        QVERIFY(controller.wireGuardProfiles().isEmpty());
        QVERIFY(!QFileInfo::exists(data.filePath("wireguard/catalog.dat")));
        QCOMPARE(platform->writes,0);
    }

    // 已保存名称属于创建时用户数据：zh→en→zh 往返及再次进入都原样返回，且不回译。
    void wireGuardExistingNameSurvivesLanguageRoundTrip() {
        banapig::test::LanguageRoundTrip guard;
        QTemporaryDir data; QVERIFY(data.isValid());
        auto platform=std::make_shared<LanguageTestPlatform>();
        QVERIFY(Translation::instance().setLanguage("en"));
        const QString created=QCoreApplication::translate("TunnelProfiles","WireGuard tunnel");
        WireGuardStore store(data.path(),platform);
        const auto saved=store.saveCandidate(created,wireGuardSource());
        QVERIFY2(saved.result.ok,qUtf8Printable(saved.result.error));
        QCOMPARE(saved.profiles.size(),1);
        const auto id=saved.profiles.first().id;

        AppController controller(data.path(),true,nullptr,platform);
        QSignalSpy initialized(&controller,&AppController::initialized);
        controller.initialize(false); QTRY_COMPARE(initialized.size(),1);
        QCOMPARE(controller.wireGuardProfiles().size(),1);
        QCOMPARE(controller.wireGuardProfiles().first().name,created);
        QSignalSpy finished(&controller,&AppController::operationFinished);

        // 既有名称属于创建时用户数据：语言往返只应改变界面语言，不应改写/回译名称。
        for (const auto& language : {QStringLiteral("zh_CN"),QStringLiteral("en"),QStringLiteral("zh_CN")}) {
            QVERIFY2(Translation::instance().setLanguage(language),"语言未生效");
            QCoreApplication::processEvents();
            QCOMPARE(controller.wireGuardProfiles().first().name,created);
            QCOMPARE(controller.wireGuardProfiles().first().id,id);
        }
        QVERIFY(controller.wireGuardProfiles().first().name!=QCoreApplication::translate("TunnelProfiles","WireGuard tunnel"));
        QCOMPARE(finished.size(),0);
        QCOMPARE(platform->writes,0);
    }
};

QTEST_MAIN(WireGuardProfileTests)
#include "WireGuardProfileTests.moc"
