# 全审计域方法（可移植）

> 状态：reference；背景/专项材料，不单独新增当前约束。当前任务与主题归属见[文档入口](../README.md)。

> 读者：接手一个已有代码库、要把"评审靠手感"改成"审计有判据"的负责人。本文把 [UI 审查方法](ui-method.md)（下称"UI 方法"）的闭环——**度量 → 审计 → 复核 → 修复 → 门禁化**——扩展成覆盖七个审计域的通用方法论；可执行形态是同一套件 [`ui-method-kit/`](ui-method-kit/README.md)。
>
> 分工：UI 深度判据只在 UI 方法里维护，本文 §3.1 只给索引、不复制正文；其余六域由本文维护。判据冲突时，UI 域以 UI 方法为准、非 UI 域以本文为准，并在同一次改动里同步两边。
>
> Banapig（Qt 6 Widgets 桌面应用，分支 `feature/showroom-overhaul`）只作案例。**文中每个数字都标注出处文件；核不实的标注"未验证"或直接删除，不写"大概""约莫"。** 出处汇总与未验证项见 §8。

## 1. 总则（6 条）

解决什么问题：先钉死六条不可协商的规矩；缺了它们，后面五个阶段只是换了名字的"再看一眼"。

| # | 一句话原则 | 违反后的真实形态（出处） |
|---|---|---|
| 1 | **一个事实一个 owner** | 同一事实有两个表达就会互相矛盾。`AppState.links` 快照与字段分叉，测试改字段再手动发 `stateChanged()` 后读到旧归属，最后删快照改实时计算（`../verification-report.md` U1 节）；功能清单同时存在 `F01` 与 `F-CORE-01` 两套编号、互不引用（`../engineering.md` 原则 12 失败样例）。 |
| 2 | **度量先于判断** | 目测与手抄数字不可反驳。间距统计曾因口径不可复现被推翻，复核为 276 处调用、其中纯零 84 处（`../design/ui-detail-audit.md` §四）；度量脚本曾把 `UiTheme::Spacing3` 的 `3` 当字面量，官方命令一度显示 174→186 的"反向改善"（`../verification-report.md` S3 节）。**数字类现状事实的唯一 owner 是规范 §8 与脚本输出**，正文只写命令、不复制计数。 |
| 3 | **结论必须可复跑** | 没有命令的陈述等于没有证据。交付原则 VP6 记录三次"报告与代码不符"（`delivery-principles.md` VP6）；因此每个数字都要能指回一条命令与一个扫描范围。 |
| 4 | **复核必须攻击推断链** | 机制类结论靠读调用点猜一定出错。"QIcon 的 7 档 DPR 变体从未被消费"正是这样被写进审计，复核用最小实验推翻（`../design/ui-detail-audit.md` §四）。 |
| 5 | **修复必须升级为门禁** | 修一次不等于不再复发。`ci_smoke.ps1` 残留 `throw` 恒失败，而"93 条全绿"没发现它——因为没有任何门禁读取该脚本（`../verification-report.md` 独立复核后的修复①）。 |
| 6 | **审计产物必须可打包** | 只在本机能跑的审计不算资产。新克隆无需构建即可复现全部结构检查，因为脚本、基线、契约头与容器表都在提交里（`../verification-report.md` 提交基线与新克隆复核节）。 |

## 2. 通用五阶段

解决什么问题：把一次审计拆成五个有输入、有产出、有量化退出门槛的阶段；跳过哪一步，都要在设计记录里写明替代证据。

| 阶段 | 输入 | 输出 | 退出判据（量化） |
|---|---|---|---|
| **1 度量** | 审计域清单；每域的数据源（脚本、夹具、日志、配置） | 基线表：指标 / 值 / 命令 / 路径 glob / 统计口径 | 每个指标三要素齐全；同一口径两次独立复跑结果一致；文档只引用脚本输出、不复制会漂移的计数。 |
| **2 审计** | 基线表；规范与契约；本域失效模式清单 | 发现清单：ID / 现象 / 证据 `file:line` / 根因 / 影响面 / 最小修复 / 可反驳条件 | 每条发现落到"层 / 模块 / 契约 / 门禁"之一；同一根因合并；无证据的标"待测"而不是"疑似"；本域失效模式逐条回答"命中/不适用 + 理由"。 |
| **3 复核** | 结论 + 证据 + 可反驳条件（**不给修复方案**） | 判定表 + 被推翻判断表（append-only）+ 未验证项 + 门禁缺口 | 100% 结论落到确认 / 修正 / 推翻之一，不存在"存疑但通过"；机制类结论有最小实验或源码证据；至少交叉核验另一路的一条结论。 |
| **4 修复** | 已确认的发现 | 每点 RED 的真实输出、GREEN 结果与复跑命令 | 新增违例 = 0；基线只减不增；每批 ≤3 点；每 2–3 点一次全量且失败逐项保留；未验项显式登记。 |
| **5 门禁化** | 已修复的缺陷**类** | 脚本 + `--self-test` + 基线/白名单 + 统一入口注册 | 注入 1 条违例 exit=1、移除后 exit=0；基线棘轮自检（新增 key 或计数上升）exit=1；对历史缺陷能复现失败；"本门禁不验证什么"写进脚本头注释。 |

**纪律**：阶段产出物是下一阶段的输入，跳过要写替代证据（借 `../engineering.md` 原则 7 的"产出物未落地不进入下一阶段"）。**不要先写规范再补度量**：规范里的每个"现状"数字都必须来自脚本，否则下一轮审计会先推翻规范本身（UI 方法 §7 末）。

## 3. 七个审计域

解决什么问题：同一套五阶段在七个域里落地，每域固定回答六问——审计对象 / 度量手段 / 典型失效模式 / 证据要求 / 门禁化方式 / DoD，避免"域"退化成口号。

### 3.1 UI（深度判据见 UI 方法，此处只给索引）

**解决什么问题**：UI 是唯一已有独立深度方法的域；这里只说明它如何嵌入五阶段，不重复其正文。

- **审计对象**：语义 token、容器层级与滚动所有权、布局决策、状态矩阵、配色与对比度、可访问性与命中区、资源预算。
- **度量手段**：见 UI 方法 §3.1 的指标表（间距取值分布、固定尺寸、字号、布局类型、WCAG 对比度、状态覆盖、可访问名、选择器、资源预算），脚本形态为 `scripts/measure_ui_spec.py`、`scripts/measure_ui_resources.py`、`scripts/check_ui_colors.py`、`scripts/check_ui_selectors.py`、`scripts/check_a11y_names.py`、`scripts/check_ui_states.py`、`scripts/container_taxonomy.py`。**数字类现状事实的唯一 owner 是 `../design/ui-component-specification.md` §8 与度量脚本输出；本节只引用命令，不复制计数。**
- **典型失效模式**：UI 方法 §4 收录 18 条。高频误判的 4 条见下表（图例：现象 / 根因 / 检查 / 修法）。

