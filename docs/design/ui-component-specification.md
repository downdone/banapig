# UI 控件与布局规范（唯一声明）

日期：2026-11-26。适用：`src/ui/**` 全部 Widgets 代码与 QSS。上位文档：[Banapig VI 第9节](banapig-vi.md)（当前品牌与逐页视觉）、`docs/engineering.md` 原则 11（token-only 样式、容器分层）。本文档**补充并取代**散落在实现里的尺寸/间距/状态约定；冲突时以本文为准，并同步修改实现与实现文档。

度量脚本：`python scripts/measure_ui_spec.py`（本文所有"现状"数字都由它产出，可复跑）。

---

## 0. 三条元规则

1. **一切数值来自 token**：颜色、字号、间距、高度、圆角、图标尺寸只能引用 `UiTheme` / `design::ShadowrocketStyle`，不允许在控件代码或 QSS 里写新数字。需要新值 → 先加 token，再使用。
2. **只有四层容器**：Shell → Page → Section → Row/Item。任何新控件都必须能明确归属到某一层；不能确定归属即说明结构没想清楚。
3. **一个语义一个值**：同一个用途（如"面板内距"）在全局只有一个数值；两个控件用不同值必须给出理由并登记例外。

---

## 1. 令牌总表（唯一来源）

### 1.1 颜色（23 个语义槽，`design::Colors`）

| 槽位 | 用途 | 禁止用法 |
|---|---|---|
| `window` | 页面底色 | 不用作卡片/面板填充 |
| `surface` | 卡片、面板、弹窗、抽屉主体 | 不用于整页背景 |
| `sidebar` | 侧栏、状态栏 | 不用于内容区 |
| `ink` | 正文/标题文字 | 不用于禁用态 |
| `secondary` | 次要文字、说明、图标默认色 | 不用于主操作 |
| `disabled` | 禁用态文字与图标 | 不用于正文 |
| `border` | **结构**边框：面板、卡片、只读区轮廓（卡片保持 1px 结构边框，实际取值由 ShadowrocketStyle 维护） | 不用于交互控件边界（用 `track`）；不用于分隔线（用 `separator`） |
| `separator` | **装饰**分隔线：行间、区段间 | 不承担 3:1，不用于输入框/按钮轮廓 |
| `brand` / `primary` | 主操作、选中态强调、链接 | 一个视图内主操作 ≤1 |
| `onPrimary` | 主操作上的文字/图标 | 不用于背景 |
| `selection` | 选中行/选中项底色 | 不用于装饰填充 |
| `hover` / `pressed` | 悬停/按下填充 | 不与 `selection` 混用 |
| `focus` | 焦点环 | 不用于填充 |
| `control` | 静置控件底色（设置行、胶囊） | 不用于页面背景 |
| `track` | **交互**控件边界（输入框、按钮轮廓）、滑轨 | 不用于分隔线 |
| `primaryPressed` | 主操作按下 | — |
| `success` / `warning` / `error` | 状态文字与图标 | 不做大面积填充 |
| `artworkSurface` | 插画/头像底 | — |
| `switchOn` | 开关打开色 | — |

**明度层次（浅色，L\*，实测）**：window 100.0 > surface 96.9 > sidebar 96.2 > control 95.8 > hover 93.0 > selection 92.0 > pressed 88.1。
静止 > 悬停 > 选中 > 按下 的顺序不可颠倒；深色同向。

**对比度（浅色，实测最差组合）**：

| 前景 | /window | /surface | 要求 |
|---|---|---|---|
| `ink` | 17.01 | 15.76 | ≥4.5 ✓ |
| `secondary` | 6.52 | 6.04 | ≥3（实达 4.5）✓ |
| `track`（交互边界） | 4.36 | 4.04 | ≥3 ✓ |
| `brand` | 5.70 | 5.28 | ≥4.5 ✓ |
| `success`/`warning`/`error` | 6.19/6.16/6.28 | 5.74/5.71/5.81 | ≥4.5 ✓ |
| `border`（结构边框） | 1.30 | 1.21 | 装饰性，不作信息载体 |
| `separator`（分隔线） | 1.16 | 1.08 | 必须比 `border` 更淡 ✓ |
| `disabled` | 2.75 | 2.55 | 禁用态豁免 |

复算：`python scripts/measure_ui_spec.py` 只给结构数据；对比度用 WCAG 相对亮度公式（本文档 §1.1 的数值即按该公式算出）。

### 1.2 字体（`design::Typography`，单位 pt）

