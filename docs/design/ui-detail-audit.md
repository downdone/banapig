# 界面精细化审计（含复核修正）

> 状态：reference；背景/专项材料，不单独新增当前约束。当前任务与主题归属见[文档入口](../README.md)。

日期：2026-11-25。分析 + 独立复核两轮。**本文件只保留经复核确认或已修正的结论**；被推翻的原始判断记录在文末"复核修正表"，避免后人重复踩坑。

范围：`src/ui/**`、`src/ui/design/ShadowrocketStyleSheet.cpp`、`src/ui/design/UiDesignTokens.h`、`scripts/check_ui_*.py`。

## 一、高严重度（经复核确认）

### H1 抽屉的表面与左边框从未渲染，且修复不止一行

- **事实**：`DetailsDrawer` 继承 `QFrame`（`DetailsDrawer.h:8`、`DetailsDrawer.cpp:15-16`），QSS 写的是 `QDialog#nodeDetailsDrawer`（`ShadowrocketStyleSheet.cpp:265`）。类型选择器不匹配 → 该规则永不命中。
- **复核补充（关键）**：只把 `:265` 的类型改掉**仍不生效**：
  1. `ShadowrocketStyleSheet.cpp:8` 的 `QScrollArea { background:@Window }` 会把抽屉主体刷成窗口色；
  2. `DetailsDrawer.cpp:173` 设置的 `inspectorMode` 属性**没有任何 QSS 消费它**。
- **最小修复**：三处一起改——`:265` 改 `QFrame#nodeDetailsDrawer`（或 `QWidget#`）；为抽屉内部滚动区补 `QScrollArea#nodeDetailsDrawer QScrollArea{background:@Surface}` 之类的作用域规则；`inspectorMode` 要么补 QSS 规则、要么删属性。
- **单点验证**：打开节点/连接详情抽屉截图，取像素色等于 `UiTheme::Surface` 且左边框可见；改前应有明显差异。

### H2 命中区低于可点击底线（修正后清单）

- **成立**：窗口控制按钮 `30×28`（`MainWindow.cpp:303`）；状态栏按钮实际 ≈16–22（QSS `:215`/`:222` + `MainWindow.cpp:451` 固定高 22）；`WebsiteTestsPage.cpp:100` 28×28；`ContextNote.h:13` 26×26（被 12 处调用）；`WebsiteTestsPage.cpp:80` 26×26（原报告漏）。
- **复核推翻**：`#settingsSearch` 实测约 **26**（18 min-height + padding 3×2 + border 2），不是 24；**复选框指示器 14×14 不成立**——`QCheckBox::hitButton` 用的是整个控件（`qtbase qcheckbox.cpp`），`ProxySwitch` 自绘且 `hitButton=rect()`、高 28（`ProxySwitch.h:11,16`）。
- **阈值出处需注明**：u40 文档写 32，`ui-apple-review.md:34` 与设计规格写 28 底线。本审计按 **32** 判，因同时服务触摸与键盘。
- **最小修复**：`RefinedStyle` 补 `PM_IndicatorWidth/Height=18`；图标按钮统一 `min-width/min-height:32px`；`ContextNote`/`websiteMethod` 26→32；状态栏按钮加 `min-height:@ControlMinimum`。
- **单点验证**：新增 QTest 遍历 `findChildren<QAbstractButton*>()`，断言"可见且 `sizeHint().height()<32`"的集合为空（文字链接白名单）。

### H3 窗口控制按钮没有可访问名（原报告漏，复核补）

- **事实**：`MainWindow.cpp:301-308` 的 chromeButton 只设 text/tooltip（`−□×`），读屏会念符号；同文件其它符号按钮都设了 `setAccessibleName`（`:191`、`:344`、`:349`）。
- **最小修复**：三个按钮各补 `setAccessibleName("最小化"/"最大化"/"关闭")`。
- **单点验证**：`check_a11y_names.py` 通过 + 用例断言三个按钮 `accessibleName()` 非空。

### H4 全局样式叠加是建窗的最大成本（与性能轨道交叉）

- **事实**：`UiTheme.cpp:68` 的 `qApp->setStyleSheet(...)` 与 `WidgetStyle.cpp:219` 的自定义 `QProxyStyle` 叠加，关断实验显示整窗构建约 **700 ms** 来自这两者（详见 `docs/design/lazy-construction-and-light-mode.md` 的关断表）。
- **注意**：这不是"运行期高频路径"——`setPreferences` 同值早退（`UiTheme.cpp:53`），只在首启、系统配色变化、偏好值真变化时触发。原报告把它标成"运行期高严重度"是**方向偏移**。
- **最小修复（待 spike）**：验证"用 QStyle + palette 表达统一风格、减少 QSS 规则"能否拿回大部分 700 ms；不能则缩到"样式表只作用于窗口"。
- **单点验证**：同一关断夹具对比 `after_home_page` / `after_tunnel` 时间。

