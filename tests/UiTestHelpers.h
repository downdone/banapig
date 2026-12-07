#pragma once
#include <QTest>
#include <QWidget>
#include "domain/Types.h"

namespace banapig::test {
// FocusReason alone is not an input event; model the keyboard epoch before placing test focus.
inline void keyboardFocus(QWidget* widget){QTest::keyClick(widget,Qt::Key_Shift);widget->setFocus(Qt::TabFocusReason);}


// Synthetic receipts follow the production typed/legacy pair; they do not invoke a command.
template<class Controller>
void deliverReceiptFixture(Controller& controller,bool ok,const QString& text,OperationId id=OperationId::Unspecified){
    const auto receipt=ok?Result::notice(text):Result::fail(text);
    controller.operationReceipt(receipt,id);controller.operationFinished(ok,text,id);
}

// 按对象名取子控件，取不到就直接失败并打印名字。
// 直接写 findChild<T>(...)-> 会在控件改名后变成空指针解引用（历史上让测试进程崩溃过），
// 因此新增代码一律走这里；scripts/check_test_wiring.py 用棘轮看守旧写法不再增加。
template <class T>
T* requireChild(QObject* root, const char* name) {
    auto* child = root ? root->findChild<T*>(name) : nullptr;
    if (!child) {
        QTest::qFail(qPrintable(QStringLiteral("缺少子控件：%1").arg(QString::fromUtf8(name))),
                     __FILE__, __LINE__);
    }
    return child;
}

} // namespace banapig::test