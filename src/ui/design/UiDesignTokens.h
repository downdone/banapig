#pragma once

namespace mlash::design {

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
};

// 图标尺寸：四档语义值，页面不再写死像素。
  struct Icons {
  int small, nav, body, large;
  };

  // 摘要卡片尺寸（原先另有一份 SummaryCardStyle.h，已并入此处）。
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

  struct Typography {
    double bodyPointsWindows, bodyPointsMac, captionPoints;
    double dialogPoints, sectionPoints, valuePoints, titlePoints;
};

} // namespace mlash::design
