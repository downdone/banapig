# 性能优化方案

> 本文件只保留**切片与顺序**。指标定义、阈值、场景、门禁、证据形态一律以
> [全面审核方案](performance-audit-plan.md)（v4）为唯一事实源；两处冲突时以该文件为准。
>
> 历史说明：本文件早期版本曾提出 `PerfProbe` 编译期开关、`repaint_us`、`startup_ready_ms` 等设计，
> 经复核判定不可执行（`--smoke-test` 是运行期参数、`refresh()` 非单一入口），已被 v4 取代，此处不再重复。

产品目的是"把多个内核融合在一个软件里，减少实例、维护成本、内存与 CPU 开销"。性能不是附加项，是这个目的的**直接度量**。

本方案遵循 `docs/engineering.md` 的七阶段流程与原则 1–6，验证纪律遵循 `docs/engineering/delivery-principles.md`（VP1–VP10）。

## 事实核对表

本表把方案里**引用既有代码的每一条事实**绑定到可执行核对。`scripts/check_doc_claims.py` 逐行验证；
数值抄错、接口不存在、能力判断错误都会在此失败。**新增断言必须进表，否则等于没被核对。**

| 断言 | 核对 | 期望 |
|---|---|---|
| 资格模式禁止写系统代理 | line:src/diagnostics/QualificationRun.cpp:27 | writeProxy |
| 资格模式看门狗 45 秒 | line:src/diagnostics/QualificationRun.cpp:58 | 45000 |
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
| 现有 CLI 是 --qualification-seconds | line:src/main.cpp:57 | qualification-seconds |
| 资格运行要求 data-dir 与报告路径 | line:src/main.cpp:64 | qualification-report |

## 一、当前事实（不是估计）

以下都是仓库里可查的现状，先摆出来，避免凭感觉优化。

| 事实 | 数值 | 来源 |
|---|---|---|
| 常驻 timer | 26 | `tests/ui_resource_baseline.json` |
| 采样器 | 12 | 同上 |
| 进程数 / 服务数 | 2 / 1 | 同上 |
| 有上限的缓存 | 4 处 | 同上 |
| **无界图标缓存** | **5 处** | `unbounded_icon_caches`：`NodeNameDelegate::icons_`、`NodePresentation::assets`、`TrayController::icons`、`TrayController::menuIcons_`、`UiIcons::cache` |
| 同周期采样链 | 2 条 2000 ms | `connections`（`AppController::connectionsTimer_`）与 `home-metrics`（`HomeMetrics::timer_`） |
| 隧道观测重建 | 每次调用构造一份 QJsonObject（7 个注入键 + 载荷） | `AppControllerWireGuard.cpp` |
| 运行时探针 | **未实现**（V5） | `runtime_probes.implemented=false` |

**复跑方式**（本表每一行都能重算）：

```powershell
python scripts/measure_ui_resources.py --json | Select-String 'resident_timers|sampler_timers|unbounded_icon_caches|runtime_probes'
Select-String -Path src/ui -Pattern 'tunnelLink\(\)' | Measure-Object
Select-String -Path src/app -Pattern 'QJsonObject AppController::wireGuardObservation'
```

**结论：现在没有可信的内存/CPU 数字。** 在没有基线的情况下做"优化"违反原则 3（收益必须可度量），所以第一步不是改代码。

## 二、总目标与验收口径

| 指标 | 定义 | 现状 | 目标 |
|---|---|---|---|
| `startup_ready_ms` | 进程启动 → 首屏可用（已有 `ready_ms`） | 未建分布，单次观测 856–1287 ms | 建立 p50/p95 基线，后续只降不升 |
| `working_set_mb` | 首页可见、隧道运行时的进程工作集 | 未知 | 建立基线 |
| `idle_cpu_pct` | 静置 60 秒的平均 CPU | 未知 | 建立基线；目标"融合两内核后仍低于分别运行之和" |
| `repaint_us` | 首页/数据页一次状态刷新耗时 | 未知 | 建立基线，后续只降不升 |
| `resident_timers` | 常驻 timer 数 | 26 | 只降不升（棘轮已有） |
| `unbounded_caches` | 无上限缓存数 | 5 | 降到 0 |

