# 性能优化方案

> 状态：proposal；设计/验收方案，不代表已实现或通过。当前任务与主题归属见[文档入口](../README.md)。

> 本文件只保留**切片与顺序**。指标定义、阈值、场景、门禁、证据形态一律以
> [全面审核方案](performance-audit-plan.md)（v4）为唯一事实源；两处冲突时以该文件为准。
>
> 历史说明：本文件早期版本曾提出 `PerfProbe` 编译期开关、`repaint_us`、`startup_ready_ms` 等设计，
> 经复核判定不可执行（`--smoke-test` 是运行期参数、`refresh()` 非单一入口），已被 v4 取代，此处不再重复。

产品目的是"把多个内核融合在一个软件里，减少实例、维护成本、内存与 CPU 开销"。性能不是附加项，是这个目的的**直接度量**。

本方案遵循 `docs/engineering.md` 的七阶段流程与原则 1–6，验证纪律遵循 `docs/engineering/delivery-principles.md`（VP1–VP10）。

## 事实核对表

与本方案共用的15项事实由[全面审核方案的核对表](performance-audit-plan.md#事实核对表)唯一维护和机检，不复制数值、路径与行号。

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
## PT21 当前执行增量（2026-12-04）

本节为当前性能专题，替代上文尚未实现的PerfProbe设想、旧timer/缓存数字与预设施工顺序；正式资格指标仍归performance-audit-plan。先测当前代码，不据2026-11-25数字宣称当前性能或按500节点外推大规模。

七阶段：功能定义为大连接集合排序/绘制/稀疏采样不卡住日常操作，同时建立可见/隐藏资源基线；选型继续Qt计时器、Qt模型与既有ProcessMetrics，无外部profiler；架构保持Controller状态写入、UI模型纯展示及资格平台拒绝OS写入；模块复用PerfGuiTests/ActivityTableModel，先有相同测量夹具再改模型；协议只新增隔离测试JSON（规模、20原始样本、p50/p95、语义摘要、信号影响范围和二进制身份），无用户持久格式变化；接口沿原data/setRows及Qt角色，候选为按角色/列延迟格式化和同ID稀疏通知；安全不输出真实连接/订阅，不改网络/代理/权限，测试只用生成数据，资源采样使用既有只读平台。

基线：模型1000和10000连接，每场景独立进程3次，每次2轮预热+20轮测量，记录完整样本与最近秩p50/p95。测数字排序、常见列读取、无关绘制角色、单行计数更新；稀疏通知同时记录触及行数。语义摘要包含Display/Sort/Search/Tooltip/未知角色，不以加速为由改变格式或数字排序。GUI可见/隐藏与页面切换另用真实Qt窗口及只读平台短时采样，CPU按单核/逻辑核总量分别给口径；短时观察不是72小时/冷启动或真实隧道资格。

优化裁决：未经测量的投影缓存、timer合并、日志增量和新线程不自动实施；没有收益或语义风险较高则放弃，不为了填满旧P0–P6修改全部模块。正式发行资格不降阈值，新版本按现行R流程作为软件预发布结算。

PT21基线裁决：大连接集合排序和单行更新在GUI同步路径达到秒级；精确样本与统计只归验证报告PT21。确认data()每个角色/单元格都构造15列，setRows()同ID刷新整表。实施按角色早退、数值直接读取、单列延迟格式化及一段首末变更行通知；不引入投影缓存。连续多行更新只发一个包围范围，ID/顺序/数量改变仍reset，以保持Qt代理排序和持久选择语义。GUI使用1000节点、每个可见/隐藏状态3个独立进程各30秒；只是短时观察。原始调用路径或输出失败不计作采样通过。

## MU22 内存专题测量设计（实施前）

先用既有PerfGuiTests/ProcessMetrics和GuiHost测空壳、1000节点界面可见、仅hide、dispose后、重复重建后；每场景至少3独立进程、采样private/working-set/句柄及widget数量。区分Qt/字形/QPixmapCache、应用QIcon缓存与真实业务快照；清工作集不是优化，不能用EmptyWorkingSet或删减必要功能做漂亮数字。只针对实测存活所有者实施回收，保留托盘、Controller/网络与窗口书签，结果用相同流程复测。短时释放实验不等同泄漏/72小时或真实Core进程树预算。

MU22测量裁决：982控件隐藏几乎不释放内存；dispose后widget归零但UiIcons全局QIcon缓存仍持有位图。3次保持缓存和3次清缓存的原生进程显示可回收数MiB；只在窗口真正销毁/dispose后清此缓存，再清QPixmapCache。托盘已有QIcon按Qt共享引用继续存活，Controller/业务快照不销毁，重开按原renderer重建。不是每次hide或重绘清缓存。逐轮样本/准确统计归验证报告。

MU22补充观察：首5轮仍有约1–2MiB波动，增加每进程30轮、3个独立进程，检查后半程释放点是否持续增长。只扩展既有显式测量夹具、上限30轮，默认CTest继续跳过；不以短时间线性外推小时/72小时泄漏结论。

30轮进一步发现WindowChrome旁表以裸窗口地址为键，QPointer值置空不会移除表项；销毁窗口时在注册点移除键，重复注册不增加销毁连接。夹具同时记录旁表项、应用/Controller子对象与widget数量，并对释放点表项/widget为零作断言；此小型保留问题不能未经测量归因为全部private增长。

MU22生命周期崩溃修复设计：本机gdb复现SIGSEGV栈位于MainWindow::event→QWidget::testAttribute_helper；event先调用QMainWindow::event处理DeferredDelete，窗口已销毁后仍访问integratedChrome_/testAttribute，是确定的释放后访问。非Show/WinIdChange直接返回基类结果；仅帧准备事件保留后处理，并用QPointer防重入销毁。保留原生缩放准备，不取消WA_DeleteOnClose、不把异步释放改成常驻隐藏。新增实际GuiHost关闭/DeferredDelete反例，与既有交互完整场景复验。

## 设置页按需创建

首页保留设置路由槽位。首次打开设置窗口或经旧路由进入设置时才创建目录，沿用同一实例和原有窗口挂载逻辑。创建后按控制器最新快照同步，构造及同步不得触发写入。关闭、重开和搜索沿用现有交互。验收包括冷启动、独立窗口和旧路由、未激活配置、500 节点 GUI 与托盘十分钟采样。
