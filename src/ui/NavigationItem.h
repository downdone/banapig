#pragma once
#include <QIcon>
#include <QRect>
#include <QString>
class QPainter;
namespace banapig {
struct NavigationItemState {
    bool selected=false;
    bool hovered=false;
    bool focused=false;
    bool collapsed=false;
    bool enabled=true;
    bool pressed=false;
};
// 总览、区域任务与设置的唯一条目绘制契约；状态来自调用者，不持有路由。
void paintNavigationItem(QPainter& painter,const QRect& bounds,const QString& text,
                         const QIcon& icon,const NavigationItemState& state);
}