**不做承诺**：本方案不预设"降低 X%"。所有百分比必须由 P0 建立的基线给出，未测之前一律写"待测"。

## 三、切片

按原则 4（一次一提交一片）与原则 5（隔离到最小可测），拆成 7 片。P0 是地基，其余可并行但**必须先有 P0**。

### P0 度量地基（前置，必做）

**措施**
1. 新增 `scripts/measure_ui_perf.py`：在冒烟运行结束后读取 `perf.json`，与 `tests/perf_baseline.json` 做棘轮比较（只降不升）。
2. 冒烟产物增加 `perf.json`：`startup_ready_ms`、`working_set_mb`、`idle_cpu_pct`、`resident_timer_count`、`sampler_active_count`、`cache_entries`、`process_tree`。
3. 探针实现放在 `src/app/PerfProbe.{h,cpp}`：只在 `--smoke-test` 且显式开关下采样，生产路径零开销（`if (!enabled) return;` 且 enabled 为编译期常量 false）。

**依据**：`runtime_probes.implemented=false`，五项探针原因已写明（静态扫描无法证明运行期状态）。

**效果**：把"感觉慢"变成可比较的数字；后续每一片都能证明自己没让别处变慢。

**DoD**
- `python scripts/measure_ui_perf.py --check` 在干净树上 exit 0，改坏基线 exit 1；
- `--self-test` 覆盖"指标上升必报""指标下降不报"；
- 冒烟产出 `perf.json` 且字段齐全；
- 生产构建下探针代码不进入热路径（代码审查确认 `enabled` 恒 false 分支被编译器消除）。

**不改**：不改现有 `measure_ui_resources.py` 的静态口径；不引入第三方 profiler。

### P1 消除重复投影计算

**措施**
- `linkStates()` 结果按"输入版本号"缓存：`AppController` 维护 `linkRevision_`，任何影响投影的状态变更递增；`linkStates()` 命中缓存则直接返回引用。
- `tunnelLink()`、`tunnelDetail()`、`tunnelMetrics()` 共用一次观测解析，不再各自解析 `routes`/`peers`。
- UI 里 `controller_->tunnelLink()` 在同一个表达式出现两次的 3 处，改为先存局部值。

**依据**：`wireGuardObservation()` 每次构造 QJsonObject；`tunnelMetrics()` 与 `tunnelDetail()` 各解析一遍 peers 与 routes；`tunnelLink()` 在 `src/ui` 有 12 处调用、其中 3 处同一表达式调用两次。

**效果**：一次界面刷新从"多次投影 + 多次 JSON 构造"降到"一次"。

**DoD**：`repaint_us` 不升（P0 基线）；新增用例断言"同一版本号内多次调用只解析一次"（用计数器注入）；`linkStates()` 返回引用后**不得**出现悬垂（沿用 VP2 教训：调用方按值持有或立即使用）。

**不改**：不改变投影规则本身（`LinkProjection` 语义不动）。

### P2 合并同周期采样链

**措施**：`connections`（2000 ms）与 `home-metrics`（2000 ms）共享一个 tick 源，各自采样函数独立，避免两套 timer 对齐漂移。

**依据**：两条链同为 2000 ms，同源可省一次唤醒与一次锁竞争。

**效果**：静置唤醒次数下降；`sampler_active_count` 只降不升。

**DoD**：`idle_cpu_pct` 不升；两条链的现有用例全绿；`measure_ui_resources.py --check` 的 `chains` 不新增。

**不改**：不合并 `core-health`(15 s) 与 `window-refresh`(8 s)——周期不同，合并会改变语义。

### P3 表格更新局部化

**措施**：连接表与节点表在数据变化时做按行 diff（按 id 定位），不再整表 reset。

**依据**：整表 reset 会丢失滚动位置与选区，且是全量重绘；连接页 2 秒一刷新，是最热的表。

**效果**：`repaint_us` 下降；滚动位置不再被刷新打断（可测的行为改进）。

**DoD**：新增用例"刷新后选中行与滚动位置不变"；`repaint_us` 下降。

**不改**：不改 `ActivityTableModel` 的列定义与排序语义。

### P4 无界缓存收口