| 现象 | 根因 | 检查 | 修法 |
|---|---|---|---|
| QSS 规则写了却像没写，整条静默失效 | 选择器绑定具体类型 + 全局规则二次覆盖 + 属性选择器只在 polish 时求值（H1） | 规则名必须有创建点；改完取像素断言 | 统一写 `#name`、补 `WA_StyledBackground`、属性变化处 `unpolish/polish` |
| 断言"7 档 DPR 变体从未被消费" | 对框架取值机制推断错误，未做实验 | 机制类结论必须读框架源码或做最小实验 | 撤回结论；真问题是混合 DPI 多屏降采样，按实际屏幕 DPR 集合生成 |
| 四处写死 76/80/180/26，120% 字号出现内部滚动条 | 用像素表达"几行"，缩放后不如数 | 120% 字号下断言无内部滚动条；扫描 `setFixedHeight(<数字>)` | 改 `linesHeight(font, lines, padding)` 并在字号变化时重算 |
| 搜索无结果显示"此配置没有节点" | 同一空标签承载两种事实 | 分别构造"总数=0"与"有查询且可见=0"，断言文案不同 | 按可见数与查询拆两套文案 |

- **证据要求**：UI 方法 §11 的三种替代验收（离屏像素断言 / 截图基线 / 双人目检），并写清"能证明 / 不能证明"；**替代验收不得写成"视觉通过"**。
- **门禁化方式**：UI 方法 §5 的四项通用要求（可复现判据 / 自检能失败 / 基线棘轮 / 统一入口）。落地样例：存量违例先进基线棘轮（键数以脚本输出为准，不抄进文档），注入 `setContentsMargins(7,3,7,3)` 实测 exit=1，并注册"正例 + 自检"两条用例（`../verification-report.md` UI 规范落地·S1 节 S4 段）；CTest/CMake 只是映射示例，见 §3.3 的示例块。
- **DoD**：UI 方法 §9 的五阶段退出判据全部满足；债务只进 §3.6 的两个容器。

### 3.2 性能（内存 / CPU / 延迟 / 任务与线程 / 资源加载与释放）

**解决什么问题**：把"感觉卡 / 感觉占内存"变成可对比的读数，并区分"框架固定成本"与我们可避免的成本。

- **审计对象**：稳态与峰值私有内存、工作集、CPU（空闲/运行/峰值）、延迟与卡顿、线程与定时器、句柄、缓存上限、资源加载与释放路径。
- **度量手段**（通用三要素：命令 / 采样范围 / 口径）：
  - 指标表：内存（稳态/峰值私有、工作集）、CPU（空闲/运行/峰值）、延迟与卡顿、句柄、线程、定时器、缓存条目；每项写清单位与采样窗口。
  - 采集方式：周期采样夹具（默认跳过，显式环境变量开启）+ 发布口径脚本（CPU 归一、内存 p95、增长判据）；阈值来源唯一，写在门禁脚本里，不散落在文档。
  - 静态反模式扫描：先确认检查器存在再引用；**未落地的脚本不得引用其结果**（下文示例里标了本项目的一个缺口）。
  - 对照实验：分阶段打点、"只度量不绘制"对照组、关断实验（`../design/lazy-construction-and-light-mode.md` 关断表）。
  - 人工项边界：进程树、融合比值、系统代理、隧道、托盘点击、首帧、冷启动只能人工取证（`performance-audit-plan.md` §七），不进自动棘轮。

**示例（本项目在 Windows/mingw 下的跑法；换项目替换路径、环境变量与夹具名）**：

```text
夹具（构建目标名即权威名）  banapig_perf_tests（CTest perf_harness，默认跳过）
                           banapig_perf_gui_tests（CTest perf_gui，offscreen 渲染真窗）
复跑（单场景）             BANAPIG_PERF_SECONDS=<秒> BANAPIG_PERF_NODES=<节点数> \
                           BANAPIG_PERF_OUT=<out.json> \
                           build/windows-mingw/bin/banapig_perf_tests.exe measureIdleFootprint
GUI 场景                   BANAPIG_PERF_GUI_SECONDS=<秒> build/windows-mingw/bin/banapig_perf_gui_tests.exe measureGuiFootprint
分阶段资源打点             BANAPIG_STAGE_PROBE=1 BANAPIG_STAGE_ICONS=1 build/windows-mingw/bin/banapig_perf_gui_tests.exe measureGuiFootprint
```

说明：① 出处 `../design/performance-baseline-report.md` §四 的复跑示例把夹具写成 `banapig_perf_harness.exe`，与构建目标不符，**以构建目标 / CTest 名为准**；② 发布口径脚本示例名为 `scripts/qualification_summary.py`、`scripts/release_gate.py`，阈值与人工项清单见 `performance-audit-plan.md` §三/§七；③ 静态反模式扫描脚本在本项目**尚未落地**（`scripts/check_perf_antipatterns.py` 不存在），不得引用其结果。

- **典型失效模式**：

| 现象 | 根因 | 检查 | 修法 |
|---|---|---|---|
| 窗口构造 189.3 MiB | 16.9 MB 可变字体（`wght` 100–900）每次字体请求实例化引擎，**每个可变字体引擎约占 32 MiB**，多次请求累积（`../design/performance-baseline-report.md` §一之六） | 分阶段内存打点 + "只度量、不绘制"对照实验 | 构建期把轴定型为静态实例（`wght=400`，16.9→10.1 MB），窗口构造 189.3→28.6 MiB（−85%） |
| 换一种字体加载方式内存差很多 | 同一字体 qrc 路径下 Qt 与字体引擎各持一份副本，**多占约 48 MiB**（qrc 76.3 vs 文件 28.4 MiB，同文 §一之六/§五 P8） | 同一字体两种加载方式 A/B 实测 | 构建时复制到磁盘目录、运行时从文件加载；EXE 约 18→8.2 MB |
| 采样器一开，应用"看起来"就忙 | **测量在污染被测量**：`processMetrics()` 单次 56.6 ms（枚举全系统线程），每秒一次即 6.03% 单核（同文 §二） | 先量探针自身开销，要求增量 <0.1 个百分点 | 改轻量 `processCounters()`（0.000 ms/次），采样自耗 6.03%→0.07% |
| 图标缓存私有内存 11.3 MiB | 每个图标预生成 2 模式 × 7 档 DPR，多数屏只用 1 档（同文 §六） | 按实际屏幕 DPR 集合做 A/B | 按实际 DPR 生成，80 个图标 11.3→0.43 MiB（200% 下约 2.3 MiB） |
| 长跑内存单调增长 | 5 处无上限图标/资源缓存，键空间随主题×DPI×尺寸扩张（同文 §3.3） | 60 秒长跑首末差分（同文实测私有首末差 ≤0.1 MiB、句柄为负）+ 静态统计缓存上限 | 加 LRU/上限并进资源棘轮；**LRU 未做，属已登记未完成**（同文 §五 P12） |
| 500 节点数据页 21.6 ms，为七页最慢 | 页面切换时全量重建模型，未复用行（同文 §一之二） | 页面切换耗时中位数 × 规模（5 vs 500 节点）对比 | 记录 `model_rebuilds` 计数、禁止 refresh 内 `reset()`；先证明再优化 |

