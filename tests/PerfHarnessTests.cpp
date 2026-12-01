#include "app/AppController.h"
#include "diagnostics/ProcessMetrics.h"
#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QThread>
#include <QtTest>
#include "platform/GlobalHotkeys.h"
#include "profile/WebDavClient.h"
#include "profile/SubscriptionDownloader.h"

using namespace banapig;


// 性能采样夹具：默认跳过，只有显式设置 BANAPIG_PERF_SECONDS 才运行。
// 采样的是本进程的真实私有字节、工作集、句柄、线程与 CPU 时间，逐秒记录。
class PerfHarnessTests final : public QObject {
    Q_OBJECT
private slots:
    void benchProcessMetrics();
    void measureIdleFootprint();
};

namespace {

// 生成一份 N 节点配置：节点数与结构用于观察模型与视图的对象规模。
QByteArray syntheticConfig(int nodes) {
    QByteArray yaml;
    yaml += "mixed-port: 17890\nmode: rule\nlog-level: info\n\nproxies:\n";
    for (int index = 0; index < nodes; ++index) {
        yaml += "  - { name: \"node-" + QByteArray::number(index) +
                "\", type: ss, server: 127.0.0.1, port: " + QByteArray::number(20000 + index) +
                ", cipher: aes-128-gcm, password: secret }\n";
    }
    yaml += "\nproxy-groups:\n  - { name: G, type: select, proxies: [";
    for (int index = 0; index < nodes; ++index) {
        if (index) yaml += ", ";
        yaml += "\"node-" + QByteArray::number(index) + "\"";
    }
    yaml += "] }\n\nrules:\n  - MATCH,G\n";
    return yaml;
}

} // namespace

void PerfHarnessTests::benchProcessMetrics() {
    const int calls = qEnvironmentVariableIntValue("BANAPIG_PERF_METRICS_CALLS");
    if (calls <= 0) QSKIP("未设置 BANAPIG_PERF_METRICS_CALLS");
    const qint64 pid = QCoreApplication::applicationPid();
    QElapsedTimer timer;
    timer.start();
    for (int index = 0; index < calls; ++index) QVERIFY(processCounters(pid).ok);
    const double countersMs = double(timer.elapsed()) / calls;
    timer.restart();
    for (int index = 0; index < calls; ++index) QVERIFY(processMetrics(pid).ok);
    const double metricsMs = double(timer.elapsed()) / calls;
    qInfo("processCounters %.3f ms/次；processMetrics %.3f ms/次；比值 %.0fx",
          countersMs, metricsMs, metricsMs / qMax(countersMs, 0.001));
    const auto out = qEnvironmentVariable("BANAPIG_PERF_OUT");
    if (!out.isEmpty()) {
        QFile file(out);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(QJsonDocument(QJsonObject{{"calls", calls},
                                             {"counters_ms", countersMs},
                                             {"metrics_ms", metricsMs}}).toJson());
    }
}

void PerfHarnessTests::measureIdleFootprint() {
    const int seconds = qEnvironmentVariableIntValue("BANAPIG_PERF_SECONDS");
    if (seconds <= 0) QSKIP("未设置 BANAPIG_PERF_SECONDS，跳过性能采样");
    const int nodes = qMax(1, qEnvironmentVariableIntValue("BANAPIG_PERF_NODES"));

    QTemporaryDir data;
    QVERIFY(data.isValid());
    const auto path = data.filePath("perf-500.yaml");
    {
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(syntheticConfig(nodes));
    }

    if (qEnvironmentVariableIntValue("BANAPIG_PERF_NOCONTROLLER")) {
        // 基线：只跑采样循环本身，用于扣除采样器开销
    }

    QElapsedTimer startup;
    startup.start();
    static const bool withController = !qEnvironmentVariableIntValue("BANAPIG_PERF_NOCONTROLLER");
    std::unique_ptr<AppController> owner;
    if (withController) owner = std::make_unique<AppController>(data.path(), true);
    AppController& controller = *owner;
    QSignalSpy initialized(&controller, &AppController::initialized);
    QSignalSpy finished(&controller, &AppController::operationFinished);
    if (withController) {
        controller.initialize();
        QTRY_COMPARE_WITH_TIMEOUT(initialized.size(), 1, 60000);
    }
    const qint64 initializedMs = startup.elapsed();

    if (withController) controller.importFile("perf", path);
    if (withController) QTRY_VERIFY_WITH_TIMEOUT(finished.size() >= 1, 60000);
    const qint64 importedMs = startup.elapsed();
    const bool importOk = finished.isEmpty() ? true : finished.last().at(0).toBool();
    const QString importMessage = finished.isEmpty() || finished.last().size() < 2 ? QString() : finished.last().at(1).toString();
    const int profiles = withController ? controller.profiles().size() : 0;
    if (!importOk || profiles != 1) {
        qWarning("import ok=%d message=%s profiles=%d", int(importOk), qPrintable(importMessage), profiles);
    }

    const qint64 pid = QCoreApplication::applicationPid();
    QJsonArray samples;
    QElapsedTimer window;
    window.start();
    qint64 previousCpuMs = -1;
    while (window.elapsed() < qint64(seconds) * 1000) {
        const auto metrics = processCounters(pid);
        if (!metrics.ok) {
            QTest::qWait(1000);
            continue;
        }
        const double cpuSeconds = metrics.data.value("cpu_seconds").toDouble();
        QJsonObject sample{{"t_ms", double(window.elapsed())},
                           {"private_bytes", metrics.data.value("private_bytes").toDouble()},
                           {"working_set", metrics.data.value("working_set").toDouble()},
                           {"handles", metrics.data.value("handles").toDouble()},
                           {"threads", 0.0},
                           {"cpu_seconds", cpuSeconds}};
        if (previousCpuMs >= 0) {
            const double delta = cpuSeconds - double(previousCpuMs) / 1000.0;
            sample.insert("cpu_delta_seconds", delta);
        }
        previousCpuMs = qint64(cpuSeconds * 1000.0);
        samples.append(sample);
        QTest::qWait(1000);
    }

    const auto fullStart = processMetrics(pid);
    const int threadsStart = fullStart.ok ? int(fullStart.data.value("threads").toDouble()) : 0;
    const auto fullEnd = processMetrics(pid);
    const int threadsEnd = fullEnd.ok ? int(fullEnd.data.value("threads").toDouble()) : 0;
    QJsonObject report{{"nodes", nodes},
                       {"threads_start", threadsStart},
                       {"threads_end", threadsEnd},
                       {"import_ok", importOk},
                       {"import_message", importMessage},
                       {"profiles", profiles},
                       {"initialize_ms", double(initializedMs)},
                       {"import_ms", double(importedMs - initializedMs)},
                       {"logical_processors", QThread::idealThreadCount()},
                       {"seconds", seconds},
                       {"samples", samples}};
    // 线程数单独取一次（昂贵，只取首尾）
    const auto out = qEnvironmentVariable("BANAPIG_PERF_OUT");
    if (!out.isEmpty()) {
        QFile file(out);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(QJsonDocument(report).toJson(QJsonDocument::Compact));
    }
    QVERIFY2(samples.size() >= seconds - 2, "采样点数量不足");
}

QTEST_GUILESS_MAIN(PerfHarnessTests)
#include "PerfHarnessTests.moc"