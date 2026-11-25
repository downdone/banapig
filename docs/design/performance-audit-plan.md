# 内存、性能与响应：全面审核方案（v3）

> v3 依据两轮独立复核重写。
> v1 的错误：凭空设计采集层，无视既有 `ProcessMetrics`/`QualificationRun`。
> v2 的错误：把阈值写错 10 倍（托盘 ≤100 写成 ≤1000）、把 `processMetrics` 说成已返回创建时间、给了与 `release_gate` 不兼容的 schema、计数容差自相矛盾、预登记的白名单里混入真命中。
> 本版**以 `scripts/release_gate.py` 与 `scripts/qualification_summary.py` 的实际代码为准**，所有阈值与字段名均可逐行核对。

## 一、既有资产（核对过的，不是设想）

| 资产 | 实际提供 | 实际不提供 |
|---|---|---|
| `processMetrics(pid)`（`src/platform/windows/ProcessMetrics.cpp:18-26`） | `pid`、`private_bytes`、`working_set`（**字节**）、`cpu_seconds`（秒）、`handles`、`threads` | **创建时间**（取了 `created` 但未返回）、GDI/user 对象、进程树枚举 |
| `processMemory(pid)` | `working_set`、`private_bytes` | — |
| `measurementEnvironment()` | 环境指纹（含 `logical_processors`） | — |
| `QualificationRun`（`src/diagnostics/QualificationRun.h`） | 三阶段编排、JSONL 流式写盘（保留 32 行 / 积压上限 64）、`system_writes_blocked` 写阻断（`createMeasurementPlatform()`） | **场景参数**（构造只有 `report, seconds, retainGui`）、场景名、进程树、stall 指标 |
| `qualification_summary.summarize()` | `private_mib_p95`、`cpu_average_percent`、`private_trend_mib_per_hour`、`last_vs_first_quarter_mib`、`max_sample_gap_seconds`、`core_ready_ms`、`menu_preparation_p95_ms`、`node_sort_p95_ms`、`ten_minute_idle_evidence` | 进程树、stall、投影耗时 |
| `release_gate.py` | 验收阈值见 §三 | 读取 `fusion.*`（目前不读） |

**现有 CLI（`src/main.cpp`）**：`--silent`、`--import-url`、`--data-dir`、`--smoke-test`、`--screenshots-dir`、`--runtime-report`、`--qualification-seconds`、`--qualification-report`、`--qualification-gui`。
**v2 写的 `--qualification-performance`、`--report <dir>` 不存在**——本版不再杜撰，改为"在既有参数族上新增 `--qualification-scenario`"。

## 二、口径（以既有实现为准）

| 量 | 既有实现 | 本方案采用 |
|---|---|---|
| CPU 百分比 | `(cpu[-1]-cpu[0]) / duration / logical_processors * 100`（`qualification_summary.py:71`） | **总 CPU%**，不做单核换算 |
| 内存主判据 | `private_mib_p95`（`qualification_summary.py:69`） | 同 |
| 增长 | `private_trend_mib_per_hour ≤ 1` **且** `last_vs_first_quarter_mib ≤ 8`（`:79`） | 两条都要 |
| 十分钟证据 | `completed && stable_window && duration ≥ 600`，其中 `stable_window = max_gap ≤ 45 && times[0] ≤ 1 && |times[-1] − elapsed| ≤ 5`（`:74-75`） | 完整引用，不只写 600 s |
| 一小时证据 | 同上 + `duration ≥ 3600` + `system_writes_blocked`（`:77`） | 同 |

## 三、验收阈值（逐行摘自 `release_gate.py`）

### `checks.performance`（`release_gate.py:50-58`）

| 条件 | 值 |
|---|---|
| artifact 形态 | `[{"path": ..., "sha256": ...}]`，路径可为相对，哈希必须匹配 |
| scope 集合 | **恰好等于** `{"GUI idle", "lightweight tray idle"}`，两份报告都要 |
| 每份报告 | `ten_minute_idle_evidence == true`；`executable_sha256`、`core_sha256` 与当前二进制一致 |
| 客户端内存 | `client.private_mib_p95 ≤ 55` |
| 托盘 CPU | 仅 `lightweight tray idle`：`cpu_average_percent ≤ 0.5` |
| 内核就绪 | `core_ready_ms ≤ 5000` |

