#include "SidebarLayout.h"
#include "UiTheme.h"
namespace banapig {
SidebarLayout SidebarLayout::forHeight(int height,bool collapsed){
    namespace s=design::ShadowrocketStyle;
    const bool compact=height<s::sidebarCompactBelow;
    return {compact?s::sidebarCompactRowHeight:s::navigationRowHeight,
        compact?UiTheme::SpacingHairline:UiTheme::Spacing1,
        compact?UiTheme::Spacing2:UiTheme::Spacing3,
        compact?UiTheme::Spacing2:UiTheme::Spacing4,
        compact?UiTheme::Spacing2:UiTheme::Spacing3,
        collapsed?(compact?UiTheme::ControlHeight:s::sidebarCollapsedBrandHeight):s::sidebarBrandHeight,
        collapsed&&compact};
}
}
