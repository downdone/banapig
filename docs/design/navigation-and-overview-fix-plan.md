# 导航与总览：精细化实施方案

日期：2026-11-26。输入：`docs/design/navigation-and-overview-review.md`（结构 + 产品 + 视觉三方合并）、UX 交互分析（本轮）。所有结论已对代码复核（HEAD `9e783fa`）。

## 一、目标与不变量

**目标**：让侧栏"看得懂、点得准、到得了"，让总览真正承担"3 秒判断两条链路状态"的职责。

**不变量（不得破坏）**
1. `Route` 模型与 `routeKey` 往返语义（持久化、托盘、启动页共用）。
2. ADR 0010（轻量模式关闭即释放、托盘重开重建）与 ADR 0048（首屏只留一个开关）。
3. 既有 110 项 CTest 与四类门禁；页面构造顺序与 840×560 可用性。
4. 视觉 token 单一来源；不引入新的导航控件类型（沿用 QListWidget + QToolButton/分段器）。

## 二、问题清单（编号供实施引用）

### 结构（S）
- **S1** 导航混层：视图/工作区分段/同页锚点/别视图页签同列同形。
- **S2** 规则页无侧栏入口（唯一常规入口是设置搜索 `MainWindowSettings.cpp:187`）。
- **S3** 数据页无一级入口（只从工作区"流量/日志"、总览页脚、托盘、状态栏进入）。
- **S4** 选中态不唯一/不可信：`syncSectionNavigation`（`MainWindowNavigation.cpp:74-86`）把 Global 的 Home/Data 映射为 Overview；Rules 映射为 Profiles；area 形态不点亮一级。

### 视觉（V，均可用 token/QSS 修）
- **V1** 一级导航 9pt（`MainWindow.cpp:110`）小于二级 10.5pt，层级反转。
- **V2** 未选中一级项画 `Surface` 圆角底（`MainWindow.cpp:100`），对比 1.02:1，像两张小卡。
- **V3** 侧栏图标 12/14/16/18 混用；徽标 20px 非 token。
- **V4** 选中态 4 种并存（一级填充、链接填充+品牌描边、设置填充、分段白 pill）；暗色下 pill 由"凸起"变"凹陷"。
- **V5** 侧栏内裸间距 6/4；工作区组无组标题、无缩进。
- **V6** 总览卡片 `QFrame#panel { border:none }`，白底上 1.08:1，"卡"不成形。

### 交互（I）
- **I1** 三处"成员/节点"入口落到不同路由：侧栏/托盘→Proxy 区节点页；热键 show-proxy 与启动页"节点"→Global+anchor（`fromLegacyPage(2)` 只设 anchor、未设 area，`Route.cpp`）。
- **I2** 切换工作区分段跳"该区上次的任意页"（可能是日志），不可预测。
- **I3** 重复点击当前页无任何反馈。
- **I4** 保存/应用进行中点击侧栏被静默 return（`MainWindowNavigation.cpp:111`）。
- **I5** 关闭/退出时有在途写入，`confirmDiscardEdits()` 直接 false，窗口与托盘静默不动。
- **I6** 切页后焦点不迁移（`navigate()` 无 setFocus），键盘用户需穿过剩余侧栏。
- **I7** 导航激活键不一致：列表 Enter，QToolButton 默认 Space；设置齿轮同。
- **I8** 任务页无 Esc 返回；关闭任务后焦点不恢复（抽屉有先例 `DetailsDrawer.cpp:132-142`）。
- **I9** 非轻量隐藏后托盘"显示主窗口"仍强制 `contentStack→0`，设置任务被踢回目录（`GuiHost.cpp:16-18`）。
- **I10** 首次使用：总览"运行 ›"落到代理运行页后空态卡被隐藏，只剩禁用开关 + "导入配置"，下一步不唯一（`MainWindowHome.cpp:356-364`）。
- **I11** 总览把错误压成"连接失败"，无重试；首页/隧道页有细分原因与重试。
- **I12** 命名三套：配置/订阅、成员/节点/Peer（`ViewIds.cpp` vs `Route.cpp` vs `TrayController.cpp`）。

