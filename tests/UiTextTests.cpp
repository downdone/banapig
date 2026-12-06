#include "ui/UiText.h"
#include "common/Translation.h"
#include <QAction>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSignalSpy>
#include <QtTest>
using namespace banapig;
class UiTextTests final:public QObject {
    Q_OBJECT
private slots:
    void sourcesRefreshWithoutEditingDrafts() {
        auto& languages=Translation::instance();QVERIFY(languages.setLanguage("en"));
        QWidget owner;QLabel label(&owner);QLineEdit draft(&owner);QAction action(&owner);QPushButton button(&owner);
        draft.setText("private-%2-source");QSignalSpy changed(&draft,&QLineEdit::textChanged);
        QVERIFY(UiText::set(&label,"text",localized("RuntimeSettings","Could not save: %1").arg(QString("private-%2-source"))));
        QVERIFY(UiText::set(&draft,"placeholderText",localized("Settings","Port %1").arg(QString("7890"))));
        QVERIFY(UiText::set(&action,"text",localized("QPlatformTheme","Save")));
        QVERIFY(!UiText::set(&draft,"text",localized("QPlatformTheme","Save")));
        QVERIFY(!UiText::set(&draft,"objectName",localized("QPlatformTheme","Save")));
        QVERIFY(UiText::set(&button,"text",localized("QPlatformTheme","Save")));
        QVERIFY(UiText::set(&button,"text",localized("QPlatformTheme","Cancel")));
        QVERIFY(languages.setLanguage("zh_CN"));
        QCOMPARE(label.text(),QString::fromUtf8("未能保存：private-%2-source"));
        QCOMPARE(draft.placeholderText(),QString::fromUtf8("端口 7890"));
        QCOMPARE(action.text(),QString::fromUtf8("保存"));QCOMPARE(button.text(),QString::fromUtf8("取消"));
        QCOMPARE(changed.count(),0);QCOMPARE(draft.text(),QString("private-%2-source"));
        QVERIFY(languages.setLanguage("en"));QCOMPARE(label.text(),QString("Could not save: private-%2-source"));
        QCOMPARE(button.text(),QString("Cancel"));
    }
    void destroyedTargetsAndReentrantReplacementAreSafe() {
        auto& languages=Translation::instance();QVERIFY(languages.setLanguage("en"));
        auto* doomed=new QLabel;QVERIFY(UiText::set(doomed,"text",localized("QPlatformTheme","Save")));delete doomed;
        QAction action;
        QVERIFY(UiText::set(&action,"text",localized("QPlatformTheme","Save")));
        connect(&action,&QAction::changed,&action,[&]{if(action.text()==QString::fromUtf8("保存"))UiText::set(&action,"text",localized("QPlatformTheme","Cancel"));});
        QVERIFY(languages.setLanguage("zh_CN"));QCOMPARE(action.text(),QString::fromUtf8("取消"));
        QVERIFY(languages.setLanguage("en"));QCOMPARE(action.text(),QString("Cancel"));
    }
};
QTEST_MAIN(UiTextTests)
#include "UiTextTests.moc"