### `checks.comparison`（`release_gate.py:85`）

artifact 是**单个 JSON**，字段必须写在**文件内**（不是 `checks` 下）：

| 字段 | 要求 |
|---|---|
| `executable_sha256` / `core_sha256` | 与当前二进制一致 |
| `result` | `"pass"` |
| `same_core_config_os` | 真 |
| `cold_start_measured` | 真 |
| `tray_interaction_p95_ms` | **≤ 100** |
| `cold_tray_ready_p95_ms` | ≤ 1500 |

### `summarize()` 需要的最小字段集（`qualification_summary.py:22-77`）

报告 JSON 顶层需含：`samples_file`、`sample_count`、`samples_sha256`、`executable_sha256`、`core_sha256`、`scope`、`elapsed_seconds`、`completed`、`gui_released`、`core_ready_ms`、`menu_preparation_p95_ms`、`node_sort_p95_ms`、`system_writes_blocked`、`environment.logical_processors`。
样本行需含：`private_bytes`、`working_set`、`cpu_seconds`、`handles`、`threads`、`pid`（按进程分组，`client` / `core`）。

**v2 的示例（`artifacts: ["perf.json"]`、把 `same_core_config_os` 放在 `checks.comparison` 下）与此不兼容，已废弃。**

## 四、指标字典 v3

标注：`既有` = 现在就能产出；`扩展` = 加字段；`新增` = 新代码；`不测` = 环境不可得，不承诺。

### 4.1 内存

| ID | 来源 | 采集点 | 判据 |
|---|---|---|---|
| `mem.client.private_p95` | 既有 | 报告结束 | ≤ 55 MiB |
| `mem.core.private_p95` | 既有 | 同上 | 记录 |
| `mem.tree.private_p95` | 扩展（枚举子树 + 求 `processMetrics`） | 同上 | 记录；与 `fusion.*` 联动 |
| `mem.private_trend_mib_per_h` | 既有 | 长跑 | ≤ 1 |
| `mem.last_vs_first_quarter_mib` | 既有 | 长跑 | ≤ 8 |
| `mem.handles` / `mem.threads` | 既有 | 每样本 | 不得单调增长 |
| `mem.gdi_objects` / `mem.user_objects` | 新增（`GetGuiResources`） | 真窗场景 | 不增长；**不写"10000 硬上限"**（配额可配） |
| `mem.cache_entries` | 新增（5 处缓存各开只读计数） | 场景末 | 与 `unbounded_icon_caches` 双向约束 |

### 4.2 性能

| ID | 来源 | 判据 |
|---|---|---|
| `perf.startup.core_ready_ms` | 既有 | ≤ 5000 |
| `perf.startup.window_to_ready_ms` | 既有（`initializationMs`） | 记录 |
| `perf.startup.process_to_window_ms` | 扩展（**需先给 `processMetrics` 增加 `creation_time`**） | 记录 |
| `perf.idle_cpu_total` | 既有 | 托盘空闲 ≤ 0.5 |
| `perf.tree_cpu_total` | 扩展 | 记录 |
| `perf.sample_gap_s` | 既有 | `≤ 45`（证据前置） |
| `perf.timer_callbacks` | 新增（**常驻计数器**，见 §六） | 计数，见 §七容差 |
| `perf.model_rebuilds` | 新增（同上） | 同上 |
| `perf.projection_us_p50/p95` | 新增（挂点见 §六） | 记录 |
| `perf.log_throughput` | 新增 | 记录 |

### 4.3 响应

| ID | 来源 | 判据 |
|---|---|---|
| `resp.stall_p99_ms` | 新增（`Qt::PreciseTimer` + `timeBeginPeriod(1)`，取 `max(0, Δ−16)` 的 p99） | 见 §七 |
| `resp.stall_over_100` | 新增（计数） | 见 §七 |
| `resp.command_roundtrip_ms` | 新增（`operationFinished`） | 记录 |
| `resp.tray_interaction_p95_ms` | **不测**（见下） | — |
| `resp.page_switch_ms` | **暂不测**（见下） | — |
| `resp.input_to_filter_ms` | 新增 | 记录 |

### 4.4 明确不测（v1/v2 都写错的地方）