## 三、目标结构（推荐）

```
品牌区（logo + 折叠）
── 组标题「概览」 ──
  总览
── 组标题「工作区」 ──
  [代理 | 隧道]            ← 分段：切换工作区 = 进入该区运行页
    运行                   ← 当前区控制页
    节点                   ← 当前区成员（代理=节点 / 隧道=Peer）
    流量  ›数据            ← 视觉上标注去向
    日志  ›数据
── 组标题「管理」 ──
  配置
  规则                      ← 新增（S2）
  数据                      ← 新增（S3）
  设置                      ← 由底部齿轮升入本组，保留底部也可（见决策 D3）
```

**理由**：7 个视图全部一级可达；工作区四链接保留为"快捷方式"但通过组标题 + 缩进表明从属；不新增路由。

**选中态规则（唯一派生函数）**
```
activeNav(route):
  area != Global                     → 高亮「工作区」组 + 对应链接（运行/节点/流量/日志）
  view == Home(Global)               → 视为「代理工作区·运行」（并由批 2 把该路由归一化为 area=Proxy）
  view == Data(Global)               → 高亮「数据」（全局数据页是合法目的地）
  view == Rules                      → 高亮「规则」
  view == Settings                   → 高亮「设置」
  else                               → 高亮「总览」或「配置」

> 归一化后 `Home@Global` 只可能来自 `setPage()`/`SmokeRunner` 等旧入口；批 2 统一其 area，activeNav 的该分支仅作兜底。
```
删除现有 `Global+Home/Data → Overview` 的映射；Rules 映射到 Profiles 的临时规则随 S2 一并删除。

**分段器语义（决策 D1，建议）**：点击分段 = 切换到该区并落到 `WorkspacePage::Run`；"回到该区上次页面"改由"运行"链接承担（明确、可预测）。工作区记忆仍用于侧栏链接的"当前区"。

## 四、分批实施（4 批，每批独立提交 + 全量 ctest）

### 批 1：视觉与选中态（V1–V5 + S4 的映射部分）— ✅ 已实施 `37a9121`
| 项 | 改动 | 文件 | 验证 |
|---|---|---|---|
| V1 | 一级文字改 `bodyFont`（10.5pt），二级保持 10.5；选中 600 | `MainWindow.cpp` delegate | 用例：`navigation_->sizeHintForRow(0)` 内文字高度 ≥ 二级按钮文字高度；截图 |
| V2 | 未选中项背景改 `Qt::transparent`，hover 用 `Hover` | 同上 | 像素：未选中行中心色 == 侧栏底色 |
| V3 | 徽标 20→24（新 token `sidebarBadge`），徽标内 glyph 14→16；分段自绘 12/15→16；设置保持 18 | `MainWindow.cpp`、`MainWindowWorkspaces.cpp`、token | 用例断言各图标 logical size ∈ {16,18} |
| V4 | 选中态统一：`Selection` 底 + `Brand` 字，无描边；分段选中改 `Selection` 底（不做白 pill） | QSS、`MainWindowWorkspaces.cpp` | 像素断言：任一页只有一处 Selection 填充（遍历侧栏控件） |
| V5 | 裸 6/4 改 `InlineGap1`/`Space1`；组标题「概览/工作区/管理」9pt Secondary；四链接缩进 8 | 上述文件 | 门禁 C1 零新增；截图 |
| S4 | `syncSectionNavigation` 改为 `activeNav(route)` 统一派生 | `MainWindowNavigation.cpp` | 用例：全局数据入口进入后高亮「数据」；area 入口高亮工作区组 |
| D3（前置决策） | 设置升入「管理」组后，组标题结构与 `settingsNav_` 相关断言同步改 | `MainWindow.cpp`、`AppearanceTests`/`UiTests` | 用例：设置入口在管理组内且仍可一键到达；`settingsNav` 尺寸断言更新 |
| 既有断言 | 更新会随本批失败的断言：导航行高/字号、侧栏行数（`navigation->count()==2` 在 `AppearanceTests.cpp:564`、`UiTests.cpp:1754`、`WebsiteTests.cpp:150`）、`settingsNav` 尺寸（`UiTests.cpp:1767/1777`） | tests | 全量 ctest 绿 |
| 可量化对比度 | V2 未选中行对比度、V6 卡片边框对比度改为数值断言（复用 `ui_colours`/`stateFillStepsArePerceptible` 的计算方式），不因“无视觉模型”跳过 | tests | 断言 >1.15:1（卡片边界）与未选中行不出现 `Surface` 填充 |
| a11y | 组标题与新增项补 `accessibleName`；接线 `check_a11y_names` | `MainWindow.cpp` | 门禁 0 新增 |
| token 登记 | 新 token `sidebarBadge=24` 写入 u32 取值索引与 `check_visual_tokens` 索引 | docs + gate | `visual_token_index` 0 findings |

