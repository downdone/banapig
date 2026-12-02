#include "WindowFrameTestSupport.h"
#include <windows.h>
namespace banapig::test {
WindowFrameProbe probeWindowFrame(quintptr windowId) {
    const auto window=reinterpret_cast<HWND>(windowId); WindowFrameProbe out;
    RECT r{}; if(!IsWindow(window)||!GetWindowRect(window,&r))return out;
    const auto style=GetWindowLongPtrW(window,GWL_STYLE);
    out.resizable=(style&WS_THICKFRAME)!=0;out.nativeCaption=(style&WS_CAPTION)!=0;
    out.bounds=QRect(r.left,r.top,r.right-r.left,r.bottom-r.top);
    const int l=r.left+3,t=r.top+3,x=(r.left+r.right)/2,y=(r.top+r.bottom)/2,b=r.bottom-3,rt=r.right-3;
    for(const auto p:{POINT{l,y},POINT{rt,y},POINT{x,t},POINT{x,b},POINT{l,t},POINT{rt,t},POINT{l,b},POINT{rt,b},POINT{x,y}})
        out.hits.append(int(SendMessageW(window,WM_NCHITTEST,0,MAKELPARAM(p.x,p.y))));
    return out;
}
}