**措施**：5 处无界图标缓存加上限（按绘制尺寸与图标名做键，LRU 上限 128）。

**依据**：`unbounded_icon_caches` 五项已列出；图标缓存的键空间随主题 × 尺寸 × 图标数增长。

**效果**：长时间运行不再单调增长工作集。

**DoD**：`measure_ui_resources.py` 的 `unbounded_icon_caches` 归零；新增用例"超过上限后条目数不超过 128"。

**不改**：不改图标绘制逻辑与缓存键语义（只加上限）。

### P5 启动路径拆分

**措施**：把 `ready_ms` 拆成三段：进程起 → 主窗口可见 → 首屏数据就绪；三段分别记录到 `perf.json`。

**依据**：现有 `ready_ms` 混在一起，无法判断慢在加载、建窗还是首次采样。

**效果**：定位启动瓶颈；后续优化有靶子。

**DoD**：`perf.json` 三段齐全；冒烟用例断言三段单调（起 ≤ 可见 ≤ 就绪）。

**不改**：不改变启动顺序与 `--smoke-test` 的等待策略。

### P6 日志与连接表上限复核

**措施**：复核日志缓冲与连接表的上限是否按"行数"而非"字节"限制；统一为行数 + 字节双上限。

**依据**：长跑场景下日志是主要增长源；现有上限口径未统一。

**效果**：长跑工作集平稳。

**DoD**：`perf.json` 在 30 分钟模拟下工作集斜率 ≤ 基线；新增用例"超过上限自动裁剪"。

**不改**：不改日志格式与脱敏规则。

## 四、顺序与依赖

```text
P0（地基，必做且最先）
 ├─ P1 重复投影      ┐
 ├─ P2 采样链合并    ├─ 可并行，但每片都要用 P0 的数字证明
 ├─ P4 缓存收口      ┘
 ├─ P3 表格局部更新（依赖 P1 的投影缓存）
 ├─ P5 启动拆分（独立）
 └─ P6 上限复核（独立）
```

## 五、不做清单

| 不做 | 理由 |
|---|---|
| 引入第三方 profiler / 基准框架 | 违反原则 3 的最小化；Qt 自带能力足够 |
| 多线程渲染或 Qt Quick 重写 | 违反"no QML"约定，收益与风险不成比例 |
| 调整内核（mihomo/WireGuard）参数 | 不属于本项目职责，且会改变网络语义 |
| 为性能牺牲语义（如跳过状态校验） | 违背原则 1 与既有不变量 |
| 预先承诺百分比目标 | 无基线时的百分比是编造（VP6） |

## 六、门禁与验证

| 检查 | 脚本 | 何时 |
|---|---|---|
| 静态资源棘轮 | `measure_ui_resources.py --check` | 每次提交 |
| 运行时性能棘轮 | `measure_ui_perf.py --check`（P0 新建） | 每次冒烟 |
| 缓存上限 | `measure_ui_resources.py` 的 `unbounded_icon_caches` | 每次提交 |
| 行为不回归 | 现有 101 条 CTest | 每片 |

**验证分层**（VP5）：静态基线属"自动测试"；`perf.json` 属"打包冒烟"；真实工作集与 CPU 属"真机人工"，未跑不得写达成。

## 七、风险

1. **测量本身影响测量**：探针在冒烟进程内采样，需确认开销 < 1 ms/次，否则结论失真。
2. **缓存化的失效时机**：P1 的 `linkRevision_` 若漏更新，会出现"界面不刷新"——比慢更严重。必须配"状态变更后必须重算"的用例。
3. **P3 的 diff 正确性**：行复用会带来"更新到错误行"的风险，需要 id 唯一性保证（现值对象是否保证唯一，待 P3 设计阶段确认）。

## 八、阶段交付

按七阶段流程，本文件完成"功能定义 + 技术选型"。每片开工前还需各自补齐：

- 架构设计（模块边界落在哪）：P1 涉及 `app` 与 `domain`，需 ADR；
- 模块设计（一个模块一个文件）：P0 的 `PerfProbe`；
- 接口设计（对外契约与 CONTRACT 头）：P0/P1 必写；
- 安全设计：P0 会读进程工作集与进程树，不得输出用户路径（沿用 `check_document_privacy.py` 的规则）。