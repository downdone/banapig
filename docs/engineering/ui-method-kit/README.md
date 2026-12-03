# UI 方法套件（ui-method-kit）

> 状态：reference；背景/专项材料，不单独新增当前约束。当前任务与主题归属见[文档入口](../../README.md)。

这个文件解决什么问题：让"规范 → 清单 → 审计 → 模板 → 门禁"这条质量闭环可以被另一个项目整包拿走复用，而不是每次从零摸索或只抄结论；同时说清"UI 深度方法"与"全审计域方法"两套正文的关系和使用顺序。

## 是什么

一套与具体项目解耦的工程方法包：判据、可直接勾选的审查清单、规范/审计/门禁三类模板，以及一个可移植的规范门禁脚本。它服务两套正文：

- **全审计域方法** [`../audit-method.md`](../audit-method.md)：七个域（UI / 性能 / 架构 / 可优化点 / 安全 / 技术债务 / 缺陷）共用的五阶段闭环、证据分级、复核方法、套件打包与移植变量。
- **UI 深度方法** [`../ui-method.md`](../ui-method.md)：UI 单域细则（18 条失效模式、容器与 token 判据、门禁模板）。
- 本套件是它们的**可执行形态**；判据冲突时：UI 域以 UI 方法为准，非 UI 域以全审计方法为准，并在同一次改动里同步两边。

Banapig 只作为案例：出现 Banapig 数字时标注出处文件；没有出处的数字不写（两套正文开头的共同约定）。

## 两套方法的关系（先读这一节再决定用哪个）

| 层 | 正文 | 覆盖什么 | 什么时候用 |
|---|---|---|---|
| 骨架 | [`../audit-method.md`](../audit-method.md) | 七域、通用五阶段、证据分级、复核与打包、非 UI 移植变量 | 项目开工、季度全审计、跨域审计交接 |
| 细则 | [`../ui-method.md`](../ui-method.md) | UI 单域判据、18 条失效模式、UI 门禁模板 | UI 专项审查、UI 规范落地 |
| 执行 | 本套件 | 清单、模板、门禁脚本 | 每轮审计与每次加门禁 |

两者不是替代关系：**全审计方法定骨架与跨域纪律，UI 方法补 UI 的深度判据**。只做 UI 时，用全审计方法的 §1–§2 与 §4–§6 做流程，用 UI 方法做内容；做全项目审计时，七域都用全审计方法，UI 域再向下引 UI 方法，不重复写两遍。

## 包含什么

| 文件 | 作用 | 何时用 |
|---|---|---|
| [`ADAPTING.md`](ADAPTING.md) | 移植到新项目要替换的变量：UI 8 个 + 非 UI 5 个 | 开工前 |
| [`checklists/audit-checklist.md`](checklists/audit-checklist.md) | UI 五组勾选清单 + 典型误判 | UI 专项审计 |
| [`checklists/audit-checklist-full.md`](checklists/audit-checklist-full.md) | **七域**勾选清单，每域 7–8 项并附典型误判 | 全域审计 |
| [`templates/component-spec-template.md`](templates/component-spec-template.md) | 控件规范文档模板（令牌/层级/矩阵/门禁） | 写 UI 规范 |
| [`templates/audit-report-template.md`](templates/audit-report-template.md) | UI 单域审计报告模板（含被推翻判断/未验证项） | UI 出报告 |
| [`templates/audit-report-full.md`](templates/audit-report-full.md) | **七域**审计报告模板（含被推翻判断/未验证项/证据分级三章） | 全域出报告 |
| [`templates/gate-spec-template.md`](templates/gate-spec-template.md) | 单个门禁的规格模板 | 加门禁 |
| [`scripts/check_component_spec.py`](scripts/check_component_spec.py) | C1 间距 / C2 字体 / C3 尺寸门禁 + 棘轮 + 自检 | 接 CI |

## 使用顺序

1. **定骨架**：读 [`../audit-method.md`](../audit-method.md) §1–§2，确认六条总则与五阶段退出判据；决定本轮覆盖哪几个域（不适用要写理由）。
2. **换变量**：按 [`ADAPTING.md`](ADAPTING.md) 填 UI 8 项与非 UI 5 项；两套全有值才允许启用门禁。
3. **度量**：先跑度量脚本拿到基线，再写规范；规范里的每个"现状"数字都必须附命令与扫描范围（全审计方法 §2 阶段 1）。
4. **勾清单**：UI 专项用 `audit-checklist.md`；全域审计用 `audit-checklist-full.md`，勾不上的进"未验证项"。
5. **审计与复核**：审计产出可反驳条件；复核独立只读、必须复跑、只允许确认/修正/推翻（全审计方法 §5）。
6. **落盘与门禁**：发现、修复与门禁缺口用对应报告模板落盘，被推翻判断 append-only；每修完一类缺陷，用 `gate-spec-template.md` 立一条门禁，并照 `check_component_spec.py` 的形态补 `--self-test` 与两条 CTest。

顺序不可倒置：先写规范再补度量，下一轮审计会先推翻规范本身（UI 方法 §7 末）；先写"已完成"再补证据，会被证据分级当场打回（全审计方法 §4）。

## 维护

- 维护人：判据与模板由审计方法 owner 维护；门禁脚本另设 owner，负责脚本、自检与注册。每个文件只设一个 owner。
- 更新规则：判据变更必须同时改正文（两套之一或两者）与本套件，并重跑 `--self-test`；案例数字变更必须附新命令与范围。
- 新增文件前先确认现有七类承载不了；目录内保持"一个文件一个用途"。
- 门禁脚本变更后至少跑一次 `python <脚本> --self-test`；基线刷新必须写明理由。
- 本套件不承诺"零问题"，只承诺每类问题有判据、有证据、有门禁，且门禁能失败。
- 本套件自身过门禁：`python scripts/check_docs.py`（链接与可达性）与 `python scripts/check_document_privacy.py`（不得含工作站路径、真实机密）在 Banapig 已注册为 CTest（`documentation_links` / `document_privacy` 及各自 `_self_test`）。
- 套件不得包含项目私有路径、真实订阅、令牌、日志或截图；整目录复制即可用。

## 变更记录

| 日期 | 文件 | 变更 | 复核 |
|---|---|---|---|
| 2026-11-26 | `README.md` | 增加与全审计方法的关系、使用顺序；登记七域清单与报告模板 | 独立复核（需修订 → 套件已按复核修订） |
