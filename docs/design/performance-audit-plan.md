# 内存、性能与响应：全面审核方案（v2）

> v2 依据独立复核重写。v1 的主要错误是**凭空设计了一套采集层**，而仓库已有 `ProcessMetrics` + `QualificationRun` + `qualification.ps1` + `qualification_summary.py`，且 `release_gate.py` 已规定验收阈值。本版改为"在既有测量栈上扩展"，并修正 5 处口径冲突与 3 个不可测指标。

上游：`docs/design/performance-program.md`（切片顺序）。
纪律：`docs/engineering.md` 原则 1–6；`docs/engineering/delivery-principles.md` VP1–VP10。

## 一、既有资产（先盘清，避免重复造）

| 资产 | 位置 | 已提供 |
|---|---|---|
| `processMetrics(pid)` | `src/diagnostics/ProcessMetrics.h` → `src/platform/windows/ProcessMetrics.cpp` | `working_set`、`private_bytes`、`handles`、`threads`、`cpu_seconds`、创建时间 |
| `processMemory(pid)` | 同上 | `working_set`、`private_bytes` |
| `measurementEnvironment()` | 同上 | 机器与环境指纹 |
| `QualificationRun` | `src/diagnostics/QualificationRun.*` | 场景编排：准备 → 预热 GUI → 空闲采样 → 落盘；JSONL 流式写盘防爆内存 |
| `qualification.ps1` / `qualification_summary.py` | `scripts/` | 采样聚合：`private_mib_p95`、`cpu_average_percent`、`max_sample_gap_seconds`、`core_ready_ms`、`ten_minute_idle_evidence` |
| `release_gate.py` | `scripts/` | 验收阈值：`private_mib_p95 ≤ 55`；托盘空闲 `cpu_average_percent ≤ 0.5`；`scope ∈ {GUI idle, lightweight tray idle}`；`comparison` 需 `same_core_config_os`、`cold_start_measured`、`tray_interaction_p95_ms ≤ 1000` |

**结论**：本方案不新建 `ProcessCounters`；只对 `ProcessMetrics` 做**增量扩展**，对 `QualificationRun` 做**场景扩展**。

## 二、口径统一（v1 的三处冲突）

| 量 | v1 写法（错） | 统一为 | 依据 |
|---|---|---|---|
| CPU 百分比 | 单核百分比 | **总 CPU% = Δcpu_seconds / 墙钟 / 逻辑核数 × 100** | `qualification_summary.py:71` 既有实现；`release_gate.py:57` 的 0.5% 阈值按此口径 |
| 内存增长 | 工作集 2 MiB/h | **私有字节 ≤ 1 MiB/h**，且以 `private_mib_p95` 为主要判据 | 工作集受 OS trim 与共享页影响；既有 72h 判据用私有字节 |
| 稳态时长 | `soak30m` | **≥ 600 秒**才算证据；长跑用既有 10 min / 1 h 档位 | `ten_minute_idle_evidence` 要求 `duration ≥ 600` |

**违反后果**：同一量两套分母会让容差含义漂移（1% 单核 ≈ 0.05% 总 CPU），属于 VP1 缺陷。

## 三、指标字典 v2

标注来源：`既有` = 现成实现可直接产出；`扩展` = 对既有实现加字段；`新增` = 需要新代码；`不测` = 当前环境下不可测，明确不承诺。

### 3.1 内存

| ID | 定义 | 来源 | 口径/判据 |
|---|---|---|---|
| `mem.client.private_p95` | 客户端进程私有字节 p95 | 既有 | ≤ 55 MiB（`release_gate.py`） |
| `mem.client.working_set` | 工作集（参考值，不作判据） | 既有 | 仅记录 |
| `mem.tree.private_p95` | **进程树**私有字节 p95（客户端 + core + TunService + WG 辅助） | 扩展 | 产品目的的核心指标 |
| `mem.handles` | 句柄数（场景末 + 峰值） | 扩展 | 不得单调增长 |
| `mem.threads` | 线程数 | 既有 | 不得单调增长 |
| `mem.gdi_objects` / `mem.user_objects` | GDI / User 对象 | 新增（`GetGuiResources`） | **仅真窗场景**；不设"10000 硬上限"说法（配额可配），只判"不增长" |
| `mem.cache_entries` | 5 处缓存条目总和 | 新增（各缓存开只读计数） | 与 `unbounded_icon_caches` 双向约束 |
| `mem.growth_private_mib_per_h` | 私有字节线性斜率（最小二乘） | 既有（`qualification_summary.py`） | ≤ 1 MiB/h |

### 3.2 性能

