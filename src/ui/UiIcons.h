#pragma once
#include <QIcon>
#include <QList>
#include <QString>

class QPainter;
class QColor;
class QRectF;

namespace banapig::UiIcons {
enum class Glyph { Play, Clear, Clock, Search, Refresh, Plus, Folder, Settings, Copy, Close, Save, Globe, Info, Home, Chart, List,
    // 同一24逻辑像素网格的语义图形。
    Route, Rocket, Gauge, Locate, Layers, Sliders, Check, ChevronRight, ChevronDown, Moon, More, Import, Sidebar, Link, WindowMinimize, WindowMaximize, WindowRestore, ArrowRight, ChevronUp, ChevronLeft, Pause, Minus, Grip, Square,
    TextSize, Window, WindowHidden, Tray, Keyboard, Archive, Cloud, Chip,
    Dashboard, Pulse, FileSliders, Network, GlobePulse, LogLines };
enum class BadgeTone { Blue, Violet, Teal, Neutral };
// Navigation has its own line treatment; QIcon::On follows the actual selected route.
enum class NavigationTone { Indigo, Blue, Violet, Teal, Orange, Slate };
QIcon navigation(Glyph glyph,NavigationTone tone);
QIcon badge(Glyph glyph,BadgeTone tone);
// QIcon 消费者（setIcon/addAction）用：缓存按「有效 DPR」分桶，屏幕集合变化由 invalidate() 重建。
// QLabel 位图消费者在 Qt 6.10 里也经 QIcon 解析（QLabel::setPixmap 存 QIcon），DPR 变化后重设即可。
QIcon icon(Glyph glyph,const QString& color={});
// 无缓存的共享轮廓入口；按钮箭头、菜单和图谱都复用同一几何。
void paint(QPainter& painter,Glyph glyph,const QRectF& bounds,const QColor& color,qreal opticalStroke=0);
QIcon service(const QString& id);
// 明确选择彩色对象徽标时使用；导航与设置默认使用 icon() 中性轮廓。
QIcon tile(Glyph glyph,int extent=0);
// 生成位图用的有效 DPR：生产 = qApp->devicePixelRatio()（所有屏幕 DPR 的最大值）。
qreal currentDevicePixelRatio();
// 屏幕集合 / 有效 DPR 变化后清空缓存；cacheGeneration() 每次 +1（诊断与测试）。
void invalidate();
quint64 cacheGeneration();
// 仅供测试：离屏进程无法真实换屏，用它制造 DPR 过渡。生产代码不得调用。
namespace Testing {
void setDprOverride(qreal dpr);                    // 0 = 关闭覆盖
void setScreenScalesOverride(QList<qreal> scales); // 空 = 关闭覆盖
void clear();                                      // 复位覆盖并 invalidate()
}
}
