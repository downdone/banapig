#pragma once
// DPI 生命周期：屏幕集合/缩放变化时先失效图标缓存，再驱动既有的外观刷新总线。
//
// 依据（Qt 6.10）：QScreen 没有 devicePixelRatioChanged；Windows 改缩放表现为
// 逻辑几何变化，logicalDpi 恒为 96。因此以「快照比较」作为正确性兜底，信号只负责
// 尽早触发；DevicePixelRatioChange 事件只作提前量。
#include "UiIcons.h"
#include "UiTheme.h"
#include <QApplication>
#include <QEvent>
#include <QGuiApplication>
#include <QList>
#include <QObject>
#include <QPointer>
#include <QScreen>
#include <QSet>
#include <QTimer>
#include <algorithm>
#include <functional>
#include <utility>

namespace banapig::UiDpi {

struct Snapshot {
    int appPercent=0;
    QList<int> screenPercents;
    bool operator==(const Snapshot&) const = default;
};

// 生成位图所依赖的两个事实：有效 DPR 与每屏档位集合。
inline Snapshot currentSnapshot() {
    Snapshot snapshot;
    snapshot.appPercent=qRound(UiIcons::currentDevicePixelRatio()*100.0);
    QSet<int> percent{100};
    for (const auto* screen:QGuiApplication::screens()) percent.insert(qRound(screen->devicePixelRatio()*100.0));
    for (const int value:percent) snapshot.screenPercents.append(value);
    std::sort(snapshot.screenPercents.begin(),snapshot.screenPercents.end());
    return snapshot;
}

// 唯一刷新入口：先失效缓存，再走既有 AppearanceNotifier::changed。
// 顺序写死——反了会让消费者从旧缓存里拿回旧 QIcon。
// 不重建样式表/调色板：DPR 变化只影响位图与图标，重跑 QSS 是纯浪费。
inline void applyDpiRefresh() {
    UiIcons::invalidate();
    UiTheme::refreshAppearanceBindings();
}

// 监听屏幕集合与每屏几何/DPI；父对象销毁时事件过滤器与连接随之解除。
class DpiWatcher final : public QObject {
public:
    using Handler=std::function<void()>;
    explicit DpiWatcher(Handler handler,QObject* parent=nullptr) : QObject(parent),handler_(std::move(handler)) {
        setObjectName("dpiWatcher");
    }
    void start() {
        if (started_) return;
        started_=true;
        baseline_=currentSnapshot();
        qApp->installEventFilter(this);
        connect(qApp,&QGuiApplication::screenAdded,this,[this](QScreen* screen) { watch(screen); schedule(); });
        // 屏移除时不手工断开：QScreen 销毁后 Qt 自动断连，这里只重新比较快照。
        connect(qApp,&QGuiApplication::screenRemoved,this,[this](QScreen*) { schedule(); });
        triggerSources_=2;
        for (auto* screen:QGuiApplication::screens()) watch(screen);
    }
    void stop() {
        if (!started_) return;
        started_=false; pending_=false;
        qApp->removeEventFilter(this);
        disconnect(qApp,nullptr,this,nullptr);
        for (const auto& screen:watched_) if (screen) disconnect(screen,nullptr,this,nullptr);
        watched_.clear();
        triggerSources_=0;
    }
    // 与基线不同才调用 handler（幂等；测试可用合成快照）。
    void observe(const Snapshot& value) {
        if (value==baseline_) return;
        baseline_=value;
        if (handler_) handler_();
    }
    void refresh() { observe(currentSnapshot()); }
    bool isStarted() const { return started_; }
    // 已连接的应用级 + 每屏信号数（诊断/测试用它证明 watcher 真的接线了）。
    int triggerSourceCount() const { return triggerSources_; }
protected:
    bool eventFilter(QObject*,QEvent* event) override {
        if (started_&&event->type()==QEvent::DevicePixelRatioChange) schedule();
        return false;
    }
private:
    void watch(QScreen* screen) {
        if (!screen) return;
        for (const auto& watched:watched_) if (watched==screen) return;
        watched_.append(screen);
        connect(screen,&QScreen::geometryChanged,this,[this] { schedule(); });
        connect(screen,&QScreen::availableGeometryChanged,this,[this] { schedule(); });
        connect(screen,&QScreen::logicalDotsPerInchChanged,this,[this] { schedule(); });
        connect(screen,&QScreen::physicalDotsPerInchChanged,this,[this] { schedule(); });
        triggerSources_+=4;
    }
    // 合并连续信号：一次缩放会同时触发几何/DPI 多个回调，只刷新一次。
    void schedule() {
        if (!started_||pending_) return;
        pending_=true;
        QTimer::singleShot(0,this,[this] { pending_=false; refresh(); });
    }
    Handler handler_;
    Snapshot baseline_;
    QList<QPointer<QScreen>> watched_;
    bool started_=false;
    bool pending_=false;
    int triggerSources_=0;
};

} // namespace banapig::UiDpi