- **证据要求**：每次测量附提交号、构建 preset、机器核数、夹具形态（offscreen / 真窗）、采样次数；必须有对照组或关断实验；离屏读数与真窗读数分开记录，不得互相顶替；人工项（进程树、融合比值、系统代理、隧道、托盘点击、首帧、冷启动）只进"人工证据"栏（`performance-audit-plan.md` §七），**不得计入自动棘轮**。
- **门禁化方式**：`release_gate.py` 的 `checks.performance` / `checks.comparison` 契约（同文 §三）+ 场景矩阵（同文 §五）+ 统一容差（同文 §6.2：延迟 p95 20% 或 5 ms 取大、内存 10% 或 8 MiB 取大、CPU 0.5 个百分点）；资源与缓存上限走 `measure_ui_resources.py` 棘轮（只降不升）。
- **DoD**：阈值满足且超差项在容差内复测确认；探针自耗 <0.1 个百分点；人工项按 §七归档；**不得据离屏数字外推真机，也不得越级宣称 release-qualified**（同报告 §四"声明"）。

### 3.3 架构（分层、耦合方向、单写者、契约头、依赖边界）

**解决什么问题**：让"文档写着的边界"变成"违反就会红的检查"，并让结构债务有可下降的数字。

- **审计对象**：分层与依赖方向、模块与文件一一对应、状态所有者（单写者）、契约头（`// CONTRACT`）、依赖边界矩阵、功能与容器双向映射、单文件规模。
- **度量手段**（命令示例为本项目脚本名；换项目替换）：
  - `python tests/test_architecture_boundaries.py`（矩阵检查 + `--self-test`）；矩阵的唯一来源是 `tests/architecture_matrix.py`，被边界检查与度量脚本共用。
  - `python scripts/measure-architecture.py --check`（`--json` / `--details` / `--self-test`）：越层 include、`ui_lower_includes`、`files_over_600_lines`、`QJsonObject` 行数、控制器头依赖、`add_test` 条数、链接界面库的测试数。
  - `python scripts/check_contract_headers.py`：必需文件清单 + 六个字段 + 块长 ≤8 行 + `tests:` 引用的 CTest 必须存在。
  - `python scripts/check_feature_outline.py`、`python scripts/check_container_binding.py`：功能编号 ↔ 容器/路由的双向映射。
- **典型失效模式**：

| 现象 | 根因 | 检查 | 修法 |
|---|---|---|---|
| UI 直接包含下层具体头、直读领域观测 | 边界只写在文档，没有机制；落点惯性让"最近可用位置"获胜（`../design/architecture-optimization-program.md` §2 R1/R2） | 矩阵口径报告越层 include（**数量以 `measure-architecture.py` 输出为准**）；历史基线快照：UI 直接 include 下层具体头 16 行（仅 `.cpp`、15 文件）、含头文件共 20 行 / 18 文件（同文 §3.2）；`ui_lower_includes` 以脚本输出为准（当时为 12 个去重头，`../verification-report.md` 复核修复第 2 批） | 用**契约值类型**替换直读：界面直读 `wireGuardObservation()` 18→0，靠新增 `TunnelDetail` 由 app 层填充（同文 U1 达成节） |
| 两次"多改几行"都想收掉直读，两次回退 | 缺一个承载整份详情的数据类型，硬拆会让同一面板从两个来源各取一半（同文 U1 第二次尝试节） | 发现类结论先问"缺的是类型还是改动" | 先建类型再改调用方；把一个设计切片独立出来，而不是顺带完成 |
| 单文件过大被长期接受 | 拆页依赖同文件私有控件，外置会把 Qt 细节扩散（`../verification-report.md` L4 节） | `files_over_600_lines` 作为**告警清单**而不是门禁（`../engineering.md` 原则 9；同文 §3.2 备注） | `MainWindowProfiles.cpp` 1049 行按职责拆成 555/231/325 三片；`MainWindowWireGuard.cpp` 791 行**判定收益不抵风险、保留为长期例外**，先做"页面共享控件模块"再拆；`WireGuardService.cpp` 662 行属单一服务自洽实现 |
| 同一事实有第二个写者 | 快照与字段双份状态（`../verification-report.md` U1 节） | 同一事实的表达计数；状态是否只有一个命令面写入 | 删快照、改为实时计算，UI 只调 `linkStates()`；不为"让 publish 成为唯一出口"先做前置改造 |
| 契约头缺失或引用不存在的用例 | 头注释没有校验器就会漂移（`../engineering.md` 原则 13） | `check_contract_headers.py`：字段必填、块 ≤8 行、`spec:` 文档存在、`tests:` 用例存在 | 补齐字段并加入必需清单（触发文件数随清单增长，**以 `python scripts/check_contract_headers.py` 的输出为准**，不抄进文档）；依赖方向**不写进头**，指向矩阵检查 |
| 守卫与矩阵对不上：矩阵口径报出越层边，旧守卫到底拦住几条两处记载不一致（见 §8 未验证项） | 两套清单各写各的 | 守卫与度量必须共用同一份矩阵 | 矩阵改为唯一来源，`--self-test` 构造临时目录树验证"拦住越层、放过允许边"（`../design/architecture-optimization-program.md` §B） |

- **证据要求**：结构指标区分**债务指标**（只许变好）与**快照指标**（要求精确相等）——`controller_header_lines`、`cross_module_edges` 曾从债务改快照，因为正常接线就会增长（`../verification-report.md` L3 租约闸门接线与校验收敛节）；数字必须绑定提交，不接受"工作树快照"当基线。
- **门禁化方式**：每条结构检查只认四项**通用要求**——① 可复现判据（一句话断言 + 扫描范围 + 豁免清单）；② 自检能失败（注入 1 条违例 exit=1、移除 exit=0，另测一次基线棘轮）；③ 债务指标有基线且只降不升、快照指标精确相等、键集合与指标集合一致；④ 注册进项目唯一测试入口。债务指标上升即失败、键集合与指标集合不一致同样失败。**CTest/CMake 只是映射示例**；本项目的映射名（仅作案例）：`architecture_metrics`、`architecture_boundaries`、`contract_headers`、`feature_outline` 及各自 `_self_test`。

**门禁映射示例（CTest/CMake；不是要求，其他测试入口等价）**：

```text
脚本      python scripts/measure_<topic>.py --check / --write-baseline / --self-test
基线      tests/<topic>_baseline.txt（key|count，# 注释，只减不增）
白名单    tests/<topic>_allowlist.txt（条目 + 理由 + 复查条件）
注册      add_test(NAME <topic> …) 与 add_test(NAME <topic>_self_test …)
```

- **DoD**：`measure-architecture.py --check` 0 drift；新增越层边 = 0；债务指标不高于基线；触发文件 100% 有完整契约头；新抽象必须先有 ADR（原则 1）。

### 3.4 可优化点（不违反契约，但成本可避免）

