#pragma once

#include "UiDesignTokens.h"

namespace mlash::design::ShadowrocketStyle {

inline constexpr Geometry geometry{32,28,8,8, 16,12,12,200, 42,32,36,36, 36,36,52,350, 12,2,16,76,4, 64,120, 80,80,300, 360,480,280, 8,6,6};
inline constexpr int narrowSidebarWidth=144;
inline constexpr int minimumSidebarWindowWidth=840;
inline constexpr int fullSidebarWindowWidth=1040;
inline constexpr int collapsedSidebarWidth=60;
inline constexpr int navigationRowHeight=36;
// 光学补偿间距：非 4 网格但属于既有设计值，见 UiDesignTokens.h 的说明。
inline constexpr OpticalSpacing opticalSpacing{1,3,5,6,7,10,35};
inline constexpr Radius radius{4, 8, 12, 16};
inline constexpr Icons icons{14, 16, 18, 22};
inline constexpr StatusMark statusMark{8, 12};
inline constexpr SummaryCard summaryCard{92, 236, 12, 9, 32, 7, 32, 1, 4, 8};
static_assert(geometry.controlHeight==32 && geometry.tableRow==28 && geometry.rowHeight==36 &&
                  geometry.settingRowHeight==36 && geometry.nodeRowHeight==36 && geometry.profileRowHeight==36 &&
                  geometry.topbarHeight==42, "行高阶梯必须为 24/28/32/36/42");
static_assert(icons.small < icons.nav && icons.nav < icons.body && icons.body < icons.large,
              "图标尺寸必须递增");
static_assert(radius.small < radius.control && radius.control < radius.menu &&
              radius.menu < radius.panel, "圆角四档必须严格递增");
inline constexpr Typography typography{10.5,10.5,9, 13,11.5,15,13, 9};
inline constexpr int brandPoints=16;
inline constexpr const char* scheduleFill(bool dark) { return dark ? "#173b29" : "#def3e6"; }

// Daymark DesignTokens colors, mapped to the existing Mlash widget roles.
inline constexpr Colors light{
    "#ffffff","#f3f4f6","#f6f6f8",
    "#1c1c1e","#5d5d66","#989ca5",
    "#d8dae1","#e4e6ed","#0063cf","#dfe9f8",
    "#0055b4","#ffffff","#e9ebf0","#0050a8",
    "#f2f3f6","#dadde4","#004a9e",
    "#236e46","#945000","#b92330","#787883","#f2f3f6","#248a3d"};
inline constexpr Colors dark{
    "#1c1c1e","#171719","#252527",
    "#f2f2f7","#b7b7c2","#6f7580",
    "#3a3a40","#33333a","#83baff","#26496b",
    "#4a9eff","#102038","#34343a","#9cc7ff",
    "#2b2b30","#41414a","#5aa8ff",
    "#83d6aa","#ffc18c","#ff9ca4","#8b8b97","#2b2b30","#32d45a"};
inline constexpr Colors highContrastLight{
    "#ffffff","#f3f4f6","#f6f6f8",
    "#1c1c1e","#484a50","#989ca5",
    "#626772","#9fa5b0","#004ca8","#d9e8ff",
    "#003f88","#ffffff","#e4e6ea","#002f66",
    "#f2f3f6","#d5d8df","#003572",
    "#236e46","#945000","#b92330","#626772","#f2f3f6","#248a3d"};
inline constexpr Colors highContrastDark{
    "#1c1c1e","#171719","#252527",
    "#f2f2f7","#ced2da","#6f7580",
    "#a4afbe","#77808d","#a7ceff","#2f4c72",
    "#7fb6ff","#102038","#3a3a42","#cfe4ff",
    "#2b2b30","#47474f","#8fc0ff",
    "#83d6aa","#ffc18c","#ff9ca4","#a4afbe","#2b2b30","#32d45a"};

constexpr const Colors& colors(bool isDark, bool highContrast) {
    if (highContrast) return isDark ? highContrastDark : highContrastLight;
    return isDark ? dark : light;
}

} // namespace mlash::design::ShadowrocketStyle
