#include "StartupProbe.h"

#include "ProcessMetrics.h"

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QJsonObject>
#include <QVector>

namespace mlash {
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
    static const bool enabled = qEnvironmentVariableIntValue("MLASH_STAGE_PROBE") != 0;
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

} // namespace mlash