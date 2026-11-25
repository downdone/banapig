# 内存、性能与响应：全面审核方案

本文件是执行手册，不是愿景。它规定**测什么、怎么测、测几次、多少算劣化、劣化后怎么定位**。

上游：`docs/design/performance-program.md`（切片与顺序）。本文件把它展开到可执行粒度。
纪律：`docs/engineering/delivery-principles.md`（VP1–VP10），尤其是 VP5（未验即未达）与 VP6（结论必须可复跑）。

## 一、为什么要审这三项

产品目的是"多个内核融合进一个软件，减少实例、维护成本、内存与 CPU 开销"。因此：

- **内存**：融合的前提是"比分别运行更省"；省不了，产品目的就不成立。
- **性能**：内核转发是数据面，UI 抢 CPU 会直接影响吞吐。
- **响应**：多内核意味着更多后台活动，界面卡顿会被归因为"软件变重"。

三者必须**同时**审，只测其中一个会得出错误结论（例如"省内存"靠的是让 UI 卡住采样）。

## 二、指标字典

每个指标都有唯一 ID，报告与门禁只引用 ID。所有指标都注明**采集点**与**单位**。

### 2.1 内存（`mem.*`）

| ID | 定义 | 采集点 | 单位 |
|---|---|---|---|
| `mem.working_set` | 进程工作集（`GetProcessMemoryInfo` → `WorkingSetSize`） | 场景结束时 | MiB |
| `mem.private_bytes` | 私有提交（`PrivateUsage`） | 场景结束时 | MiB |
| `mem.peak_working_set` | 场景内峰值工作集（每 500 ms 采样取最大） | 场景全程 | MiB |
| `mem.gdi_objects` | `GetGuiResources(hProcess, GR_GDIOBJECTS)` | 场景结束时 | 个 |
| `mem.user_objects` | `GetGuiResources(hProcess, GR_USEROBJECTS)` | 场景结束时 | 个 |
| `mem.growth_30m` | 30 分钟长跑中工作集线性斜率 | 长跑场景 | MiB/小时 |
| `mem.cache_entries` | 图标/字形/位置缓存条目总和 | 场景结束时 | 个 |
| `mem.model_rows` | 连接表、节点表、日志缓冲的行数 | 场景结束时 | 行 |

**判据**：GDI/User objects 不得持续增长（Windows 每进程上限 10000）；`mem.growth_30m` 超过 2 MiB/h 视为泄漏嫌疑。

### 2.2 性能（`perf.*`）

| ID | 定义 | 采集点 | 单位 |
|---|---|---|---|
| `perf.startup.process_to_window` | 进程起 → 主窗口 `showEvent` | 启动 | ms |
| `perf.startup.window_to_ready` | 主窗口可见 → 首屏数据就绪（`initialized`） | 启动 | ms |
| `perf.startup.total` | 进程起 → 首屏可用（现 `ready_ms`） | 启动 | ms |
| `perf.idle_cpu` | 静置 60 s 的平均 CPU（`GetProcessTimes` 差值 / 墙钟） | 空闲场景 | % 单核 |
| `perf.home_cpu` | 首页可见 60 s 的平均 CPU | 首页场景 | % 单核 |
| `perf.tunnel_cpu` | 隧道运行 + 数据页 60 s 的平均 CPU | 隧道场景 | % 单核 |
| `perf.timer_wakeups` | 60 s 内 timer 回调次数（探针计数） | 各场景 | 次/分 |
| `perf.repaint_us.p50` | 一次状态刷新的耗时中位数（`QElapsedTimer` 包裹 `refresh()`） | 首页/数据页 | µs |
| `perf.repaint_us.p95` | 同上 95 分位 | 同上 | µs |
| `perf.model_rebuilds` | 60 s 内整表 reset 次数（探针计数） | 数据页 | 次 |
| `perf.log_throughput` | 每秒处理的日志行数（人为注入 N 行） | 日志场景 | 行/秒 |

**判据**：`perf.idle_cpu` 是融合价值最直接的证据；`perf.model_rebuilds` 应与"数据真的变了"次数一致，而不是与刷新次数一致。

### 2.3 响应（`resp.*`）

| ID | 定义 | 采集点 | 单位 |
|---|---|---|---|
| `resp.event_loop_stall_ms` | 事件循环最大阻塞（16 ms 心跳的实测间隔最大值 − 16） | 各场景全程 | ms |
| `resp.page_switch_ms` | 点击导航 → 目标页首帧（`navigate()` 到 `paintEvent` 返回） | 页面切换 | ms |
| `resp.tray_menu_ms` | 托盘图标的右键 → 菜单可见 | 托盘 | ms |
| `resp.command_roundtrip_ms` | 命令发起 → `operationFinished`（分代理开关/隧道连接/配置切换） | 命令 | ms |
| `resp.input_to_frame_ms` | 搜索框键入 → 结果区重绘 | 设置搜索 | ms |

