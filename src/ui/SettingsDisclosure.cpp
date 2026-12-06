#include <QCoreApplication>
// CONTRACT owner=ui layer=ui
// invariant: folding preserves the editor and its draft; pending writes keep content visible
// forbidden: destroying drafts on fold or duplicating the editor command/receipt handling
// lifecycle: parent-owned content; synchronous visibility changes on UI thread
// tests: flat_workspace_tests, tun_tests
// spec: docs/design/settings-information-architecture.md
#include "SettingsDisclosure.h"
#include "common/TranslationScope.h"
#include "PrototypeUi.h"
#include "DialogDraftGuard.h"
#include <QDialog>
namespace banapig {
SettingsDisclosure::SettingsDisclosure(const QString& title,UiIcons::Glyph glyph,QWidget* parent):QWidget(parent) {
    setObjectName("settingsDisclosure");setSizePolicy(QSizePolicy::Preferred,QSizePolicy::Maximum);
    auto* layout=new QVBoxLayout(this);layout->setContentsMargins(0,0,0,0);layout->setSpacing(UiTheme::Spacing2);
    header_=new PrototypeUi::ActionRow(title,glyph);header_->setObjectName("settingsDisclosureToggle");
    header_->setCheckable(false);header_->setProperty("firstRow",true);header_->setProperty("lastRow",true);layout->addWidget(header_);
    content_=new QWidget;content_->setObjectName("settingsDisclosureContent");bodyLayout_=new QVBoxLayout(content_);
    bodyLayout_->setContentsMargins(UiTheme::Spacing3,0,UiTheme::Spacing3,UiTheme::Spacing3);bodyLayout_->setSpacing(UiTheme::Spacing3);layout->addWidget(content_);
    connect(header_,&QPushButton::clicked,this,[this]{setExpanded(!isExpanded());});setExpanded(false);
    auto* language=new TranslationScope(this);language->bind(this,[this]{setSummary(summary_);});
}
SettingsDisclosure::SettingsDisclosure(LocalizedText title,UiIcons::Glyph glyph,QWidget* parent):SettingsDisclosure(title.render(),glyph,parent){
    auto* language=new TranslationScope(this);language->bind(this,[this,title=std::move(title)]{setTitle(title.render());});
}
QPushButton* SettingsDisclosure::toggle()const{return header_;}
void SettingsDisclosure::setTitle(const QString& title){header_->setTitle(title);}
bool SettingsDisclosure::isExpanded()const{return !content_->isHidden();}
bool SettingsDisclosure::setExpanded(bool expanded) {
    const bool requested=expanded;
    const bool previous=isExpanded();
    if(!expanded) {
        bool pending=DialogDraftGuard::hasPending(content_);
        // An advanced section shares its nearest dialog's transaction; the
        // guard may live on the editor rather than on the section's children.
        for(auto* owner=parentWidget();owner&&!pending;owner=owner->parentWidget())if(auto* dialog=qobject_cast<QDialog*>(owner)){pending=DialogDraftGuard::hasPending(dialog);break;}
        if(pending)expanded=true;
    }
    // 展开只表达结构，不借用按钮checked状态染色或改变焦点。
    header_->setChevron(expanded?UiIcons::Glyph::ChevronUp:UiIcons::Glyph::ChevronDown);
    content_->setVisible(expanded);setSummary(summary_);
    if(previous!=expanded)emit expandedChanged(expanded);
    return expanded==requested;
}
void SettingsDisclosure::setSummary(const QString& value){summary_=value;header_->setValue(value);header_->setAccessibleDescription((isExpanded()?QCoreApplication::translate("Settings","Expanded"):QCoreApplication::translate("Settings","Collapsed"))+(value.isEmpty()?QString():QString(" · ")+value));}
}
