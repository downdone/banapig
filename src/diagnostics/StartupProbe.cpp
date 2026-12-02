// CONTRACT owner=diagnostics layer=diagnostics
// invariant: startup measurements record bounded process observations only
// forbidden: including user configuration or calling a sample a cold-start qualification
// lifecycle: composition root controls phase order and atomic report completion
// tests: perf_harness, perf_gui
// spec: docs/architecture.md
#include "StartupProbe.h"

#include "platform/ProcessMetrics.h"

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QJsonObject>
#include <QFile>
#include <QJsonDocument>
#include <QVector>

namespace banapig {
namespace {

struct Stage {
    QString name;
    double privateMiB = 0;
    double workingMiB = 0;
    qint64 elapsedMs = 0;
};

QVector<Stage>& stages() {
    static QVector<Stage> value;
    return value;
}

QElapsedTimer& clock() {
    static QElapsedTimer value;
    return value;
}

} // namespace

bool startupProbeEnabled() {
    static const bool enabled = qEnvironmentVariableIntValue("BANAPIG_STAGE_PROBE") != 0;
    return enabled;
}

void startupProbeReset() {
    stages().clear();
    clock().start();
}

void startupProbeMark(const char* name) {
    if (!startupProbeEnabled()) return;
    if (!clock().isValid()) clock().start();
    const auto counters = processCounters(QCoreApplication::applicationPid());
    Stage stage;
    stage.name = QString::fromUtf8(name);
    stage.elapsedMs = clock().elapsed();
    if (counters.ok) {
        stage.privateMiB = counters.data.value("private_bytes").toDouble() / 1048576.0;
        stage.workingMiB = counters.data.value("working_set").toDouble() / 1048576.0;
    }
    stages().append(stage);
    // 生产环境可用：把每次打点追加到文件（BANAPIG_STAGE_OUT 指定路径），供原生平台测量。
    const auto outPath = QString::fromLocal8Bit(qgetenv("BANAPIG_STAGE_OUT"));
    if (!outPath.isEmpty()) {
        QFile out(outPath);
        if (out.open(QIODevice::WriteOnly | QIODevice::Append)) {
            out.write(QJsonDocument(QJsonObject{{"stage", stage.name},
                                                {"private_mib", stage.privateMiB},
                                                {"working_mib", stage.workingMiB},
                                                {"elapsed_ms", double(stage.elapsedMs)}})
                          .toJson(QJsonDocument::Compact) + '\n');
        }
    }
}

QJsonArray startupProbeStages() {
    QJsonArray result;
    for (const auto& stage : stages()) {
        result.append(QJsonObject{{"stage", stage.name},
                                  {"private_mib", stage.privateMiB},
                                  {"working_mib", stage.workingMiB},
                                  {"elapsed_ms", double(stage.elapsedMs)}});
    }
    return result;
}

} // namespace banapig