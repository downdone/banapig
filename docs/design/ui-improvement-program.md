# 界面改进方案

本文把三份分析（界面结构、宏观 M0、daymark 视觉参照）合并成可排期的优化项，并已按独立复核的 23 条意见修订。体例照[架构优化项清单](architecture-optimization-program.md)。界面应当是什么样由[交互契约](../ui-interactions.md)、[视觉识别规范](u32-banapig-visual-identity.md)、[分层设计](../ui-layered-design.md)拥有；分析方法见[界面体系分析方法](ui-analysis-method.md)。

## 0. 证据纪律与已修正的错误

首版方案有 9 处阻断级事实或逻辑错误，复核后逐条更正。**凡未给出复跑命令的数字，一律标"待测"，不得写入效果表。**

| 首版断言 | 实测更正 |
|---|---|
| "托盘只表达代理，隧道运行与代理未接管一样" | **错**。`TrayController::appearance()` 在 `state.proxy==Owned \|\| state.tunObserved` 时都返回 `state.mode`——真正不可区分的是 **TUN 运行** 与 **系统代理接管** |
| 输入框边框对比度 1.30 | **口径错**。输入框背景是 `@Surface`：浅 1.21、深 1.33；1.30/1.71 是相对 `@Window` |
| `artworkSurface` 无深色配对是缺陷 | **错**。这是 ADR 0051 的决定（第三方原色图标用固定浅色底托），不改 |
| UI 直接依赖下层 26 个头 | 实测 **21 个不同头**（104 条 include 边） |
| `objectName` 614 定义 / 524 引用 | 实测 `setObjectName` 674 次 / **639 唯一名**；测试 `findChild` 995 行 / 1335 次 / 516 唯一名 |
| 强调色推导 2 处 | 实测 **3 处**（`StatusSentence`、`MainWindowNavigation`、`MainWindowState`） |
| 状态词表 4 套 | 实测 **5 处**（另含 `Storage::proxyStateText`） |
| 删 4 个"重复槽" | **错**。重复的是 `add_test` 参数，删槽会打掉专用目标 |
| "门禁禁止 `findChild("x")->`" | 实测会命中 **281+ 处**（`UiTests` 179、`AppearanceTests` 43、`ConnectionViewTests` 41、`WorkflowDepthTests` 18），必须做棘轮 |
| "ADR↔token 对齐脚本" | `ADR` 是散文，不可机读；改为 **u32 取值表 ↔ token** |
| G1–G9 | 该编号与既有文档撞名且未定义；本方案改用 **UG1–UG10**（§7） |

## 1. 判定标准

### 1.1 产品目的（M0）

把多个内核融合进同一个软件：减少并列实例、减少内存与 CPU 开销、降低长期维护成本，**简约而不简单**。

| 判据 | 含义 | 本方案的承接项 |
|---|---|---|
| 融合度 | 一个产品的两种链路，而非两个应用并排 | U1、U4、U6、U8 |
| 实例与开销 | 进程/服务数、常驻定时器、采样、对象数、图标缓存 | **U10（新增）** |
| 维护成本 | 同一事实几处维护；新增链路/状态/任务的触点 | U1、U2、U3、U4、U6、U9 |
| 简约而不简单 | 默认面只回答当前问题，深度能力一次可达 | U7、U8 |

### 1.2 视觉判据

**[C]** 正文 ≥4.5:1、非文本边界 ≥3:1（**同一背景内两两比较**）；**[G]** 页级间距为 4 的倍数；**[S]** 取值只来自既定序列；**[H]** 同语义控件高度差 ≤1 DIP；**[R]** token 圆角严格递增（仅约束 C++ token，不宣称覆盖 QSS 字符串）；**[P]** 固定夹具 + 同机同 DPI 的**预期差异清单**，非预期区域零差异。

## 2. 结构与视觉现状

