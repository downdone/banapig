#pragma once
#include <QPalette>
#include <QString>
#include <QObject>
#include <QFont>
#include <QFontMetrics>
#include "design/ShadowrocketStyle.h"

class QWidget;
class QLayout;

namespace banapig::UiTheme {
#ifdef Q_OS_WIN
inline constexpr QFont::Weight EmphasisWeight=QFont::Weight(design::ShadowrocketStyle::emphasisWeightWindows);
#else
inline constexpr QFont::Weight EmphasisWeight=QFont::Weight(design::ShadowrocketStyle::emphasisWeightOther);
#endif

// Compatibility bridge for existing components. The specialization is the
// sole source of values; applyAppearance updates these roles as one snapshot.
inline const char *Window=design::ShadowrocketStyle::colors(false,false).window, *Sidebar=design::ShadowrocketStyle::colors(false,false).sidebar, *Surface=design::ShadowrocketStyle::colors(false,false).surface;
inline const char *Ink=design::ShadowrocketStyle::colors(false,false).ink, *Secondary=design::ShadowrocketStyle::colors(false,false).secondary, *Disabled=design::ShadowrocketStyle::colors(false,false).disabled;
inline const char *Border=design::ShadowrocketStyle::colors(false,false).border, *Separator=design::ShadowrocketStyle::colors(false,false).separator, *Brand=design::ShadowrocketStyle::colors(false,false).brand, *Selection=design::ShadowrocketStyle::colors(false,false).selection;
inline const char *Primary=design::ShadowrocketStyle::colors(false,false).primary, *OnPrimary=design::ShadowrocketStyle::colors(false,false).onPrimary, *Hover=design::ShadowrocketStyle::colors(false,false).hover, *Focus=design::ShadowrocketStyle::colors(false,false).focus;
inline const char *Control=design::ShadowrocketStyle::colors(false,false).control, *Pressed=design::ShadowrocketStyle::colors(false,false).pressed, *PrimaryPressed=design::ShadowrocketStyle::colors(false,false).primaryPressed;
inline const char *Success=design::ShadowrocketStyle::colors(false,false).success, *Warning=design::ShadowrocketStyle::colors(false,false).warning, *Error=design::ShadowrocketStyle::colors(false,false).error, *Track=design::ShadowrocketStyle::colors(false,false).track;
inline const char *SwitchOn=design::ShadowrocketStyle::colors(false,false).switchOn;
inline const char *ArtworkSurface=design::ShadowrocketStyle::colors(false,false).artworkSurface;
inline constexpr int ControlHeight = design::ShadowrocketStyle::geometry.controlHeight, TableRow = design::ShadowrocketStyle::geometry.tableRow, PanelGap = design::ShadowrocketStyle::geometry.panelGap, PopupRadius = design::ShadowrocketStyle::geometry.popupRadius;
inline constexpr int ContentInset = design::ShadowrocketStyle::geometry.contentInset, ContentTop = design::ShadowrocketStyle::geometry.contentTop, PanelInset = design::ShadowrocketStyle::geometry.panelInset, SidebarWidth = design::ShadowrocketStyle::geometry.sidebarWidth;
inline constexpr int TopbarHeight = design::ShadowrocketStyle::geometry.topbarHeight, SidebarItemHeight = design::ShadowrocketStyle::geometry.sidebarItemHeight, RowHeight = design::ShadowrocketStyle::geometry.rowHeight, NodeRowHeight = design::ShadowrocketStyle::geometry.nodeRowHeight;
// 独立图标按钮的最小可点击尺寸（触摸与键盘可达性）。
inline constexpr int MinimumTarget = ControlHeight;
// 分区标题 / 密集菜单和表格 / 控件 / 标准行 / 顶栏。
inline constexpr int RowSection = 24;
inline constexpr int RowStandard = 36;
inline constexpr int RowControl = 32;
inline constexpr int RowBar = TopbarHeight;
inline constexpr int MenuRowHeight = TableRow;
static_assert(RowSection==24 && MenuRowHeight==28 && RowControl==32 && RowStandard==36 && RowBar==44,
              "The row-height ladder must be 24/28/32/36/44");
static_assert(MenuRowHeight==TableRow, "Menus and tables must share the dense row height of 28");
static_assert(RowSection < MenuRowHeight && MenuRowHeight < RowControl &&
              RowControl < RowStandard && RowStandard < RowBar, "Row heights must increase strictly");
static_assert(RowStandard==design::ShadowrocketStyle::geometry.rowHeight &&
              RowStandard==design::ShadowrocketStyle::geometry.settingRowHeight &&
              RowStandard==design::ShadowrocketStyle::geometry.nodeRowHeight &&
              RowStandard==design::ShadowrocketStyle::geometry.profileRowHeight,
              "Standard row aliases must match geometry");
static_assert(RowControl==MinimumTarget && RowBar==TopbarHeight, "Control and topbar aliases must match base tokens");
// 侧栏一级导航的徽标直径：4 网格、固定像素画布（不是图标档位，不得复用 icons）。
inline constexpr int SidebarBadge = 24;
// 间距只用 4 的倍数；1/2 仅用于 1px 描边与 hairline 补偿。
inline constexpr int Spacing1 = 4, Spacing2 = 8, Spacing3 = 12,
                       Spacing4 = 16, Spacing5 = 24, Spacing6 = 32;
// 行内密度刻度（第二套）：4k+2 半档，服务密集上下文；与 4/8/12/16 布局刻度并存。
// 取值来自既有视觉，不得为了"落 4 网格"而改写（改写即改变设计值）。
inline constexpr int InlineGap1 = 6,  // 密集行内间隙：比 Space1(4) 松、比 Space2(8) 紧
                     InlineGap2 = 10, // 控件组与说明之间：介于 Space2(8) 与 Space3(12)
                     InlineGap3 = 14; // 摘要/指标列之间：介于 Space3(12) 与 Space4(16)
// 光学补偿值（第二套）：比布局刻度更细的视觉微调，每一档只补偿一种偏差。
inline constexpr int OpticalInset = 3,      // 文字在带描边控件内的垂直光学补偿
                     OpticalNudge = 5,      // 行内按钮/图标的微调间距，补偿字形上下留白
                     OpticalRow = 7,        // 密集行（表头/设置行）的垂直节奏，保持行高不越 30/36
                     OpticalTrack = 9,      // 图标与文字列之间的水平光学间距（目录行）
                     OpticalInsetWide = 13; // 设置行 22px 图标列到文字列的宽光学间距
// hairline 补偿（原门禁白名单值）：1px 描边/紧排造成的亚像素补偿，不再写裸数字。
inline constexpr int SpacingHairline = 2;   // 带描边控件、页签与行与邻居之间每侧 1px 的补偿
inline constexpr int SpacingLineTight = 1;  // 双行文字（标题/副标题）之间 1px 紧排，改用 Space1 会拉开行距
inline constexpr int SettingRowHeight = design::ShadowrocketStyle::geometry.settingRowHeight, ProfileRowHeight = design::ShadowrocketStyle::geometry.profileRowHeight, NodeCardHeight = design::ShadowrocketStyle::geometry.nodeCardHeight, DrawerWidth = design::ShadowrocketStyle::geometry.drawerWidth;
// 尺寸 token（规范 §3 规则 4）：宽度由内容或 token 决定，不再 setFixedWidth 字面量。
inline constexpr int CompactButtonWidth = design::ShadowrocketStyle::geometry.compactButtonWidth, SettingFieldWidth = design::ShadowrocketStyle::geometry.settingFieldWidth;
// 浮层/状态栏尺寸 token：弹窗列表上下限、屏幕预算、状态栏内按钮收进量与工作区选择器行距。
inline constexpr int PopupMinListHeight = design::ShadowrocketStyle::geometry.popupMinListHeight,
                     PopupScreenReserve = design::ShadowrocketStyle::geometry.popupScreenReserve,
                     PopupMaxWidth = design::ShadowrocketStyle::geometry.popupMaxWidth;
inline constexpr int ColumnsPopupMaxListHeight = design::ShadowrocketStyle::geometry.columnsPopupMaxListHeight,
                     ColumnsPopupMaxHeight = design::ShadowrocketStyle::geometry.columnsPopupMaxHeight,
                     ColumnsPopupWidth = design::ShadowrocketStyle::geometry.columnsPopupWidth;
inline constexpr int StatusDetailsInset = design::ShadowrocketStyle::geometry.statusDetailsInset,
                     StatusAlarmInset = design::ShadowrocketStyle::geometry.statusAlarmInset,
                     WorkspaceSelectorGap = design::ShadowrocketStyle::geometry.workspaceSelectorGap;
// 详情抽屉几何（§3 规则 4）：抽屉文件只引用这几个 token，不再就地写数字。
// 540 = 正文单列的最大阅读宽度；110 = 键列宽度，值列以此为对齐基线；
// 860 = 侧栏 + 抽屉仍放得下内容的最小宿主宽度（更低即整页显示）；22/30 = 滚动区到
// 底部动作区、动作区到宿主底边的间距（既有视觉值，不落 4 网格，故单独具名）。
inline constexpr int DrawerContentMaxWidth = 540;
inline constexpr int TaskContentMaxWidth = 960;
inline constexpr int TaskFormMaxWidth = 720;
inline constexpr int DrawerLabelMinWidth = 110;
inline constexpr int DrawerStackBreakpoint = 860;
inline constexpr int DrawerActionsGap = 22;
inline constexpr int DrawerBottomInset = 30;
static_assert(DrawerLabelMinWidth < DrawerContentMaxWidth, "The drawer label column must be narrower than its content");
static_assert(DrawerContentMaxWidth < DrawerStackBreakpoint, "The drawer breakpoint must exceed its content width");
#ifdef Q_OS_MACOS
inline constexpr double BodyPoints=design::ShadowrocketStyle::typography.bodyPointsMac;
#else
inline constexpr double BodyPoints=design::ShadowrocketStyle::typography.bodyPointsWindows;
#endif
inline constexpr double DialogPoints=design::ShadowrocketStyle::typography.dialogPoints, SectionPoints=design::ShadowrocketStyle::typography.sectionPoints, ValuePoints=design::ShadowrocketStyle::typography.valuePoints, TitlePoints=design::ShadowrocketStyle::typography.titlePoints;
inline constexpr double CaptionPoints=design::ShadowrocketStyle::typography.captionPoints;
enum class TextRole { Body, Caption, Section, DialogTitle, PageTitle, Metric, Code, WindowTitle, Emphasis };
enum class SurfaceRole { Panel, Card, Inset };
QFont textFont(TextRole role);
QFont rowCaptionFont(QFont font);
void applyTextRole(QWidget* widget,TextRole role);
void applySurface(QWidget* widget,SurfaceRole role);
inline constexpr qreal BorderStroke=design::ShadowrocketStyle::stroke.border;
inline constexpr qreal IconStroke=design::ShadowrocketStyle::stroke.icon;
inline constexpr qreal EmphasisStroke=design::ShadowrocketStyle::stroke.emphasis;
inline constexpr qreal PopupStroke=design::ShadowrocketStyle::stroke.cosmetic;
inline constexpr int IconCorner=design::ShadowrocketStyle::iconCorner;
inline constexpr int ChartMarkerCorner=design::ShadowrocketStyle::chartMarkerCorner;
inline constexpr int TrayBadgeCorner=design::ShadowrocketStyle::trayBadgeCorner;
inline constexpr qreal TrayOutlineStroke=design::ShadowrocketStyle::trayOutlineStroke;
inline constexpr qreal TraySymbolStroke=design::ShadowrocketStyle::traySymbolStroke;
inline constexpr int nestedRadius(int outer,int inset) { return qMax(0,outer-inset); }
inline constexpr int SmallRadius=design::ShadowrocketStyle::radius.small;
inline constexpr int ControlRadius=design::ShadowrocketStyle::radius.control;
inline constexpr int CardRadius=design::ShadowrocketStyle::radius.menu;
// 按"行数 × 行距 + 内距"算高度，供不应写死像素的多行控件使用（字号变化时重算）。
inline int linesHeight(const QFont& font,int lines,int padding=12) {
    return QFontMetrics(font).lineSpacing()*qMax(1,lines)+padding;
}
inline int twoLineRowHeight(const QFont& font,int minimum=NodeRowHeight) {
    return qMax(minimum,QFontMetrics(font).height()+QFontMetrics(rowCaptionFont(font)).height()+4);
}
class AppearanceNotifier final : public QObject {
    Q_OBJECT
public:
    using QObject::QObject;
signals:
    void changed();
};
AppearanceNotifier* notifier();
void install();
void applyAppearance(Qt::ColorScheme scheme,bool highContrast=false);
// 只重新广播外观绑定（配色/对比度/文字比例/DPR 任一变化），不重建样式表与调色板：
// DPI 变化复用同一条刷新总线，消费者在 changed 里按当前有效 DPR 重取位图/图标。
void refreshAppearanceBindings();
struct DensitySpacing {
    int sections, cardPadding, rowGap, toolbarGap, brandGap, footerGap;
};
DensitySpacing densitySpacing();
enum class LayoutRhythm { Rows, Sections, Panel };
void bindSpacing(QLayout* layout,LayoutRhythm rhythm);
inline int settingsDirectoryRowPadding() { return qMax(0,densitySpacing().rowGap/2-SpacingLineTight); }
inline int settingsDirectoryRowHeight() { return RowControl+2*settingsDirectoryRowPadding(); }

void setPreferences(const QString& appearance,int scale,int density=0);
int textScale();
int controlHeight();
int controlVisualHeight();
int controlInset();
bool isDark();
bool highContrast();
inline auto overviewColors() { return isDark()?design::ShadowrocketStyle::overviewDark:design::ShadowrocketStyle::overviewLight; }
QFont bodyFont();
// 一级导航文字：与正文同字号（层级高于二级链接），选中态 平台强调字重。
// 自绘 delegate 与断言共用这一处，避免把字号/字重再写第二遍。
QFont navigationFont(bool active);
QFont brandFont();
// 自绘小徽标内的文字字体：像素字号来自设计层 token，供固定像素画布使用（C2 例外由本文件承担）。
QFont badgeFont();
QPalette palette();
QString styleSheet();
}
