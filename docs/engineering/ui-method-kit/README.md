# UI 方法套件（ui-method-kit）

这个文件解决什么问题：让"规范 → 清单 → 审计 → 模板 → 门禁"这条 UI 质量闭环可以被另一个项目整包拿走复用，而不是每次从零摸索或只抄结论。

## 是什么

一套与具体项目解耦的 UI 工程方法包：判据、可直接勾选的审查清单、规范/审计/门禁三类模板，以及一个可移植的规范门禁脚本。方法论正文在 [`../ui-method.md`](../ui-method.md)（下称"方法正文"），本套件是它的可执行形态；判据冲突时以方法正文为准并同步两边。

Mlash 只作为案例：出现 Mlash 数字时标注出处文件；没有出处的数字不写（方法正文开头约定）。

## 包含什么

| 文件 | 作用 | 何时用 |
|---|---|---|
| [`ADAPTING.md`](ADAPTING.md) | 移植到新项目要替换的 8 个变量 | 开工前 |
| [`checklists/audit-checklist.md`](checklists/audit-checklist.md) | 度量/审计/复核/修复/门禁五组勾选清单 + 典型误判提醒 | 每轮审计 |
| [`templates/component-spec-template.md`](templates/component-spec-template.md) | 控件规范文档模板（令牌/层级/矩阵/门禁） | 写规范 |
| [`templates/audit-report-template.md`](templates/audit-report-template.md) | 审计报告模板（含被推翻判断/未验证项） | 出报告 |
| [`templates/gate-spec-template.md`](templates/gate-spec-template.md) | 单个门禁的规格模板 | 加门禁 |
| [`scripts/check_component_spec.py`](scripts/check_component_spec.py) | C1 间距 / C2 字体 / C3 尺寸门禁 + 棘轮 + 自检 | 接 CI |

## 使用顺序

1. **规范**：先跑度量脚本拿到基线，再填 `component-spec-template.md`；规范里的每个"现状"数字都必须附命令与扫描范围（方法正文 §3.1）。
2. **清单**：用 `audit-checklist.md` 的"度量"组确认数字口径可复现，再进入审计。
3. **审计**：按"审计 → 复核"两组执行；复核独立只读，只允许确认/修正/推翻。
4. **模板**：发现、修复与门禁缺口用 `audit-report-template.md` 落盘，被推翻判断 append-only。
5. **门禁**：每修完一类缺陷，用 `gate-spec-template.md` 立一条门禁，并照 `check_component_spec.py` 的形态补 `--self-test` 与两条 CTest。

顺序不可倒置：先写规范再补度量，下一轮审计会先推翻规范本身（方法正文 §7 末）。

## 维护

- 维护人：UI 负责人负责判据与模板；门禁脚本另设 owner，负责脚本、自检与注册。每个文件只设一个 owner。
- 更新规则：判据变更必须同时改方法正文与本套件，并重跑 `--self-test`；案例数字变更必须附新命令与范围。
- 新增文件前先确认现有五类承载不了；目录内保持"一个文件一个用途"。
- 门禁脚本变更后至少跑一次 `python <脚本> --self-test`；基线刷新必须写明理由。
- 本套件不承诺"零问题"，只承诺每类问题有判据、有证据、有门禁，且门禁能失败。