- **宏观**：外壳已融合，链路未融合。两条链路的接管状态在托盘同形同色；"是否在接管"手写 11 处字面谓词 / 4 文件（含文本派生共 13 处 / 6 文件）；`wireGuardObservation()` 有 18 个 UI 调用点 / 8 文件（另声明与定义各 1）。
- **结构**：`ContainerIds` 33 个标识在代码中 0 引用；页面与容器无可寻址单位。
- **视觉**：输入框静止边相对自身背景仅 1.21/1.33；`muted == secondary`（四套全等）；`popupRadius` 无消费者；QSS 圆角 9 种；`font-weight:500` 6 处；图标 `setIconSize` 6 档（12/14/16/17/18/22）；`SummaryCardStyle.h` 是第二套尺寸来源。

## 3. 优化项总览

| 编号 | 名称 | 规模（估算） | 风险 | 顺序 | 依赖 |
|---|---|---|---|---|---|
| U0 | 用例接线与死用例归零 | 3 切片 / ~7 文件 | 低 | 1 | — |
| U1 | 链路状态投影层 | 5 / ~20 | 高 | 2 | U0 |
| U2 | 选择器契约与存在性棘轮 | 2 / ~8 | 中 | 3 | U0 |
| U3a | 容器绑定与定位 | 3 / ~14 | 中 | 4 | U2 |
| U3b | 页面生命周期归页 | 3 / ~10 | 中高 | 6 | U3a、U4 |
| U4 | 状态词与强调色单一推导 | 2 / ~10 | 中 | 5 | U1、U2 |
| U5 | 视觉取值与 token 完整化 | 4 / ~10 | 中 | 7 | U2 |
| U6 | 路由单一表示 | 3 / ~12 | 高 | 8 | U3a、U4 |
| U7 | 状态矩阵、a11y、冒烟 | 4 / ~28 | 中 | 9 | U3b、U6 |
| U8 | 死元素与入口收敛 | 2 / ~9 | 低 | 10 | U7 |
| U9 | 依赖收敛与门禁补齐 | 2 / ~8 | 中 | 11 | U3a |
| U10 | 资源预算 | 2 / ~5 | 低 | 3（与 U1 同步） | — |

串行主干：U0 → U1/U10 → U2 → U3a → U4 → U3b → U5 → U6 → U7 → U8 → U9。

## 4. 分项

每项固定字段：目标 / 依据（`file:line`）/ 措施 / 切片 / 效果 / 验证 / 回滚 / DoD / 不改范围。

### U0 用例接线与死用例归零

**依据**：`UiTests.cpp` 65 槽、56 接线、9 未接线；4 个槽被两个 `add_test` 重复引用；未接线中 3 过 / 5 败 / 1 崩溃（`UiTests.cpp:1255` 对已删除的 `profileTaskStack` 未判空解引用）。

**措施**：
1. `scripts/check_test_wiring.py`：槽 ↔ `add_test` 双向；未接线与重复接线失败；`tests/unwired_ui_cases.txt` 棘轮（只删不加）。
2. **从聚合目标 `ui_components` 移除 4 个重复参数**，专用目标保留。
3. 3 个已通过未接线槽接入既有目标；5 败 1 崩溃按规则处理：能对准现行容器（`profileList`、来源与维护任务的 `profileEditName`、`operationAlarm`）的重写，现行已无该语义的退役并在项目状态登记债务。
4. `tests/UiTestHelpers.h` 增 `requireChild<T>()`（**不放进 `TestPorts.h`**，那是端口预留职责）；对 `findChild(...)->` 形态启用**棘轮**：先记录 281 处基线，只对新增行失败。

**切片**：0.1 门禁 + 去重参数（~4 文件）；0.2 六条用例重写/退役（~2 文件）；0.3 访问器 + 棘轮（~3 文件）。

**效果**：未接线 9→0；重复接线 4→0；失败/崩溃 6→0；未校验解引用新增 0。

**验证**：`python scripts/check_test_wiring.py`（正反例）；`ctest -R 'ui_components|profile_navigation_ui|profile_rename_ui|settings_value_tests'`；全量 CTest。

**回滚**：门禁与登记为纯新增；参数移除单行可还原；用例按槽提交。