**解决什么问题**：把"可以更好"和"出错"分开管理——前者不进缺陷清单，只有同时满足三条件才允许动手。

- **审计对象**：关断实验可结算的构建期成本、可避免的重复实例化、可延迟的构造、缓存策略、可忽略却被立项的"优化"。
- **判定三条件（缺一不做）**：① **收益可测**——改动前后各一次真实输出（`../engineering.md` 原则 3）；② **风险可控**——先做前置审计（如成员访问与空值保护），而不是边改边发现；③ **有回滚**——能独立回退并记录原因（UI 方法 §3.4"回滚是合法结果"）。
- **度量手段**（三要素：命令 / 采样范围 / 口径）：
  - 关断实验：同一夹具上分阶段打点，再逐项关闭（字体 / QSS / `QProxyStyle`），记录每次关断后的建窗耗时中位数。口径 = 建窗耗时中位数；范围 = 启动装配函数与全局样式/代理样式实现文件（`../design/lazy-construction-and-light-mode.md` §一 关断表）。**唯一口径**：叠加总成本 ≈700 ms，拆分为字体 ≈600 / QSS ≈190 / `QProxyStyle` ≈250；单独 QSS 的 ≈516 ms 来自另一夹具，不作为口径。
  - 改前/改后两次真实输出：同一提交范围、同一预设与机器，记录命令、采样次数与中位数（`../engineering.md` 原则 3）。
  - 资源增量：对每个页面在构造前后各取一次私有内存/工作集，差值即该页增量。口径 = 单页增量；范围 = 逐页构造路径（`../design/performance-baseline-report.md` §一之六 逐页表）。
  - 示例命令（本项目）：`BANAPIG_STAGE_PROBE=1 BANAPIG_STAGE_ICONS=1 build/windows-mingw/bin/banapig_perf_gui_tests measureGuiFootprint`（`../verification-report.md` 图标缓存节）。
- **典型失效模式**：

| 现象 | 根因 | 检查 | 修法 |
|---|---|---|---|
| 把低频操作当高频热点 | 先看调用点、不看触发频率与同值早退；真成本在建窗期 QSS + `QProxyStyle` 叠加 ≈700 ms（`../design/ui-detail-audit.md` H4） | 先证触发频率，再做关断实验计量 | 建窗期成本单独结算；运行期只在真实状态变化时 repolish |
| 收益与风险不匹配仍推进 | 设置页按需构造可省约 400 ms 首开，但延迟后暴露多处既有空指针路径（`../verification-report.md` 性能与视觉收尾§3） | 动手前先做"成员访问审计 + 全部空值保护" | **回退**并登记为后续独立切片，不硬推 |
| 收益口径被作用域变化抵消 | 全局 QSS 只挂窗口仅省约 96 ms（1800 ms 量级），却改变对话框/弹窗样式作用域（同文） | 关断实验 + 作用域回归用例 | **不采用**，写清"QSS 成本是逐控件 polish 的固有成本，不是作用域问题" |
| 收益可忽略却立项 | QSS 编译期化：样式表字符串 24.6 KB、空应用上应用样式表仅 +0.05 MiB（`../design/performance-baseline-report.md` §五 P13） | 先量收益再立项 | 评估后不做，写进优化项表并标注"评估后不做" |
| 优化掩盖更大问题 | 有 ≈500 ms 的结构性成本未解释，却先做 ≈200 ms 的按需构造（`../design/lazy-construction-and-light-mode.md` §二） | 先解释最大项，再排优先级 | 在最大项未解释前，不实施小收益改造 |
| 只做一半就写成"完成" | 图标缓存只落地"按实际 DPR"，LRU 未做（同性能报告 §五 P12 标注"部分完成"） | 优化项表逐项标注 状态/实测依据/预期收益 | 未做部分登记为债务，不写"已完成" |

- **证据要求**：两次真实输出（改前/改后）+ 夹具 + 不采用也要留证据；回退记录原假设、暴露的风险与结论；未做项进债务登记。
- **门禁化方式**：可优化点本身不门禁化；**其收益若稳定且可判，才升级为棘轮**（如常量驻留定时器与缓存上限进资源基线）。判据是"能否用一句话可执行断言表达"。
- **DoD**：三条件齐备且两条真实输出入档；有回滚点与回滚演练记录；未做项有 owner 与触发条件。

### 3.5 安全（机密边界、提权、日志脱敏、失败降级）

**解决什么问题**：把"我们没把秘密写进日志"从口头承诺变成可指认的边界清单与检查点，并明确哪些只能人工验收。

- **审计对象**（本仓示例；换项目按产品规格重写）：DPAPI 状态、订阅 token/来源 URL、原始 YAML 与运行配置中的明文 Secret、TUN 提权服务、备份密码与 WebDAV 凭据、日志与诊断导出、ACL 与文件所有权、失败降级。
- **本仓边界事实（示例；换项目按同一组问题重写：存哪 / 谁能读 / 怎么脱敏 / 失败怎么降级 / 谁检查）**：
  - `state.dat`（设置 + 完整索引）与 `state.last-good.dat` 走 DPAPI，恢复记录 `recovery/proxy-journal.dat` 同样 DPAPI；DPAPI 绑定**当前 Windows 用户**，因此"portable"只指程序可解压运行，用户数据不能跨账户直接搬（`../architecture.md` 存储节；ADR [0002](../adr/0002-atomic-state-and-provider-snapshots.md)）。
  - 源 URL 与认证信息在索引中 DPAPI 加密；日志过滤 URL query/用户信息和已知节点机密；诊断导出由 worker **再次脱敏**并原子写 JSON，不读取原始 YAML/来源索引/连接快照（`../architecture.md` 日志节）。
  - 内核运行配置**可能仍需含明文控制 Secret**，只能靠权限隔离降低暴露面（`../Banapig_Codex_Design_Spec_v2.0.md` 端口与机密节）；配置预览在 worker 读取/脱敏、上限 512 Ki 字符、不编辑不记录原文（`../architecture.md`）。
  - TUN 是独立 LocalSystem SCM 服务：GUI 保持普通用户权限；服务只执行固定哈希的随包内核、不接收任意程序或命令行；IPC 限定帧大小/时间、拒绝远程连接、客户端核对服务 PID、服务核对客户端 SID；`TunApiGate` 只开放实际使用的查询与关闭端点（ADR [0036](../adr/0036-windows-tun-service.md)）。
  - 备份不得上传明文：WebDAV 目录/账户/密码只存本机 DPAPI 索引；归档 64 MiB 有界；HTTPS 严格验证、默认拒绝私有地址（ADR [0034](../adr/0034-encrypted-webdav-snapshots.md)）。
