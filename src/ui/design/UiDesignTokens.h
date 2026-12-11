#pragma once

namespace banapig::design {

// Semantic colors describe component roles, independent of Qt's runtime palette.
struct Colors {
    const char *window, *sidebar, *surface;
    const char *ink, *secondary, *disabled;
    const char *border, *separator, *brand, *selection;
    const char *primary, *onPrimary, *hover, *focus;
    const char *control, *pressed, *primaryPressed;
    const char *success, *warning, *error, *track, *artworkSurface, *switchOn;
};

// Physical dimensions are in device-independent pixels. Text scaling is applied
// to fonts and content-sensitive rows by the Qt adapter, not to every margin.
struct Geometry {
    int controlHeight, tableRow, panelGap, popupRadius;
    int contentInset, contentTop, panelInset, sidebarWidth;
    int topbarHeight, sidebarItemHeight, rowHeight, nodeRowHeight;
    int settingRowHeight, profileRowHeight, nodeCardHeight, drawerWidth;
    int sidebarInset, sidebarGap, topbarHorizontalInset, topbarActionSlotWidth, topbarActionGap;
    // 宽度 token（规范 §3 布局通用规则 4：宽度只由内容或 token 决定）：
    // 设置行右侧控件的最小宽度、行内紧凑按钮的最小宽度。
    int compactButtonWidth, settingFieldWidth;
    // 浮层尺寸（规范 §3 规则 4）：屏幕内高度预算、列表上下限与浮层宽度。
    // 这些值此前以内联表达式出现，静态门禁读不到，改为具名 token 后无魔法数字。
    int popupMinListHeight, popupScreenReserve, popupMaxWidth;
    int columnsPopupMaxListHeight, columnsPopupMaxHeight, columnsPopupWidth;
    // 状态栏内按钮/告警相对状态栏高度的收进量，以及工作区选择器的额外行距。
    int statusDetailsInset, statusAlarmInset, workspaceSelectorGap;
};

// 光学补偿间距（非 4 网格）：既有视觉经人工目检确认，不为网格整齐而改动设计值。
// 仅用于描边旁内距、文字垂直居中、紧凑控件内距、行尾图标预留等无法用 4 网格
// 表达的场合；4 网格值仍走 Space1..Space6，不得用本结构替代。
struct OpticalSpacing {
    int hairline;       // 1：1px 描边旁的最小内距
    int text;           // 3：单行文字在控件内的垂直光学补偿
    int compact;        // 5：安静图标按钮/页签的内距
    int tight;          // 6：紧凑行与单元格的横向内距
    int row;            // 7：表格表头/导航行的内距
    int inset;          // 10：控件与区段标题的横向内距
    int separatorInset; // 35：首页控件分隔线对齐文字列的缩进
};

// QSS 控件自身的尺寸：样式表只引用这些 token，不再写像素字面量。
// 它们描述控件几何而不是间距节奏，因此不并入 Space1..6；4 的倍数按 4 网格声明，
// 非 4 网格值保留既有视觉并就地标注（与 OpticalSpacing 同一处理原则）。
struct ControlMetrics {
    int menuIndicatorWidth;       // 20：下拉/菜单箭头槽宽度（4 网格）
    int scrollBarThickness;       // 8：滚动条轨道厚度（4 网格）
    int scrollBarHandleMinimum;   // 24：滚动条滑块最小长度（4 网格）
    int tabLabelMinimumHeight;    // 18：页签文字行最小高度（非 4 网格，既有视觉）
    int dialogActionMinimumWidth; // 64：对话框动作按钮最小宽度（4 网格，2×控件高）
    int quickSubmitMinimumWidth;  // 44：卡片快速提交按钮最小宽度（4 网格）
    int importActionMinimumWidth; // 37：订阅导入按钮最小宽度（非 4 网格，既有视觉）
    int modeButtonMinimumWidth;   // 35：模式选择按钮最小宽度（非 4 网格，既有视觉）
};

// 图标尺寸：四档语义值，页面不再写死像素。
  struct Icons {
  int small, nav, body, large;
  };

  // 状态点/徽标（规范 §5.5）：比图标档位更小，落在 4 网格上，不是图标不得复用 icons。
  struct StatusMark {
  int dot, badge;
  };

  // 摘要卡片尺寸（原先另有一份 SummaryCardStyle.h，已并入此处）。
  struct ProfileCard { int minimumWidth, surfaceHeight, textLeft, rightInset, rowCenter, metadataBaseline, actionSize; };
  struct SummaryCard {
  int minimumHeight, minimumWidth, inset, topInset;
  int markSize, markGap, detailSize, identityGap, rowGap, gridGap;
  };

  // 圆角阶梯：语义名固定，取值必须严格递增（见 ShadowrocketStyle.h 的 static_assert）。
  // 圆角只用四档：小(徽标)/控件(输入按钮)/菜单(卡片弹窗)/面板(对话框)。
  // 历史上 control=7 与 row=8 相差 1px 不可辨，已合并；row/group 作为别名映射到相邻档。
  struct Radius {
  int small, control, menu, panel;
  };

  struct Stroke { double border, icon, emphasis, cosmetic; };

  struct Typography {
    double bodyPointsWindows, bodyPointsMac, captionPoints;
    double dialogPoints, sectionPoints, valuePoints, titlePoints;
    // 自绘小徽标（24×18 画布、4x 缩放）内的像素字号：徽标画在固定像素画布上，
    // 点字号会随 DPI 与字号偏好漂移，因此这里锁定像素尺寸而非 pt。
    int badgePixelSize;
};

} // namespace banapig::design