| 指标 | 为什么不测 |
|---|---|
| `tray_interaction_p95_ms` | 既有只产 `menu_preparation_p95_ms`（`TrayController.cpp:74`），ADR0016 已声明不等于 OS 点击/绘制延迟；真实点击延迟需输入注入，本项目无此能力。**但 `release_gate` 要求 ≤100**——因此这一项**只能人工测量并如实记录**，不得由自动脚本伪造 |
| `page_switch_ms`（含 paint） | paint 发生在子控件，无统一回调；`frameSwapped` 在 QWidget 光栅窗口是否可用**未验证**。在验证前不承诺该指标 |
| `repaint_us`（整次刷新） | `refresh()` 非单一入口，异步段测不到。只承诺 `projection_us` |

## 五、场景矩阵（每个 ID 都有落点）

| 场景 | scope / 参数 | 时长×次数 | 承载指标 | 环境 |
|---|---|---|---|---|
| `gui-idle` | `--qualification-gui`，scope=GUI idle | 600 s × 3 | `perf.idle_cpu_total`、`mem.client.private_p95`、`mem.handles`、`resp.stall_p99_ms` | 真窗 |
| `tray-idle` | 默认（隐藏窗口），scope=lightweight tray idle | 600 s × 3 | `perf.idle_cpu_total`（判 ≤0.5）、同上 | 真窗 |
| `soak-1h` | `--qualification-seconds 3600` | 3600 s × 1 | `mem.private_trend_mib_per_h`、`mem.last_vs_first_quarter_mib` | 真窗 |
| `startup-cold` | 冷缓存启动 | 三次 | `perf.startup.*` | 真窗 |
| `home` | offscreen 冒烟 | 60 s × 3 | `perf.projection_us_*`、`resp.stall_*` | offscreen |
| `data-connections` | offscreen | 60 s × 3 | `perf.model_rebuilds`、`perf.projection_us_*` | offscreen |
| `log-flood` | 注入 10 万行 | 60 s × 3 | `perf.log_throughput`、`mem.cache_entries` | offscreen |
| `settings-search` | 连续键入 | 30 s × 3 | `resp.input_to_filter_ms` | offscreen |
| `import-bulk` | 500 节点配置 | 60 s × 3 | `mem.peak`、`perf.projection_us_*` | offscreen |
| `tun-tunnel` | 隧道运行 | 60 s × 3 | `perf.tree_cpu_total`、`mem.tree.private_p95`、`resp.stall_*` | 真窗 |
| `proxy-owned` | 系统代理接管 | 60 s × 3 | `perf.tree_cpu_total`、`resp.command_roundtrip_ms` | 真窗（受控） |
| `theme-dpi` | 切主题/DPI | 30 s × 3 | `mem.cache_entries`、`resp.stall_*` | 真窗 |
| `sleep-wake` | 睡眠 30 s 后唤醒 | 60 s × 1 | `resp.stall_over_100`、`perf.sample_gap_s` | 真窗（人工） |
| `fusion-1core` / `fusion-2core` | 1 / 2 个内核同时运行 | 600 s × 1 | `fusion.*` | 真窗 |

**对齐规则**（门禁双向检查）：每个指标 ID 至少一个场景；每个场景至少一个 ID。

## 六、实现方式（解决 v2 的自相矛盾）

**v2 的矛盾**：一边禁止 `src/ui` 引用探针，一边要求统计 `model_rebuilds` 与投影耗时（只能埋在 `src/ui`）。

**v3 的机制**（VP7 要求"不跳过被测主干"）：

1. **常驻计数器**：`src/core/CounterBlock` 提供若干 `std::atomic<quint64>` 或普通 `quint64` 成员（单线程 UI 用普通整型即可）。`src/ui` 增加的是 `++counters_.modelRebuilds;` 这类**一行增量**，无条件执行、无分支、无探针引用——开销可忽略且**不会被条件编译删掉**（否则测试与生产不一致）。
2. **读取方**：`QualificationRun` 通过 `AppController`/`MainWindow` 暴露的只读访问器读取计数，`src/ui` 不知道谁在读。
3. **禁止项收窄**：禁止的是 `src/ui` 引用 `PerfProbe`/`StallWatchdog` 这类**会做 I/O、会开 timer 的模块**；计数器增量不在禁止之列。门禁检查的正是这个收窄后的规则。

