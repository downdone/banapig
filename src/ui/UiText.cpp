// CONTRACT owner=ui layer=ui
// invariant: each presentation property retains only its latest source-bound value
// forbidden: binding editable contents, reverse translation, business commands or model resets
// lifecycle: target-owned bindings die before any later language notification
// tests: ui_text_tests
// spec: docs/adr/0095-qt-internationalization.md
#include "UiText.h"
#include "common/Translation.h"
#include <QAbstractButton>
#include <QAction>
#include <QHash>
#include <QLabel>
#include <QMenu>
#include <QPointer>
#include <QThread>
namespace banapig::UiText {
namespace {
class Bindings final:public QObject {
public:
    explicit Bindings(QObject* target):QObject(target) {
        setObjectName("_banapigTextBindings");
        connect(&Translation::instance(),&Translation::languageChanged,this,[this]{
            const auto snapshot=values;const QPointer<Bindings> alive(this);const QPointer<QObject> target=parent();
            for(auto it=snapshot.cbegin();it!=snapshot.cend();++it){
                if(!alive||!target)return;
                // A setter may synchronously replace this binding; the newer value always wins.
                target->setProperty(it.key().constData(),values.value(it.key()).render());
            }
        });
    }
    QHash<QByteArray,LocalizedText> values;
};
}
bool set(QObject* target,const char* property,LocalizedText value) {
    if(!target||!property)return false;
    Q_ASSERT(target->thread()==QThread::currentThread());
    const QByteArray key(property);
    const bool staticText=key=="text"&&(qobject_cast<QLabel*>(target)||qobject_cast<QAbstractButton*>(target)||qobject_cast<QAction*>(target));
    const bool presentation=staticText||QList<QByteArray>{"windowTitle","title","toolTip","statusTip","whatsThis","accessibleName","accessibleDescription","placeholderText","suffix","prefix"}.contains(key);
    if(!presentation||target->metaObject()->indexOfProperty(property)<0)return false;
    Bindings* bindings=nullptr;
    for(auto* child:target->children())if((bindings=dynamic_cast<Bindings*>(child)))break;
    if(!bindings)bindings=new Bindings(target);
    bindings->values.insert(key,std::move(value));
    return target->setProperty(property,bindings->values.value(key).render());
}
QLabel* label(LocalizedText value,QWidget* parent) {
    auto* result=new QLabel(parent);set(result,"text",std::move(value));return result;
}
QAction* action(QMenu* menu,LocalizedText value){
    auto* result=menu->addAction(QString());set(result,"text",std::move(value));return result;
}
}
