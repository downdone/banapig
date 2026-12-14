# 专门合同、参考与历史目录

本目录按documentation.json的状态编排；不是现行要求的并列表。先从[当前入口](../README.md)查主题owner；reference只供背景阅读，history只证明当时过程，不得覆盖现行合同或未实施提案。

## 保留理由

原始规格、ADR和真实验证证据保留；源码CONTRACT引用的细分合同保留。早期重复施工稿和生产不使用的HTML原型已删除，原文按[撤销清单](retired-ui-documents.md)中的Git提交追溯，不保留逐文件跳转空壳。

## 专门合同（按需查阅）

- [交付原则（VP1–VP10）](../engineering/delivery-principles.md)

- [视觉token字段索引](../design/u32-banapig-visual-identity.md)

- [内核/API 契约](../api-contracts.md)
- [Banapig 架构与详细设计](../architecture.md)
- [UI全路径与组合合同](../design/banapig-ui-ux-program.md)
- [Banapig VI：当前批准身份](../design/banapig-vi.md)
- [五页代理工作区的 UI/UX 实施清单](../design/dual-link-ui-implementation.md)
- [Banapig 双链路 UI/UX 重构基准](../design/dual-link-ui-ux-baseline.md)
- [Banapig 安装与分版本更新设计](../design/managed-installation-update.md)
- [导航与总览：精细化实施方案](../design/navigation-and-overview-fix-plan.md)
- [逐页优化方案（基于全量审计）](../design/page-optimization-plan.md)
- [性能与资源实测报告（首次）](../design/performance-baseline-report.md)
- [设置：信息架构与统一交互（B07最终裁决）](../design/settings-information-architecture.md)
- [流量账本（TrafficLedger）](../design/traffic-ledger.md)
- [U40 Banapig 功能清单与入口映射](../design/u40-feature-inventory.md)
- [界面改进方案](../design/ui-improvement-program.md)
- [界面状态矩阵](../design/ui-state-matrix.md)
- [工作区页面重构方案（2026-11-27）](../design/workspace-pages-plan.md)
- [构建、测试与打包](../development/build.md)
- [Codex 专用工程工作流](../development/codex-workflow.md)
- [功能模块契约](../development/feature-contracts.md)
- [工程方法](../engineering.md)
- [构建与发布验收](../release-readiness.md)
- [需求与验证映射](../requirements-traceability.md)
- [当前 UI / UX 契约](../ui-interactions.md)
- [路由与UI组合边界](../ui-layered-design.md)

## 提案（未完成实施）

- [内存、性能与响应：全面审核方案（v4）](../design/performance-audit-plan.md)
- [性能优化方案](../design/performance-program.md)
- [UI组件与布局合同及DS3方案](../design/ui-component-specification.md)

## 参考材料（不单独增加约束）

