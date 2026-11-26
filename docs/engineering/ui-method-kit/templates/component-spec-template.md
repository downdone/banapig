# {{项目}} 控件与布局规范（唯一声明）

这个文件解决什么问题：把"某个界面该用哪个值、挂在哪一层、每个状态长什么样"的答案收敛成一份唯一声明，防止同一用途出现两套数值。

> 模板用法：替换 `{{...}}`；不适用章节写 `N/A: <理由>`，不删章节；每个"现状"数字必须附命令与扫描范围。
> 上位文档：{{视觉识别}}；度量脚本：`{{MEASURE_SCRIPT}}`；门禁脚本：`{{GATE_SCRIPT}}`。

## 0. 三条元规则

1. 一切数值来自 `{{TOKEN_FILE}}`：颜色/字号/间距/圆角/高度/图标；新用途先加 token 再消费。
2. 只有四层容器：{{L0}} → {{L1}} → {{L2}} → {{L3}}；无法归层即结构没想清楚。
3. 一个语义一个值；例外必须在本文件登记理由与到期条件。

## 1. 令牌总表（唯一来源）
| 类别 | token | 值 | 用途 / 禁止 |
|---|---|---|---|
| 颜色 | `{{window/surface/sidebar/control}}` | {{...}} | 背景四槽，同层只一种；`{{border}}`/`{{track}}`/`{{separator}}` 不可互换 |
| 颜色 | `{{ink/secondary/disabled/brand}}` | {{...}} | 正文 ≥4.5:1，交互边界/焦点 ≥3:1；对比度按控件自身背景算 |
| 字体 | `{{title/dialog/section/body/caption}}` | {{15/13/11.5/10.5/9}} pt | 只允许这些级数；缩放由主题层统一乘系数，控件内不得自算 |
| 间距 | `{{Space1..Space6}}` | {{4/8/12/16/24/32}} | 唯一刻度；`{{1/2}}` 仅描边与 hairline |
| 尺寸 | `{{controlHeight/rowHeight/MinimumTarget}}` | {{30/34/32}} | 命中区只用于独立图标按钮；行高来自 token |
| 圆角/图标 | `{{small/control/menu/panel}}` / `{{small/nav/body/large}}` | {{4/8/12/16}} / {{14/16/18/22}} | 圆角四档严格递增；图标只四档、等比缩放 |

## 2. 容器层级（唯一归属）
```text
{{L0 Shell}}
└─ {{L1 Page}} ─ {{L2 Section}} ─ {{L3 Row}} ─ {{L4 Item}}
   └─ {{浮层：对话框/弹窗/菜单，独立窗口}}
```

| 层 | 边距所有者 | 滚动所有者 | 允许子元素 |
|---|---|---|---|
| {{L0}} | {{无（0）}} | {{无}} | {{L1}} |
| {{L1 Page}} | {{页面内距 token}} | **仅页面级 QScrollArea** | {{L2 或直接 L3}} |
| {{L2 Section}} | {{面板内距 token}} | {{无（由页面滚动）}} | {{L3/L4}} |
| {{L3 Row}} | {{0，行内间距 token}} | {{无}} | {{控件/图标/标签}} |

禁止：{{Section 内再套滚动 / Page 外套滚动 / Row 里放 Section / 手工 resize-move}}。

## 3. 布局决策表
| 场景 | 必须使用 | 禁止 |
|---|---|---|
| 纵向堆叠 / 单行 / 二维网格 | {{QVBoxLayout / QHBoxLayout / QGridLayout}} | {{addSpacing 硬撑 / 固定宽占位 / 手工坐标}} |
| 表单 / 互斥视图 / 滚动 | {{QFormLayout / QStackedWidget / QScrollArea+ScrollPerPixel}} | {{QHBox 模拟表单 / show-hide 切页 / 嵌套滚动}} |
| 可拖拽分割 / 多页签 | {{QSplitter（仅对话框）/ QTabWidget}} | {{页面级 QSplitter / 自绘 tab}} |

## 4. 边距矩阵（唯一答案）
| 容器 | 上 | 右 | 下 | 左 | 间距 |
|---|---|---|---|---|---|
| Page | {{contentTop}} | {{contentInset}} | {{0}} | {{contentInset}} | {{Space2}} |
| Section / 卡片 | {{Space3}} | {{Space3}} | {{Space3}} | {{Space3}} | {{GroupGap}} |
| Row | {{0}} | {{0}} | {{0}} | {{0}} | {{Space2}} |
| 对话框 / 弹窗 | {{Space3}} | {{Space4}} | {{Space3}} | {{Space4}} | {{Space2}} |

## 5. 控件表
| 控件 | 字体 | 高度 | 内距 | 圆角 | 边框/填充 | 状态 |
|---|---|---|---|---|---|---|
| {{主按钮 primary}} | {{body}} | {{32}} | {{12}} | {{control}} | {{无边框 + primary 填充}} | {{hover/pressed/focus/disabled 四态}} |
| {{次按钮/图标按钮}} | {{body}} | {{32}} | {{8/0}} | {{control}} | {{1px track}} | {{同上 + accessibleName 必填}} |
| {{输入/下拉/数字}} | {{body}} | {{controlHeight}} | {{3,8}} | {{control}} | {{1px track；focus=border focus}} | {{+error 描边}} |
| {{列表/表格行}} | {{body}} | {{tableRow/nodeRow}} | {{水平 12}} | {{control}} | {{选中 selection}} | {{ScrollPerPixel + UniformItemSizes}} |

## 6. 状态矩阵（每个容器必须覆盖）
| 状态 | 必须覆盖的控件 | 视觉来源 | 自绘分支要求 |
|---|---|---|---|
| {{empty-none / empty-filter}} | {{列表/搜索/卡片}} | {{emptyState 文案不同}} | {{按总数与可见数分文案}} |
| {{loading / failed / cancelled / unavailable / stale / dirty}} | {{全部异步容器}} | {{token 状态色/文案}} | {{不得空白；错误可见}} |
| {{default / hover / pressed / focus / disabled}} | {{全部可交互}} | {{hover/pressed/focus/disabled}} | {{isEnabled() + focusIn/Out + update()}} |

## 7. 配色规则

1. 背景只用 {{window/surface/sidebar/control}}，同一层级只用一种。
2. 边框三分不可互换：结构 `{{border}}`、交互 `{{track}}`、装饰 `{{separator}}`。
3. 一个视图内主操作 ≤1；状态色只用于文字/图标/小徽标，不做大面积填充。
4. 对比度是门槛不是口味：不达标先改 token，不在控件里打补丁。

## 8. 现状偏差与迁移表
| 指标 | 现状（命令 + 范围） | 规范目标 | 迁移批次 |
|---|---|---|---|
| {{间距/固定尺寸/字号/颜色/状态覆盖}} | {{数值}} | {{目标}} | {{S1..Sn}} |

## 9. 落地路径
| 阶段 | 内容 | 可独立验证 |
|---|---|---|
| {{S1 令牌}} / {{S2 封装}} / {{S3 迁移}} / {{S4 门禁}} | {{...}} | {{门禁/度量/截图断言}} |

## 10. 门禁
| 判据 | 脚本 | 基线 | 注册 |
|---|---|---|---|
| {{C1/C2/C3 ...}} | `{{GATE_SCRIPT}}` | `{{BASELINE_PATH}}`（只减不增） | {{<name> + <name>_self_test 两条 CTest}} |