**判据**：`resp.event_loop_stall_ms` 超过 100 ms 记一次"卡顿事件"；超过 500 ms 记为缺陷。

## 三、采集架构

### 3.1 模块划分（遵循"一模块一文件"）

| 文件 | 职责 | 依赖 |
|---|---|---|
| `src/app/PerfProbe.h/.cpp` | 采样器门面：场景开始/结束、指标快照、写入 `perf.json` | 仅 `domain` |
| `src/app/PerfSampler.h/.cpp` | 周期采样（工作集、CPU、缓存条目） | `platform` 的计数器接口 |
| `src/platform/windows/ProcessCounters.h/.cpp` | `GetProcessMemoryInfo`、`GetGuiResources`、`GetProcessTimes` 封装 | Win32 |
| `src/app/StallWatchdog.h/.cpp` | 16 ms 心跳测事件循环阻塞 | Qt Core |
| `tests/perf_baseline.json` | 基线（只降不升的棘轮） | — |

**为什么拆四个文件**：平台调用、周期采样、场景编排、卡顿检测是四件不同的事，混在一个类里就没法单测平台无关的部分。

### 3.2 生产零开销

```cpp
// PerfProbe 的入口形态：enabled 是编译期常量，生产构建下整段被优化掉
if constexpr (kPerfProbeEnabled) { ... }
```

`kPerfProbeEnabled` 由 CMake 选项控制，仅在 `--smoke-test` 构建（当前打包配置）为 true。
**门禁**：`check_perf_antipatterns.py` 检查生产路径（`src/ui`、`src/core`）不得引用 `PerfProbe`。

### 3.3 采样时机

| 场景 | 触发 | 时长 | 采集 |
|---|---|---|---|
| `startup` | 进程起 | 至首屏可用 | 三段启动 |
| `idle` | 首屏后不操作 | 60 s | CPU、唤醒、阻塞、内存 |
| `home` | 停在首页 | 60 s | CPU、repaint、阻塞、内存 |
| `data` | 连接页 + 用户流量 | 60 s | repaint、重建次数、内存 |
| `tunnel` | 隧道连接 + 数据页 | 60 s | CPU、内存、阻塞 |
| `soak30m` | 空闲 + 周期刷新 | 30 min | 内存斜率、句柄、缓存 |
| `bulk` | 大配置（500 节点 / 2000 连接） | 60 s | repaint、启动、内存 |

## 四、基线建立

1. 同一构建、同一机器、**无人使用**（CPU 负载 < 5%）。
2. 每个场景跑 **3 次**，取**中位数**；三次的结果一并入库（便于看离散度）。
3. 记录环境：构建 hash、Qt 版本、OS 版本、CPU 型号、内存容量。
4. 写入 `tests/perf_baseline.json`，由 `measure_ui_perf.py --write` 生成。

**噪声处理**：判定劣化用"中位数 × (1 + 容差)"，容差按指标类型给：

| 指标类型 | 容差 |
|---|---|
| 内存（MiB） | 10% 或 8 MiB，取大者 |
| CPU（%） | 0.5 个百分点 |
| 延迟（ms） | 20% 或 5 ms，取大者 |
| 计数（次） | 0（必须严格不增） |

## 五、门禁设计

`scripts/measure_ui_perf.py`：

```
--check          对比基线，超出容差即失败
--write          重写基线（必须说明理由）
--json           输出全部指标
--self-test      造"指标上升/下降/在容差内"三种样本
```

规则：
1. 棘轮**只降不升**；需要放宽必须改基线并写明原因，且进"偏离登记"。
2. 计数类（`perf.timer_wakeups`、`perf.model_rebuilds`）**零容差**。
3. 缺指标视为失败（不允许"没采到就跳过"）。
4. 基线文件按场景分组，缺场景即失败。

## 六、静态审计清单（可与运行时并行，进 CI）

`scripts/check_perf_antipatterns.py` 扫描下列模式，命中即报（带 allowlist 与棘轮）：

| 模式 | 为什么 | 例外 |
|---|---|---|
| UI 线程 `waitForFinished` / `waitForReadyRead` / `QThread::sleep` | 直接阻塞事件循环 | 无（必须改异步） |
| 运行期 `setStyleSheet` | 触发全量 polish，代价极高 | 仅启动装配阶段允许 |
| `refresh()` 内 `reset()` / `setRowCount(0)` | 整表重建，丢滚动与选区 | 数据源真的换了 |
| `paintEvent` 内 `new` / `QPixmap` 构造 | 每帧分配 | 已缓存并命中 |
| `paintEvent` 内 `QJsonObject` / `QString::arg` 链 | 每帧解析与拼接 | 无 |
| `QFile` / 目录遍历在 UI 线程 | 磁盘 I/O 阻塞 | 无 |
| 无上限 `QHash/QMap` 成员（名字含 cache/icons 且无上限逻辑） | 单调增长 | 键空间有界且已证明 |
| `QDateTime::currentDateTime` 在 16 ms 级路径 | 时间查询开销 | 无 |

