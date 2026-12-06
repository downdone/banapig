#include "LanguagePreferenceRow.h"
#include "PrototypeUi.h"
#include "WidgetStyle.h"
#include <QCoreApplication>
#include <QEvent>
#include <QMenu>

namespace banapig {
namespace {
QString label(const QString& code) {
    if(code=="en")return QCoreApplication::translate("Settings","English");
    if(code=="zh_CN")return QCoreApplication::translate("Settings","Simplified Chinese");
    return QCoreApplication::translate("Settings","Follow system");
}
}
LanguagePreferenceRow* LanguagePreferenceRow::create(QVBoxLayout* rows,Read read,Submit submit) {
    auto* row=PrototypeUi::row(rows,"settingsLanguageRow",{},UiIcons::Glyph::Globe);
    return new LanguagePreferenceRow(row,std::move(read),std::move(submit));
}
LanguagePreferenceRow::LanguagePreferenceRow(PrototypeUi::ActionRow* row,Read read,Submit submit):QObject(row),row_(row),read_(std::move(read)),submit_(std::move(submit)) {
    row_->installEventFilter(this);
    connect(row_,&QPushButton::clicked,this,[this]{
        auto* menu=new QMenu(row_);menu->setObjectName("languagePreferenceMenu");
        connect(menu,&QMenu::aboutToHide,menu,&QObject::deleteLater);
        for(const auto& code:QStringList{"system","en","zh_CN"}){
            auto* action=menu->addAction(label(code));action->setData(code);action->setCheckable(true);action->setChecked(read_().language==code);
            connect(action,&QAction::triggered,this,[this,code]{submit_(code);});
        }
        WidgetStyle::popupMenu(menu,row_->trailingMenuAnchor(),true);
    });refresh();
}
void LanguagePreferenceRow::refresh() {
    const auto state=read_();row_->setTitle(QCoreApplication::translate("Settings","Language"));row_->setValue(label(state.language));row_->setEnabled(state.enabled);
    row_->setProperty("settingSearchName",QCoreApplication::translate("Settings","Language"));
    row_->setProperty("settingSearchTerms","language locale English Chinese");row_->setProperty("settingsEntry","inline");
}
bool LanguagePreferenceRow::eventFilter(QObject* watched,QEvent* event) {
    if(watched==row_&&event->type()==QEvent::LanguageChange)refresh();return QObject::eventFilter(watched,event);
}
}