- **度量手段与检查项（命令形态）**：
  - 静态：`python scripts/check_contract_headers.py`——处理机密/原始配置/跨版本格式的文件必须带 `// CONTRACT`（owner / invariant / forbidden / lifecycle / tests / spec），字段缺失或引用不存在的用例即失败。
  - 文档面：`python scripts/check_document_privacy.py`（禁工作站绝对路径、用户目录、个人邮箱、会话附件标识）——**它只覆盖文档，不覆盖产品日志**。
  - 测试：跑与机密读写/脱敏相关的定向用例（示例：`ctest -R '^(backup_tests|remote_backup_tests|service_tests|protocol_tests|tun_tests)$'`）；本项目验收项 A24 = 索引加密 + URL/password 脱敏测试，但"真实源审计待验收"（`../requirements-traceability.md` A24 行）。
  - 人工：UAC 安装/移除、驱动创建、路由与 DNS 恢复、断电/休眠只能在受控 VM 实测；未跑之前标未验证，不以模拟测试冒充系统级通过（ADR [0036](../adr/0036-windows-tun-service.md)）。
- **典型失效模式**：

| 现象 | 根因 | 检查 | 修法 |
|---|---|---|---|
| 日志或导出里出现 token | 脱敏只做一遍、或做在 UI 线程、漏 URL query | 用含 token 的夹具跑导出并断言；核对脱敏函数的调用点覆盖出口 | 在 worker 出口二次脱敏、字段白名单、原子写 |
| 拷走数据目录换账户读不出 | DPAPI 绑定当前用户，而产品宣传"便携" | 文档 + 失败提示是否说明跨账户不可搬 | 明确 portable 语义；迁移走导出/恢复而不是复制文件 |
| 明文运行配置被其他用户读到 | 内核必须拿到明文 Secret | 检查文件位置与 ACL、是否进日志 | 私有 ACL/权限隔离；不落日志、不进导出 |
| 提权面被扩大成"任意程序/任意路由" | IPC 接受宽输入或完整 REST API 开放给 GUI | 帧白名单、固定哈希、SID/PID 校验、端点清单 | 只开放实际使用的查询/关闭端点，未知路由拒绝 |
| 模拟测试通过就写"已通过" | 没有真机/VM 证据，也无证据分级 | 复核对照"未验登记"与交付表（VP5） | 标未验证并登记补证条件 |
| 缺"日志不含机密"的静态门禁 | 只有事务用例，没有词法级检查器 | 本次核实 `scripts/` 下无此类检查器 → 门禁缺口 | 新增 `check_log_secrets.py`：注入 1 条含 token 的日志样本必须 exit=1 |

- **证据要求**：证据里不得出现真实用户机密；测试用临时数据与假令牌；真实 UAC/路由/网络单列人工；每条机密边界写 owner、检查点与失败降级方式。
- **门禁化方式**：契约头门禁（触发条件覆盖"处理机密/密钥/原始配置"）+ 文档隐私门禁 + 脱敏用例；缺口按 §5 的"门禁缺口"表登记并补脚本。
- **DoD**：机密边界清单每项有 owner + 检查点；跨账户/跨机迁移语义写进文档；人工项全部登记；`release_qualified` 保持 false 直到真实源审计与受控 VM 验收完成。

### 3.6 技术债务（基线棘轮、allowlist、例外登记、冻结时点）

**解决什么问题**：让"现在还不对"的东西只有两个合法去处，并且**永远只能变少**——否则门禁会稳定地把违例冻成合规。

- **审计对象**：baseline（已冻结的待清理违例）、allowlist（合法例外）、长期例外登记、冻结时点、指标方向（债务 vs 快照）。
- **本仓真实容器**：
  - `tests/ui_component_spec_baseline.txt`：S4 首次冻结存量违例，S3 迁移期间持续收缩且**纯删除、无新增键**（`../verification-report.md` UI 规范落地·S1 节 S4 段、S3 节）。格式 `key|count`、`#` 注释；**键数以 `python scripts/check_ui_component_spec.py` 的输出为准，本文不复制**。
  - `tests/ui_selector_baseline.txt`：U2 选择器存在性棘轮；曾因死 helper 与死样式被清到零（同文 U2 选择器契约节）。**当前条目以脚本 `--check` 输出为准**，文档只描述"只减不增"的方向。
  - QSS 选择器基线 `tests/ui_qss_selector_baseline.txt`：首版把 `#include` 当选择器写进基线，后重写为真实 `#name` 条目（条数以脚本输出为准；同文代码层复核 #5）。
  - allowlist：`tests/ui_selector_allowlist.txt`、`tests/ui_qss_selector_allowlist.txt`、`tests/assertion_field_allowlist.txt`——每条必须带理由，文件删除后未同步即失败。
- **度量手段**：各门禁的 `--check` 与 `--self-test`；`python scripts/measure-architecture.py --check`（0 drift）；`python scripts/check_ui_component_spec.py --self-test`；棘轮自检要求"新增 key 或计数上升 → exit 1"。
- **典型失效模式**：

| 现象 | 根因 | 检查 | 修法 |
|---|---|---|---|
| 门禁天天绿，但存量全是违例 | 基线只记录、不收敛；无 owner/到期/复查 | 抽查 3 条基线是否真违规；每条是否有 owner 与到期 | 只冻结存量且只减不增；新增债不得进基线；每批顺带清理 1–2 条 |
| 假条目进基线 | 用正则/裸替换代替词法分析，`#include`、注释、字符串被当代码 | 对历史缺陷复现：注入 `#include`、前缀 token、注释里的调用 | 先剥离注释/字符串/预处理行再匹配；假条目立即删除并重写基线 |
| 白名单退化为永久豁免 | 没有理由、没有存在性校验 | `--self-test` 检查白名单条目对应的文件/控件是否还在 | 每条写理由 + 复查条件；删除对象即删条目 |
| 刷新基线掩盖债务 | "先刷新让它绿" | 刷新是否写"旧值→新值 + 理由"，且理由是"功能增长"或"债务掩盖"二选一 | 先证明是功能增长再刷新；刷新记录进提交信息。Banapig 全量曾三次唯一失败为 `architecture_metrics` 基线漂移，均按实际值刷新后通过（同文各轮全量记录） |
| 快照指标与债务指标混写 | 指标分类没定，数字一涨就误判为债务 | 指标分类表 + 基线键集合与指标集合一致性检查 | 正常接线会增长的量标"快照、要求相等"；真正债务只许下降 |
| 长期例外没有到期条件 | 例外只写"已接受" | 例外登记表是否含 owner、理由、复查触发条件 | 光学补偿 3 处、设置页两级滚动、`MainWindowWireGuard.cpp` 未拆都登记为长期例外并写明触发条件 |

- **证据要求**：基线文件本身 + 冻结时点的提交 + 每次刷新理由；**不把会漂移的计数抄进文档**，引用脚本输出。
- **门禁化方式**：棘轮 + `--self-test`（含基线棘轮用例）+ 统一入口注册；债务指标"只许变好"、快照指标"精确相等"、键集合不一致即失败（`../verification-report.md` 门禁补强节）。
- **DoD**：`--check` 0 drift；新增违例 = 0；allowlist 无过期条目；每条长期例外有 owner 与复查条件；基线全绿只表示"不比昨天更差"，**不表示合规**。

### 3.7 缺陷（故障注入、竞态、TOCTOU）

