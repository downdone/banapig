#pragma once
// CONTRACT owner=diagnostics layer=diagnostics
// invariant: 未设置 BANAPIG_STAGE_PROBE 时 mark() 是一次分支后立即返回，不采样、不分配
// forbidden: 在 mark() 里做 I/O 或阻塞；把本探针用于生产逻辑
// lifecycle: 进程级单例；首次 mark 时读取一次环境变量
// tests: perf_gui
// spec: docs/design/performance-baseline-report.md

#include <QJsonArray>

namespace banapig {

// 启动/构造阶段打点：记录每个阶段结束时的私有字节与耗时。
// 用途是回答"内存花在哪个阶段"，不是常规运行时统计。
bool startupProbeEnabled();

void startupProbeMark(const char* name);

// 清零并重新开始计时（GUI 采样夹具在构造窗口前调用）。
void startupProbeReset();

QJsonArray startupProbeStages();

} // namespace banapig