## 一之补：H2 与 M4 的实施结果（实测修正）

- **H2 命中区**：实测违规只有 5 处——三个窗口按钮 `30×28`、`systemProxy` 高 28、`homeConnectivityTest` 高 30。
  已全部提升到 32；**口径定为"独立图标按钮 ≥32，文字链与状态栏密集动作按 `@ControlMinimum`+白名单"**，
  否则密集状态栏永远无法达标。行内按钮的 32 由 `28 内容 + 2 padding + 2 border` 精确构成，保持原有行高 36 与卡片密度（`homeControlCard ≤124` 断言仍通过）。
- **M4 禁用态**：复核说"`ElidedLabel` 忽略 Disabled 组"——**实测不成立**，它的禁用色已是 `#989ca5`（正是 Disabled token），
  因为 `palette().color(QPalette::WindowText)` 会按控件状态解析到 Disabled 组。
  真正需要修的是 `MenuPushButton`：禁用态文字与箭头用的是 `Secondary`（`#5d5d66`），已改为 `Disabled`。

## 二、中严重度（经复核调整）

| 编号 | 问题 | 复核状态 | 最小修复 | 验证 |
|---|---|---|---|---|
| M1 | WebsiteTests 每次 `changed` 对每卡 unpolish/polish、重设图标、新建 pixmap（`WebsiteTestsPage.cpp:162-180`，`:173` 硬编码 dpr=2） | 成立但**严重度下调**：量级微秒~毫秒，无卡顿证据；另外 `updateResults` 缺 `isVisible` 早退（`:144`） | 仅在 state/label 真变化时 repolish；dot 用 `StatusShape::pixmap(tone, devicePixelRatioF())`；补 `isVisible` 早退 | 用 `QElapsedTimer` 包 `updateResults()` 对比；`QT_SCALE_FACTOR=1.25` 截图点圆无灰边 |
| M2 | 空态与过滤态混用：`ProxyEditorDialog.cpp:70-74` 把"搜索无匹配"显示成"此配置没有节点"；`GroupPickerPopup.h:42-52` 过滤后空白；`WebsiteTestsPage.cpp:153-159` 与 `:185` 同屏重复原因 | 成立 | emptyHint 按"总数为 0 / 可见为 0"分两套文案；GroupPicker 补居中"无匹配"；setup 可见时清空 progress | 三态截图对比 |
| M3 | `setTabOrder` 全仓 0 处；`MainWindowData.cpp:364/387` 用 `insertWidget` 插到左侧导致视觉与 Tab 顺序相反 | 成立（计数）；但"顺序有缺陷"需具体反例，已给出一处 | 该行加 `setTabOrder(advanced, providers)`；删除未被使用的 `GroupCardDelegate` 或补 focus 绘制 | Tab/Shift+Tab 走查 |
| M4 | 自绘控件禁用/悬停态缺失：`MenuPushButton.h:15` 三元两分支同值；`PrototypeUi.h:45-55` 行无禁用绘制；`ElidedLabel.h:16` 忽略 Disabled 组；`ProxySwitch.h:19` 用 Secondary | 成立 | 改 `UiTheme::Disabled`；`ElidedLabel` 按 `isEnabled()` 选 Active/Disabled | 取像素色等于 Disabled token |
| M5 | 列表滚动/长列表策略不一致：`ProxyEditorDialog.cpp:86`、`ProxyChainDialog.cpp:17`、`BackupDialog.cpp:65` 未设 `ScrollPerPixel`；`ProxyEditorDialog.cpp:160-174` 每次 clear 重建全部 item、未 `setUniformItemSizes`、丢滚动位置 | 成立 | 统一滚动模式；加 `setUniformItemSizes(true)`；保存/恢复滚动位置 | 500 节点下列表刷新前后滚动位置不变；计时 refresh |
| M6 | 固定高度不随字号（90–120%）变化：`YamlFormEditor.cpp:29`(76)、`TunDialog.cpp:80`(80)、`WebsiteTestsPage.cpp:117`(180)、`HomeMetricsView.cpp:15`(26) | 成立 | 改为 `n*lineSpacing()+2*padding`（项目已有范式） | 120% 字号下不出现内部滚动条 |
| M7 | 图标档位 11 种（14/16/18/20/21/22/23/24/26/28/30/32），且 `PrototypeUi.h:30` 把 24×24 压成 13×18；同 glyph 多义（Close=停止/关闭/阻断，Settings=三种设置） | 成立 | 收敛到 4 档；13×18 修正比例；新增 `Stop`/`Block` glyph | 图标网格截图对齐基线；逐 glyph 使用点清单 |
| M8 | hairline 三种实现并存：QSS 35 条 `1px solid` + 7 处 `QFrame::setFixedHeight(1)` + 5 处自绘；`UiHairline.h` 注释自述高 DPI 问题 | 成立 | 分隔线统一走 `UiHairline`；QSS 行分隔迁移自绘 | 150% 下相邻行间像素亮度一致 |
| M9 | 间距未走 token：dialog 外距 9 种写法；`panelInset` token 全工程 0 引用；同组件两套内距（`SettingRow.h:47/:52`）；分隔线缩进硬编码 46 与 QSS 35 | 成立 | dialog 统一 `ContentInset/ContentTop`；panel 统一 `PanelInset/PanelGap`；缩进由图标尺寸+间距计算 | 截图叠参考线，控件列与分隔线左缘对齐 |
| M10 | 死 QSS 选择器（原报告 19，复核修正为 **21 个 objectName**，另有 4 条死属性选择器与 1 条同型死规则 `QPushButton#recentNodes` 的 objectName 设在 QAction 上） | 成立（数字修正） | 删除或补回控件；写脚本比对 objectName 清单 | 门禁：QSS 选择器必须有创建点 |
| M11 | `check_ui_tokens.py` 的 `numeric-radius`/`numeric-icon` 规则只扫 `*.cpp`（`:91`），漏掉 `GroupPickerPopup.h:40` 这类头文件 | 成立（表述修正：默认扫描含 .h，是这两条规则漏） | 规则改 `rglob` 含 `*.h` | 在头文件制造违例应失败 |