**DoD**：65 槽各自恰好被一个 `add_test` 引用；6 条损坏用例清零；全量 CTest 通过（当前 79 条，Windows 77 执行 + 1 门禁跳过，新增后以实际条数为准）。**不改范围**：不改产品行为。

### U1 链路状态投影层

**目标**：所有展示面从一份链路状态派生；**TUN 运行与系统代理接管在托盘可区分**。

**依据**：`TrayController.cpp:78`（两者同返回 `state.mode`）；11 处字面谓词 / 4 文件；`wireGuardObservation()` 18 个 UI 调用点 / 8 文件。

**措施**：
1. 新增 `src/domain/LinkState.h`（纯值对象）：`LinkKind`、`LinkSession`（8 值）、**`LinkOwnership` 位标志**（本地端口 / 系统代理 / TUN / 路由租约 / 外部管理，可并存）、`LinkEvidence`、`LinkState`。单值枚举会把并存状态压扁，必须用位标志。
2. 新增 `src/app/AppControllerLinkState.cpp`（原则 9：不追加进既有文件）承载唯一映射函数；`AppController` 新增 `QVector<LinkState> linkStates() const`。
3. UI 对 `wireGuardObservation()` 的直读降到 0，全部改读 `linkStates()`；兼容期若需保留，必须写明退出条件。
4. 托盘 `appearance()` 改为按 `LinkOwnership` 派生：`TUN` 与 `系统代理` 至少在一项上不同（图标键 / 徽标字形 / 颜色）。
5. 采样按链路状态启停，并与 U10 的预算对齐。

**切片**：1.1 契约与 ADR（~3 文件）；1.2 唯一映射 + Controller 投影（~4）；1.3 UI 全部改读（~10）；1.4 托盘派生 + 判别用例（~3）。

**效果**：字面谓词 13→1；`wireGuardObservation` UI 直读 18→0；托盘四态（代理接管 / TUN 运行 / 两者 / 全关）可区分。

**验证**：`link_state_tests`（8 状态 × 位标志组合）；新增 `tray_ownership_distinct_ui`——**该用例在改动前必须失败**（当前两者同键），改后通过；全量回归。

**回滚**：新文件可整体删除；UI 改读按文件提交。

**DoD**：判别用例先红后绿；四态原生截图；ADR 记录新增公开面（§6 不变量相应放宽为"除已登记 `linkStates()` 外不变"）。

### U2 选择器契约与存在性棘轮

**依据**：`setObjectName` 674 次 / 639 唯一名；测试 `findChild` 995 行 / 1335 次 / 516 唯一名；22 处动态 `setObjectName`；87 行非字面量 `findChild`。

**措施**：`src/ui/UiSelector.h` 作为**常量注册表**（高频选择器常量化）＋ `scripts/check_ui_selectors.py`：正引用必须存在于 `src/ui`（排除 `design/`）或匹配登记前缀；22 个动态定义与 87 个动态查找进 allowlist；反向断言不误报；`--self-test`。

**效果**：正引用未声明 ≥10→0；allowlist 显式化 109 条。

**验证**：门禁正反例；负向（改一个常量名必须失败）。

**DoD**：门禁注册为 CTest；**"构建期失败"表述改为"门禁失败"**。

### U3a 容器绑定与定位

**依据**：`ContainerIds::` 0 引用；`MainWindowData.cpp` 一个文件 5 个构建器；`proxy:members` 拆在两个文件。

**口径修正**：`ContainerIds` 里 `proxy:run` / `proxy:members` / `tunnel:run` / `tunnel:members` 是**路由状态**（同一视图的不同锚点），不是独立控件；它们不参与容器绑定，单独登记。可绑定容器因此是 28 个（33 减 `infra` 与 4 个路由状态）。

**措施**：`src/ui/ContainerBinding.{h,cpp}`（`bindContainer`/`containerWidget`/`boundContainerIds`）＋ `scripts/check_container_binding.py`（每容器至少一次绑定、每容器恰一个拥有文件、无字面量）＋ `tests/ContainerBindingTests.cpp`。`infra` 与短生命周期的 `tray:menu` 写明例外与绑定时机。

**效果**：可寻址容器 0→32（33 减 `infra`）；孤儿容器 0。

