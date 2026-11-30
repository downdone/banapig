# 文档导航

## 使用与发行

- [使用指南](getting-started.md) · [版本变更](../CHANGELOG.md) · [项目状态](project-status.md)
- [兼容矩阵](compatibility-matrix.md) · [发布验收](release-readiness.md) · [第三方许可](../licenses/README.md)

## 开发与当前契约

- [双链路 UI/UX 重构基准](design/dual-link-ui-ux-baseline.md)的第 8–10 节给出宽窄窗样板、13 个目的地的首屏与操作结果，以及二级任务的失败与返回效果；第 1–7 节定义实现边界和验收切片。

- [团队约束](../AGENTS.md) · [构建、测试和打包](development/build.md) · [工程方法](engineering.md) · [交付原则](engineering/delivery-principles.md) · [UI 审查方法与设计原则](engineering/ui-method.md) · [UI 方法套件](engineering/ui-method-kit/README.md) · [全审计域方法](engineering/audit-method.md) · [DPI 与高分辨率审计](design/dpi-audit-report.md) · [DPI 修复方案](design/dpi-fix-plan.md) · [导航与总览分析](design/navigation-and-overview-review.md) · [导航与总览实施方案](design/navigation-and-overview-fix-plan.md) · [全局行高系统](design/row-height-system.md) · [工作区页面方案](design/workspace-pages-plan.md) · [逐页审计报告](design/page-audit-report.md) · [逐页优化方案](design/page-optimization-plan.md) · [流量账本](design/traffic-ledger.md) · [架构优化项清单](design/architecture-optimization-program.md)
- [总体架构](architecture.md) · [功能模块契约](development/feature-contracts.md) · [内核 API 契约](api-contracts.md)
- [界面与交互](ui-interactions.md) · [视觉识别规范](design/u32-mlash-visual-identity.md) · [界面体系分析方法](design/ui-analysis-method.md) · [界面改进方案](design/ui-improvement-program.md) · [状态矩阵](design/ui-state-matrix.md) · [性能方案](design/performance-program.md) · [性能审核手册](design/performance-audit-plan.md) · [性能实测报告](design/performance-baseline-report.md) · [按需构造与轻量模式](design/lazy-construction-and-light-mode.md) · [界面精细化审计](design/ui-detail-audit.md) · [UI 控件与布局规范](design/ui-component-specification.md) · [多层内容大纲](design/u35-information-architecture.md)
- [U40 全界面重新设计与验收](design/u40-ios-daymark-polish.md) · [全量功能清单](design/u40-feature-inventory.md) · [末级任务设计](design/u40-leaf-design.md)
- [U40 视觉与交互详细设计](design/u40-visual-interaction-design.md) · [深层页面与末级控件](design/u40-deep-interaction-design.md)
- [Mihomo 与 WireGuard 双内核设计草案](design/mihomo-wireguard-dual-engine.md) · [双内核界面设计](design/mihomo-wireguard-ui.md) · [随包内核补丁清单](core-patch-list.md)
- [原始产品规格](Mlash_Codex_Design_Spec_v2.0.md) · [架构决策索引](adr/README.md)

## 进度与证据

- [需求映射](requirements-traceability.md)对应实现与验收场景，[验证报告](verification-report.md)记录实际执行结果。
- [历史归档](archive/README.md)收录阶段计划、设计稿、原型和实施记录。

规格偏差查对应 ADR，当前行为查模块或交互契约。新增和移动文档时同步更新导航，运行 `python scripts/check_docs.py` 与 `python scripts/check_document_privacy.py`。