**投影耗时的挂点**（v2 只写"改名"，没给位置）：`HomePage::onEnter` 与 `DataPage::onEnter` 调用的同步投影函数处，用 `QElapsedTimer` 包一次，样本数 200，取 p50/p95。异步部分不计入，指标名即 `projection_us`。

## 七、噪声与容差（v2 三处互斥的修正）

v2 同时写了"±1 正常""计数零容差""stall>0 即不可交付"，互相矛盾。v3 统一为一条规则：

| 指标类型 | 规则 |
|---|---|
| 延迟（`*_ms`、`*_us`） | 取 **p95**；容差 20% 或 5 ms 取大；超差**同场景复测一次**，两次都超才判劣化 |
| 内存（MiB） | 取 **p95**；容差 10% 或 8 MiB 取大；复测同上 |
| CPU（%） | 中位数；容差 0.5 个百分点；复测同上 |
| 计数（`timer_callbacks`、`model_rebuilds`、`stall_over_100`） | **不做容差比较**；只校验"是否与理论值一致"：理论值 = `窗口时长 ÷ 周期` 的整数部分，允许 −0/+1（timer 相位）；超过 +1 才判异常 |
| `stall_over_100` | 单独判据：**> 0 即需修订**（不是"不可交付"）；`≥ 500 ms 单次阻塞` 才升级为不可交付 |

**"只降不升"的正确表述**：棘轮只针对**基线与容差之外的劣化**；容差内的波动不触发棘轮更新。

## 八、静态审计

`scripts/check_perf_antipatterns.py`，函数级作用域（不是行级）：

| 模式 | 识别 | 例外 |
|---|---|---|
| UI 线程 `waitForFinished`/`waitForReadyRead`/`sleep` | 函数体扫描，含 lambda 与 `Async.h` 包装 | 析构函数的**限时**清理（见下） |
| 运行期 `setStyleSheet` | 函数体扫描 | 启动装配函数 |
| `reset()`/`setRowCount(0)` 在 refresh 内 | 函数体扫描 | 数据源更换 |
| `paintEvent` 内分配 / JSON / `arg` 链 | 函数体扫描 | 已缓存命中 |
| UI 线程 `QFile`/目录遍历 | 函数体扫描 | 无 |
| 无界缓存成员 | 字段名 + 上限逻辑 | 键空间有界且已证明 |

**预登记（已核对，v2 的第三条是错的）**：

| 位置 | 实情 | 处置 |
|---|---|---|
| `src/ui/UiTheme.cpp:53` | `setStyleSheet`，启动装配 | 允许（函数级） |
| `src/ui/WidgetStyle.cpp:122` | `setStyleSheet`，启动装配 | 允许（函数级） |
| `src/core/CoreManager.cpp:57-58` | **`waitForFinished(1500)` / `waitForFinished(2000)`，在析构中** | **不是白名单**：按规则该报。处置：加注释说明"析构限时清理不可异步"，并进 allowlist 且**标注为技术债**，不得写成"合法无例外" |

## 九、融合价值指标（产品目的）

| ID | 定义 | 测量设置 |
|---|---|---|
| `fusion.tree_private_1core` | 1 个内核运行时进程树私有字节 p95 | `fusion-1core` 场景 |
| `fusion.tree_private_2core` | 2 个内核同时运行 | `fusion-2core` 场景 |
| `fusion.ratio` | `2core ÷ (A 单独 + B 单独)` | 分母由**两次单内核运行**测得（同机、同配置、同 OS），可复跑 |
| `fusion.cpu_ratio` | 同上，CPU 版 | 同上 |

**现状说明**：`release_gate.py` **不读** `fusion.*`。因此 v3 把它列为**建议性指标**：先产出数据，是否纳入发布门禁需另提 ADR 修改 `release_gate`。不得声称"已纳入验收"。

## 十、审核程序

### 10.1 前置
- 构建 hash 与基线一致；机器空闲（CPU < 5%）；高性能电源计划；无调试器；证据目录为空。
- 冷启动场景须先重启或清 DLL 缓存。

### 10.2 执行（参数名以 `src/main.cpp` 为准）

1. `Mlash.exe --data-dir <隔离目录> --qualification-seconds <N> --qualification-report <file> [--qualification-gui] [--qualification-scenario <name>]`
   ——`--qualification-scenario` 为**待新增**参数，由 A2 交付；未交付前只能跑既有的两种 scope。