**DoD**：门禁正反例；容器遍历用例；`infra`/`tray:menu` 例外登记。

### U3b 页面生命周期归页

**依据**：`MainWindow.cpp:426-433` 一个 8 行 `Page` 结构体注册 7 个视图，两个 override 各 1 行转发；副作用集中在 `MainWindowNavigation.cpp:185-242` 的 3 个分支。

**措施**：`PageServices` 纯接口（给出方法签名与测试替身）；**7 个页面各自实现 `onEnter/onLeave`**，其中 3 个重页（Home/Rules/Data）承载副作用，4 个薄页只做可见性与计时归零；`MainWindow` 实现 `PageServices` 薄转发；删除 `enterView/leaveView` 的 switch。

**效果**：`MainWindow` 页面 switch 3 分支→0；转发结构体 1→0；新增视图触点 7→3。

**DoD**：`page_lifecycle_tests` 用假 `PageServices` 断言调用序列；切页原生验证轮询随页启停；**效果不写"7→0"**（7 个页面仍各自存在）。

### U4 状态词与强调色单一推导

**依据**：3 处强调色推导；5 处状态词表；顶栏"已接管/内核就绪"与首页"系统代理已接管/未接管流量"措辞不同。

**措施**：
1. `StatusAccent` 枚举 + `statusAccent()` 单一推导；`accentName(StatusAccent)` 供 QSS property 与 `StatusShape` 共用（QSS 吃字符串，不能直连枚举）。
2. **词也统一**：顶栏状态文字与首页接管文字改读 `statusSentence(statusFacts(...)).line1 / takeoverText`。
3. `check_ui_vocabulary.py` 只约束**状态句词表**，显式豁免 `Storage::proxyStateText`、命令错误文案（如"内核未就绪"）等非状态词。

**效果**：推导处 3→1；状态措辞来源 2→1。

**DoD**：`status_bar_tests` 增 6 组事实一致性；负向（把"外部代理"判成 success 必须失败）。

### U5 视觉取值与 token 完整化

**依据**：输入框边相对 `@Surface` 1.21/1.33；`muted==secondary`；`popupRadius` 无消费者；QSS 圆角 9 种；`font-weight:500` 6 处；图标 6 档；`SummaryCardStyle.h` 10 个尺寸常量。

**措施**：
1. 新增 `outline` 语义色（浅 `#787883` / 深 `#8b8b97` / 增强 `#626772` / `#a4afbe`），输入框静止边改用它。相对 `@Surface` 由 1.21→**4.04**（浅）、1.33→**4.54**（深）。
2. **删除 `muted`**：可读文字用 `secondary`，禁用文字用 `disabled`（`AppearanceTests` 要求 Muted ≥4.5，而它是重复值）。
3. 圆角收敛 6 档 + `static_assert` 顺序；`popupRadius` 接线到 QSS 与自绘两处。
4. 字重收敛 400/600（品牌字重原为 700，已于 2026-11-26 统一为 600）；图标 token 14/16/18/28 并给出 12/17/22 的映射；控件高 `max(32, 字高+12)`。
5. `SummaryCardStyle.h` 的 10 个常量并入 `Geometry` 语义名并删除该头。
6. `check_ui_tokens.py`：**QSS 所在 `design/` 继续整体豁免**（单一 QSS 是设计决定），只检查页面代码；新增 `check_ui_colors.py` 做脱离 GUI 的对比度审计（按相邻背景两两比较）。

**效果**：输入框边界 1.21→4.04 / 1.33→4.54；圆角 9→6；字重越界 6→0；尺寸来源 2→1。

**验证**：`[C]` 四套外观；`[R]` 编译期；`[S]` 越界 0；`[P]` 预期差异清单（描边/圆角/字重/图标/控件高）+ 非预期区域零差异。

**回滚**：token 结构新增；QSS 替换按类提交。

**DoD**：负向（写回 `8px` 必须失败）；预期差异清单入验证报告。

### U6 路由单一表示

