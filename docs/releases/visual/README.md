# 视觉签收清单

本目录保存每个发布版本的**人类视觉签收**。它把“谁看过这一版的截图、基于哪个 commit 与哪份产物、结论是什么、何时复审”写成可机器校验的清单。

签收是人的判断，不是构建产物。`scripts/check_visual_manifest.py` 只能证明清单字段、哈希和期限自洽，不能证明签收人真的看过截图，也不能把 agent 的生成行为变成人的验收。

## 不可代签

- `signed_by` 必须是**人类用户或指定的设计 owner**；执行构建、生成截图或编写文档的 agent 不得填写自己的名字，也不得代替用户签 `accept`。
- `generated_by` 记录生成截图的人或构建运行；`signed_by` 与 `generated_by` 必须不同（不区分大小写）。门禁会拒绝“自签”。
- 如果还没有人看过这一版，就保留模板，不要创建 `<version>.json`。缺少已签清单时发布门禁失败，这是预期行为。
- `conclusion=reject` 表示明确不接受；它和过期一样阻断发布，不得改成 `accept` 绕过。

## 文件命名

- 已签清单：`docs/releases/visual/<version>.json`，例如 `0.1.19.json`。
- 待填模板：`docs/releases/visual/<version>.template.json`，例如 [`0.1.19.template.json`](0.1.19.template.json)。
- 以 `.template.json` 结尾的文件被视为模板，检查器会跳过；模板**不构成签收**。发布门禁只接受 `<version>.json`。
- 截图建议放在 `docs/releases/visual/screenshots/<version>/` 下；清单中的 `path` 使用仓库相对路径。

## 必填字段

| 字段 | 约束 |
|---|---|
| `version` | 与命令行 `--version` 一致，格式 `X.Y.Z` |
| `tag` | 与命令行 `--tag` 一致，例如 `v0.1.19` |
| `commit` | 与命令行 `--commit` 一致，完整 40 位 git commit |
| `portable_sha256` | 发布便携 ZIP 的 SHA-256，与命令行一致 |
| `exe_sha256` | 便携包内 `Banapig.exe` 的 SHA-256，与命令行一致 |
| `screenshots` | 非空数组；每项 `{path, sha256}`，文件必须存在且哈希一致 |
| `generated_by` | 截图生成者或构建运行标识，非空 |
| `signed_by` | 人类签收人，非空，且不得等于 `generated_by` |
| `role` | 固定为 `visual-reviewer` |
| `date` | 签收日期，ISO `YYYY-MM-DD` |
| `conclusion` | `accept` 或 `reject`；`reject` 阻断发布 |
| `expires_at` | 复审日期，ISO `YYYY-MM-DD`；必须晚于 `date` 且不超过 90 天，过期阻断发布 |

额外字段（例如 `issues`）允许保留，检查器不据此放宽上述约束。

## 签收步骤

1. 从模板复制出 `<version>.json`，保留模板不动。
2. 用实际发布的 commit、便携包、包内 EXE 和截图文件计算 SHA-256；不要用本地重新压缩后的包冒充发布字节。
3. 由人类签收人逐张看截图，填写 `signed_by`、`date`、`conclusion` 与 `expires_at`。agent 只能准备模板、整理链接和运行检查，不能代填 `signed_by`。
4. 运行门禁：

```powershell
python scripts/check_visual_manifest.py `
  --version 0.1.19 --tag v0.1.19 --commit <40-hex> `
  --portable-sha256 <64-hex> --exe-sha256 <64-hex>
```

5. 若结论为 `reject`、已过期或任何哈希不符，先修复或重新签收；不要通过删除字段、改日期或复制模板让门禁变绿。

## 与发布账本的关系

视觉签收回答“人是否接受这一版的观感”，[发布账本](../../../scripts/release_ledger.py)回答“公网字节是否就是被签收的那一份”。两者必须绑定同一个 commit、版本和产物哈希；签收清单中的 `portable_sha256`/`exe_sha256` 应与账本和 `package-verification.json` 一致。

发布资格、真实系统证据与视觉签收是三件事：本清单通过不代表 Windows 10/11 干净机、72 小时稳定性或 TUN/WireGuard 已验。相关边界见[发布验收](../../release-readiness.md)与[系统性整改方案](../../design/systemic-remediation.md)；实际结果与未验项归[验证报告](../../verification-report.md)。

## 当前状态

0.1.20 的签收于 2026-12-13 由用户（downdone）完成，清单与 28 张原生截图已入仓：[0.1.20.json](0.1.20.json)。0.1.19 的签收由用户完成，但本仓库只提供[模板](0.1.19.template.json)，没有伪造 `0.1.19.json`。历史 0.1.18 的附件问题见[勘误](../errata/0.1.18.md)。