| token | 值(pt) | 用途 |
|---|---|---|
| `title` | 16 | 页面标题 |
| `dialog` | 14 | 二级任务/对话框标题 |
| `value` | 18 | 关键指标/数值 |
| `section` | 12 | 区段与卡片标题（600） |
| `body` | 10.5 | 正文、按钮、输入、列表、普通日志 |
| `caption` | 9 | 来源、时间、单位等元数据 |

2026-11-30 按 ADR0068 更新为六级。Windows 内容统一采用 Microsoft YaHei UI 优先的系统字体链。代码编辑器显式使用 Code 角色；普通多行表单和日志不使用代码字体。secondary 只改变颜色，不改变字号。

`UiTheme::textFont(TextRole)` 拥有绝对字号与字重；`rowCaptionFont` 无论输入为何都返回当轮 Caption，不叠乘缩小。`applyTextRole` 绑定外观变化，100/120% 等偏好对每档缩放一次。QSS 只消费相应语义 token。

**字重只有两档**（2026-11-26 统一，覆盖 QSS、控件字体与委托自绘文本）：
- `Normal(400)`：正文、次要说明、输入、未选中的列表/卡片文本；
- `DemiBold(600)`：标题、区块标题、强调、选中态、品牌字（品牌为 16pt/600；**16pt 是 100% 标称，随 textScale 等比放大**，120% 时为 19.2pt）。
- 例外：徽标像素字体（`badgeFont()`，固定 9px 画布）也使用 DemiBold；不再有 500/700 档。

门禁用例 `fontTiersAreUnified` 校验：可见控件字体族必须等于正文族（等宽控件除外）、字号 ∈ {9, 10.5, 12, 14, 16, 18}、字重 ∈ {400, 600}。

### 1.3 间距刻度（4 的倍数，唯一刻度）

**两套刻度，各管一段语义**：

| 刻度 | token | 值 | 用途 |
|---|---|---|---|
| 布局 | `Space1` | 4 | 紧凑内联 |
| 布局 | `Space2` | 8 | 控件间距、行内元素间距 |
| 布局 | `Space3` | 12 | 面板内距、卡片内距 |
| 布局 | `Space4` | 16 | 对话框内距、页面横向内距 |
| 布局 | `Space5` | 24 | 区段之间 |
| 布局 | `Space6` | 32 | 页面顶部/大分隔 |
| **行内密度** | `InlineGap1` | 6 | 密集行内间隙（4 与 8 之间的半档） |
| **行内密度** | `InlineGap2` | 10 | 控件组与说明之间（8 与 12 之间的半档） |
| **行内密度** | `InlineGap3` | 14 | 摘要/指标列之间（12 与 16 之间的半档） |
| **光学补偿** | `OpticalInset` | 3 | 带描边控件的文字垂直补偿 |
| **光学补偿** | `OpticalNudge` | 5 | 行内按钮/图标的字形留白补偿 |
| **光学补偿** | `OpticalRow` | 7 | 密集行（表头/设置行）垂直节奏 |
| **光学补偿** | `OpticalTrack` | 9 | 目录行图标列到文字列 |
| **光学补偿** | `OpticalInsetWide` | 13 | 22px 图标列到文字列的宽间距 |
| **hairline** | `SpacingHairline` | 2 | 1px 描边旁每侧 1px 亚像素补偿 |
| **hairline** | `SpacingLineTight` | 1 | 双行文字紧排 / 1px 分隔线高度 |

规则：**布局用 Space\*，行内/密集用 Inline\*，光学对齐用 Optical\*，hairline 用 SpacingHairline/SpacingLineTight**；
任何间距调用只允许引用 token，不再允许裸数字（门禁 C1 已收紧到"只认 4 网格 + token"）。

> 现有 token（2026-11-26 已落地）：`geometry.contentInset=16`、`contentTop=12`、`panelInset=12`、`panelGap=8`、`sidebarInset=12`、`sidebarGap=2`、`topbarHorizontalInset=16`、`topbarActionGap=4`。
> 页面留白与侧栏内距已进入 4 网格；`Spacing1..Spacing6` 与 QSS `@Space1..@Space6` 已被广泛消费（S3 迁移完成）。

### 1.4 尺寸

> 行高阶梯与归属见 [全局行高系统](row-height-system.md)：24 / 28 / 32 / 36 / 42。与高度（`design::Geometry` 与派生）

| 角色 | token/值 | 用途 |
|---|---|---|
| 标准控件高 | `controlHeight=32` | 输入框、下拉、紧凑按钮 |
| 可点击底线 | `UiTheme::MinimumTarget=32` | 独立图标按钮（触摸/键盘下限） |
| 行高 | `rowHeight=36` | 控件行（横向） |
| 设置行 | `settingRowHeight=36` | `settingRow()` 行 |
| 节点行 | `nodeRowHeight=36` | 列表行（委托绘制） |
| 配置行 | `profileRowHeight=36` | 配置卡片行 |
| 卡片高 | `nodeCardHeight=52` | 摘要卡 |
| 顶栏 | `topbarHeight=42` | 顶栏 |
| 侧栏 | `sidebarWidth=200`（窄 144/收起 60） | 侧栏 |
| 表格行 | `tableRow=28` | 表格 |
| 抽屉 | `drawerWidth=350` | 详情抽屉 |