**依据**：`Traffic`/`Connections` 同映射 4；`Tunnel`/`Overview` 落 0；启动页下拉 8 项（0–7）；`GuiHost::show(-1)` 在 `startup==0` 落 `Overview`，而 `fromLegacy(0)` 是 `Home`。

**决定**：`startup_page=0` 的**启动语义为总览**（与 `GuiHost` 现行行为一致，也与 `F-U40-36` 一致）；`fromLegacy(0)=Home` 只服务旧页面导航，两者分开命名并在文档写明差异。

**措施**：`routeKey`/`routeFromKey` 覆盖 7 视图 + Home 锚点 + 4 工作区页 + 4 数据页签 + **设置分类**；`Settings.startupRoute` 新键 + schema 版本 + 未知键回退；旧 `startup_page` 只读并迁移；托盘改 `showRoute`。

**效果**：往返冲突 2 组→0；旧 8 个整数入口（7 个不同落点）语义不变。

**DoD**：`route_key_tests` 往返恒等；升级夹具逐条；`ui-interactions.md`/`requirements-traceability.md` 同步。

### U7 状态矩阵、可访问名、冒烟

**依据**：六态分布不均；`setAccessibleName` 73 处 / 交互控件约 229；冒烟只走 8 个旧整数页；`scripts/ci_smoke.ps1:23,27-30` 硬编码 8 张截图与期望视图/页签。

**措施**：
1. 状态矩阵：**十态 = 空(无对象)/空(无匹配)/加载中/有内容/失败/取消或冻结/未就绪(服务或权限)/过期/脏/禁用**；32 容器 × 10 态；缺省 `N/A:<理由>` 需评审。
2. **主屏 15** = 7 视图 + 4 工作区页 + 4 数据页签；次级 16（8 设置任务 + 8 配置任务）每类 1 代表；托盘 1。
3. a11y 分母定义为"可见、可聚焦、可点击的交互控件"，先由脚本产出清单与豁免表，目标 ≥90%。
4. **`SmokeRunner`、`scripts/ci_smoke.ps1`、`ci_release_check.py` 的期望表抽到同一份 JSON**，否则改条数必失败。

**效果**：矩阵缺格 0；a11y ≥90%；冒烟主屏 15 全覆且三处清单同源。

**DoD**：三个门禁正反例；每容器至少 1 条状态注入；包内冒烟条数与 JSON 一致。

### U8 死元素与入口收敛

**依据**：`homeInlineStat` 永久隐藏（`WorkflowDepthTests.cpp:405,411（改动前）` 依赖其存在）、`statusDot_` 0×0、`proxyModes_` 从未填充、`proxyMasterSwitch_` 从未创建、**`sidebarStatus` 整块永久隐藏**（`MainWindow.cpp:214`，但 `MainWindowState.cpp:143-153` 仍更新，`TunTests.cpp:190`、`UiTests.cpp:2534,2555` 有断言）。

**决定**：数据容器**不新增一级入口**，保持工作区页签；但代理工作区内四个页签始终可见（隧道工作区仍隐藏"连接"，因无意义），写入 `ui-interactions.md`。

**措施**：删除 5 处死元素（含 `sidebarStatus`）及 `TunTests.cpp:190`、`UiTests.cpp:2534-2569`、`WorkflowDepthTests.cpp:405,411（改动前）` 的对应断言；隧道段按"存在隧道配置"显示。

**效果**：死元素 5→0；无配置时一级可点导航 9→8（隐藏隧道选择，链接共享）。

**DoD**：两种配置状态的原生截图；契约文档同步。

### U9 依赖收敛与门禁补齐

**依据**：UI 直接包含 21 个下层头（104 条边）；4 个文件含 `storage/Storage.h`，其中 `UiTheme.cpp` 完全未使用。

**措施**：纯校验函数归 `domain`；度量增 `ui_lower_includes`/`ui_storage_includes` 棘轮；**u32 取值表 ↔ token** 比对脚本（不用 ADR）；删除不可实现的检查。

**效果**：含 `storage/Storage.h` 的 UI 文件 4→0；UI 下层头 21→17。

**DoD**：棘轮只降不升；脚本带 `--self-test`。