**风险**：一级字号变大后 38 行高偏挤 → 行高可同步 +2；折叠态宽度 60 需复测。
**回滚**：本批一个 commit，单独 revert。

### 批 2：入口补齐与统一（S2/S3/S4 行为 + I1/I2/I12）— ✅ 已实施 `3985990`
| 项 | 改动 | 验证 |
|---|---|---|
| S2/S3 | 主列表新增「规则」「数据」两项（`navigation_->addItems` 与 pageOrder 同步）；路由/启动页/托盘经 `routeKey` 不变 | 用例：7 个视图均可从侧栏 1 次点击到达 |
| I1 | `fromLegacyPage(2)` 显式 `area=Proxy`；热键 show-proxy 与启动页"节点"统一到 `workspaceRoute(Proxy, Members)` | 用例：三入口 `currentRoute()` 全等 |
| I2 | 分段点击 → `workspaceRoute(area, Run)` | 用例：从日志切到隧道，落点为隧道运行页 |
| I12 | 词表统一：导航=配置文件语境用「配置」、成员语境代理用「节点」、隧道用「Peer」；窗口标题/托盘同步 | 文案断言（关键 4 处） |

| 路由归一化（A1） | `fromLegacyPage(0/2)` 与 `setPage()` 统一给 `area=Proxy`（Data 保持 Global），消除 `Home@Global` | 用例：旧入口 0/2 的 `currentRoute().area==Proxy` |
| 托盘入口 | 托盘仍用页号算术（`TrayController.cpp:319-324`），随主列表项数变化需复核映射；规则/数据入口同步到托盘菜单（若产品同意） | 用例：托盘"设置/连接"落点与侧栏一致 |
| 既有断言 | 折叠态高度与 `ScrollBarAlwaysOff` 下 560 高的预算（A7）：主列表 2→4 + 3 个组标题需实测并固定预算 | 用例：840×560/560 高下列表无截断；截图 |

**前置决策**：D1（分段语义）、D2（命名）必须在批 2 开工前拍板；D1 决定 I2 落点，D2 决定四处文案与标题/托盘改动。
**回滚**：按项拆 2–3 个 commit（S2/S3 一项、I1 一项、I2+I12 一项）。