| ID | 定义 | 来源 | 口径/判据 |
|---|---|---|---|
| `perf.startup.process_to_window_ms` | 进程创建 → 主窗口可见 | 扩展（用 `processMetrics` 的创建时间） | 记录；冷启动须先清 DLL 缓存，否则不算 |
| `perf.startup.window_to_ready_ms` | 主窗口可见 → `initialized` | 既有（`initializationMs`） | 记录 |
| `perf.startup.core_ready_ms` | 内核就绪 | 既有 | `release_gate` 有阈值 |
| `perf.idle_cpu_total` | 空闲 60 s 的总 CPU%（见 §二） | 既有 | 托盘空闲 ≤ 0.5% |
| `perf.tree_cpu_total` | 进程树总 CPU% | 扩展 | 产品目的的核心指标 |
| `perf.sample_gap_s` | 采样最大间隔 | 既有（`max_sample_gap_seconds`） | 防"采样停了却显示正常" |
| `perf.timer_callbacks` | 60 s 内 timer 回调次数 | 新增（计数器） | 计数类，零容差；按周期整除校验 |
| `perf.model_rebuilds` | 60 s 内整表 reset 次数 | 新增（model 计数器） | 应与"数据真的变了"次数一致 |
| `perf.projection_us.p50/p95` | **投影段**耗时（改名，见 §四） | 新增 | 只覆盖同步投影 |
| `perf.log_throughput` | 注入 N 行后的处理速率 | 新增 | 记录 |

### 3.3 响应

| ID | 定义 | 来源 | 口径/判据 |
|---|---|---|---|
| `resp.stall_p99_ms` | 事件循环阻塞 **p99**（`Qt::PreciseTimer` 16 ms 心跳，`max(0, Δ−16)`） | 新增 | 需 `timeBeginPeriod(1)`；**只判 p99 与超阈次数，不判单次最大值** |
| `resp.stall_over_100` | 阻塞 > 100 ms 的次数 | 新增 | 计数类，零容差 |
| `resp.command_roundtrip_ms` | 命令 → `operationFinished` | 新增（信号已存在） | 按命令类型分组 |
| `resp.page_switch_ms` | `navigate()` → **首次 `frameSwapped`** | 新增 | **仅真窗**；offscreen 下不测、不承诺 |
| `resp.tray_interaction_p95_ms` | 托盘交互 p95 | 新增 | `release_gate` 要求 ≤ 1000 |
| `resp.input_to_filter_ms` | 键入 → 搜索过滤完成（不含重绘） | 新增 | 仅同步段 |

### 3.4 明确不测（v1 声称可测但实际不可测）

| v1 声称 | 为什么不可行 | v2 处理 |
|---|---|---|
| `resp.tray_menu_ms`（右键 → 菜单可见） | 需要真实输入注入；ADR0016 明写"菜单预构建不冒充 OS 点击/绘制延迟" | 改测 `resp.tray_interaction_p95_ms`（既有口径），真实点击延迟归入真机人工 |
| `resp.page_switch_ms`（含 paintEvent） | paint 发生在子控件，无统一回调；DWM 异步 | 改测 `frameSwapped`，且仅真窗 |
| `perf.repaint_us`（整次刷新） | `refresh()` 不是单一入口，异步部分测不到 | 改名 `projection_us`，只声称同步投影 |

## 四、场景矩阵（与字典一一对应）

| 场景 | `scope` | 触发 | 时长 | 覆盖面 | 可跑环境 |
|---|---|---|---|---|---|
| `startup-cold` | — | 冷启动 | 至首屏 | `perf.startup.*` | 真窗（需清缓存） |
| `startup-warm` | — | 热启动 | 至首屏 | 同上 | 真窗 |
| `gui-idle` | GUI idle | 窗口可见不操作 | 600 s | CPU、内存、stall | 真窗 |
| `tray-idle` | lightweight tray idle | 窗口隐藏常驻 | 600 s | CPU、内存 | 真窗 |
| `home` | — | 停首页 | 60 s | `projection_us`、stall | offscreen 可 |
| `data-connections` | — | 连接页 + 流量 | 60 s | `model_rebuilds`、`projection_us` | offscreen 可 |
| `proxy-owned` | — | 系统代理接管 | 60 s | CPU、命令往返 | 真窗 |
| `tun-tunnel` | — | TUN / 隧道运行 | 60 s | CPU、内存、stall | 真窗 |
| `import-bulk` | — | 导入大配置（500 节点） | 60 s | 启动、内存峰值 | offscreen 可 |
| `log-flood` | — | 注入 10 万行日志 | 60 s | `log_throughput`、内存 | offscreen 可 |
| `settings-search` | — | 连续键入 | 30 s | `input_to_filter_ms` | offscreen 可 |
| `theme-dpi` | — | 切换主题与 DPI | 30 s | 全量 re-polish、缓存重建 | 真窗 |
| `sleep-wake` | — | 睡眠 30 s 后唤醒 | 60 s | stall、timer 追帧 | 真窗（人工） |
| `soak-10m` / `soak-1h` | — | 空闲 + 周期刷新 | 600 s / 3600 s | 增长斜率、句柄 | 真窗 |