**解决什么问题**：让"偶发失败"不再被当成噪声或环境问题，而是有复现次数、有诊断证据、有修复后连续通过记录的缺陷。

- **审计对象**：竞态与 TOCTOU 窗口、半初始化/掉线/取消路径、间歇性失败（flaky）、失败诊断能力、测量自身缺陷、门禁恒真失败。
- **度量手段**：
  - 失败可诊断（示例，本项目）：`scripts/test.ps1` 在失败时扫描 `build/**/*.xml` 的 `Incident[@type="fail"]`，打印用例名 + 断言描述，并把证据复制到 `build/test-temp/failures-<时间戳>/`（`../design/performance-baseline-report.md` §一之三）。
  - 抖动判别：失败 → 复测一次 → 两次都失败才报错；一次失败一次通过打印 `FLAKY（已记录）` 并写 `build/test-temp/flaky.log`（同文）。
  - 连续复现：同一用例单跑 N 次 + 满载对照，记录 N 次结果与耗时分布。
  - 故障注入：反向注入门禁违例（状态矩阵写不存在选择器、容器重复绑定、未接线测试槽、`border-radius: 8px`、去掉 `setAccessibleName`）确认 exit≠0（`../design/delivery-review-plan.md` 阶段 2）；平台侧覆盖启动/回读/取消/掉线/回滚（ADR [0036](../adr/0036-windows-tun-service.md)）。
- **典型失效模式**：

| 现象 | 根因 | 检查 | 修法 |
|---|---|---|---|
| 测试预留的端口在"探测→释放→绑定"之间被外部进程抢走，全量失败率约 1/3、每次失败项不同、单跑都过 | **TOCTOU**：随机端口 → 监听确认可用 → 关闭 → 交给内核绑定，窗口几十到几百 ms；本机常驻代理软件占用 21501/21503/23443（`../design/performance-baseline-report.md` §一之三） | 失败时保存 XML 抓断言；比对单跑与满载耗时 | 用例镜像产品行为：检测到失败消息含"端口"就换端口重试一次；修复前 10 次单跑失败 1 次、6 次失败 1 次，修复后 10/10 通过（同文） |
| 一次端口冲突被放大成 52.4 秒超时（正常 1.8 秒） | 假内核停在半初始化状态，服务查询回调不再推进，对话框的 `loading_` 守卫 `if (loading_) return;` 把后续刷新全部吞掉（同文） | 比较同一用例单跑与失败时耗时；检查"早退守卫是否吞掉恢复路径" | 状态机复位 + 超时可见；守卫只在真正在途时生效 |
| 失败没有任何断言信息 | 测试用 `-o <file>.xml` 输出，控制台为空，`ctest --output-on-failure` 只拿到 `<end of output>`（同文） | 失败时是否能看到断言文本与证据文件 | 脚本扫描 XML 提取 Incident、复制证据目录 |
| 两轮全量各挂一个不同测试、单跑均通过 | 环境性抖动被当成"稳定" | 单跑 vs 满载；复测规则是否生效 | 只记"间歇性失败"并隔离排查，**抖动不得冒充稳定**（UI 方法 §3.5） |
| 门禁恒真失败却无人发现 | 脚本存在但没有执行者（`ci_smoke.ps1` 残留 `throw`；QSS 自检只检查"索引非空"） | 每条门禁是否有 `--self-test`、是否被 CI 调用、自检里是否有"构造违例→非 0" | 补自检与语法解析测试；门禁注册进统一入口（`../verification-report.md` 独立复核后的修复①/代码层复核 #5） |
| 测量在污染被测量 | 探针与被测同进程且每秒一次昂贵采样 | 先量探针自身开销 | 轻量路径 + 低频调用，把探针开销写进报告（性能报告 §二） |

- **证据要求**：失败命令、连续 N 次结果、RED 的真实输出（实际像素值/返回值/文案）、失败 XML 与耗时、机器负载条件；修复后要有连续通过记录（如 10/10），不是"单跑通过"。
- **门禁化方式**：回归套件 + 复测策略 + 反向注入自检；缺陷类修完即按 §2 阶段 5 升级为门禁；`--self-test` 必须覆盖"构造违例 → 非 0"。
- **DoD**：竞态类有连续 N 次证据；flaky 全部登记且不写成通过；失败可诊断（有断言文本与证据目录）；门禁无恒真/恒假。

## 4. 证据分级

解决什么问题：同一句"已验证"可能指五种完全不同的证据强度；不分级就会出现"自动测试通过"被读成"可以发布"。

| 级别 | 含义 | 允许的宣称 | 不得越级宣称 |
|---|---|---|---|
| **implemented** | 代码存在、能编译 | "已实现" | 不得称"已测试通过" |
| **automated-tested** | 目标用例/定向套件通过 | "目标路径自动验证" | 不得称"全量通过"，更不得称"包内可用" |
| **package-smoke** | 从**包内 EXE** 隔离启动、按路由切页与截图 | "包内验证" | 不得称"原生人工验证"；文件数/退出码/单张截图不能证明全页正确（`../engineering.md` UI 交付检查节） |
| **native-manual** | 真机人工：DPI/缩放、读屏、键盘、UAC、系统代理、真实网络 | "原生人工验证" | 不得称"发行资格"；人工证据不得计入自动棘轮（`performance-audit-plan.md` §七） |
| **release-qualified** | 发布门禁证据齐备：同一二进制 SHA、规范场景、十分钟证据 ≥600 s、系统写入阻断证据（示例字段名 `system_writes_blocked`）等 | "正式发行合格" | 不得跨机器外推；也不得用本机读数代表其他环境（`../design/performance-baseline-report.md` §四"声明"） |

**铁律**：
1. **未验即未达**：跳过的档不得写成"达成"；`release_qualified=false` 时结论只能是"实现完成 + N 项未验"（`delivery-principles.md` VP5）。
2. **替代验收必须写边界**：离屏像素断言、截图基线、双人目检各自"能证明/不能证明"要写清，且不得写成"视觉通过"（UI 方法 §11）。
3. **人工项独立成表**：进程树、融合比值、系统代理、隧道、托盘点击、首帧、冷启动等只出现在"人工"栏（`performance-audit-plan.md` §七）。
4. **不得用离屏夹具读数代替真窗读数**；不得用模拟测试冒充真实内核或系统写入验证（`../engineering.md` 完成定义节）。

## 5. 复核方法

解决什么问题：把"再确认一遍结论"改成"主动尝试推翻结论"；复核的主要产出是被推翻的判断，而不是一句"同意"。

**独立性**：
- 复核者只读：不改仓库文件、不参与修复、不构建、不跑完整 ctest；临时实验放 `%TEMP%`（`../design/delivery-review-plan.md` §一）。
- 交付给复核的是"结论 + 证据 + 可反驳条件"，不是结论本身。
- 交叉核验：多路并行时，每路必须核验另一路至少一条结论，防止三路共同遗漏（同文）。
- 对抗性要求：必须主动构造能让结论不成立的反例；推演不出来时写"无法证伪，原因 X"，**不得默认通过**（同文）。

