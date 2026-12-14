#pragma once

#include "UiDesignTokens.h"

namespace banapig::design::ShadowrocketStyle {

inline constexpr int pageInset=16;
inline constexpr Geometry geometry{32,28,12,12, pageInset,12,12,168, 44,32,36,36, 36,36,52,350, 12,2,pageInset,76,4, 64,120, 80,80,300, 360,480,280, 8,6,6};
// Visible surfaces are inset inside the accessible target, never by page-specific padding.
inline constexpr int controlVisualHeight=geometry.controlHeight-4;
inline constexpr int controlTextPadding=8;
inline constexpr int menuShortcutGap=12, menuEdgeInset=12;
inline constexpr int switchTrackWidth=46, switchTrackHeight=26, switchKnobSize=20;
// Semantic form widths inherit the global control scale; pages select roles, never private sizes.
inline constexpr int shortFieldWidth=geometry.controlHeight*4;
inline constexpr int mediumFieldWidth=geometry.controlHeight*8;
inline constexpr int formLabelEmCount=7;
inline constexpr int taskColumnMinWidth=geometry.controlHeight*10;
inline constexpr int taskSelectionVisibleRows=6;
inline constexpr int narrowSidebarWidth=136;
inline constexpr int minimumSidebarWindowWidth=840;
inline constexpr int fullSidebarWindowWidth=920, defaultWindowHeight=620;
inline constexpr int collapsedSidebarWidth=56;
inline constexpr int navigationRowHeight=36;
inline constexpr int sidebarCompactBelow=600,sidebarCompactRowHeight=34,sidebarCollapsedBrandHeight=64;
inline constexpr int navigationStatusSize=12;
inline constexpr double navigationStatusHaloOpacity=0.12;
inline constexpr int navigationIconSlot=26,navigationIconGap=8,navigationInset=8,navigationIconSize=20;
inline constexpr double navigationIconStroke=1.5;
inline constexpr int sidebarBrandIcon=24, sidebarSparklineHeight=16;
struct NavigationInk {const char* normal;const char* selected;};
// Palette order follows NavigationTone; functional hue never represents runtime health.
inline constexpr NavigationInk navigationInkLight[]{
    {"#6862b2","#5147a5"},{"#447aa5","#24679d"},{"#8a62a4","#75418f"},
    {"#448779","#257465"},{"#a77a43","#956128"},{"#6c8193","#4d6c85"}};
inline constexpr NavigationInk navigationInkDark[]{
    {"#a69bdf","#c1b4f5"},{"#7faed7","#9bc9f3"},{"#b998d2","#d2b2e8"},
    {"#7cb9a9","#a2d7c7"},{"#d1ad79","#e7c28d"},{"#9baebd","#bfd0df"}};
struct NavigationColors {const char* selection;const char* edge;const char* cool;const char* warm;const char* blush;};
inline constexpr NavigationColors navigationLight{"#e8eef8","#dce5f3","#c6d8ef","#eee3c7","#ead8de"};
inline constexpr NavigationColors navigationDark{"#303c4e","#3a4c65","#334552","#443f34","#413b49"};
inline constexpr int materialWidth=128,materialHeight=256;
inline constexpr double materialLightOpacity=.82,materialDarkOpacity=.9,materialMenuOpacity=.78;
// Navigation/settings compose global primitives; neither page owns private icon or row scales.
inline constexpr int settingsContentMaximumWidth=geometry.controlHeight*30;
inline constexpr int settingsWindowWidth=680, settingsWindowHeight=480, settingsWindowMinimumHeight=420;
inline constexpr int settingsReadingWidth=560, settingsShortReadingWidth=480;
inline constexpr int settingsIconGap=geometry.panelGap*3/4;
inline constexpr int workspaceInset=geometry.panelGap/4;
inline constexpr int workspaceSegmentHeight=geometry.rowHeight;
struct TaskWindowMetrics { int width, minimumWidth, maximumWidth, bodyHeight; };
inline constexpr TaskWindowMetrics messageWindow{440,360,560,240};
inline constexpr TaskWindowMetrics formWindow{480,400,640,360};
inline constexpr TaskWindowMetrics selectionWindow{800,480,960,440};
inline constexpr TaskWindowMetrics listEditorWindow{960,720,1120,480};
inline constexpr TaskWindowMetrics textEditorWindow{960,720,1200,480};
inline constexpr int taskWindowHeader=geometry.controlHeight;
inline constexpr int sidebarTopInset=8, sidebarBrandHeight=36, sidebarBrandGap=8;
inline constexpr int sidebarWorkspaceGap=24, sidebarNavigationGap=12;
// 光学补偿间距：非 4 网格但属于既有设计值，见 UiDesignTokens.h 的说明。
inline constexpr OpticalSpacing opticalSpacing{1,3,5,6,7,10,35};
// QSS 控件尺寸：取值顺序与 ControlMetrics 声明一致，样式表只消费这些 token。
inline constexpr ControlMetrics controlMetrics{20, 8, 24, 18, 64, 44, 37, 35};
inline constexpr Radius radius{4, 8, 12, 16};
// VI §11: semantic strokes and view-box optical details are single-source.
inline constexpr Stroke stroke{1.0,1.7,2.0,0.0};
inline constexpr int iconCorner=2, chartMarkerCorner=1, trayBadgeCorner=6;
inline constexpr double trayOutlineStroke=3.0, traySymbolStroke=4.0;
inline constexpr Icons icons{14, 16, 18, 22};
inline constexpr StatusMark statusMark{8, 12};
inline constexpr ProfileCard profileCard{280,80,60,12,24,58,32};
inline constexpr double profileCardBorder=1.2, profileCardCurrentBorder=stroke.emphasis;
inline constexpr SummaryCard summaryCard{84, 236, 12, 8, 28, 7, 32, 1, 4, 8};
static_assert(geometry.controlHeight==32 && geometry.tableRow==28 && geometry.rowHeight==36 &&
                  geometry.settingRowHeight==36 && geometry.nodeRowHeight==36 && geometry.profileRowHeight==36 &&
                  geometry.topbarHeight==44, "The row-height ladder must be 24/28/32/36/44");
static_assert(icons.small < icons.nav && icons.nav < icons.body && icons.body < icons.large,
              "Icon sizes must increase strictly");
static_assert(radius.small < radius.control && radius.control < radius.menu &&
              radius.menu < radius.panel, "The four radius tiers must increase strictly");
inline constexpr Typography typography{10,10,9, 12,11,16,16, 9};
inline constexpr int emphasisWeightWindows=700, emphasisWeightOther=600;
inline constexpr int brandPoints=16;
inline constexpr int brandWordmarkWidth=318, brandWordmarkHeight=92;
inline constexpr int brandSymbolCompact=32;
inline constexpr int windowCornerRadius=radius.control;
inline constexpr const char* windowEdgeLight="#d1d1cb";
inline constexpr const char* windowEdgeDark="#54544f";
// Banapig VI §10: brand-only accents; never used as health status colors.
struct OverviewColors { const char* proxy; const char* tunnel; const char* cream; const char* blush; };
inline constexpr OverviewColors overviewLight{"#a67400","#b84f77","#fff8e6","#fcf0f0"};
inline constexpr OverviewColors overviewDark{"#efc34a","#f2c4c3","#302b21","#302628"};
inline constexpr const char* scheduleFill(bool dark) { return dark ? "#173b29" : "#def3e6"; }

// Daymark DesignTokens colors, mapped to the existing Banapig widget roles.
// iOS 参考：分组背景/内容面与语义强调分离，文字蓝保留对比度。
inline constexpr int iconTileSize=24;
inline constexpr int iconTileInset=4;
inline constexpr int categoryBadgeRadius=6;
inline constexpr double categoryBadgeStroke=1.5;
inline constexpr const char* categoryBadgeLight[]{"#006cde","#7346c8","#087f83","#62625e"};
inline constexpr const char* categoryBadgeDark[]{"#176bc0","#7750ba","#147c80","#686862"};
inline constexpr const char* iconTileInk="#ffffff";
inline constexpr const char* switchKnob="#ffffff";
inline constexpr const char* iconTileColors[]{"#007aff","#5e5ce6","#af52de","#e87900","#8e8e93","#24a865"};
// 分类标题与正文都须可辨；图标块的鲜艳色不直接用作小字。
inline constexpr const char* headingColorsLight[]{"#005bbb","#7346c8","#9d5700","#54545c","#c02b58"};
inline constexpr const char* headingColorsDark[]{"#92c2ff","#c4a8ff","#ffc28b","#c5c5cd","#ff9db9"};
// Banapig VI §9: warm neutral canvas, white content, restrained category accents.
inline constexpr Colors light{
    "#f5f5f4","#fafaf9","#ffffff",
    "#282827","#62625e","#969690",
    "#deded9","#e9e9e5","#005bbb","#e1e2dd",
    "#006cde","#ffffff","#e9e9e6","#00489c",
    "#f1f1ef","#d5d6d1","#0058bb",
    "#247746","#965300","#c32c45","#808079","#f4f4f1","#24a450"};
inline constexpr Colors dark{
    "#191919","#222222","#292929",
    "#f2f2ef","#bdbdb7","#7d7d77",
    "#454541","#383835","#92c2ff","#464642",
    "#298aff","#0c2340","#353532","#c5ddff",
    "#30302d","#4d4d48","#aad1ff",
    "#91d5ad","#ffc28b","#ff9cae","#989891","#30302d","#30c859"};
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

} // namespace banapig::design::ShadowrocketStyle