### 批 3：交互反馈与焦点（I3–I9）— ✅ 已实施 `1526911`（集成修正 `3ec5867`）
| 项 | 改动 | 验证 |
|---|---|---|
| I3 | 重复导航到当前 route：状态栏短暂提示「已在该页」（复用现有 message 区域，2s 自动清除） | 用例：同路由二次导航后状态栏文本非空且不含错误 |
| I4 | applying/saving 期间导航：改为状态栏提示「正在提交，请稍后」 | 用例：模拟 busy 时导航，状态栏文本包含提示 |
| I5 | 在途写入时关闭：`confirmDiscardEdits()` 返回 false 同时给提示（窗口与托盘共用） | 用例：busy 时 close 不关闭且出现提示 |
| I6 | `navigate()` 末尾把焦点送到页面首个可交互控件；记录来源控件用于返回 | 用例：键盘激活侧栏后，焦点在页面内 |
| I7 | 侧栏 QToolButton 补 Return 激活（`WidgetStyle` 现有 QPushButton 逻辑扩展） | 用例：对设置齿轮发 Return，页面切换 |
| I8 | TaskWorkspace 支持 Esc 返回；关闭后焦点回到打开前控件 | 用例：Esc 返回目录；焦点恢复 |
| I9 | 托盘"显示主窗口"改为纯 show（不 navigate，不重置 contentStack） | 用例：设置任务打开→隐藏→托盘显示，任务仍在 |
| 忙碌反馈（视角 3） | 轻量重开期间在托盘/状态栏给"正在恢复界面…"直到首帧；复用 `BANAPIG_WINDOW_TIMING` 打点做超时保护 | 用例：关闭→重开路径出现提示并被清除 |
| 刷新性能（视角 6） | 总览 `refresh` 改为"字段/状态未变化不写 UI"；错误行固定占位（不 `setVisible` 抖动） | 用例：1000 次 `stateChanged` 后无 `layoutRequested`、耗时阈值 |

**风险**：焦点迁移可能干扰既有键盘测试（Tab 顺序断言）；状态栏提示可能与操作消息竞争 → 使用独立短提示位。
**回滚**：每项一个 commit。

### 批 4：总览页重构（V6 + I10/I11 + 定位）— ✅ 已实施 `73c10c4`
| 项 | 改动 | 验证 |
|---|---|---|
| 状态层级 | 状态改「状态点（语义色）+ 10.5pt/600」并与卡片标题同行；图标颜色随状态 | 用例：运行中/未运行两种状态点颜色不同且来自 token |
| 字段 | 值改左对齐；长值 Elide + tooltip；字段间距用 `Space1`（去掉 OpticalRow 充当布局） | 像素/几何断言：两卡同名字段顶对齐 |
| 主行动 | 无配置 → 「导入配置」；有配置未运行 → 「启动」？**否**（ADR 0048）→ 「打开运行页」；运行中 → 「查看运行页」；统一 Secondary 档 + ChevronRight 图标 | 用例：三种状态下按钮文本与目标 route 不同 |
| 错误摘要（分层） | 定义三层归属：页面提示（操作结果）/ 最近操作（可撤销或重试）/ 当前告警（阻塞）。代理卡取 `linkStates().lastError` 并提供「重试启动」；隧道卡取 `tunnelDetail` 的 phase/cleanupPending 并提供「重试清理」 | 用例：分别注入两类失败，卡片显示对应原因与重试按钮，重试发出同一 Controller 命令，失败后回到可操作态 |
| 零写入断言 | 总览全程只读：用例用 mock/信号计数断言导航或刷新不发写命令 | 用例：进入/停留/刷新总览期间写命令计数为 0 |
| 主行动区分（A5） | 三态：无配置→「导入配置」（打开导入对话框）；有配置未运行→「打开运行页」；运行中→「查看运行页」（后者可省略，只有两态也可） | 用例：无配置态的主行动目标存在且打开导入；有配置态目标为运行路由 |
| 页脚 | 保留口径句，移入卡片下方 `Space3`；删除「流量总览 ›」（与侧栏重复） | 用例：页脚无按钮 |
| 卡片边框 V6 | 总览卡改用 `Surface` + 1px `Border`（或改 `panel` 的语义为带描边） | 像素：卡左缘与页面底不同 |

**风险**：卡片高度增加（状态行 + 错误行）→ 840×560 需复测；错误摘要依赖 controller 现有错误字段，需确认可用（否则分批）。
**回滚**：整批一个 commit（总览页单文件为主）。

## 五、验收与门禁

- **自动**：110 项 CTest 全绿；`ui_components` 新增 8–10 条（导航高亮唯一性、入口等价、焦点迁移、提示文本、总览三态）；`check_docs`/`check_ui_tokens`/`check_ui_component_spec`/`check_ui_qss_selectors` 0 新增。
- **手动**：截图（总览三态、侧栏展开/折叠、设置任务返回、首次使用空态）；键盘-only 走查（Tab/Enter/Esc/方向键）。
- **不做视觉像素门禁**（无视觉模型），以几何/文案/角色断言代替。