## 三、低严重度（摘要）

- 省略策略只有 `ElideRight`，路径/URL 类应 `ElideMiddle`；`ElidedLabel` 无条件弹 tooltip，delegate 绘制的省略文本无兜底。
- QSS 注释与 token 漂移（`:189` 写 52px 实际 `settingRowHeight=36`；`:24` 写 72px 实际 `topbarHeight=42`）。
- QSS 唯一字号字面量 `font-size:14px`（`:26`）不随 textScale；窗口按钮用文本字符而非 glyph。
- `StatusShape.h:16` 默认 `devicePixelRatio=2.0` 是"漏传即错"陷阱。
- 动效为零（`QPropertyAnimation` 0 处）且主动关闭菜单动画；若是决策应写入文档。
- `HomeMetricsView.cpp:36` 错误只在 tooltip，界面无错误文本。
- a11y 覆盖率：显式 `setAccessibleName` 81/234（34.6%），tooltip 61.5%，description 6.4%。

## 四、复核修正表（原报告被推翻的判断）

| 原判断 | 复核结论 |
|---|---|
| "7 档 DPR 图标变体从未被使用，高 DPI 下 QLabel 放大" | **机制错误**：`QIcon::pixmap(w,h)` 传 dpr=-1 时用 `qApp->devicePixelRatio()`，`QLabel::setPixmap` 存 QIcon 并按控件 DPR 重取；7 档**确实被消费**。真问题仅是混合 DPI 多屏下用"最高屏 DPR"可能降采样 |
| "复选框命中区 14×14" | **不成立**：`QCheckBox::hitButton` 用整个控件；生产复选框均带文字 |
| `#settingsSearch` 命中区 24 | **修正为 ≈26** |
| "WebsiteTests 刷新高严重度" | **降为中**：无卡顿证据，量级毫秒 |
| "运行期 setStyleSheet 高严重度" | **降级且换方向**：低频触发；真正的成本是**建窗期** QSS+QProxyStyle ≈700 ms |
| "19 条死选择器" | **修正为 21 个 objectName + 4 条死属性 + 1 条同型死规则** |
| "间距字面量 269/356(75.6%)" | **口径不可复现**：复核脚本得 276 处（纯零值 84 处占 30%），且"字面量"≠"偏离 token"；需附可复现脚本与范围后重算 |

## 五、未验证项

1. 抽屉修复后的实际视觉效果（需截图目检）。
2. 命中区 32 DIP 在触摸/键盘下的实际体验（需真机）。
3. "QSS + QProxyStyle 700 ms"的可优化空间（需 spike，见性能轨道 H4）。
4. 间距统计的可复现口径（需固定脚本与范围）。
