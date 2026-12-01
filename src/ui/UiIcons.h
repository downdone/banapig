#pragma once
#include <QIcon>
#include <QList>
#include <QString>

namespace banapig::UiIcons {
enum class Glyph { Play, Clear, Clock, Search, Refresh, Plus, Folder, Settings, Copy, Close, Save, Globe, Info, Home, Chart, List,
    // 原型图标表（GPT 原型 ICON 词典）里首页与标题行用到的几个：
    Route, Rocket, Gauge, Locate, Layers, Sliders, Check, ChevronRight, ChevronDown, Moon, More, Import, Sidebar, Link, WindowMinimize, WindowMaximize, WindowRestore };
// QIcon 消费者（setIcon/addAction）用：缓存按「有效 DPR」分桶，屏幕集合变化由 invalidate() 重建。
// QLabel 位图消费者在 Qt 6.10 里也经 QIcon 解析（QLabel::setPixmap 存 QIcon），DPR 变化后重设即可。
QIcon icon(Glyph glyph,const QString& color={});
QIcon service(const QString& id);
// 导航与内容入口共用的彩色圆角图标块，沿用同一 DPR 缓存。
QIcon tile(Glyph glyph);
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