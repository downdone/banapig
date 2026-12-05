#include "SettingsIcon.h"
#include "UiTheme.h"
#include <QEvent>
namespace banapig {
SettingsIcon::SettingsIcon(UiIcons::Glyph glyph,QWidget* parent):QLabel(parent),glyph_(glyph){
    setObjectName("settingIcon");setFixedSize(design::ShadowrocketStyle::icons.large,design::ShadowrocketStyle::icons.large);
    setAlignment(Qt::AlignCenter);setAttribute(Qt::WA_TransparentForMouseEvents);refresh();
    connect(UiTheme::notifier(),&UiTheme::AppearanceNotifier::changed,this,[this]{refresh();});
}
void SettingsIcon::useDirectorySlot(){setFixedSize(design::ShadowrocketStyle::iconTileSize,design::ShadowrocketStyle::iconTileSize);}
void SettingsIcon::setCategory(UiIcons::Glyph glyph,UiIcons::BadgeTone tone){glyph_=glyph;tone_=tone;category_=true;useDirectorySlot();setProperty("categoryBadge",true);refresh();}
void SettingsIcon::refresh(){
    const int size=category_?design::ShadowrocketStyle::iconTileSize:design::ShadowrocketStyle::icons.body;
    setPixmap((category_?UiIcons::badge(glyph_,tone_):UiIcons::icon(glyph_,UiTheme::Secondary)).pixmap(size,size,isEnabled()?QIcon::Normal:QIcon::Disabled));
}
bool SettingsIcon::event(QEvent* event){const auto handled=QLabel::event(event);if(event->type()==QEvent::EnabledChange)refresh();return handled;}
}
