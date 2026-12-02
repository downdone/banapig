#include "QtStandardText.h"
#include <QApplication>
#include <QTranslator>
#include <QHash>
#include <QByteArray>
namespace banapig {
namespace {
class StandardText final : public QTranslator {
public:
    using QTranslator::QTranslator;
    bool isEmpty() const override { return false; }
    QString translate(const char* context,const char* source,const char*,int) const override {
        const QByteArray owner(context);
        if(owner!="QLineEdit"&&owner!="QWidgetTextControl"&&owner!="QAbstractSpinBox"&&owner!="QPlatformTheme"&&owner!="QDialogButtonBox")return {};
        static const QHash<QByteArray,QString> words{
            {"&Undo","撤销(&U)"},{"&Redo","重做(&R)"},{"Cu&t","剪切(&T)"},{"&Copy","复制(&C)"},{"&Paste","粘贴(&P)"},
            {"Delete","删除"},{"&Delete","删除(&D)"},{"Select All","全选"},{"&Select All","全选(&A)"},{"Clear","清空"},
            {"Step &up","增加(&U)"},{"Step &down","减少(&D)"},
            {"OK","确定"},{"Cancel","取消"},{"Apply","应用"},{"Close","关闭"},{"Save","保存"},
            {"Open","打开"},{"Reset","重置"},{"Help","帮助"},{"Yes","是"},{"No","否"},
            {"Discard","放弃"},{"Restore Defaults","恢复默认"},{"Save All","全部保存"},
            {"Retry","重试"},{"Abort","中止"},{"Ignore","忽略"},{"Yes to All","全部是"},{"No to All","全部否"}
        };
        return words.value(QByteArray(source));
    }
};
}
void installQtStandardText() {
    if(qApp->property("banapigStandardTextInstalled").toBool())return;
    auto* text=new StandardText(qApp);qApp->installTranslator(text);
    qApp->setProperty("banapigStandardTextInstalled",true);
}
}