## 六、决策记录（2026-11-26 已拍板）

- **D1 已定：分段器点击 = 切区并落「运行」页**；"回到上次页"由「运行」链接承担。
- **D2 已定：命名口径 = 配置 / 节点 / Peer**（导航用"配置"，代理语境"节点"，隧道语境"Peer"）；窗口标题与托盘同步。
- **D3 已定：设置升入导航列表（与配置/规则/数据同级），底部齿轮保留为快捷方式。**
- **D4 移出本方案**（轻量关闭首次说明需要新增持久化字段，单独立项）。

## 七、不做清单

- 总览加代理/TUN 开关（违反 ADR 0048，且与首页/托盘重复）。
- 侧栏改图标栏/顶部 tab、引入新导航控件类型。
- 新增日志/诊断入口（现有 5 处已偏多）。
- 改动 `Route` 模型与 `routeKey`（阶段 3 独立立项，不在本方案）。

## 八、复核补充：视角覆盖与悬空项闭合

### 8.1 15 个视角的覆盖安排

| # | 视角 | 落在哪 | 处理方式 |
|---|---|---|---|
| 1 | 首次使用 | 批 4 | 主行动三态 + 首页空态恢复（I10） |
| 2 | 错误与恢复 | 批 4 | 三层归属 + 代理/隧道各自重试（上面已补） |
| 3 | 加载与忙碌 | 批 3 | 轻量重开提示（见 8.2） |
| 4 | 可访问性 | 批 1/2 | 组标题与新增项 accessibleName、键盘-only 用例、高对比走查、`check_a11y_names` |
| 5 | 国际化 | 批 2（仅术语）；**其余登记为债务** | 源码 `tr()` 为 0 且无 .ts 文件，完整 i18n 不在本方案；只统一术语与标题，避免中英混排歧义 |
| 6 | 性能 | 批 3/4 | 总览仅变化时刷新；导航行数与组标题的 560 高预算 |
| 7 | 持久化与深链 | 批 2/3 | `area` 归一化；数据入口 `tab=-1` 语义写明"沿用上次页签"；侧栏滚动是否入 bookmark 另行登记 |
| 8 | 多窗口/工具窗口 | 批 3 | I8 Esc/焦点；Rules 工具窗口归域与返回路径随 S2 一并修正 |
| 9 | 托盘/通知 | 批 2 | 托盘映射随主列表项数复核；不加新通知 |
| 10 | 破坏性动作/撤销 | 批 3 | I5；撤销**不做**（现有只有 YAML 局部撤销），删除类操作维持确认 |
| 11 | 效率用户 | 批 2/3 | I7 Enter 激活；规则页随 S2 可达；侧栏搜索/数字跳转不做 |
| 12 | 触摸/小屏/高 DPI | 批 1/2/4 | 840×560、1.5×、32px 命中区用例纳入每批验收 |
| 13 | 数据完整性 | 批 4 | 总览零写入断言；导航副作用（8s 定时器、inspectRuleSource）在批 2 变更 I2 落点时复测 |
| 14 | 测试与门禁 | 全部批次 | 更新 4 处既有断言 + `ui_test_wiring`/`check_visual_tokens`/`ui_vocabulary` |
| 15 | 文档/契约同步 | 批 2/4 | 见 8.3 |

### 8.2 悬空项闭合

- **A2/D3**：设置入「管理」组已写入批 1 改动项。
- **A3/D4**：轻量关闭首次说明需要新增持久化字段（`Types.h`/`Storage.cpp` 白名单），**移出本方案**，单独立项。
- **A4**：隧道卡错误源明确为 `tunnelDetail` 的 phase/cleanupPending，不再"待确认"。
- **A5/A6**：主行动改为两态（无配置→导入、有配置→运行页）；V1 验证改为"一级文字 pt 值 == BodyPoints 且 600 字重"等可区分断言。
- **A7**：折叠态高度不随项数变，真实风险是 560 高下列表预算，已加用例。
- **B**：V2/V6 改为数值对比度断言，不再以"无视觉模型"跳过。
- **C**：D1/D2 阻塞批 2，D3 阻塞批 1；D4 移出。