**必须复跑证据**：
- 每个数字用自己的命令复跑，禁止引用他人转述（`delivery-principles.md` VP6）。
- 机制类结论必须读框架源码或做最小实验；单看调用点不算证据（UI 方法 §3.3）。
- 严重度必须有证据链：没有卡顿证据就降级，"看起来影响大"不算高严重度。
- 复核也审门禁与文档：本可发现却漏掉的检查单列"门禁缺口"；每个"现状"断言都要能执行核对（UI 方法 §3.3）。

**判定只允许三种**：确认 / 修正（数字或严重度）/ 推翻。不存在"存疑但通过"；不能判定的进"未验证项"（缺什么证据、如何补、责任与何时）。

**被推翻的判断 append-only**：记录原判断、原证据、推翻依据（机制/实验/重算）、新结论、出处；只追加不删改，让后人不必重复踩坑（UI 方法 §12；模板见 [`ui-method-kit/templates/audit-report-template.md`](ui-method-kit/templates/audit-report-template.md)）。Banapig 一次 UI 审计有 7 条被推翻，包括 7 档 DPR、"14×14 复选框"、19 条死选择器→21+4+1、间距比例口径不可复现（`../design/ui-detail-audit.md` §四）。

**输出格式（判定表 + 必改项 + 一句话结论）**：

```text
复核结论：可交付 / 需修订 / 不可交付
判定表：ID | 原结论 | 判定(确认/修正/推翻) | 复跑命令 | 实际输出 | 依据
必改项：P0/P1 列表 + owner + 触发条件（没有就写"无"）
未验证项：缺的证据 / 如何补 / 责任与何时
门禁缺口：本可发现却漏掉 + 补门禁方案（脚本 + 自检 + 注册位置）
被推翻判断：append-only 表
一句话结论：<本轮能不能交付，卡在哪一条>
```

判定使用"阶段 5"的三值口径：阶段 0–4 全过且未验项全部登记才是"可交付"；存在任一 P0/P1 或任一声明不成立即"需修订"；存在无法定位的回归或二进制不代表 HEAD 即"不可交付"（`../design/delivery-review-plan.md` 阶段 5）。

## 6. 打包成审计套件

解决什么问题：让方法在另一个项目里**整包拿走就能跑**，而不是留在某台机器和某个人的记忆里。

**套件应包含的文件**（判据正文 + 可执行形态一一对应）：

```text
docs/engineering/
  audit-method.md                    全审计方法正文（非 UI 六域判据唯一来源）
  ui-method.md                       UI 深度方法正文（UI 域判据唯一来源）
  ui-method-kit/
    README.md                        套件入口：两套方法的关系与使用顺序
    ADAPTING.md                      移植变量（UI 8 项 + 非 UI 5 项）
    checklists/audit-checklist.md            UI 五组勾选清单
    checklists/audit-checklist-full.md       七域勾选清单（含典型误判）
    templates/component-spec-template.md     规范模板
    templates/audit-report-template.md       UI 单域报告模板
    templates/audit-report-full.md           七域报告模板（含被推翻/未验证/证据分级）
    templates/gate-spec-template.md          单条门禁规格模板
    scripts/check_component_spec.py          可移植门禁示例（含 --self-test 与棘轮）
```

**内容四件套**（缺一件后果固定）：基线表（度量产出）、发现清单（审计产出）、复核判定表与被推翻表（复核产出）、门禁规格（门禁化产出）。规范无度量 → 数字不可复现；审计无复核 → 误判直接进修复；修复无门禁 → 同类问题换处复发；门禁无自检 → 恒绿比没有更危险（UI 方法 §6）。

**版本与变更记录方式**：
- 每份文件头部写"最后修订日期 + 适用提交范围"；判据变更必须同时改正文与套件，并重跑 `--self-test`。
- 每份文件末尾保留 `## 变更记录`（append-only）：日期 / 文件 / 判据或案例变更 / 复核人。
- 案例数字变更必须附新命令与扫描范围；**不把会漂移的计数抄进正文**，引用脚本输出。
- 套件自身要过门禁：链接可达性（无坏链接、无不可达文档）与隐私（无工作站路径、无真实机密）；两项都注册进统一入口并带 `--self-test`（判据见 §2 阶段 5 与 §3.3 的四项通用要求）。
- 打包边界：套件不得包含项目私有路径、真实订阅、令牌、日志或截图（`check_document_privacy.py` 规则）；整目录复制即可用，新克隆无需构建即可跑结构检查。

**映射示例（CTest/CMake；不是要求，其他统一入口等价）**：

```text
add_test(NAME documentation_links             COMMAND python scripts/check_docs.py)
add_test(NAME documentation_links_self_test   COMMAND python scripts/check_docs.py --self-test)
add_test(NAME document_privacy                COMMAND python scripts/check_document_privacy.py)
add_test(NAME document_privacy_self_test      COMMAND python scripts/check_document_privacy.py --self-test)
```

## 7. 换项目适配

解决什么问题：把"照抄一套阈值"改成"只替换有限几个变量"，并让两套方法的移植清单互相对齐。

UI 域沿用 UI 方法 §14 的 6 组变量（在 [`ui-method-kit/ADAPTING.md`](ui-method-kit/ADAPTING.md) 中展开为 8 项：token 声明处、扫描目录、基线路径、门禁注册、阈值来源、语言/字号单位、例外白名单、状态容器清单）。**非 UI 域另需 5 个变量**：

| # | 变量 | Banapig 取值（仅参考） | 如何确定 |
|---|---|---|---|
| 1 | **审计域清单与风险排序** | 七个域全上（UI/性能/架构/可优化/安全/债务/缺陷） | 按"有没有可被违反的契约 + 有没有可观测证据"筛；没有提权/网络/机密的产品可以删安全域的提权子项，但**必须写明"不适用"而不是静默略过**。 |
| 2 | **性能口径与夹具** | `banapig_perf_tests` / `banapig_perf_gui_tests`；offscreen 与真窗分列；阈值在 `release_gate.py` | 先固定"哪个夹具算什么"，再定阈值；自动与人工边界写死（`performance-audit-plan.md` §一/§七）；探针自身开销上限先测。 |
| 3 | **结构度量与债务容器** | `measure-architecture.py` + `architecture_matrix.py`；基线 `tests/*_baseline.txt`、`tests/*_allowlist.txt` | 分层目录与允许依赖方向各恰好一处声明；基线放入库测试目录、CI 只读；冻结只在门禁首次上线时做一次。 |
| 4 | **证据通道与可得性** | 单元/定向 → 全量 → 包内冒烟 → 原生人工 → 发布资格 | 逐级问"这一级在这台机器上跑得起来吗"；跑不起来就登记未验并写补证条件（真机/VM/录屏），不得用低一级顶替。 |
| 5 | **安全边界清单** | 机密：DPAPI 状态、订阅 URL/token、原始 YAML、备份密码；提权：TUN 服务；出口：日志与诊断导出 | 从产品规格与 ADR 取唯一来源，逐项写"存哪/谁能读/怎么脱敏/失败怎么降级/谁检查"；没有出处的"安全"不进清单。 |

