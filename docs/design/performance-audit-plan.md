# 内存、性能与响应：全面审核方案（v4）

> 状态：proposal；设计/验收方案，不代表已实现或通过。当前任务与主题归属见[文档入口](../README.md)。

> 三轮复核后的定稿。v1 凭空造采集层；v2 阈值错 10 倍、字段凭空假设；v3 仍有 4 个场景结构上不可执行。
> **v4 的取舍**：凡在当前代码与 Qt 6.10.2 下**无法自动测量**的，一律移出自动门禁，改为"人工证据 + 明确声明"，不再设计跑不通的指标。

依据（逐行可核对）：`scripts/release_gate.py`、`scripts/qualification_summary.py`、`src/main.cpp`、`src/qualification/QualificationRun.*`、`src/platform/windows/ProcessMetrics.cpp`、`src/platform/ProxyCoordinator.cpp`、`src/platform/windows/TunNative.cpp`。

## 事实核对表

本表把方案里**引用既有代码的每一条事实**绑定到可执行核对。`scripts/check_doc_claims.py` 逐行验证；
数值抄错、接口不存在、能力判断错误都会在此失败。**新增断言必须进表，否则等于没被核对。**

| 断言 | 核对 | 期望 |
|---|---|---|
| 资格模式禁止写系统代理 | grep:src/qualification:Result writeProxy.*Result::fail | 1 |
| 资格模式看门狗 45 秒 | grep:src/qualification:watchdog_\.start\(45000\) | 1 |
| 默认平台不支持 TUN 服务 | line:src/platform/PlatformServices.h:31 | tunServiceInfo |
| processMetrics 用 QUERY_INFORMATION 取句柄 | line:src/platform/windows/ProcessMetrics.cpp:15 | PROCESS_QUERY_INFORMATION |
| 托盘交互阈值 ≤ 100 ms | line:scripts/release_gate.py:224 | > 100 |
| 客户端私有内存上限 55 MiB | line:scripts/release_gate.py:184 | > 55 |
| 托盘空闲 CPU 上限 0.5% | line:scripts/release_gate.py:184 | .5 |
| 内核就绪上限 5000 ms | line:scripts/release_gate.py:184 | 5000 |
| CPU 百分比按逻辑核数归一 | line:scripts/qualification_summary.py:71 | logical |
| 十分钟证据门槛 ≥600 秒 | line:scripts/qualification_summary.py:75 | >= 600 |
| 增长判据含"首末四分位差 ≤8 MiB" | line:scripts/qualification_summary.py:79 | last_vs_first_quarter_mib |
| 源码中没有 frameSwapped 信号 | grep:src:frameSwapped | 0 |
| 源码中没有显式 timeBeginPeriod | grep:src:timeBeginPeriod | 0 |
| 现有 CLI 是 --qualification-seconds | grep:src:parser.addOption.*qualification-seconds | 1 |
| 资格运行要求 data-dir 与报告路径 | grep:src:if \(qualification.*parser.isSet\("data-dir"\).*parser.isSet\("qualification-report"\) | 1 |

## 一、能力边界（先说做不到什么）

| 限制 | 证据 | 后果 |
|---|---|---|
| 资格模式**禁止写系统代理** | `QualificationRun.cpp:27` 的 `writeProxy` 硬失败；`ProxyCoordinator.cpp:88` 必经此处 | **系统代理接管场景无法自动测量** |
| `MeasurementPlatform` **不支持 TUN 服务** | `PlatformServices.h:31-33` 默认返回"不支持"；TUN 是独立 SCM 服务（`TunNative.cpp:36-44`） | **隧道场景在资格模式下无法启动**，融合的 WG 半侧不可测 |
| 单 pid 采样，无进程树 | `ProcessMetrics.cpp:14-27` 只接受一个 pid；无父 PID 映射 | **进程树内存/CPU 无法在进程内测**；TUN/WG 是服务，不在 Job 对象里 |
| SYSTEM 服务拿不到访问权限 | `processMetrics` 用 `PROCESS_QUERY_INFORMATION\|PROCESS_VM_READ` | 对服务采样会失败，且当前实现是"单成员失败即整轮 stop"（`QualificationRun.cpp:100`） |
| `QWindow` 无 `frameSwapped` | Qt 6.10.2 `qwindow.h` 信号块中无此信号；只有 `QOpenGL*` 有 | **首帧交换不可测**，页面切换只能测到"逻辑切换完成" |
| 既有硬超时会误杀 | `QualificationRun.cpp:58` 看门狗 45 s；端口随机试 32 次（`:68`） | 慢机上导入大配置会"测量准备超时"，需在风险中列明 |
| 每次运行要求空 data-dir 与不存在的报告 | `main.cpp:63-65`（否则 exit 4） | 每场景 3 次 = **3 个独立 runRoot**，必须经 `qualification.ps1` |

**结论**：自动门禁只覆盖"能证明的"；融合价值、系统代理、隧道、页面首帧属于**人工证据**，必须如实标注，不得由脚本伪造。

## 二、口径（既有实现为准）

| 量 | 定义 | 来源 |
|---|---|---|
| CPU% | `(cpu[-1]-cpu[0]) / duration / logical_processors × 100` | `qualification_summary.py:71` |
| 内存主判据 | `private_mib_p95` | `:69` |
| 增长 | `private_trend_mib_per_hour ≤ 1` **且** `last_vs_first_quarter_mib ≤ 8` | `:79` |
| 十分钟证据 | `completed && stable_window && duration ≥ 600`；`stable_window = max_gap ≤ 45 && times[0] ≤ 1 && \|times[-1]−elapsed\| ≤ 5` | `:74-75` |
| 一小时证据 | 同上 + `duration ≥ 3600` + `system_writes_blocked` | `:77` |

## 三、发布门禁的真实契约

### `checks.performance`（`release_gate.py:50-58`）

- artifact 形态：`[{"path": "...", "sha256": "..."}]`（`{path,sha256}` 对象数组）
- 每份 artifact 必须能被 `summarize()` 解析（即**完整的 QualificationRun 报告 + JSONL 样本**）
- scope 集合**恰为** `{"GUI idle", "lightweight tray idle"}`
- 每份：`ten_minute_idle_evidence == true`、`executable_sha256`/`core_sha256` 与当前二进制一致
- 阈值：`client.private_mib_p95 ≤ 55`；`lightweight tray idle` 追加 `cpu_average_percent ≤ 0.5`；`core_ready_ms ≤ 5000`

### `checks.comparison`（`release_gate.py:85`）

单个 JSON，字段**在文件内**：`executable_sha256`、`core_sha256`、`result == "pass"`、`same_core_config_os`、`cold_start_measured`、`tray_interaction_p95_ms ≤ 100`、`cold_tray_ready_p95_ms ≤ 1500`。

### `summarize()` 需要的最小字段集（`qualification_summary.py:22-77`）

顶层：`samples_file`、`sample_count`、`samples_sha256`、`executable_sha256`、`core_sha256`、`scope`、`elapsed_seconds`、`completed`、`gui_released`、`core_ready_ms`、`menu_preparation_p95_ms`、`node_sort_p95_ms`、`system_writes_blocked`、`environment.logical_processors`。
样本行：`private_bytes`、`working_set`、`cpu_seconds`、`handles`、`threads`、`pid`（按进程分组）。

**产出形态**：`measure_ui_perf.py` 不生成"自己的格式"，而是**直接聚合两份原始 QualificationRun 报告**，写出 `checks` 片段供 `ci_release_check` 合并。

## 四、自动指标（只列能证明的）

### 4.1 内存

| ID | 来源 | 判据 |
|---|---|---|
| `mem.client.private_p95` | 既有 | ≤ 55 MiB |
| `mem.core.private_p95` | 既有 | 记录 |
| `mem.private_trend_mib_per_h` | 既有 | ≤ 1 |
| `mem.last_vs_first_quarter_mib` | 既有 | ≤ 8 |
| `mem.handles_max` | 既有（报告已含） | 记录；趋势见 §六 |
| `mem.threads_max` | 既有 | 记录 |

**移出**：`mem.tree.*`（进程树不可枚举，见 §一）→ 转人工证据（§七）。

### 4.2 性能

| ID | 来源 | 判据 |
|---|---|---|
| `perf.startup.core_ready_ms` | 既有 | ≤ 5000 |
| `perf.startup.window_to_ready_ms` | 既有 | 记录 |
| `perf.idle_cpu_total` | 既有 | 托盘空闲 ≤ 0.5 |
| `perf.sample_gap_s` | 既有 | ≤ 45（证据前置） |
| `perf.timer_callbacks` | 新增（常驻计数器） | 见 §六 |
| `perf.model_rebuilds` | 新增（常驻计数器） | 见 §六 |
| `perf.projection_us_p50/p95` | 新增 | 记录 |
| `perf.log_throughput` | 新增 | 记录 |

**移出**：`perf.startup.process_to_window_ms`（需新增 `creation_time`，且与既有 `core_ready_ms` 语义重叠）→ 列为 A1 的可选项，不进首版判据。

### 4.3 响应

| ID | 来源 | 判据 |
|---|---|---|
| `resp.stall_p99_ms` | 新增（`Qt::PreciseTimer` 16 ms 心跳） | p99 ≤ 100 |
| `resp.stall_max_ms` | 新增 | 单次 ≥ 500 ms 记缺陷 |
| `resp.command_roundtrip_ms` | 新增（`operationFinished`） | 记录 |
| `resp.navigate_shown_ms` | 新增（`navigate()` → 目标页 `onEnter` 完成 + 事件队列空） | 记录；**明确不含绘制** |
| `resp.input_to_filter_ms` | 新增（`setText` → 过滤完成） | 记录；**明确非真实键入** |

**移出**：`resp.page_switch_ms`（无帧信号）、`resp.tray_interaction_p95_ms`（需输入注入；既有只产 `menu_preparation_p95_ms`）→ 人工证据。

**`timeBeginPeriod` 说明**：Qt 的 `PreciseTimer` 自身会调 `timeBeginPeriod(1)`；`src/` 内无显式调用，**不需要新增**。探针只需在场景开始时记录一次 `QElapsedTimer` 起点。

## 五、场景矩阵（只含可自动执行的）

| 场景 | 参数 | 时长×次数 | 承载指标 | 环境 |
|---|---|---|---|---|
| `gui-idle` | `--qualification-gui` | 600 s × 3 | `perf.idle_cpu_total`、`mem.*`、`resp.stall_*` | 真窗 |
| `tray-idle` | 默认（隐藏） | 600 s × 3 | 同上（CPU 判 0.5） | 真窗 |
| `soak-10m` | `--qualification-seconds 600` | 600 s × 3 | 增长、句柄 | 真窗 |
| `home` | offscreen 冒烟 + 场景 | 60 s × 3 | `perf.projection_us_*`、`resp.stall_*` | offscreen |
| `data-connections` | 同上 | 60 s × 3 | `perf.model_rebuilds` | offscreen |
| `log-flood` | 注入 10 万行 | 60 s × 3 | `perf.log_throughput` | offscreen |
| `settings-search` | `setText` 序列 | 30 s × 3 | `resp.input_to_filter_ms` | offscreen |
| `import-bulk` | 500 节点配置 | 60 s × 3 | `mem.client.private_p95`、`perf.projection_us_*` | offscreen |

**移出自动矩阵**（转 §七 人工场景）：`proxy-owned`、`tun-tunnel`、`theme-dpi`（会命中被豁免的 `setStyleSheet`）、`sleep-wake`、`startup-cold`（需清 DLL 缓存，不可自动保证）、`fusion-*`。

## 六、实现方式与容差

### 6.1 常驻计数器（解决"UI 不能引探针"与"UI 必须计数"的矛盾）

- `src/core/CounterBlock.h`：普通 `quint64` 成员（UI 单线程，无需原子）+ 只读访问器。
- `src/ui` 只做一行 `++counters_.modelRebuilds;`，**无条件执行**（不做条件编译，避免测试与生产不一致）。
- **禁止**的是 `src/ui` 引用 `PerfProbe`/`StallWatchdog`（会 I/O、会开 timer 的模块）。门禁检查这条收窄后的规则，并列入 §八 静态审计。
- 缓存计数（`mem.cache_entries`）走同一机制，**不进探针**。

### 6.2 容差（只此一条，不再多处并存）

| 类型 | 统计量 | 容差 | 复测 |
|---|---|---|---|
| 延迟（ms/µs） | p95 | 20% 或 5 ms 取大 | 超差再跑一次，两次都超才判劣化 |
| 内存（MiB） | p95 | 10% 或 8 MiB 取大 | 同上 |
| CPU（%） | 中位数 | 0.5 个百分点 | 同上 |
| 计数 | 与理论值比对：`窗口 ÷ 周期` 的整数部分，允许 −0/+1（timer 相位） | 超 +1 判异常 | — |

**卡顿判据只有两条**：`stall_p99_ms ≤ 100` 与 `stall_max_ms < 500`。不存在"`stall_over_100 > 0 即不可交付`"。

## 七、人工证据（不得由脚本伪造）

| 项 | 怎么测 | 记录形式 |
|---|---|---|
| 进程树内存/CPU | 外部 PowerShell：按进程名汇总 `Get-Process` 的私有字节与 CPU | `manual/tree.json` + 执行人签字 |
| 融合比值 | 依次单独运行内核 A、内核 B，再一次同时运行；同一机器、同一配置、各 600 s | `manual/fusion.json` |
| 系统代理接管 | 受控 VM 中人工操作，记录耗时与资源 | `manual/proxy-owned.md` |
| 隧道运行 | 真机启动 `BanapigTun` 服务后人工测量 | `manual/tun.md` |
| 托盘真实点击延迟 | 人工计时或录屏逐帧 | `manual/tray-click.md` |
| 页面首帧 | 录屏逐帧（无 `frameSwapped` 可用） | `manual/first-frame.md` |
| 冷启动 | 重启后首次启动 | `manual/cold-start.md` |

**规则**：人工证据只出现在审核报告的"人工"栏，**不得计入任何自动棘轮**，也不得写成"已通过自动验证"。

## 八、静态审计

`scripts/check_perf_antipatterns.py`（函数级作用域）：

| 模式 | 例外 |
|---|---|
| UI 线程 `waitForFinished`/`waitForReadyRead`/`sleep` | 无（包括析构：见下） |
| 运行期 `setStyleSheet` | 仅启动装配函数 |
| `reset()`/`setRowCount(0)` 在 refresh 内 | 数据源更换 |
| `paintEvent` 内分配/JSON/`arg` 链 | 已缓存命中 |
| UI 线程 `QFile`/目录遍历 | 无 |
| 无界缓存成员 | 键空间有界 |
| `src/ui` 引用 `PerfProbe`/`StallWatchdog` | 无 |

**预登记（已逐条核对，v2/v3 的理由有误）**：

| 位置 | 实情 | 处置 |
|---|---|---|
| `src/ui/UiTheme.cpp:53` | 启动装配时应用主题 | 允许，但**`theme-dpi` 场景期间临时关闭该豁免**，否则等于把被测对象豁免 |
| `src/ui/WidgetStyle.cpp:122` | **运行期** combo popup 的 `setStyleSheet` | **不允许**，列入待修（P2） |
| `src/core/CoreManager.cpp:57-58` | **析构期** `waitForFinished(1500/2000)` | 记为技术债：析构不能异步，但**必须**在文档注明"限时"，不得称为合法无例外 |

## 九、审核程序

### 9.1 参数契约（以 `src/main.cpp` 为准）

现有：`--qualification-seconds <秒>`、`--qualification-report <文件>`、`--qualification-gui`、`--data-dir <目录>`。
**待新增**（A2 交付）：`--qualification-scenario <name>`；未知场景 exit 2；`--qualification-scenario` 必须与 `--qualification-report` 同用。

**每次运行必须**：独立 `--data-dir`（空目录）、独立报告路径（不存在）、经 `qualification.ps1`（该脚本也需新增 `-Scenario`）。

### 9.2 步骤

1. 每场景 3 次 → 3 个 runRoot。
2. `python scripts/measure_ui_perf.py --check --evidence <dir>`。
3. `python scripts/check_perf_antipatterns.py`。
4. 执行 §七 人工项并归档。

### 9.3 预算

| 阶段 | 时间 |
|---|---|
| 自动场景（8 个 × 3 次，多数 60 s） | ≈ 30 min |
| `gui-idle` + `tray-idle`（各 3×600 s） | ≈ 1 h |
| `soak-10m`（3×600 s） | ≈ 30 min |
| 人工项 | ≈ 40 min |
| **合计（串行）** | **≈ 2.5 h** |

探针自身开销须先测：启用探针后 `perf.idle_cpu_total` 的增量 < 0.1 个百分点，否则拆分到独立进程。

### 9.4 判定

| 结论 | 条件 |
|---|---|
| 通过 | §三阈值满足；§六容差内；静态审计 0 新命中 |
| 需修订 | 阈值或容差超限且复测确认；或 `stall_p99_ms > 100`；或静态审计新命中 |
| 不可交付 | `stall_max_ms ≥ 500`；或 `mem.private_trend_mib_per_h > 1`；或 `last_vs_first_quarter_mib > 8` |

## 十、交付物与 DoD

| 编号 | 交付物 | DoD |
|---|---|---|
| A1 | `ProcessMetrics` 扩展（峰值、可选 `creation_time`、GDI/user） | 每字段单测（含失败路径）；对服务 pid 失败时**返回 Result 而非中止整轮** |
| A2 | `QualificationRun` + `main.cpp` 参数 + `qualification.ps1 -Scenario` | 未知场景 exit 2；每场景独立 runRoot；既有 10 分钟证据不回归 |
| A3 | `CounterBlock` + 计数增量 + `StallWatchdog` + 架构矩阵登记 | 计数器无条件执行；`src/ui` 0 引用探针；矩阵新增边已登记 |
| A4 | `measure_ui_perf.py` | 产出可直接喂 `release_gate` 的 `{path,sha256}` 与两份 scope 报告；`--check/--write/--self-test` |
| A5 | `check_perf_antipatterns.py` | 七类模式；函数级 allowlist；预登记三条按 §八 处置 |
| A6 | `tests/perf_baseline.json` + CTest 注册 | 场景 × 指标；`add_test` 已注册 |
| A7 | 首次审核报告 | 自动项与人工项分列；人工项不得标"自动通过" |

**债务**：`release_gate` 的 `performance`/`comparison` 无生产者（`project-status.md` 已登记）；A4 消除。

## 十一、v3 → v4 修正记录

| v3 的问题 | 证据 | v4 处置 |
|---|---|---|
| `proxy-owned`、`tun-tunnel` 场景排进自动矩阵 | `QualificationRun.cpp:27`、`PlatformServices.h:31-33` | 移入人工证据 |
| `mem.tree.*`、`fusion.*` 当作自动指标 | `ProcessMetrics.cpp:14-27` 单 pid；服务不在 Job | 移入人工证据，改外部脚本 |
| `resp.page_switch_ms` 用 `frameSwapped` | Qt 6.10.2 `qwindow.h` 无此信号 | 删除，改 `navigate_shown_ms`（明示不含绘制） |
| `stall_over_100` 与 p99 判据矛盾 | v3 §七 自相矛盾 | 只留 `p99 ≤ 100` 与 `max < 500` |
| 称需 `timeBeginPeriod(1)` | Qt `PreciseTimer` 已处理，`src` 内 0 处 | 写明不需要新增 |
| `WidgetStyle.cpp:122` 当启动装配 | 实为运行期 popup | 改为待修项 |
| `CoreManager.cpp:57-58` 当合法 | 析构期限时清理 | 记为技术债，非"无例外" |
| 未提 `main.cpp` 参数改动与每场景独立 runRoot | `main.cpp:63-65` | 写入 A2 DoD |
| 未给审核预算与探针开销 | — | 新增 §9.3 |
| 未与上游切片对齐 | `performance-program.md` 仍写旧设计 | 上游改为引用本文件为唯一事实源 |