### 8.3 文档与契约同步（写入批次）

| 文档 | 改什么 | 批次 |
|---|---|---|
| `docs/design/u32-banapig-visual-identity.md` | 导航入口数量与"设置固定底部"表述（与 D3 对齐）；新增 `sidebarBadge` | 批 1/2 |
| `docs/ui-layered-design.md` | 导航层级与路由职责表 | 批 2 |
| ADR | 新增 D1（分段语义）与 D3（设置位置）决策记录 | 批 2 |
| `docs/verification-report.md` | 每批实测与截图 | 每批 |
| feature inventory | 新增"规则/数据"主入口的映射 | 批 2 |

### 8.4 口径修正

- CTest 在 Windows 上为 **110 条**（`ui_refinement_tests` 仅在非 Windows 注册；`system_test_guard` 走 SKIP）。

## 九、视觉系统审查补充（第四份独立分析：色彩 / 圆角 / 线条）

方法：Pillow 对 `build/verify/manual-inspection-1.23.0/` 17 张截图（125% DPI）逐像素采样 + WCAG 相对亮度计算；模型无图像输入，结论均来自采样与 QSS/token 核对。

### 9.1 实测问题（数值）

| 类别 | 问题 | 证据 |
|---|---|---|
| 色彩层次 | `surface/window` 1.08、`sidebar/window` 1.10、`control/surface` 1.03、`control/sidebar` 1.01——相邻层全部 <1.15，层次靠"几乎看不见"的底色差 | 截图采样 + token |
| 卡片无边界 | `QFrame#panel { border:none }` 同时盖掉了高对比模式下的 @PanelBorder；内容区结构性边框像素数为 0（page-4/5/6） | QSS:53、UiTheme.cpp:110 |
| 语义色当装饰 | 导航徽标用 Success/Warning/Brand 表示"配置/数据/总览"；选中文字也用徽标色 → 同一"选中"在总览是蓝、配置是绿 | MainWindow.cpp:92,113 |
| 一色多义 | 四套主题中 `brand = primary = focus` 完全同值；主按钮焦点被迫改用 `@OnPrimary` 描边，全应用出现"蓝焦点/白焦点"两套 | ShadowrocketStyle.h |
| 暗色缺陷 | `artworkSurface` 为常量 #f2f3f6，暗色下压 #252527 = **13.79:1**（网站测试图标底必现白块） | ShadowrocketStyle.h:25、QSS:110 |
| 圆角错配 | 卡片同时存在 8 与 12 两档；`@RadiusPanel(16)` 唯一使用者 topbarStatus 实测 **0 次出现**；代码里另有 6/5/3 三种非 token 圆角（约 12 处） | QSS 分布统计 |
| 嵌套无规则 | 分段器外 8 / 内 6 / inset 3（应为 8−3=5，且应落回四档） | MainWindowWorkspaces.cpp:174,185 |
| 线条分工漂移 | "结构边框"几乎全在壳层，内容区卡片 0 处；`track` 同时兼任按钮轮廓/输入框/滑轨/页签描边 | QSS 36 处 1px 统计 |
| 浮层无阴影 | 所有弹层 `NoDropShadowWindowHint`，只有 1px border + 1.08 surface，压在同色卡片上会糊 | 多个 Popup 构造 |
| 容器外观数量 | 配置页同屏 **7 种**容器外观，设置页 4 种，数据页 1 种 | 截图采样 |

### 9.2 六条可落地改进（只动 token/QSS/委托常量）— ✅ 已实施 W1 `3af27a3`、W2 `0c836a1`、W3/W4/W6 `1b6b046`、W5 `4fdd14e`

