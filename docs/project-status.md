# 项目状态与实施队列

0.1.21 readiness15 已统一按钮角色和选中态，Windows 定向回归及便携包验证通过，替代 readiness14，待人工视觉签收。

已完成旧总览退役、测试迁移及历史标志资产清理。Windows 构建和 42 项针对性检查通过，首页、活动连接和配置工具空态已修正，readiness10 已由 readiness13 替代。

当前本地候选为 0.1.21 readiness7。设置按需创建已完成，Windows 默认回归 152 通过、1 受控跳过，GUI 与托盘内存预算通过。

1.0 发布暂缓。稳定性已由用户验收通过，独立的同版 72 小时自动采样仍在运行。干净系统、真实网络、对比测试及授权证据尚不齐全，见[验证报告](verification-report.md)。

当前公开版本：**0.1.20 Windows x64 预览版**，2026-12-13 已发布并入账 17 项资产（release id 480038539，prerelease，immutable=false）；0.1.19 为上一公开版本（release id 478374355）。0.1.18 的 `package-verification.json` 为 0.1.7 错版，见[勘误](releases/errata/0.1.18.md)，不得用于资格/升级校验。0.1.20 仍为 preview：真实系统/72h/干净机未验；视觉由用户以 28 张截图签收。

## 0.1.21 Windows x64 预览（设置布局已调整）

已完成：全页垂直间距审视及 Windows 原生验证，已生成便携预览包，详见验证报告。

首页列表密度已复核，Windows 首屏 10 → 12 条。[原生对照](verification-report.md#首页列表密度对照)

[四入口导航与分组列表](design/banapig-task-navigation.md)已实现 Windows 本地预览，20 项定向回归与便携包冒烟通过。[验证范围](verification-report.md#四入口与紧凑列表预览)

首页、主窗口导航和工具栏精简已实施。日志代理类型筛选与全量节点测速完成定向回归，Windows 原生截图和本地便携预览包可供复核。[首页验证](verification-report.md#首页导航与节点工具栏精简)

独立设置窗口与主窗口的布局密度已统一，完成 Windows 原生截图及定向回归。发布候选需重新冻结和视觉签收。[设置窗口验证](verification-report.md#独立设置窗口密度)

调整前的候选 `37d5259` 已完成 Windows 默认回归、便携包隔离冒烟和 NSIS 测试安装器验证。该记录保留供追溯。尚未创建发布标签。[候选验证](verification-report.md#0121-windows-预览候选)

## 0.1.20 Windows x64 预览（已发布并回验）

冻结 4bd633d，默认回归 153 项中 152 通过、1 项受控跳过，包内冒烟覆盖 12 目的地/19 入口，NSIS 隔离安装、修复、运行中拒绝、维护锁、模拟版本切换、卸载及数据保留通过；用户完成原生截图签收。17 项资产上传后逐项回读 GitHub digest 并发布为 prerelease，公开字节重新下载、签名/内容复算与账本均通过。实际命令、失败与未验边界见[验证报告](verification-report.md)。

## 维护入口

首页、配置、数据与设置以[当前导航设计](design/banapig-task-navigation.md)为准。分发使用 NSIS，旧版 Inno 试验、旧导航方案及各阶段进度仅作历史参考。已完成的 CA25、IN26、NS30、NS33、RT34 和 I18N35 记录见[验证报告](verification-report.md)。

设计唯一入口：[DS3组件合同](design/ui-component-specification.md)、[UI组合](design/banapig-ui-ux-program.md)、[安装更新](design/managed-installation-update.md)、[性能专题](design/performance-program.md)。阶段命令、原始失败、截图与发行身份统一在[验证报告](verification-report.md)，不再在任务队列重复滚动进展。

## 延期、运行约束与范围边界

- 真实WireGuard、真实系统接管/恢复与权限服务端到端资格、干净Win10/11及跨平台实跑仍未验，不得由隔离替身或软件测试推定通过；本轮不修改宿主代理。
- Windows更新元数据已有独立P-256签名及本机互操作验证；Windows Authenticode不是同一种签名，目前未获得。
- 0.1.8历史卸载首失败缺少当时原生诊断，根因不能确证；0.1.9新复现的卸载克隆互斥时序已独立确证并修复，不能反推历史。
- 用户已选择直接截图审视，Computer Use不作为待执行门槛。任意配置自定义图标已由UI组合裁决不引入，并非漏实现。未知状态不冒充连接/零流量/零延迟。
