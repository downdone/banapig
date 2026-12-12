#pragma once
#include "ShadowrocketStyle.h"
#include <algorithm>
namespace banapig::design {
// Homepage density derives from global controls; viewport changes never scale fonts.
struct OverviewLayout {
    int gap, inset, bannerHeight, chartHeight;
    bool compact, shortScreen;
    static constexpr int maximumWidth=ShadowrocketStyle::geometry.controlHeight*40;
};
inline OverviewLayout overviewLayout(int height, int textScale=100) {
    const int row=ShadowrocketStyle::geometry.controlHeight;
    const int extra=std::max(0,textScale-100)*row/100;
    const int room=height-extra*4;
    const int step=std::clamp((room-row*14)/(row*2),0,4);
    const int gap=ShadowrocketStyle::geometry.panelGap;
    const int inset=room<row*14?gap*3/8:gap*3/4+step*gap/8;
    return {room<row*14?gap/4:gap/2+step*gap/4,inset,row*2+step*gap/2,
            std::clamp(room-row*16,row*2+gap*3/2,row*6+gap*3/2),room<row*20,room<row*14};
}
}