| # | 改动 | 当前 → 建议 | 影响 | 验证 |
|---|---|---|---|---|
| W1 | 恢复卡片结构边框 | 去掉 `QFrame#panel{border:none}` 与 transparent 分支；@PanelBorder=1px @Border；`border #e0e1e7 → #d8dae1` | 9 条 QSS 规则 | 总览卡左缘出现 1px #d8dae1；对比 ≥1.29 |
| W2 | 卡片圆角 8→12 + 嵌套公式 | @RadiusRow→@RadiusMenu；代码 6/5 改 8；`inner = outer − inset` 且落回四档（8−3→4） | 约 12 处 | 卡片角轮廓从 r8 变 r12；嵌套角 ≤ 外角 |
| W3 | 拆分 brand / primary / focus | light primary `#0063cf→#0055b4`、focus `#0050a8`；删除主按钮焦点特判 | 4 套主题 6 个值 | 主按钮焦点统一 @Focus；focus≠brand |
| W4 | 暗色两处修正 | artworkSurface 改双值（dark `#2b2b30`）；dark selection `#2b4257→#26496b` | 2 个 token | 暗色下白块消失；selection 与 hover 可区分 |
| W5 | 导航去类别色 | 徽标 tint 统一 Brand（或中性），选中文字统一 Brand | MainWindow.cpp 2 处 | 选中色不再随页面变 |
| W6 | 分隔线与页签选中 | separator `#eceef2→#e4e6ed`；页签选中 `@Surface` → `@Window + 1px @Border` | 2 条规则 | 页签选中对比 1.03 → ≥1.11 |

### 9.3 需要你拍板的视觉决策

- **VD1 已定：恢复卡片 1px 结构边框**（W1 执行）。
- **VD2 已定：拆分 brand / primary / focus**（W3 执行）。
- **VD3 已定：卡片圆角统一 12**（W2 执行）。
- 可直接做、无需拍板：**W4（暗色白块是缺陷）**、**W5（去类别色，符合"一义一色"）**、**W6（分隔线/页签对比度）**。

### 9.4 与既有结论的冲突

- 视觉分析建议"卡片加边框"，与 `ui-component-specification.md` §1.1"面板靠 3.06 L* 底色差分层、无卡片套卡片"不一致；需先更新规范再实现。
- "拆分 brand/primary/focus"与 §7 配色规则（`primary` 每视图 ≤1）不冲突，但会改动 `u32` 的强调色定义。
- W2 与 §1.5 四档体系一致，但需确认"卡片=12"（现规范写 menu=12，卡片实际 8）。

## 十、复核后的补充实施（R1，2026-11-26）

**最终定稿（2026-11-27，用户决定）**：一级列表 3 项（总览/配置/数据）；设置回左下角齿轮；规则改为订阅右键「编辑分流规则…」；流量/日志并入「数据」页签；工作区仅保留分段器 + 运行 + 节点。

复核三路（导航/视觉/交付）提出的必改项已实施：

| 项 | 处理 |
|---|---|
| Home@Global 归一化不彻底 | `navigate()`、`routeFromKey`、设置搜索统一归一化；`routeKey` 只为 Data 输出区域后缀，旧键保持稳定；`SmokeRunner` 改按 `routeKey` 比较 |
| I3 早退误判设置任务 | 设置任务打开时不再当作"已在该页"，点击设置可回目录 |
| 重开提示 0ms 即清 | 改为首帧后保留 1.2s 的「界面已恢复」 |
| I10 空态被 scoped 隐藏 | 无配置时 `prototypeHomeEmpty` 在代理工作区也显示 |
| 工作区模型下的旧断言 | 外观/无配置/双内核用例改为 Proxy vs Tunnel 两套期望（Home 只含本地代理，隧道在 Tunnel 页） |
| 视觉残留 | 3px 圆角归到 4；`formField` 输入框边框改 `@Track`；卡片圆角/边框规范同步 |

**登记为已知缺口（未做）**：托盘未增加规则/数据入口；数据入口 `tab=-1` 沿用上次页签的语义仅在此文记录；侧栏滚动未入 bookmark；总览 840×560 高度仅字段对齐断言。
