# 全局行高与控件高度系统（2026-11-27）

## 背景

此前行高分散在 `30 / 32 / 34 / 36 / 38` 五个相邻值，菜单 28、组合框弹层 26–31，视觉上"同级不同高、相邻级差 2px 不可辨"。本文件定义唯一阶梯与归属，UI 不得再引入阶梯外的行高。

## 唯一阶梯（5 级）

| 级别 | 值 | token | 用途 |
|---|---|---|---|
| 分区标题 | **24** | `UiTheme::RowSection` | 侧栏组标题（页面/工作区）、分区说明行 |
| 密集行 | **28** | `UiTheme::MenuRowHeight` | 弹出菜单项、组合框下拉项、表格行（`TableRow`） |
| 控件 | **32** | `UiTheme::RowControl`（`MinimumTarget`/`SidebarItemHeight`） | 按钮/链接/开关/设置齿轮等交互控件 |
| 标准行 | **36** | `UiTheme::RowStandard`（`RowHeight`/`SettingRowHeight`/`NodeRowHeight`/`ProfileRowHeight`/`navigationRowHeight`） | 列表行、设置行、节点行、配置行、侧栏一级项、运行页控制行 |
| 顶栏 | **56** | `UiTheme::RowBar`（`TopbarHeight`） | 顶栏 |

规则：

1. 同一层级的所有行必须同高；不得新增 24/28/32/36/56 之外的行高。
2. 阶梯严格递增；不允许出现 30/34/38 等"夹缝值"（2026-11-27 已删除）。
3. 行高用 token；`setFixed*` 与 `setMinimumHeight(30|34|38)`、QSS `min-height: 30|34|38px` 由 `check_ui_component_spec.py` C3 拦截（含自检）。
4. 120% 字号下，密集行 28 必须能容纳单行文字（字体度量 ≤ 约 21px）；放不下的内容改用标准行 36，而不是加高菜单。
5. 行内只放"一个任务"的要素；状态、说明另起一行（见下）。

## 组件归属

| 组件 | 行高 | 说明 |
|---|---|---|
| 侧栏组标题（页面/工作区） | 24 | `RowSection` |
| 侧栏一级项（总览/配置/数据） | 36 | `navigationRowHeight` |
| 侧栏工作区链接（运行/节点） | 32 | `SidebarItemHeight` |
| 设置齿轮 | 32 | `SidebarItemHeight` |
| 弹出菜单项 | 28 | `MenuRowHeight` |
| 组合框下拉项 | 28 | `ComboItemDelegate` 使用同一 token |
| 表格行 | 28 | `TableRow` |
| 运行页控制行（本地代理/路由/连通性） | 36 | `RowStandard`；状态另起一行 |
| 设置行 / 节点行 / 配置行 | 36 | 统一为 `RowStandard` |
| 顶栏 | 56 | `RowBar` |

## 运行页行规则

- 「本地代理 / WireGuard 分流隧道」行只放：图标 + 单个标题 + 动作/开关，行高固定 `RowStandard`。
- 运行/启动/失败/端口等状态**不在行内**，改为行下方的独立状态行（`localProxyStatus`），单行省略；状态切换不改变行高。
- 隧道工作区用自己的状态展示（`workspaceTunnelStatus`），不在代理工作区重复。

## 实施单元（每个单元独立提交 + 全量 CTest + 复核）

1. **U1 阶梯 token**：收敛 `controlHeight/rowHeight/profileRowHeight/navigationRowHeight`；新增 `RowSection/RowStandard/RowControl/RowBar` 别名。
2. **U2 侧栏**：组标题 24；一级项 36；链接/齿轮 32。
3. **U3 列表与卡片**：设置/节点/配置行 36；表格 28；节点区标题行 36。
4. **U4 菜单与弹层**：菜单项 28；组合框下拉 28；分组选择弹层 28；无自定义行高。
5. **U5 门禁与测试**：C3 禁止 30/34/38 行高；阶梯绝对值与递增断言；表格默认行高由样式统一设为 28。

## 验收

- 全量 CTest 通过；`check_ui_component_spec` 0 违规。
- 关键行高用例：侧栏 36/32/24、菜单与下拉 28、运行页行 36 且状态切换行高不变、设置/节点/配置行 36。
- 目检：120% 字号下无文字裁切；同屏同级行高一致。
0.1.1：应用一体化顶栏调整为56 DIP，以容纳标题、窗口按钮与留白；其余密集/控件/标准行高不变。
