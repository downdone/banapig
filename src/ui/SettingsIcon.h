#pragma once
#include <QLabel>
#include "UiIcons.h"
namespace banapig {
// Both row families use this renderer; category colors never encode live health.
class SettingsIcon final:public QLabel {
public:
    explicit SettingsIcon(UiIcons::Glyph glyph,QWidget* parent=nullptr);
    void setCategory(UiIcons::Glyph glyph,UiIcons::BadgeTone tone);
    void useDirectorySlot();
    UiIcons::Glyph glyph()const{return glyph_;}
private:
    bool event(QEvent* event)override;
    void refresh();
    UiIcons::Glyph glyph_;UiIcons::BadgeTone tone_=UiIcons::BadgeTone::Neutral;bool category_=false;
};
}
