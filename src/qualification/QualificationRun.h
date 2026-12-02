#pragma once
// CONTRACT owner=qualification layer=qualification
// invariant: 验收模式隔离OS写入，采样有界，报告原子落盘
// forbidden: 不得作为普通启动后台任务，不得收集机密或原始配置
// lifecycle: main创建，QObject守卫异步报告，退出前等待最终结果
// tests: perf_harness, perf_gui
// spec: docs/adr/0076-maturity-layer-ownership.md
#include "app/AppController.h"
#include "ui/GuiHost.h"
#include "ui/TrayController.h"
#include <QElapsedTimer>
namespace banapig {
std::shared_ptr<PlatformServices> createMeasurementPlatform();
// Explicit isolated QA only. No OS proxy or autostart writes; ordinary startup never instantiates this.
class QualificationRun final : public QObject {
public:
    QualificationRun(AppController*,GuiHost*,TrayController*,QString report,int seconds,bool retainGui,QObject* parent=nullptr);
    void start(qint64 initializationMs);
    bool succeeded() const { return phase_==5 && failure_.isEmpty(); }
private:
    void prepared(bool ok);
    void warmGui(int remaining);
    void beginIdle();
    void sample();
    void save();
    void stop(const QString& failure={});
    AppController* controller_;
    GuiHost* gui_;
    TrayController* tray_;
    QString path_, failure_, startedUtc_;
    int seconds_, phase_=0;
    bool retainGui_;
    bool saving_=false, savePending_=false;
    QTimer timer_, watchdog_, deadline_;
    QElapsedTimer clock_, activation_, coreStart_;
    QJsonObject report_;
    QJsonArray samples_;
    QJsonArray pendingSamples_;
    int sampleCount_=0;
    qint64 firstSampleMs_=-1;
    quint64 startGeneration_=0;
};
}
