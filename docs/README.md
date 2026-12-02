# 文档导航

## 使用与发行

- [使用指南](getting-started.md) · [版本变更](../CHANGELOG.md) · [项目状态](project-status.md)
- [兼容矩阵](compatibility-matrix.md) · [发布验收](release-readiness.md) · [第三方许可](../licenses/README.md)

## 开发与当前契约

- [成熟度整改执行清单](development/maturity-hardening-plan.md)维护当前待办、依赖与实际验收进度。

- [Banapig 成熟主标重设计稿](design/banapig-logo-v2-design.md)记录从探索到用户确认F2胖猪抱蕉的过程；正式VI以第14节为准。

- [安装器与分版本更新](design/managed-installation-update.md)拥有bootstrap、GitHub负载、版本事务和验收。

- [Banapig 全页面与操作动线循环计划](design/banapig-ui-ux-program.md)维护原则、页面裁决、导航与一体化标题栏实施。
- [设置最终信息架构与统一交互](design/settings-information-architecture.md)拥有各分区的一级字段、就地展开与必要二级任务裁决。

- [banapig / 蕉小猪完整 VI](design/banapig-vi.md)第14节拥有最终胖猪抱大香蕉、全字母字标、统一功能图标与完整软件物料；单一身份边界见 ADR0074。

- [Codex 专用工作流](development/codex-workflow.md)规定直接实施、风险分级验证和自主收尾。

- [五页版 UI/UX 实施清单](design/dual-link-ui-implementation.md)给出切片依赖、代码与测试落点、反例、回退及 Windows 交接证据。
- [双链路界面收工复评](design/ui-handoff-review-20261130.md)记录代理五页版本的逐页判断、实测证据及接手重点。

- [双链路 UI/UX 重构基准](design/dual-link-ui-ux-baseline.md)的第 8–10 节给出宽窄窗样板、12 个目的地及运行页节点分区的首屏与操作结果，以及二级任务的失败与返回效果；第 1–7 节定义实现边界和验收切片，第 12 节保留前阶段实现对照；第 13–14 节拥有用户反馈后的任务化布局、统一字体与容器修订；第 15 节记录逐页必要性、信息归属和本轮优化效果，第 16 节拥有 iOS 参考配色与图标体系，第 17 节拥有随后减轻导航外框、突出选中态的修订，第 18 节拥有托盘重复请求、隐藏页卡片布局和中性表面修正，第 19 节拥有恢复时首帧与临时小窗修复，第 20 节保留前轮「瓷白与薄荷」视觉重设计，第 21 节拥有用户随后指定的 macOS 提醒事项配色与页面风格修订。

- [团队约束](../AGENTS.md) · [构建、测试和打包](development/build.md) · [工程方法](engineering.md) · [交付原则](engineering/delivery-principles.md) · [UI 审查方法与设计原则](engineering/ui-method.md) · [UI 方法套件](engineering/ui-method-kit/README.md) · [全审计域方法](engineering/audit-method.md) · [DPI 与高分辨率审计](design/dpi-audit-report.md) · [DPI 修复方案](design/dpi-fix-plan.md) · [导航与总览分析](design/navigation-and-overview-review.md) · [导航与总览实施方案](design/navigation-and-overview-fix-plan.md) · [全局行高系统](design/row-height-system.md) · [工作区页面方案](design/workspace-pages-plan.md) · [逐页审计报告](design/page-audit-report.md) · [逐页优化方案](design/page-optimization-plan.md) · [流量账本](design/traffic-ledger.md) · [架构优化项清单](design/architecture-optimization-program.md)
- [总体架构](architecture.md) · [功能模块契约](development/feature-contracts.md) · [内核 API 契约](api-contracts.md)
- [界面与交互](ui-interactions.md) · [视觉识别规范](design/u32-banapig-visual-identity.md) · [界面体系分析方法](design/ui-analysis-method.md) · [界面改进方案](design/ui-improvement-program.md) · [状态矩阵](design/ui-state-matrix.md) · [性能方案](design/performance-program.md) · [性能审核手册](design/performance-audit-plan.md) · [性能实测报告](design/performance-baseline-report.md) · [按需构造与轻量模式](design/lazy-construction-and-light-mode.md) · [界面精细化审计](design/ui-detail-audit.md) · [UI 控件与布局规范](design/ui-component-specification.md) · [多层内容大纲](design/u35-information-architecture.md)
- [U40 全界面重新设计与验收](design/u40-ios-daymark-polish.md) · [全量功能清单](design/u40-feature-inventory.md) · [末级任务设计](design/u40-leaf-design.md)
- [U40 视觉与交互详细设计](design/u40-visual-interaction-design.md) · [深层页面与末级控件](design/u40-deep-interaction-design.md)
- [Mihomo 与 WireGuard 双内核设计草案](design/mihomo-wireguard-dual-engine.md) · [双内核界面设计](design/mihomo-wireguard-ui.md) · [随包内核补丁清单](core-patch-list.md)
- [原始产品规格](Banapig_Codex_Design_Spec_v2.0.md) · [架构决策索引](adr/README.md)

## 进度与证据

- [0.1.2整体成熟度审计](design/maturity-review-0.1.2-20261201.md)区分架构基线、实际能力、代码残留、UI品牌与发布缺口。

- [需求映射](requirements-traceability.md)对应实现与验收场景，[验证报告](verification-report.md)记录实际执行结果。
- [历史归档](archive/README.md)收录阶段计划、设计稿、原型和实施记录。

规格偏差查对应 ADR，当前行为查模块或交互契约。新增和移动文档时同步更新导航，运行 `python scripts/check_docs.py` 与 `python scripts/check_document_privacy.py`。