**门槛**：新命中必须为 0；存量命中进 `tests/perf_antipatterns_baseline.txt`，只许减少。

## 七、审核程序（每次发布前）

### 7.1 前置条件

- [ ] 构建 hash 与 `perf_baseline.json` 记录的构建一致，或已重写基线
- [ ] 机器空闲（CPU < 5%），电源计划为"高性能"
- [ ] 无调试器、无性能分析器附加
- [ ] 证据目录为空（禁止复用旧截图/旧 JSON）

### 7.2 执行步骤

1. 跑 `scripts/measure_ui_perf.py --check` 之前的**采集**：`Mlash.exe --perf-audit --scenario all --evidence <dir>`。
2. 七个场景各跑 3 次（`soak30m` 只跑 1 次，30 分钟）。
3. 合并中位数 → `perf.json`。
4. `python scripts/measure_ui_perf.py --check --evidence <dir>`。
5. `python scripts/check_perf_antipatterns.py`。
6. 对每个**超出容差**的指标，按 §8 定位并记录根因。

### 7.3 判定

| 结论 | 条件 |
|---|---|
| 通过 | 全部指标在容差内；静态审计 0 新命中 |
| 需修订 | 任一指标超容差，或静态审计有新命中 |
| 不可交付 | 出现 ≥500 ms 卡顿事件，或 `mem.growth_30m` > 2 MiB/h，或 GDI 句柄持续增长 |

### 7.4 证据清单（缺一不可）

```
<dir>/perf.json              中位数与三次原始值
<dir>/environment.json       构建 hash、Qt、OS、CPU、内存
<dir>/scenarios/<name>/      每场景的原始采样
<dir>/antipatterns.txt       静态审计输出
<dir>/verdict.md             判定与超差项根因
```

## 八、劣化定位手段

按顺序用，避免一上来就读代码：

1. **看离散度**：三次差异大 → 是环境干扰，不是回归。
2. **看场景相关性**：只有 `home` 慢 → 看首页 refresh 路径；只有 `tunnel` 慢 → 看采样链与投影。
3. **用计数指标定位**：`perf.model_rebuilds`、`perf.timer_wakeups` 是"原因"，`perf.repaint_us` 是"结果"；先看原因。
4. **差分基线**：与上一版 `perf.json` 逐指标比对，只关注同向变化。
5. **最后才看代码**，并用 `check_perf_antipatterns.py` 的新增命中作为线索。

## 九、风险与反模式

| 风险 | 表现 | 对策 |
|---|---|---|
| 探针影响测量 | 开启探针后延迟反而升高 | 探针开销预先测量，> 1 ms/场景即拆分成独立进程 |
| 机器差异 | CI 与开发机数字不可比 | 基线绑定机器指纹，跨机器只比"同向趋势" |
| 容差过宽掩盖回归 | 每次都"在容差内" | 计数类零容差；每季度复核容差 |
| 只优化好测的 | 只改 repaint，不动采样链 | 指标字典覆盖三类，缺一项即审核不通过 |
| 把缓存当优化 | 缓存无上限，长跑反而更慢 | `mem.cache_entries` 与 `unbounded_icon_caches` 双向约束 |

## 十、不做清单

| 不做 | 理由 |
|---|---|
| ETW / WPA 深度追踪 | 本轮目标是建立基线，不是端到端剖析；需要时再引入 |
| 跨机器性能对比 | 无受控环境，结论不可复跑（VP6） |
| 为通过门禁而放宽容差 | 等价于改判据而非改实现，须进偏离登记 |
| 在 UI 线程做"临时"同步 I/O | 即使测不出，也违反原则 |

## 十一、交付物与 DoD

| 编号 | 交付物 | DoD |
|---|---|---|
| A1 | `PerfProbe` + 平台计数器 + 卡顿看门狗 | 四文件、各有 CONTRACT 头、有单测；生产构建零引用 |
| A2 | `scripts/measure_ui_perf.py` | `--check/--write/--json/--self-test` 齐备；自检含"上升必报" |
| A3 | `tests/perf_baseline.json` | 七场景 × 全部指标；含三次原始值与环境指纹 |
| A4 | `scripts/check_perf_antipatterns.py` | 八类模式；基线棘轮；自检含"新命中必报" |
| A5 | 审核证据目录 | 五件套齐全，判定可复跑 |
| A6 | 首次审核报告 | 每个超差项有根因；无超差则写明"基线已建立" |

**未验声明**：A1–A4 完成前，任何"性能已优化"的表述都不成立（VP5）。