**接完后的最小验证**：① 各门禁 `--self-test` exit 0 且真的咬住注入违例；② 注入 1 条违例 exit 1、移除 exit 0；③ 基线缺失/为空时首跑必须失败或明确提示先写基线，不能静默通过；④ 本方法引用的每个数字都能在目标项目里找到一条命令（完整五条见 ADAPTING.md 末节）。

## 8. 案例出处与未验证项

解决什么问题：让本文每个数字都能被追到文件，让核不实的东西显式留在台面上，而不是被下一轮审计当成事实。

**已核对（引用出处）**：

| 事实 | 出处 |
|---|---|
| 可变字体每个引擎约 32 MiB；静态化后窗口构造 189.3→28.6 MiB（−85%）；qrc 比文件加载多占约 48 MiB（qrc 76.3 vs 文件 28.4 MiB）；80 图标 11.3→0.43 MiB；数据页 21.6 ms；`processMetrics` 56.6 ms/次、采样自耗 6.03%→0.07%；GUI 私有 193.2 MiB | `../design/performance-baseline-report.md` §一之六/§一之二/§二/§六 |
| 端口 TOCTOU、失败率约 1/3、52.4 s 连锁超时、修复后 10/10 通过 | `../design/performance-baseline-report.md` §一之三 |
| QSS+`QProxyStyle` 叠加 ≈700 ms（**唯一口径**；拆分为字体 ≈600 / QSS ≈190 / `QProxyStyle` ≈250；单独 QSS 的 ≈516 ms 来自另一夹具，不作为口径） | `../design/lazy-construction-and-light-mode.md` §一；`../design/ui-detail-audit.md` H4 |
| 设置页按需构造约 400 ms 收益、回退；QSS 只挂窗口省约 96 ms、不采用；QSS 编译期化收益可忽略 | `../verification-report.md` 性能与视觉收尾§3；`../design/performance-baseline-report.md` §五 P13 |
| 间距 / 固定尺寸 / 字号 / QSS 取值的现状数字 | `../design/ui-component-specification.md` §8（唯一 owner；以 `scripts/measure_ui_spec.py` 输出为准，本文不复制计数） |
| 间距口径复核：276 处调用、纯零 84 处（更早的旧口径已废弃，不再引用）；7 条被推翻判断 | `../design/ui-detail-audit.md` §四 |
| 174→186 反向度量错误修正为 174→129；基线迁移为纯删除、无新增键（键数以脚本输出为准）；`ci_smoke.ps1` 恒失败；代码层复核 9 项修正 | `../verification-report.md` 各对应小节 |
| 越层 include（矩阵口径，数量以脚本输出为准）；历史基线快照：UI 直接 include 下层具体头 16 行（仅 `.cpp`、15 文件）/含头 20 行、18 文件，单文件 >600 行 3 个 | `../design/architecture-optimization-program.md` §2 R2、§3.2 基线表 |
| `ui_lower_includes`（以脚本输出为准，当时 12）；界面直读 18→0（靠 `TunnelDetail`）；`AppState.links` 快照删除改实时计算；`MainWindowProfiles.cpp` 1049→555/231/325；`MainWindowWireGuard.cpp` 791 行保留为长期例外；债务 vs 快照指标分类；架构度量基线漂移 3 次 | `../verification-report.md` 对应小节 |
| DPAPI `state.dat`/`state.last-good.dat`/恢复日志；绑定当前 Windows 用户；日志过滤 URL query/用户信息/已知节点机密；诊断导出 worker 二次脱敏；明文/密文各 ≤8 MiB | `../architecture.md` 存储/日志节 |
| 运行配置可能含明文控制 Secret、需权限隔离；订阅 URL 的 query token 必须脱敏 | `../Banapig_Codex_Design_Spec_v2.0.md` 端口与机密节/日志节 |
| A24 隐私 = 索引加密 + URL/password 脱敏测试，真实源审计待验收 | `../requirements-traceability.md` A24 行 |
| TUN LocalSystem 服务、固定哈希内核、SID/PID 校验、帧与端点限制；备份不传明文、64 MiB 有界 | ADR [0036](../adr/0036-windows-tun-service.md)、ADR [0034](../adr/0034-encrypted-webdav-snapshots.md) |
| 五档验证、VP5/VP6；阶段 5 三值判定、反向注入四类、禁止改仓库/构建/完整 ctest | `delivery-principles.md` VP5/VP6；`../design/delivery-review-plan.md` §一/阶段 2/阶段 5 |
| `check_docs.py`/`check_document_privacy.py` 已注册为 CTest 及自检 | 仓库统一测试入口（映射示例见 §6，不写行号依赖） |

**未验证（不得当作事实引用）**：

| 项 | 现状 | 处置 |
|---|---|---|
| 旧边界守卫到底拦住几条越层边 | 两处记载不一致：`../engineering.md` 原则 2 称"8 条检查只拦住 2 条"，`../design/architecture-optimization-program.md` §2 R2 称"实际拦住 0 条" | 标未验证；以矩阵口径的 20 条为准，守卫条数需重跑后回填。 |
| QSS 单独成本 | 关断表拆分给出 ≈190 ms，另一夹具给出 ≈516 ms | 口径冲突；唯一口径为叠加 ≈700 ms，单独值不作口径、不引用。 |
| 设置页 LRU 与 5 处无上限缓存 | 报告自述"LRU 未做" | 按债务处理，不当已完成优化。 |
| 双链路并发、真实系统代理、隧道运行、页面首帧 | 资格平台不支持，属人工证据 | 不进自动棘轮；补证条件见 `../design/performance-audit-plan.md` §七/§一。 |
| 真实公共 WebDAV/跨账户恢复 | ADR 0034 自述未验收 | 不写"已通过安全验收"。 |
| UAC 安装/移除、驱动创建、路由/DNS 恢复、断电休眠 | 需受控 VM | 标未验证，不以模拟测试顶替。 |
| "日志不含 token"的静态门禁 | 本次核实 `scripts/` 下无该检查器 | 记为门禁缺口（§3.5），不得声称已有。 |

## 变更记录

| 日期 | 文件 | 变更 | 复核 |
|---|---|---|---|
| 2026-11-26 | `audit-method.md` | 首版：总则 6 条、五阶段、七域、证据分级、复核方法、套件打包、移植变量、出处表与未验证项 | 待独立复核 |
| 2026-11-26 | `audit-method.md` | 按独立复核修订：门禁形态改为"四项通用要求 + 示例映射"并去掉行号依赖；性能跑法标为 Windows/mingw 示例并统一夹具名（`banapig_perf_tests` / `banapig_perf_gui_tests`）；安全域本仓专名就近标"示例"；QSS 统一为叠加 ≈700 ms 唯一口径、间距口径改正并声明唯一 owner；删除会漂移的计数；§3.4 补齐度量三要素 | 独立复核（需修订 → 已修） |