**对齐规则**：字典里每个 ID 至少出现在一个场景的"覆盖面"列；矩阵里有场景但字典无指标，视为无意义场景（门禁检查双向）。

## 五、融合价值指标（产品目的的直接回答）

`release_gate.py` 的 `comparison` 已要求 `same_core_config_os` 与 `cold_start_measured`，但没有"融合更省"的数字。补三项：

| ID | 定义 |
|---|---|
| `fusion.tree_1core` | 1 个内核运行时进程树私有字节 / CPU |
| `fusion.tree_2core` | 2 个内核同时运行时同上 |
| `fusion.ratio_vs_standalone` | `tree_2core ÷ (单独运行内核 A + 单独运行内核 B 之和)` |

判据：`ratio < 1.0` 才谈得上"融合更省"；`≥ 1.0` 必须如实写出，不得省略。

## 六、采集实现（在既有栈上扩展）

| 改动 | 文件 | 说明 |
|---|---|---|
| 扩展 `processMetrics` | `src/platform/windows/ProcessMetrics.cpp` | 加 `peak_working_set`、`gdi_objects`、`user_objects`（`GetGuiResources`）、进程树求和辅助 |
| 扩展 `QualificationRun` | `src/diagnostics/QualificationRun.*` | 支持场景名与 `scope`、进程树采样、`projection_us`、stall 采样、命令往返 |
| 新增场景驱动 | `src/diagnostics/PerfScenarios.*` | 只做"按场景脚本执行动作"（导航、键入、注入日志、导入），不承担采样与写盘 |
| 新增 stall 看门狗 | `src/diagnostics/StallWatchdog.*` | `Qt::PreciseTimer` + `timeBeginPeriod(1)`，统计 p99 与超阈次数 |
| 新增聚合脚本 | `scripts/measure_ui_perf.py` | 读 `QualificationRun` 产物，产出 `perf.json` 与 `checks.performance` / `checks.comparison` |

**关于探针开关（v1 的错误）**：`--smoke-test` 是**运行期**参数，打包是同一份二进制，v1 的"编译期开关让生产零开销"不成立。
v2 的规则改为：**探针只在 `--qualification-*` 运行时启用**（`QualificationRun` 已具备"普通启动从不实例化"的约定），生产路径不引用探针代码；静态审计检查 `src/ui`/`src/core` 不得出现 `PerfProbe`/`StallWatchdog` 引用。

## 七、门禁

### 7.1 与发布门对接

`measure_ui_perf.py` 必须产出 `release_gate.py` 能消费的形态：

```json
{ "checks": { "performance": {"status": "pass", "artifacts": ["perf.json"]},
              "comparison": {"same_core_config_os": true, "cold_start_measured": true,
                             "tray_interaction_p95_ms": 320} } }
```

缺生产者时 `release_gate` 永远 block——这是当前真实状态，必须在 `project-status.md` 登记为债务。

### 7.2 噪声判定（v1 缺失）

| 规则 | 内容 |
|---|---|
| 复测 | 超容差时**同场景再跑一次**；两次都超才判劣化 |
| 统计量 | 延迟用 **p50/p95**，不用最大值；CPU/内存用中位数 |
| 计数 | 按"周期整除"换算理论值（60 s 内 15 s timer 应为 4 次），±1 视为正常 |
| 容差 | 内存 10% 或 8 MiB 取大；CPU 0.5 个百分点；延迟 20% 或 5 ms 取大；**计数零容差** |
| 缺指标 | 失败（不允许跳过）；但**只在具备该场景环境时**要求（offscreen 下不要求 GDI） |

### 7.3 静态审计

`scripts/check_perf_antipatterns.py`：

| 模式 | 识别方式 | 例外 |
|---|---|---|
| UI 线程 `waitForFinished` / `waitForReadyRead` / `sleep` | 正则 + **上下文 5 行**（含 lambda、`Async.h` 包装） | 无 |
| 运行期 `setStyleSheet` | 正则 + 排除启动装配段 | 启动阶段白名单按**函数**而非文件 |
| `refresh()` 内 `reset()` / `setRowCount(0)` | 函数范围扫描（不按行） | 数据源更换 |
| `paintEvent` 内分配 / `QJsonObject` / `QString::arg` 链 | 函数范围扫描 | 已缓存命中 |
| UI 线程 `QFile` / 目录遍历 | 正则 + 上下文 | 无 |
| 无界缓存成员 | 字段名 + 有无上限逻辑 | 键空间有界且已证明 |

**已知 4 处合法命中预先登记**：`UiTheme.cpp:53`、`WidgetStyle.cpp:122`、`CoreManager.cpp:57-58`（启动装配段），allowlist 用**函数级**条目。