### 1.5 圆角（`design::Radius`）

| token | 值 | 用途 |
|---|---|---|
| `small` | 4 | 徽标、chip、小图标按钮 |
| `control` | 10 | 输入框、下拉、按钮、列表行（原 `row` 并入） |
| `menu` | 16 | 菜单、弹窗、卡片（原 `group` 并入） |
| `panel` | 20 | 品牌强调面、独立大容器；不强画系统窗口外角 |

规则：四档严格递增；同一层轮廓不得随意混用两档；焦点/内片按嵌套规则派生。历史上 `control=7` 与 `row=8` 差 1px 不可辨，2026-11-26 起合并为四档；
QSS 的 `@RadiusRow`/`@RadiusGroup` 作为别名分别映射到 `control`/`menu`，不再有独立取值。

**卡片统一 `menu`(16)**（2026-11-26）：面板、摘要卡、设置组、首页控制卡等区段级卡片一律 12；
卡片内控件使用 `control`(10)，小徽标使用 `small`(4)。

**嵌套圆角**：同底色嵌套使用 UiTheme::nestedRadius（外角减内距并截到零），属于派生值而非第五档；工作区外16、内距2、内片14。独立背景的子控件按自己的语义档。线条及光学校准角色由 [VI第11节](banapig-vi.md#11-全局线条与轮廓语言2026-12-01先设计后实施) 拥有，旧4/8/12/16是历史记录，不再是当前取值。

### 1.6 图标（`design::Icons`）

| token | 值 | 用途 |
|---|---|---|
| `small` | 14 | 行内提示、状态点 |
| `nav` | 16 | 导航、弹窗列表 |
| `body` | 18 | 工具栏、行内主图标 |
| `large` | 22 | 页面级图标、卡片主图标 |

规则：图标只用四档；`QLabel` 显示图标时必须 `setFixedSize(token,token)`；不得把 24 位图压成 13×18 这类非等比尺寸。

---

## 2. 容器层级（四层，不可越级）

```
L0 Shell(MainWindow)
 ├─ L1 Sidebar               固定宽 token；导航列表
 ├─ L1 Content
 │   ├─ L1 Topbar            高 topbarHeight
 │   ├─ L1 Pages(QStackedWidget) → L2 Page
 │   │   └─ L3 Section/Group  面板/分组，可多个
 │   │       └─ L4 Toolbar（工具带）/ Row（设置行、表单行）
 │   │           └─ L5 Item    行内控件或卡片单元格
 │   └─ L1 StatusBar
 └─ L2 浮层：Dialog / Popup / Menu（独立窗口）；Drawer 为覆盖层；ToolWindow 为注册的顶层窗口
```

**层级说明**：L0–L5 共 6 层，其中 Shell 与浮层不参与页面内边距分配；原则 11 的"工具带"在本规范中落到 **L4 Toolbar**，
与 Row 同层但职责不同（Toolbar 放动作，Row 放字段/文本）。

**归属规则**

| 层 | 谁拥有边距 | 谁拥有滚动 | 允许的子元素 |
|---|---|---|---|
| Shell | 无（0） | 无 | 侧栏、内容区 |
| Sidebar | `sidebarInset` | 自身列表可滚动 | 导航项 |
| Topbar | `topbarHorizontalInset` | 无 | 标题、动作 |
| StatusBar | `spacing(0)` + 行内 `Space2` | 无 | 状态段、按钮 |
| Page | 页面内距 `Space4/ContentTop` | **每页每语义区一个 QScrollArea** | Section 或直接 Row |
| Section | `panelInset` | 无（由页面滚动） | Toolbar、Row、Item |
| Toolbar | `Space2` | 无 | 动作按钮/图标 |
| Row | 无外边距，行内 `Space2` | 无 | 控件/图标/标签 |
| Item | `Space3` 或委托绘制 | 无 | 文本/图标/子控件 |
| Dialog | 12/16 | 内容区一个滚动 | 表单/列表 |
| Popup/Menu | 8 | 列表可滚动 | 选项 |
| Drawer（覆盖层） | `contentInset` | 内部一个滚动 | 分组行 |
| ToolWindow | 12/16 | 内容区一个滚动 | 与 Page 同构 |

> **例外（已登记）**：`pages_` 当前承载 `contentInset` 边距且下边距为 `contentTop`；设置页同时有 `settingsScroll` 与
> `settingsDirectoryScroll` 两级滚动（目录栏 + 内容区，属"每语义区一个滚动"的合法形态）。两处将在 S3 迁移时收口或登记为长期例外。

**禁止**：Section 内部再套垂直滚动；Page 之外再包滚动；Row 里放 Section。

---

## 3. 布局类型选择（决策表）

| 场景 | 必须使用 | 禁止 |
|---|---|---|
| 纵向堆叠区段/行 | `QVBoxLayout` | 用 `addSpacing(大值)` 硬撑间距 |
| 单行多个控件 | `QHBoxLayout` + 弹簧放中间 | 用固定宽度占位控件 |
| 二维卡片/网格 | `QGridLayout` | 手工 `resize/move` 计算坐标 |
| 表单标签+控件 | `QFormLayout`（`labelAlignment=AlignLeft`、`fieldGrowthPolicy=AllNonFixedFieldsGrow`、`rowWrapPolicy=DontWrapRows`）；用于对话框与内嵌编辑器（现状 19 处：14 个对话框 + 5 处内嵌表单） | 用 QHBox 模拟表单 |
| 互斥视图/页签内容 | `QStackedWidget` | 用 show/hide 切换多页 |
| 可拖拽分割 | `QSplitter`（仅对话框内的可调分割；现状 1 处 `RuleOverlayDialog`） | 自绘拖拽；页面级布局用 QSplitter |
| 滚动区域 | `QScrollArea`（`widgetResizable=true`、`ScrollPerPixel`、无嵌套垂直滚动） | 默认按项滚动、嵌套滚动 |
| 多页签 | `QTabWidget` | 自绘 tab 按钮条 |

**布局通用规则**

1. 布局对象必须设置 `setContentsMargins(...)`：页面/Section 用角色 token，Row 一律 `0,0,0,0`；
2. `setSpacing` 只用 `Space2/Space3`，禁止 0 间距替代视觉分组（分组用 Section）；
3. 拉伸只允许一个方向且必须有明确"谁吃掉剩余空间"（`addStretch` 或 stretch 因子）；
4. 不得用 `setFixedWidth` 撑布局；宽度由内容或 token 决定。

**现状（`scripts/measure_ui_spec.py`）**：QVBox 137 / QHBox 105 / QGrid 1 / QForm 19 / QStacked 8 / QSplitter 1 / QScrollArea 13 / QTabWidget 6。
QGrid 仅 1 处（`WebsiteTestsPage` 卡片网格，正是二维网格的正确用法）；QForm 19 处集中在对话框与内嵌编辑器，符合预期；QSplitter 1 处在对话框内，符合"页面不用可调分割"的约束。需要重点治理的是 Row 内间距被当作自由数值。

---

## 4. 边距矩阵（唯一答案）

| 容器 | 上 | 右 | 下 | 左 | 间距 |
|---|---|---|---|---|---|
| Page（普通） | `contentTop`(12) | `contentInset`(14→目标16) | 0 | `contentInset`(14→目标16) | `Space2`(8) |
| Page（带滚动） | 同上，作用在滚动内容上 | 同上 | 同上 | 同上 | 8 |
| Section/panel | `panelInset`(12) | 12 | 12 | 12 | `Space2`(8)（行间与组间统一） |
| Row（设置行/工具行） | 0 | 0 | 0 | 0 | `Space2`(8) |
| 卡片 | `Space3`(12) | 12 | 12 | 12 | 8 |
| 对话框 | 12 | 16 | 12 | 16 | `Space2`(8) |
| 弹窗/菜单 | 8 | 8 | 8 | 8 | `Space2`(8) |
| 列表项（委托） | 0 | 12 | 0 | 12 | — |
| 侧栏 | `sidebarInset`(10→目标12) | 8 | 8 | 8 | `sidebarGap`(2) |

---

## 5. 控件规范（按类型）

> 所有控件：必须有 `objectName`（可定位）、`accessibleName`（图标型必须）、键盘可达（`StrongFocus` 或随 Tab 链）、禁用态使用 `disabled` 色。

### 5.1 按钮

| 类型 | 字体 | 高度 | 水平内距 | 圆角 | 边框 | 图标 | 状态 |
|---|---|---|---|---|---|---|---|
| 主操作 `primary` | body | 32 | 12 | control | 无（填充 `primary`） | 无/16 | hover=primary→亮度↑、pressed=`primaryPressed`、focus=`focus` 环、disabled=文字 `disabled` + 底 `control` |
| 次操作 | body | 32 | 12 | control | 1px `track` | 16 | hover=`hover`、pressed=`pressed`、disabled 同主操作 |
| 安静图标按钮（工具栏） | — | 32 | 0 | control | 无 | 18 | hover=`hover`、pressed=`pressed`、focus 环 |
| 窗口控制钮 | body | 32×32 | 0 | small | 无 | 无（字符） | hover=`hover`、pressed=`pressed`；**必须有 accessibleName** |
| 行内文字按钮/链接 | body | 32 | 8 | control | 无 | 无 | hover=文字 `brand`、focus 环 |

### 5.2 输入类

| 类型 | 字体 | 高度 | 内距 | 圆角 | 边框 | 状态 |
|---|---|---|---|---|---|---|
| 单行输入 `QLineEdit` | body | `controlHeight`(30) | 3,8 | control | 1px `track` | hover=边框 `border`、focus=边框 `focus`、disabled=底 `control`+文字 `disabled`、error=边框 `error` |
| 搜索框 | body | 30 | 3,8 | control | 1px `track` | 同上 + 清空按钮 18 |
| 下拉 `QComboBox` | body | 30 | 3,8 | control | 1px `track` | 同上；弹层最大可视 10 项 |
| 数字 `QSpinBox` | body | 30 | 3,8 | control | 1px `track` | 同上 |
| 多行 `QPlainTextEdit` | body/mono | `linesHeight(行数)` | `Space1`(4) | control | 1px `track` | 同上；行数必须来自内容语义（3/4/6/8 行） |

### 5.3 选择类

| 类型 | 尺寸 | 状态 | 规则 |
|---|---|---|---|
| 开关 `ProxySwitch` | 高 ≥32，轨 46×26 | on=`switchOn`、off=`track`、disabled=整体 `disabled` | 整行可点（`hitButton(rect)`）；禁用文字用 `disabled` |
| 复选 `QCheckBox` | 指示器 18，整行高 ≥32 | 同上 | 文字与指示器间距 `Space1` |
| 单选/标签页 | 高 30 | 选中=底 `selection`+字 `brand` | 不得自绘 |

### 5.4 数据结构

| 类型 | 行高 | 内距 | 规则 |
|---|---|---|---|
| 列表/表格行 | `tableRow`(28) 或 `nodeRowHeight`(36) | 水平 12 | 逐像素滚动、`setUniformItemSizes(true)`、固定行高 |
| 卡片 `SummaryCard` | `nodeCardHeight`(52)+ | 12 | 图标 22、标题 body、副标题 caption |
| 空态 `emptyState` | — | 16 | 居中，标题 `secondary`；**空态与无匹配必须文案不同** |

### 5.5 文字与状态

| 类型 | token | 规则 |
|---|---|---|
| 页面标题 | title | 每页唯一 |
| 区段标题 | section（600） | 每 Section 唯一 |
| 正文/值 | body/dialog | 值右对齐时用 `dialog` |
| 说明 | caption + `secondary` | 不换行时 `ElideRight` + tooltip |
| 状态点/徽标 | small 尺寸 | 底色来自状态槽，不做大面积填充 |

---

## 6. 状态矩阵（每个控件必须覆盖）

> **两个矩阵，各有唯一 owner**：
> - **控件交互态（本节，8 态）**：owner 为本规范，用于按钮/输入/列表项等"控件"；
> - **容器语义态（10 态）**：owner 为 `docs/design/ui-state-matrix.md`，用于页面/Section 等"容器"（内核未启动、TUN 未装、候选过期、N/A 等）。
> 二者不合并：一个描述"控件此刻可交互的样子"，一个描述"容器此刻表达的业务状态"。`check_ui_states.py` 只校验后者。

| 状态 | 必须存在的控件 | 视觉来源 |
|---|---|---|
| 默认 | 全部 | 见 §5 |
| 悬停 | 全部可交互 | `hover` |
| 按下 | 全部可交互 | `pressed` |
| 焦点（键盘） | 全部可交互 | `focus` 1–2px 环；自绘控件必须自己画 |
| 禁用 | 全部可交互 | 文字/图标 `disabled`，底 `control`，不得沿用正文色 |
| 选中 | 列表/表格/页签/开关 | `selection` + 文字 `brand`（列表）/`onPrimary`（主操作） |
| 错误 | 输入、表单行、状态条 | `error` 描边或文字 |
| 加载/进行中 | 列表、按钮、页面 | 文字或 `SkeletonBlock`；不得空白 |

**自绘控件额外要求**：`paintEvent` 必须处理 `isEnabled()` 分支；`focusInEvent/focusOutEvent` 必须更新 `keyboardFocus_` 并 `update()`。

---

## 7. 配色使用规则（摘要）

1. 背景只用 `window/surface/sidebar/control` 四者，且同一层级只用一种；
2. 文字只用 `ink/secondary/disabled/brand/onPrimary/状态色`；
3. 边框：结构 `border`、交互 `track`、装饰 `separator` —— 三者不可互换；
4. 强调色 `primary` 每视图主操作 ≤1；
5. 状态色只用于文字/图标/小徽标；大面积绿底必须用专门的 `*Fill` 槽（已有 `ProfileActiveFill`/`scheduleFill` 先例）。

---

## 8. 现状偏差与迁移表

`scripts/measure_ui_spec.py` 在 166 个 `src/ui` 源文件上的结果（**S3 迁移后，2026-11-26**）：

| 指标 | 现状 | 规范目标 |
|---|---|---|
| 边距/间距调用 | 262 次，其中纯零重置 113 | 纯零只允许 Row/委托 |
| **非网格字面量** | **0**（审计起点 174；全部改为 token） | 0（门禁 C1 咬新增） |
| `setFixed*` | 70 次，**70 次全部用 token 或表达式**，字面量 0 | 0 |
| QSS | `font-size` 29/29 token；`padding/margin` 中 **9 条仍为字面声明但落在 4 网格上**（如 `padding:8px`、`margin:8px`、`padding-left:4px`），门禁放行；C1Q 违例 0；px 总数 **74**，其余为 1px 描边/边框与 2 处 `border-radius` 数字 | 描边与圆角允许；网格内字面量属可选优化 |
| 直接设字体 | `setFont` 23、`setPointSizeF` 3、`setPixelSize` 1 | 只允许 `UiTheme` 内部设置；控件内禁止 |
| QSS `px` 数值 | 116 处（font-size 已 29/29 token） | 间距/尺寸逐步 token 化 |
| 布局类 | QVBox 137/QHBox 105/QGrid 1/QForm 19/QStacked 8/QSplitter 1/QScrollArea 13/QTab 6 | 保持；新增页面按 §3 选择 |

### 迁移状态（S3 已完成 4 个文件）

| 文件 | commit | 迁移处 | 基线变化（键/出现） |
|---|---|---|---|
| `MainWindowSettings.cpp` | `d1e7562` | 6 | 125/155 → 120/149 |
| `MainWindowHome.cpp` | `fbbd5f7` | 6+1 | 120/149 → 117/143 |
| `MainWindowData.cpp` | `0f6a756` | 9+1 | 117/143 → 110/134 |
| `MainWindowProfiles.cpp` | `306019a` | 4 | 110/134 → 106/130 |
| 按钮/尺寸/对话框/滚动四阶段（S2+S4） | `6ebbe0b`/`c58e90d`/`3baa812`/`9ce40a3` | 119 文件次 | 105/129 → 82/96 → 69/82 |

> 注：门禁基线在 C3 词法修正（表达式不再当字面量）后按新口径重建为 62 键/75 处；
> 随后第二轮债务清理（`078e50f` 具名 C3 值、`f63c1bd` C1 迁移、`a935ed2` QSS token 化、`3a628ce` 死 token 清理、
> `378fa31` 行内密度刻度、`bef14e0` 徽标字体、`4de90d7` hairline token 化）把基线清空：
> **0 键/0 处**，且门禁进一步收紧（移除 1/2 白名单、C3 禁止任何字面量）。

跳过 1 类（`0,2,0,2` 共 3 处，home 页）：32px 命中区装进 36px 行高的 2px 光学补偿，改 4 会破坏行高与卡片密度不变量，登记为长期例外。

### 复核后的修正（2026-11-26）

独立复核判定迁移"可接受"，并给出 4 处语义建议，采纳 3 处：

| 位置 | 原迁移 | 修正 | 理由 |
|---|---|---|---|
| `MainWindowSettings.cpp` 目录底距 | 0,0,0,8 | **0,0,0,0** | Page 角色底距为 0，8 既非 Page 也非 Panel |
| `MainWindowData.cpp` / `MainWindowProxy.cpp` 空态内距 | 12,12,12,0 与 14,12,14,0 并存 | **16,16,16,0（Spacing4）** | §5.4 规定空态内距 16，并消除两处同型代码口径不一致 |
| `MainWindowData.cpp` 行内补偿 | 4,0,4,0 | **2,0,2,0** | 与 home 的 2px 光学补偿一致，避免 18px 图标行被撑高 |
| `MainWindowData.cpp` 规则编辑页内距 | 8,8,8,8 | **保持 8**（不采纳"改 12"） | 外层 `rulesEditorSurface` 已给 12，再叠加 12 会使编辑区明显内缩；8 已在网格上，登记为既有密度 |

### 迁移映射（非网格 → 规范值）

| 现值 | 出现 | 归入 |
|---|---|---|
| 10 | 54 | `Space2`(8) 或 `Space3`(12)，按"行内 vs 面板"判定 |
| 14 | 35 | `Space3`(12) 或 `Space4`(16)；页面内距统一 16 |
| 6 | 22 | `Space1`(4) 或 `Space2`(8) |
| 5 / 7 / 9 / 13 | 20 | 最近的 4 的倍数 |
| 18 / 20 | 8 | `Space4`(16) 或 `Space5`(24) |
| 2 / 1 | 29 | 仅描边/hairline 例外，其余改 4 |
| 28 | 1 | `Space5`(24) 或 `Space6`(32) |

---

## 9. 落地路径（每步可独立验证）

| 阶段 | 内容 | 验证 |
|---|---|---|
| **S1 令牌补全** | 新增 `Space1..Space6` 具名 token；`UiTheme` 暴露 `Spacing::*`；QSS 增加对应 `@Space*` | `check_ui_tokens.py` 通过；新增 token 有引用 |
| **S2 控件封装统一** | 把 `button()`/`settingRow()`/`panel()` 等 88/29/11 处调用收口到 §5 规格；主/次/安静按钮三档 | 组件级用例断言高度/字号/圆角 |
| **S3 布局与边距迁移** | 按 §4 矩阵改页面/Section/Row 边距；174 处非网格值按 §8 映射 | `measure_ui_spec.py` 非网格值下降；截图对比 |
| **S4 门禁** | `scripts/check_ui_component_spec.py`（已落地，注册为 `ui_component_spec`/`_self_test`）：C1 间距网格、C2 控件内禁设字体、C3 固定尺寸须 token；基线 `tests/ui_component_spec_baseline.txt` 棘轮 | 注入 `setContentsMargins(7,3,7,3)` → exit=1；基线收缩提示 |

## 10. 门禁设计（S4 判据草案）

1. **间距**：`setContentsMargins/setSpacing` 的整数字面量 ∈ {0,4,8,12,16,24,32}，或来自 token；违例进基线 `tests/ui_spacing_baseline.txt`（只减不增）。
2. **字体**：`src/ui` 内除 `UiTheme.cpp` 外禁止 `setPointSizeF/setPixelSize`；`setFont` 仅允许继承/加粗。
3. **尺寸**：`setFixedSize/FixedHeight` 的数字必须来自 token 或白名单（分隔线 1、图标档位）。
4. **布局**：`new Q*Layout` 的类型必须在 §3 白名单内；`QScrollArea` 必须有 `ScrollPerPixel`。
5. **状态**：自绘控件（含 `paintEvent`）必须有 `isEnabled()` 分支与 `focus` 处理，由现有 `check_ui_states.py` 扩展。

## 10bis. DPI 约定（2026-11-26 落地）

- **图标缓存**：`UiIcons::icon()` 的 DPR 档位按当前屏幕集合每次重算，缓存 key 含有效 DPR；
  `UiIcons::invalidate()` 后由 `UiDpi::DpiWatcher` 触发 `UiTheme::refreshAppearanceBindings()`。
  持久 `QIcon` 副本（`setIcon/addAction`）不会自动更新，必须在 `changed` 回调里重设；
`QLabel::setPixmap` 存的是 QIcon，`paintEvent` 按**控件** DPR 取图（`QLabel::pixmap()` 访问器用 app DPR）。
- **刷新顺序**：先 `invalidate()` 再发 `changed`；顺序反了消费者会拿回旧图。
- **测试接缝**：`UiIcons::Testing::{setDprOverride,setScreenScalesOverride,clear}` 仅测试用。
- **已接受限制**：
  - DEF-3：QSS `1px` 在 125% 下相邻线为 1.00/1.25 设备像素交替（150%/200% 均匀 1.5/2.0）。纯装饰，不修；
  - DEF-7：125% 下 14/16/18/22 DIP 图标重采样 0.5px，属 DPI 固有，不修。

## 11. 决策记录与未决问题

**已决策（2026-11-26）**

1. `contentInset` 由 14 改为 **16**，`sidebarInset` 由 10 改为 **12**，落入 4 网格；接受 1–2px 的页面留白变化。
2. 圆角由六档合并为 **四档**（4/8/12/16），`Radius` 结构体同步为四字段；`@RadiusRow`→`control`、`@RadiusGroup`→`menu` 作为别名。
3. 布局使用复核结论：
   - `QGridLayout` 唯一使用点 `WebsiteTestsPage` 是**二维卡片网格的正确用法**，无需改动；
   - `QSplitter` 唯一使用点 `RuleOverlayDialog` 是**对话框内可调分割**，符合"页面不使用可调分割"的约束；
   - 结论：两处均为"确实需要且用对"，不是布局选错。

**仍未决**

4. 174 处非网格值的迁移会带来像素级视觉变化，需人工目检（本会话无可视化能力）；迁移按 S3 分批进行。


## 运行页行规则（2026-11-27）

- 运行页的“本地代理 / WireGuard 分流隧道”行只放：图标 + 单个标题 + 动作/开关，行高固定 `max(rowHeight, MinimumTarget+4)`。
- 状态（运行中/启动中/失败/端口等）**不在行内**显示，改为本地代理行下方的独立状态行（`localProxyStatus`，单行省略）；行高在开关/启动过程中不变。
- 隧道工作区的运行页有自己的状态展示（`workspaceTunnelStatus`），不在代理工作区重复。
- 弹出菜单项行高统一为 `UiTheme::MenuRowHeight`（28），不随图标、勾选态或字体漂移；分隔线仍为细线。
- 组合框下拉行由 `ComboItemDelegate` 控制（约 26–31），与菜单行不共用 token，属预期差异。

### 统一表面后续决定（ADR0068）

全页容器采用 Panel/Card/Inset 三类：Panel 以 Surface 背景和 Separator 边线承载内容；Card 以 Surface 与 Border 承载可打开/选择对象；Inset 以 Control 承载内部编辑区。值由 UiTheme/设计 token 统一提供，选中、焦点和错误不共用装饰色。浅色画布为冷中性、内容面为白色；暗色以不同明度区分。圆角为 4/6/10/12 DIP。后续决定替代本文件历史测量表中的旧色值、圆角与字体示例，实际自动审计见验证报告。


### 导航与低亮度配色后续决定

基准第 16 节拥有当前导航外壳与普通主题修订：NavigationItem 是总览、任务和设置的唯一条目画法，NavigationButton 只把 QToolButton 状态转给它；上下文页签与页面选中层级分离，重复工作区标题不占布局。按用户最新裁决普通主题参考 iOS：浅灰画布、白色内容面、鲜明蓝色主行动与绿色启用态，导航和内容入口共用彩色圆角图标块；高对比模式不变。本决定替代上方“内容面为白色”及旧导航徽章描述；色值只在 ShadowrocketStyle token 维护。原生折叠/键盘和对比度检查见验证报告。

导航/总览摘要/设置目录入口的彩色图标块由 UiIcons::tile 唯一拥有，沿用屏幕 DPR 分桶与主题刷新；列表对象（节点、网站、配置）保留自身标识，不用装饰图标替换对象身份。导航条目卡片由 NavigationItem 统一绘制背景、边线与选择标记，不复制到各页。

基准第 17 节随后按用户反馈减轻导航：普通条目无外框/底色，选中使用圆角底色，键盘才显示焦点环；彩色图标、内容页卡片与配色保留。区域切换用独立胶囊，条目仍由 NavigationItem 唯一绘制。该决定替代导航普通态逐项白卡和细竖线要求。


后续用户反馈按[基准第 18 节](dual-link-ui-ux-baseline.md)修正普通主题为中性表面与中性选中面；共享 ProfileCardList 拥有显示/尺寸变化后的自适应布局，宿主不得成为正确列宽的前提。


[基准第 19 节](dual-link-ui-ux-baseline.md)约束首帧：ActionRow 的全部文本/图标在创建时归属行容器，不能让 setVisible 在装配前生成临时顶层窗口。GuiHost 的首次显示验收包含构造期顶层 Show 和恢复尺寸，不只比较稳定后的截图。


[全页视觉重设计基准第 20 节](dual-link-ui-ux-baseline.md)取代普通主题此前配色与圆角取值：瓷白/薄荷、4/8/12/16 DIP 圆角、24/20 DIP 页面内距、16 DIP 区块间距；正文/注释不变，页标题 18pt、指标 20pt。高对比及状态可辨性门槛保持，所有取值由 design token 提供。


[基准第 21 节](dual-link-ui-ux-baseline.md)替代第 20 节绿色方向：普通主题采用白色正文、中性灰侧栏/选择/分组面；分类标题拥有 design token 的独立可读色，按路由声明 headingTone，由共享顶栏与 QSS 渲染，分类图标使用圆形彩色标记。高对比标题回正文色。保留既有圆角/字阶/密度与恢复首帧契约。


当前页面色面与逐页布局以 [Banapig VI 第9节](banapig-vi.md)为准：独立摘要/任务使用 Surface 白内容面，设置成组行使用 Control 轻灰 inset；所有页面、详情、弹层共享同一 token 与控件 renderer，禁止逐页复制皮肤。