### U10 资源预算（新增，承接 M0 第二条）

**目标**：把"少开销"变成可结算的数字，而不是感觉。

**依据**：`AppController` 5 个常驻 timer（health 15s、connections 2s、localBackup/remote/provider 60s）、`HomeMetrics` 2s、`MainWindow` 8s、`WebsiteTests` 暂存、`NodePresentation` 位置/字形缓存、托盘图标缓存 13 键。

**措施**：
1. 新增 `scripts/measure_ui_resources.py`：静态清单（timer 构造、缓存常量、采样间隔）+ 运行时探针（进程数、常驻 timer 数、缓存条目）。
2. 预算写入不变量：常驻 timer **只减不增**（新增必须替换）；每条链路最多 1 条采样；`WebsiteTests` ≤8；`NodePresentation` 位置 ≤1024、字形 ≤16；图标缓存键不随链路数线性增长；进程/服务数不增。

**效果**：形成可对比的前后基线；U1 的采样合并以本预算为 DoD。

**验证**：`python scripts/measure_ui_resources.py --check`（棘轮）；两条链路同时运行的实测记录。

**DoD**：脚本入库并注册 CTest；基线写入验证报告；U1 完成后 timer/采样数不增。

## 5. 共享文件与唯一写入者

| 文件 | 涉及项 | 顺序 |
|---|---|---|
| `CMakeLists.txt` | U0、U2、U3a、U5、U7、U9、U10 | 检查器注册集中到各片末尾，串行 |
| `tests/UiTests.cpp` | U0、U2、U3b、U6、U7、U8 | 串行 |
| `MainWindowState.cpp` | U1、U4、U8 | U1→U4→U8 |
| `MainWindowNavigation.cpp` | U1、U4、U6、U8 | U1→U4→U6→U8 |
| `MainWindowHome.cpp` | U1、U3a、U8 | U1→U3a→U8 |
| `UiTheme.*` / `ShadowrocketStyle*` | U4、U5、U9 | U4→U5→U9 |
| `tests/AppearanceTests.cpp` | U4、U5、U7、U8 | 串行 |
| `scripts/ci_smoke.ps1` | U6、U7 | U6→U7 |

## 6. 不变量

每个切片结束时：全部已注册 CTest 通过（当前 79 条，Windows 77 执行 + 1 门禁跳过）；冒烟退出码 0/6 不变；`ui_tokens` 命中不增；`architecture_boundaries` 不新增允许边；**除已登记的 `linkStates()` 外** `AppController` 公开面不变；旧整数入口语义不变；资源预算不破；新增检查器均带 `--self-test` 并注册 CTest。

## 7. 门禁缺口清单（UG1–UG10）

| 编号 | 判据 | 承接 |
|---|---|---|
| UG1 | 每个用例槽恰好被一个 `add_test` 引用 | U0 |
| UG2 | 测试正引用的选择器在源码中存在（含动态前缀 allowlist） | U2 |
| UG3 | 每个 `ContainerIds` 常量至少一处绑定，且每容器一个拥有文件 | U3a |
| UG4 | 状态字面量只出现在状态句词表（显式豁免清单） | U4 |
| UG5 | 状态矩阵每格有标记或 `N/A:<理由>` | U7 |
| UG6 | 交互控件具有可访问名或登记豁免 | U7 |
| UG7 | 冒烟清单与路由表同源 | U7 |
| UG8 | 常驻 timer / 采样 / 缓存预算不破 | U10 |
| UG9 | UI 下层依赖只降不升 | U9 |
| UG10 | token 与 u32 取值表一致 | U9 |

## 8. 不做清单

整体 PIMPL 化 `AppController`；为行数拆 `WireGuardService.cpp`；引入 QML 或换 UI 框架；全量重命名 600+ `objectName`；合并两条链路的启停为一个总开关；恢复 28px 页标题或侧栏状态条；引入阴影或 golden image 门禁；把夹具 CA 装进系统证书 store 或强切 OpenSSL；改 `operationFinished` 签名携带类别；为 `artworkSurface` 补深色配对（ADR 0051 决定）。