## 八、审核程序

### 8.1 前置
- 构建 hash 与基线一致；机器空闲（CPU < 5%）；电源计划高性能；无调试器；证据目录为空。
- **冷启动**场景须先重启或清 DLL 页缓存，否则不算冷启动。

### 8.2 执行
1. `Mlash.exe --qualification-performance --data-dir <隔离目录> --scenario <name> --report <dir>`（复用既有参数族，新增 `--scenario`）。
2. 每个场景 3 次（`soak-1h` 1 次）；合并中位数并保留三次原始值。
3. `python scripts/measure_ui_perf.py --check --evidence <dir>`。
4. `python scripts/check_perf_antipatterns.py`。

### 8.3 判定
| 结论 | 条件 |
|---|---|
| 通过 | 全部指标在容差内；静态审计 0 新命中 |
| 需修订 | 任一指标超差且复测确认；或静态审计新命中 |
| 不可交付 | `stall_over_100` > 0；或 `mem.growth_private_mib_per_h` > 1；或句柄单调增长；或 `fusion.ratio_vs_standalone ≥ 1.0` 且未如实披露 |

### 8.4 证据五件套
`perf.json`（含三次原始值与 `executable_sha256`）、`environment.json`、`scenarios/<name>/`（JSONL 原始采样）、`antipatterns.txt`、`verdict.md`（逐项超差根因）。

## 九、劣化定位顺序

1. 看离散度（三次差异大 → 环境问题）
2. 看场景相关性（只有某场景慢 → 定位该场景路径）
3. 看原因指标（`model_rebuilds`、`timer_callbacks`）再看结果指标（`projection_us`）
4. 与上一版 `perf.json` 逐指标差比
5. 最后读代码，以静态审计新增命中为线索

## 十、不做清单

| 不做 | 理由 |
|---|---|
| ETW / WPA 深度剖析 | 本轮目标是基线，不是端到端剖析 |
| 跨机器数字对比 | 不可复跑 |
| 为过门禁放宽容差 | 属改判据，须进偏离登记 |
| 用单次最大值判定卡顿 | 一次抖动即红，必然被绕过 |
| 声称 offscreen 下的 GDI/帧同步指标 | 环境中不存在 |

## 十一、交付物与 DoD

| 编号 | 交付物 | DoD |
|---|---|---|
| A1 | `ProcessMetrics` 扩展（峰值、GDI/user、进程树） | 单测覆盖每字段；失败路径返回 Result 而非崩溃 |
| A2 | `QualificationRun` 扩展（场景、进程树、stall、投影耗时） | 既有 10 分钟空闲证据不回归；新增字段进报告 |
| A3 | `PerfScenarios` + `StallWatchdog` | 各有 CONTRACT 头与单测；生产路径 0 引用 |
| A4 | `measure_ui_perf.py` | 产出 `checks.performance` / `checks.comparison`；`--check/--write/--self-test`；自检含"上升必报""复测防抖" |
| A5 | `check_perf_antipatterns.py` | 六类模式；函数级 allowlist；自检含"新命中必报" |
| A6 | `tests/perf_baseline.json` | 场景 × 指标；含三次原始值与环境指纹 |
| A7 | 首次审核报告 | 超差项有根因；无超差则写"基线已建立" |

**债务登记**：`release_gate.py` 的 `performance`/`comparison` 目前**无生产者**，是既有债务，本方案 A4 完成后消除。在此之前，任何"性能已达标"的表述都不成立（VP5）。

## 十二、v1 → v2 修正记录

| v1 的问题 | v2 的处置 |
|---|---|
| 新建 `ProcessCounters`，与既有 `ProcessMetrics` 重复 | 删除，改为扩展既有模块 |
| 未提 `QualificationRun` / `qualification_summary.py` / `release_gate` 阈值 | 全篇以其为准，阈值直接引用 |
| CPU 用单核百分比 | 统一为总 CPU%（除以逻辑核数），与既有实现一致 |
| 增长判据用工作集 2 MiB/h | 改为私有字节 1 MiB/h，与既有 72h 判据一致 |
| `soak30m` 与"三次取中位数"自相矛盾 | 改为 ≥600 s 证据档位，长跑 1 h 跑 1 次 |
| `if constexpr` 编译期探针 | 改为运行期 `--qualification-*` 门控 |
| `page_switch_ms`/`tray_menu_ms`/`repaint_us` 不可测 | 改测 `frameSwapped`、既有托盘口径、`projection_us`，并把不可测项写进"不测"表 |
| 场景矩阵与字典不对齐 | 双向对齐 + 14 个场景 |
| 缺"融合更省"指标 | 新增 `fusion.*` 三项，直接回答产品目的 |
| 门禁可能永远红 | 加复测规则、p50 统计、计数按周期整除、环境相关指标按环境要求 |