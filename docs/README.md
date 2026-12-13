# 项目文档入口

先读[项目状态](project-status.md)确定当前任务，再按下表查唯一owner。文档状态分为现行合同、提案、参考、证据与历史；提案不代表已实现，历史成功不代表当前成品已验。

## 当前约束

| 要解决的问题 | 唯一入口 |
|---|---|
| 工程边界、协作及必要注释 | [AGENTS](../AGENTS.md) · [工程15原则](engineering.md) |
| Codex执行、验证深度、分发分级及文档维护 | [工作流](development/codex-workflow.md) |
| 模块/状态归属 | [总体架构](architecture.md) · [功能合同](development/feature-contracts.md) |
| 页面动作、草稿、反馈与对象 | [交互合同](ui-interactions.md) · [UI组合合同](design/banapig-ui-ux-program.md) |
| 品牌与功能图标 | [批准VI](design/banapig-vi.md) · [token字段索引](design/u32-banapig-visual-identity.md) |
| 设置分区与编辑归属 | [设置信息架构](design/settings-information-architecture.md) |
| Core、分版本安装与系统恢复 | [API](api-contracts.md) · [安装更新](design/managed-installation-update.md) |
| 功能覆盖与机器映射 | [需求映射](requirements-traceability.md) · [功能清单](design/u40-feature-inventory.md) · [状态矩阵](design/ui-state-matrix.md) |
| 发布账本格式与复算 | [发布账本](releases/ledger/README.md) |
| 原始要求及后续正式决策 | [冻结产品规格](Banapig_Codex_Design_Spec_v2.0.md) · [ADR索引](adr/README.md) |

## 正在设计与实际证据

- [DS3组件/窗口系统方案](design/ui-component-specification.md)：**现行组件合同**，本轮窗口/菜单/状态迁移落点见第12节；实际效果与资格以验证报告为准。
- [应用运行中安装/覆盖防护设计](design/running-install-protection.md)：进程扫描、根 gate、服务边界与便携锁。
- [发布方向与剩余事项决策](design/release-direction-2026-12-11.md)：冻结+勘误、阶段 1 后发 preview、签名密钥与 update 清单的第一性原理决策。
- [剩余事项的第一性原理修复方案](design/remaining-first-principles.md)：P1 产物同一性、P3 环境证据、P4 人的验收，以及遗留质量问题汇总。 其中[收尾精简实施方案](design/remaining-first-principles.md#10-收尾精简实施方案)列出优化事项、取舍依据与验收标准。
- [系统性整改落地实施方案](design/systemic-remediation-implementation.md)：P0 工作包、schema、CI 拓扑、负例与排期。
- [系统性整改方案](design/systemic-remediation.md)：六个能力体系、根因、机制、效果与实施顺序。
- [导航图标候选 V1–V4](design/navigation-icon-variants.md)：菜单/导航两套图标管线的差异与四档候选，待选择后实施。
- [I18N35收口实施方案](development/i18n35-hardening-plan.md)：本轮单元划分、逐单元复核与集成复核；实际结果归验证报告。
- [项目状态](project-status.md)：当前待办与遗留的唯一队列。
- [验证报告](verification-report.md)：最近交付与当前轮实际检查；失败/未验必须保留。
- [0.1.18 发布记录勘误](releases/errata/0.1.18.md)：错版验证记录说明；附件冻结，资格/升级校验以 0.1.19 发布时生成的记录为准。
- [视觉签收清单](releases/visual/README.md)：发布前由人类签收截图、commit 与产物哈希；模板不构成签收，agent 不得代签；[0.1.20 签收](releases/visual/0.1.20.json)已入仓。
- [发布账本](releases/ledger/README.md)：发布后复算记录的格式、写入者与复算步骤；[0.1.20 复算记录](releases/ledger/0.1.20.json)。
- [使用指南](getting-started.md) · [构建与打包](development/build.md) · [发布验收](release-readiness.md) · [支持矩阵](compatibility-matrix.md) · [第三方许可](../licenses/README.md)。

## 按需查阅

[专门合同、参考与历史目录](archive/README.md)。不要求每次任务通读全部文档；由所属owner下钻。旧方案不再与现行要求并列推荐。

文档状态和主题归属登记在documentation.json；维护流程归工作流。文档变更运行链接/登记、隐私和相关依赖门禁，不能只调整目录而留下冲突事实。
