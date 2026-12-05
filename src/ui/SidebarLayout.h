#pragma once
namespace banapig {
struct SidebarLayout {
    int rowHeight,itemGap,sectionGap,workspaceGap,brandGap,brandHeight;
    bool compactBrand;
    static SidebarLayout forHeight(int height,bool collapsed);
};
}