- [兼容与工具链](../compatibility-matrix.md)
- [随包内核补丁清单](../core-patch-list.md)
- [架构优化项清单](../design/architecture-optimization-program.md)
- [Banapig / 蕉小猪 · 正式 VI 2.0](../design/banapig-assets/README.md)
- [香蕉身体动态变体 C / D](../design/banapig-logo-v2/banana-motion/README.md)
- [B稿：饱满正面香蕉猪](../design/banapig-logo-v2/front-study/README.md)
- [F稿：柔软幼猪抱香蕉](../design/banapig-logo-v2/hug-cute-study/README.md)
- [F2：蕉小猪品牌收敛稿](../design/banapig-logo-v2/hug-refined/README.md)
- [E稿：胖猪抱香蕉](../design/banapig-logo-v2/hug-study/README.md)
- [Banapig VI 2.0 / 主标评审稿](../design/banapig-logo-v2/README.md)
- [Banapig 主标重设计：设计先于绘制](../design/banapig-logo-v2-design.md)
- [本次交付复核方案](../design/delivery-review-plan.md)
- [Banapig DPI 行为审计报告（字体 / 缩放 / 组件 DPI）](../design/dpi-audit-report.md)
- [DPI 缺陷针对性修复方案（DEF-1 … DEF-7）](../design/dpi-fix-plan.md)
- [按需构造与轻量模式释放：总体方案](../design/lazy-construction-and-light-mode.md)
- [Banapig 0.1.2 整体成熟度审计](../design/maturity-review-0.1.2-20261201.md)
- [Mihomo 与 WireGuard 双内核设计](../design/mihomo-wireguard-dual-engine.md)
- [Mihomo 与 WireGuard 界面设计](../design/mihomo-wireguard-ui.md)
- [导航与总览页分析（三方合并）](../design/navigation-and-overview-review.md)
- [逐页审计报告（已完成，2026-11-29）](../design/page-audit-report.md)
- [U16：架构分层后的测试组织](../design/u16-test-architecture.md)
- [U21：Windows 字体栅格精修](../design/u21-windows-font-rasterization.md)
- [Banapig 多层内容大纲](../design/u35-information-architecture.md)
- [U40 深层页面与末级控件设计](../design/u40-deep-interaction-design.md)
- [U40 Banapig 全界面重新设计与验收标准](../design/u40-ios-daymark-polish.md)
- [U40 Banapig 末级任务设计与验收](../design/u40-leaf-design.md)
- [U40 Banapig 视觉与交互详细设计](../design/u40-visual-interaction-design.md)
- [界面体系分析方法](../design/ui-analysis-method.md)
- [界面精细化审计（含复核修正）](../design/ui-detail-audit.md)
- [双链路界面收工复评](../design/ui-handoff-review-20261130.md)
- [全审计域方法（可移植）](../engineering/audit-method.md)
- [移植指南（ADAPTING）](../engineering/ui-method-kit/ADAPTING.md)
- [全审计域勾选清单（七域，可直接照做）](../engineering/ui-method-kit/checklists/audit-checklist-full.md)
- [UI 审计清单（可直接照做）](../engineering/ui-method-kit/checklists/audit-checklist.md)
- [UI 方法套件（ui-method-kit）](../engineering/ui-method-kit/README.md)
- [界面审查方法与设计原则（可移植）](../engineering/ui-method.md)
- [使用指南](../getting-started.md)

## 当前证据

- [当前验证报告](../verification-report.md)

## 历史证据与演变（不生效）

- [导航图标候选 V1–V4](../design/navigation-icon-variants.md)记录早期方案比较。

- [0.1.2基线整改与0.1.3候选执行清单](../development/maturity-hardening-plan.md)

- [Clash Verge Rev 与 Banapig 功能差异及跟进清单](clash-feature-gap-analysis.md)
- [Banapig 1.13.0 与 Clash Verge Rev 细粒度对照](clash-fine-grained-review-1.13.md)
- [F08 功能深度与易用性实施](f08-delivery-plan.md)
- [1.16.0 功能复核与 F09 跟进](feature-review-1.16.md)
- [历次实施与阶段状态](project-status-history.md)
- [0.1.0–0.1.6阶段状态](recent-project-history.md)
- [已撤销的UI迭代稿与原型](retired-ui-documents.md)
- [UI实施与设计演变历史](ui-implementation-history.md)
- [交互设计](ui-interactions-history.md)
- [历史验证记录（截至0.1.7最终复验前）](verification-history.md)

## 工作模板

- [{{项目}} 全审计报告（{{AUDIT_ID}}）](../engineering/ui-method-kit/templates/audit-report-full.md)
- [{{项目}} UI 审计报告（{{AUDIT_ID}}）](../engineering/ui-method-kit/templates/audit-report-template.md)
- [{{项目}} 控件与布局规范（唯一声明）](../engineering/ui-method-kit/templates/component-spec-template.md)
- [门禁规格：{{GATE_NAME}}](../engineering/ui-method-kit/templates/gate-spec-template.md)

## 原始规格与决策

[原始规格](../Banapig_Codex_Design_Spec_v2.0.md) · [ADR索引](../adr/README.md)
