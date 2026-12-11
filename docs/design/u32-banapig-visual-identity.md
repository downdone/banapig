# 视觉token字段索引

状态：contract；本页仅拥有机检所需字段映射，保留旧路径以稳定scripts/check_visual_tokens.py的消费者。F2品牌与颜色语义唯一归[VI](banapig-vi.md)，组件/窗口目标归[DS3提案](ui-component-specification.md)。旧视觉稿已删除，不再维护第二套品牌或组件规则；旧文见Git历史。

## 取值索引（机读）

下表把"界面上的语义角色"对应到代码里的 token 字段。`scripts/check_visual_tokens.py` 会校验每个 token 真实存在，
因此**新增或改名 token 时必须同步这张表**，否则门禁失败。

| 语义角色 | token | 说明 |
|---|---|---|
| 窗口底色 | `Colors.window` | 最外层背景 |
| 侧栏底色 | `Colors.sidebar` | 与窗口区分 |
| 内容面 | `Colors.surface` | 面板与列表底 |
| 正文 | `Colors.ink` | 一级文字 |
| 次级文字 | `Colors.secondary` | 说明与元信息 |
| 禁用文字 | `Colors.disabled` | 不可用状态 |
| 结构轮廓 | `Colors.border` | 内容面/卡片/输入的边界，实际用法由组件角色决定 |
| 装饰分隔线（行间/区段） | `Colors.separator` | 不承担 3:1，须比 `border` 更淡 |
| 交互轨道 | `Colors.track` | 滑轨等轨道角色，不覆盖VI的轻边界裁决 |
| 强调色 | `Colors.brand` | 主操作 |
| 选中底色 | `Colors.selection` | 选中行 |
| 主按钮文字 | `Colors.onPrimary` | 配 `Colors.primary` |
| 成功 / 警告 / 错误 | `Colors.success` `Colors.warning` `Colors.error` | 语义状态 |
| 开关开启 | `Colors.switchOn` | 轨道与内容面保持 ≥3:1 非文本边界 |
| 开关旋钮 | `ShadowrocketStyle::switchKnob` | 独立前景，不能复用主按钮文字色；共享ProxySwitch像素用例守卫 |
| 开关几何 | `ShadowrocketStyle::switchTrackWidth`、`ShadowrocketStyle::switchTrackHeight`、`ShadowrocketStyle::switchKnobSize` | renderer与几何反例共用，轨道不随文字等比放大，命中区随控件度量增长 |
| 焦点环 | `Colors.focus` | 键盘焦点 |
| 正文边距 | `Geometry.contentInset` | 页级留白 |
| 控件高度 | `Geometry.controlHeight` | 命中区基准 |
| 控件视觉高度 | `ShadowrocketStyle::controlVisualHeight`、`ShadowrocketStyle::controlTextPadding` | UiTheme按实际字体派生视觉面与命中区，QSS只消费结果 |
| 菜单列预算 | `ShadowrocketStyle::menuShortcutGap`、`ShadowrocketStyle::menuEdgeInset` | 测量与绘制共用，子菜单箭头另继承图标档位 |
| 侧栏徽标 | `UiTheme::SidebarBadge`=24（内 glyph 16） | 2026-11-26 新增 |
| 圆角（四档） | `Radius.small` `Radius.control` `Radius.menu` `Radius.panel` | 现行数值由ShadowrocketStyle和VI拥有；严格递增，卡片引用menu档，不复制历史数值 |
| QSS 控件尺寸 | `ControlMetrics.menuIndicatorWidth` `ControlMetrics.scrollBarThickness` `ControlMetrics.scrollBarHandleMinimum` `ControlMetrics.tabLabelMinimumHeight` `ControlMetrics.dialogActionMinimumWidth` `ControlMetrics.quickSubmitMinimumWidth` `ControlMetrics.importActionMinimumWidth` `ControlMetrics.modeButtonMinimumWidth` | 样式表只引用 @token，像素由该结构单点拥有；非 4 网格值在字段旁标注既有视觉 |
| 图标尺寸 | `Icons.small` `Icons.nav` `Icons.body` `Icons.large` | 严格递增 |
| 摘要卡尺寸 | `SummaryCard.minimumHeight` `SummaryCard.inset` `SummaryCard.rowGap` | 卡片几何 |
| 字阶 | `Typography.bodyPointsWindows` `Typography.captionPoints` `Typography.sectionPoints` | 最小可读见 caption |