## 9. 未决

| 项 | 处置 |
|---|---|
| 十态中"过期/脏"是否适用于全部 32 容器 | 由矩阵评审逐格判定，标 `N/A:<理由>` 不计入覆盖 |
| U1 采样合并后的实测开销 | U10 建基线后再定上限，不先写数字 |
| 原生项（读屏、DPI、高对比） | 每片如实标"未验"，不得由自动测试推断通过 |

## 偏离与未验登记

本方案在执行中产生的口径偏离与尚未取得证据的项，逐条登记。**未验不等于通过**：标注"未验"的项不得在交付说明里写成完成。

| 编号 | 类型 | 内容 | 处置 |
|---|---|---|---|
| D1 | 口径偏离 | 状态矩阵按 **32 屏**建（7 视图 + 4 数据页签 + 8 配置任务 + 1 托盘 + 8 设置任务 + 4 工作区锚点）。方案原文写"33 容器 − infra = 32"，与最终实现数量一致，但分类不同：8 个设置任务在绑定门禁里是**路由状态**（复用设置页、只过滤行），不是独立控件 | 已在 `scripts/container_taxonomy.py` 中固定，两门禁同源 |
| D2 | 口径偏离 | U5 未新增 `outline` token，交互边界由 `track` 承担（对 `surface` 对比度 4.04/4.54，≥3:1） | `check_ui_colors.py` 按 `track` 校验；`u32` 取值索引登记为"交互边界" |
| D3 | 口径偏离 | 冒烟清单"单一来源"实现为：`scripts/smoke-units.json` + C++ 镜像表 + `test_release_tools.py` 逐项比对，**不是运行时读同一文件** | 已由比对用例锁死，两侧不一致即失败 |
| D4 | 口径偏离 | U2 未新增常量注册表 `src/ui/UiSelector.h`；选择器门禁改为"字面量存在性 + 棘轮"实现同一目的 | 已由 `check_ui_selectors.py` 保证，登记为偏离 |
| D5 | 口径偏离 | U6 的用例目标名是 `ui_components` 内的 `routeKeysRoundTripAndLegacyStaysStable`，无独立 `route_key_tests` 目标 | 断言已改为整体比较 `Route`（含 `area`/`anchor`） |
| D6 | 口径偏离 | U7 的 a11y 判据是"零无名控件"，未输出 ≥90% 比例；另有 42 格 `N/A:同左` 属简写 | 需在后续补齐比例输出与简写展开 |
| V1 | 部分验 | **原生外观截图**（U8）：打包产物在原生平台（`windows` 插件）冒烟时产出 **17 张**截图，非离屏渲染 | 截图存在但**目检未做**（本轮模型不支持读图）；需人眼确认后转为"已验" |
| V2 | 未验 | **两条链路同时运行**的资源实测（U10）：静态基线与棘轮到齐，并发场景无实测记录 | 记为未验，需真机并发运行 |
| V3 | **已验** | **打包产物冒烟**（U7）：`scripts/package.ps1` 出包（40 文件完整性校验）→ `scripts/ci_smoke.ps1` 在脱 PATH 环境实跑 | exit=0；TLS `schannel` 可用；15 条路由与 `smoke-units.json` 一致；17 张截图 |
| V5 | 未验 | **U10 运行时探针未实现**：资源预算只有静态基线与棘轮 | 计入未验，不写"达成" |
| V4 | 未验 | 发布资格（release-qualified）整体状态：Windows 构建与自动化测试为真跑，其余平台与真机项未跑 | 交付说明须区分"已跑"与"未跑" |


### ADR0072 分发入口资源预算

分版本安装显式新增两个原生入口（Launcher长期监督GUI、Updater仅更新/重启期间运行），生产可执行目标2→4、子进程启动文件5→7；不新增服务、采样器或周期timer。MSI是一次性系统安装事务。测试fixture使用fake_目标排除分发统计。静态scanner补计QProcess::startDetached，避免隐藏更新器启动点；实际进程树不冒充静态目标数。此授权新增能力预算与原UI常驻预算分开登记。