2. 每个场景按 §五 的次数执行，保留原始 JSONL。
3. `python scripts/measure_ui_perf.py --check --evidence <dir>`。
4. `python scripts/check_perf_antipatterns.py`。

### 10.3 判定

| 结论 | 条件 |
|---|---|
| 通过 | §三阈值全满足；§七容差内；静态审计 0 新命中 |
| 需修订 | 任一阈值或容差超限且复测确认；或 `stall_over_100 > 0`；或静态审计新命中 |
| 不可交付 | 单次阻塞 ≥ 500 ms；或 `mem.private_trend_mib_per_h > 1`；或 `last_vs_first_quarter_mib > 8`；或句柄单调增长 |

### 10.4 证据清单

```
<dir>/perf-gui-idle.json          summarize() 可直接解析（含 samples_file/hash）
<dir>/perf-tray-idle.json         同上
<dir>/comparison.json             含 tray_interaction_p95_ms 等字段
<dir>/samples/<scope>.jsonl       原始样本
<dir>/environment.json            measureEnvironment()
<dir>/antipatterns.txt
<dir>/verdict.md
```

## 十一、交付物与 DoD

| 编号 | 交付物 | DoD |
|---|---|---|
| A1 | `ProcessMetrics` 扩展：`creation_time`、`peak_working_set`、GDI/user、子树枚举 | 每字段有单测；失败返回 `Result` |
| A2 | `QualificationRun` 扩展：`--qualification-scenario`、进程树样本、stall、投影耗时 | 既有 10 分钟证据不回归；`summarize()` 能解析新报告 |
| A3 | `CounterBlock` + 各模型的计数增量 + `StallWatchdog` | 计数器无条件执行；生产路径不引用 `PerfProbe`/`StallWatchdog` |
| A4 | `measure_ui_perf.py` | 直接产出可过 `release_gate` 的 artifact（`{path,sha256}` 形态、两份 scope）；`--check/--write/--self-test`；自检含"超阈值必报""复测防抖" |
| A5 | `check_perf_antipatterns.py` | 六类模式、函数级 allowlist、预登记三条（含标注为债务的一条） |
| A6 | `tests/perf_baseline.json` | 场景 × 指标，含三次原始值与环境指纹 |
| A7 | 首次审核报告 | 每项超差有根因；`tray_interaction_p95_ms` 如实标"人工测量" |

**债务**：`release_gate` 的 `performance`/`comparison` 无生产者（已登记于 `project-status.md`）；A4 完成后消除。

## 十二、v2 → v3 修正记录

| v2 的错误 | 证据 | v3 处置 |
|---|---|---|
| 托盘阈值写 ≤1000 | `release_gate.py:85` 实为 `> 100` | 改 ≤100，并注明该项须人工测量 |
| 称 `processMetrics` 已返回创建时间 | `ProcessMetrics.cpp:25-26` 未返回 | 改为 A1 扩展项 |
| 称 `QualificationRun` 支持场景参数 | 构造仅为 `(report, seconds, retainGui)` | 改为 A2 新增 `--qualification-scenario` |
| CLI 写 `--qualification-performance`、`--report <dir>` | `main.cpp` 只有 `--qualification-seconds`、`--qualification-report <file>` | 全部改用真实参数名 |
| schema `artifacts: ["perf.json"]` | `release_gate.py:36-39` 要求 `[{path, sha256}]` | 按真实形态重写 |
| `same_core_config_os` 放在 `checks` 下 | `release_gate.py:74-85` 读 artifact 文件内字段 | 移入 artifact |
| 缺 `core_ready_ms ≤ 5000`、`cold_tray_ready_p95_ms ≤ 1500`、两份 scope | `release_gate.py:52,57,85` | 全部补上 |
| 增长只写 ≤1 MiB/h | `qualification_summary.py:79` 还有 `≤ 8 MiB` | 补上 |
| 计数容差三处互斥 | v2 §7.2/§7.4 | 统一为"按周期整除 + −0/+1" |
| 预登记含假命中 | `CoreManager.cpp:57-58` 是析构里的 `waitForFinished` | 改标为技术债，不再称"合法" |
| `frameSwapped` 未验证 | `src` 内 0 处 | 降级为"待验证，暂不承诺" |