# 系统性整改落地实施方案（P0，v3）

状态：proposal（2026-12-11，按两轮复核修订）。依据：`docs/design/systemic-remediation.md`（终审 PASS）、`build/rootcause/review-implementation.md`。基线 `afe4b2a`，CMake `0.1.19`，`v0.1.19` 未发布。本文只排期与契约，不含实现。

## 1 范围、非目标、前置决策

范围：WP1–WP5，使 0.1.19 经 draft 门禁以 preview 发布，并让门禁可被负例证明。非目标：不改 `src/`；不产 qualified；不改 `update.json`（P1 与客户端同改）；不做 S3/S4 全量。

| ID | 决策 | 结论 | 决策人 |
|---|---|---|---|
| D1 | 0.1.18 处置 | 冻结资产+勘误：不改附件；新增 `docs/releases/errata/0.1.18.md`，0.1.19 notes 引用；body 注明验证记录错版（先探测 immutable；若正文不可改，则只在仓库 errata 记录，不改发布页） | user |
| D2 | preview/qualified | preview 可公开，须 `channel=preview`、声明“未取得真实系统/视觉证据”、≤90 天计划；qualified=22/22（REQUIRED 17 + Authenticode/SBOM/secret_scan/upgrade_rollback/support_drill）且视觉签收；0.1.19=preview | user |
| D3 | immutable | 用 **release 端点** `gh api repos/downdone/banapig/releases/tags/v0.1.18 --jq .immutable` 探测；false/缺失则 Settings 开启；不可用→ledger+ruleset+audit | user |
| D4 | 签名密钥 | owner=user；Secret 只注入 build 的签名步；公钥=`resources/update-trust.json`；**attest 与 update 域分离先立 ADR**（同钥不同域或独立钥） | user |
| D5 | VM 归属 | owner=user；无 VM 则 qualified 恒不可达，0.1.19 明示 preview，不造假证据 | user |
| D6 | tag/候选 | 0.1.19 从 commit `C` 构建；**tag 先显式创建在 `C`**，draft 用 `--target C`；tag 由 ruleset 禁止移动；发布失败保留 tag 供重试，仅经用户批准的回滚 job 可删除 | user |
| D7 | 滑期 | 超 2 天则顺延或缩小 WP5 范围；**不允许绕 gate**，不设 legacy 旁路；宁可晚发 preview | user |

## 2 P0 工作包

### WP1 CI 契约反转 + draft 门禁

- **结果**：`release_qualified=true` 不再被 CI 拒绝；0.1.19 只能 tag@C→draft→gate→publish；人工 `gh release upload` 由 ledger/audit 发现。
- **文件**：`scripts/ci_release_check.py`、`.github/workflows/windows.yml`、`docs/release-readiness.md`、新增 `scripts/release_preflight.py`、`tests/test_release_preflight.py`、更新 `tests/test_release_tools.py`。
- **改动**：
  - `ci_release_check.verify()` 去掉 `:88` 的 `or manifest["release_qualified"]`，改 `--expect-qualified/--expect-preview` 断言。
  - `required_assets(version)`：0.1.18=16；0.1.19+=17（加 `package-verification.json.sig`）；历史版本按账本记录校验，不用当前集合回溯。
  - `release_preflight.py (--repo --release-id | --draft-assets <dir>) --channel --expected-version --expected-commit --trust-root --now`（fixture 模式可省略 repo/release-id）：**gate job 用 `contents:write` token 读 draft**（GitHub 仅对 push 权限返回 draft），逐项重算上传字节；退出码 0/3，参数错误 2。
  - `windows.yml`：删 `release: published`；`plan` 检查版本/notes/账本/已发布 Release；**显式创建/校验 tag@C**（存在且指向 C 则复用，指向别处即失败）；`build` checkout `C`；`draft` 用 `--target C --draft --prerelease`；`gate` 读 draft；`publish` 翻 `draft=false` 前再复验一次。
- **负例**：N1/N2/N3（fixture 用测试信任根）。
- **验收**：`release_preflight --draft-assets tests/fixtures/release/unsigned --channel preview --expected-version 0.1.19 --expected-commit <C> --trust-root tests/fixtures/release/trust.json --now 2026-12-11` 必须 exit 3；unittest 0 skip。
- **回滚**：恢复旧 publish 与 `:88`；tag 回滚仅经用户批准 job。
- **依赖**：WP2；**人日**：3–4。

### WP2 版本化 verification 由 CI 生成并被 gate 消费

- **结果**：每版 `package-verification.json` + `.sig`，schema 2；**verification 覆盖 15 项非自指资产 + zip 内文件**；**ledger 覆盖 17 项（含 verification 与 .sig）**；gate 验签并重算 draft 字节；错版/缺签/篡改 exit 3。
- **文件**：新增 `scripts/release_verification.py`、`scripts/attest-release.ps1`、`tests/test_release_verification.py`；改 `ci_release_check.py`、`package.ps1`、`distribute.ps1`、`windows.yml`。
- **改动**：
  - `release_verification.py generate/verify/canonical`；`assets[]` = 15 项（6 负载 + 6 侧车 + source.json + update.json + update.json.sig），**不含 verification 自身与 .sig**（避免自引用）；`files[]` 为 zip 内清单。
  - attest 对 raw bytes 签名，域 `Banapig.ReleaseVerification.v1\0`；**D4 ADR 先行**。
  - `package.ps1 -VerificationOut`；`distribute.ps1:73` 删硬编码 false；**P0 不改 update.json**（客户端仍 2 资产）。
- **负例**：N4；**验收**：generate→attest→verify 绿；篡改任一资产 exit 3。
- **回滚**：schema 1 读兼容；**人日**：2.5–3。

### WP3 冻结/账本/immutable

- **结果**：已发布名拒写；`docs/releases/ledger/<version>.json` 入库；发布后公网字节重算不等即失败并开 issue。
- **文件**：新增 `scripts/release_ledger.py`、`docs/releases/ledger/README.md`、`docs/releases/errata/0.1.18.md`；改 `package.ps1`、`sign-update.ps1`、`windows.yml`。
- **改动**：
  - `check-name --version --tag --commit`：ledger 或已发布 Release 存在即失败；tag 存在但指向 `--commit` 则允许（planned），指向别处失败。
  - `package.ps1 -Release` 对已存在 `dist/<name>` throw `Banked asset immutable`；`sign-update.ps1:29` 保持拒写。
  - `record` 写 **17 项**（含 verification/sig）；`verify-public --tag --ledger --download-root` 发布后重算；`publish` 后执行；`audit` 每日全量。
  - `publish` 只翻 draft，不建 tag；tag 已由 plan/draft 建好。
- **负例**：N5；**验收**：`check-name --version 0.1.18 --tag v0.1.18 --commit <sha>` exit 3；`verify-public --tag v0.1.19` 绿。
- **回滚**：删账本；audit 降 warn 一天；**人日**：2–2.5。

### WP4 负例与到期阻断

- **结果**：N1/N6/N7/N8 必失败；过期 preview/waiver/自签视觉阻断 gate；**任何 skip 计失败**。
- **文件**：新增 `scripts/check_expiry.py`、`tests/fixtures/release/{trust,wrong-version,unsigned,extra,expired,self-signed,contracts,facts,ledger,public}`、`tests/test_release_negative.py`、`docs/releases/{waivers,preview,visual}/`。
- **改动**：
  - `check_expiry.py --root --now --channel`：过期、`approved_by==requested_by`、preview >90 天 → exit 3。
  - `release_gate.py` 增 `INCREMENTAL` 与 `QUALIFIED=REQUIRED+INCREMENTAL`（22）；**同步改 `tests/test_release_tools.py` 的 17 项断言与 `test_missing_checks_never_qualify`**。
  - 负例 runner 断言 `skipped==0`；N4 作为 subprocess 用例纳入 runner（不只 PowerShell self-test）。
- **负例**：N6/N7/N8；**验收**：expired fixture exit 3；unittest 0 skip。
- **回滚**：负例不可 skip；**人日**：2–2.5。

### WP5 facts 35/39、56/57 + contracts 登记

- **结果**：`docs/facts.json` 唯一确定性事实源；`docs/contracts.json` 登记新实现；手改即红。
- **文件**：新增 `scripts/generate_facts.py`、`scripts/check_contracts.py`、`docs/facts.json`、`docs/contracts.json`；改 `docs/requirements-traceability.md:36`、`docs/documentation.json`、`.github/workflows/docs.yml`。
- **改动**：
  - 裁定：U40 源编号 `F01–F35`；登记行 39（含 `F-U40-36..39` 扩展）；features=17+39=56；57/40 是把 4 条扩展误计入源编号；facts 记录 `u40_extra=4` 并注明 36–39 为扩展。
  - **确定性**：facts 只放可复算字段；`commit/generated_at` 放 `build/ci-evidence/facts-provenance.json`（不入库、不参与 `--check`）。
  - `check_contracts.py --check (--root <dir> | --base <sha>)`（夹具用 --root，仓库 diff 用 --base）：新类/同名类必须在 entries 或未过期 pending；`--init` 生成 legacy；pending 到期失败。
  - **docs.yml 显式接线**：`checkout` 用 `fetch-depth: 0`；job 设 `env: GITHUB_EVENT_BEFORE: ${{ github.event.before }}`，`generate_facts.py --check`、`check_contracts.py --check --base "$GITHUB_EVENT_BEFORE"`；before 为空/全零或 `workflow_dispatch` 时回退 `origin/main`；job timeout 10 分钟。否则“手改即红”不成立。
- **负例**：N8/N9；**验收**：`generate_facts.py --check --root <dir>` 输出 56；改 57 必红。
- **回滚**：脚本不接 release gate；**人日**：1.5–2。

## 3 数据格式

### 3.1 verification（schema 2）

| 字段 | 类型/必填 | 来源 | 校验 |
|---|---|---|---|
| schema/version/tag/commit/channel | int/str/bool | 常量/CMake/CI | tag=`v+version`；commit=C；channel∈preview/qualified |
| release_qualified | bool | manifest | qualified 才 true |
| generated_at/generator | ISO/obj | CI | UTC；run_id/actor 非空 |
| assets[] | array/是 | **15 项**非自指资产 | name/bytes/sha256 匹配 |
| package | obj/是 | zip | zip_sha256/bytes/file_count |
| files[] | array/是 | zip 内 | 路径升序、无重复、哈希重算 |
| executable/core/runtime/update | 64hex | 包内 | 与 manifest 相等 |
| .sig | 分离文件 | attest | 域 `Banapig.ReleaseVerification.v1\0` |

### 3.2 facts（确定性）

`schema=1`、`version`、`features{total=56,core=17,u40_source=35,u40_registered=39,u40_extra=4}`、`containers`、`files{count,lines}`、`tests{ctest_cases}`、`source_sha256`；**不含 commit/generated_at**。

### 3.3 contracts

`schema=1`、`entries[]{id,class,file,contract,spec,owner,adr?}`、`pending[]{...,expires_at}`、`duplicate_exceptions[]`。

### 3.4 ledger

`schema=1`、`version/tag/commit/channel`、`release_id/published_at/immutable`、`assets[**17**]{name,bytes,sha256}`、`verification{sha256,key_id}`、`qualified{22/22 或 preview}`、`byte_recheck{mismatches[]}`。

### 3.5 visual / waiver / preview

- visual：`version/tag/commit`、`exe_sha256/package_zip_sha256`、`generated_by/signed_by`（不同）、`role/signed_at`、`dpr/scale/font_family/font_version`、`screenshots[]{page,route,sha256}`、`conclusion`、`expires_at≤90d`。
- waiver：`id/scope(22)`、`requested_by/approved_by`（不同）、`reason/impact/exit_condition`、`created_at/expires_at≤90d`、`evidence_sha256`。
- preview：`version/tag/channel=preview`、`statement`、`plan.owner/items(22)/due_at≤90d`、`expires_at`、`approved_by`（非执行 agent）。

## 4 CI 拓扑

`plan → build → draft → gate → publish → ledger`；`publish` needs gate；`audit` 每日；`negative` 在 docs.yml。

| job | 权限 | 关键 | 失败关闭 |
|---|---|---|---|
| plan | contents:write | 版本/notes/ledger/已发布 Release；tag@C 校验/创建（仅 dispatch） | tag 指向别处/已发布名冲突即失败 |
| build | contents:read, actions:read | **仅 dispatch**；checkout C；package+attest；PR/push 走无 Secret 的 ci_build，不签名 | 缺 Secret/签名不符失败 |
| ci_build | contents:read | push/PR：编译+全量测试；不 attest、不产 release-assets、不读 Secret | 失败即红 |
| draft | contents:write | `gh release create --target C --draft --prerelease --latest=false`；已有 draft 则复用并 `upload --clobber`；17 资产 | 摘要不符失败；不覆盖已发布 |
| gate | **contents:write**（仅读 draft，不写） | `release_preflight`（认证读 draft）+`check_expiry` | exit 3 失败 |
| publish | contents:write, environment:release | 翻 `draft=false` 前再复验 | 人工批准；非 0 失败，保持 draft |
| ledger | contents:write, issues:write, pull-requests:write | `verify-public` + 账本 PR | 字节不等失败并开 issue |
| audit | contents:read, issues:write | 每日全量 `verify-public` | 漂移开 issue |

说明：draft 只对 push 权限可见，gate 必须 `contents:write`；**公网字节复算在 publish 后的 ledger**。私有免费仓 environment required reviewer 可能不生效，故同时启用 ruleset/tag protection + 每日 audit；`publish` 失败保持 draft；人工上传由 ledger/audit 发现并开 issue。tag 由 plan 显式建在 C，draft 只引用；`--target C` 防止默认分支错位。

## 5 负例与 P0 退出

| 编号 | 注入 | 期望（exit 3） |
|---|---|---|
| N1 | version=0.1.7（fixture 信任根签名） | `verification version mismatch` |
| N2 | 删 `.sig` | `verification signature missing` |
| N3 | 加 `extra.txt`（fixture 信任根签名） | `unexpected release asset` |
| N4 | 用 update 域签 | `signature domain mismatch`（Python subprocess 用例） |
| N5 | 账本 sha 改 | `public bytes differ` |
| N6 | preview/waiver 过期 | `preview expired` / `waiver expired` |
| N7 | `signed_by=generated_by` | `visual signer equals producer` |
| N8 | 新类未登记 | `unregistered implementation` |
| N9 | facts total=57 | `facts mismatch` |

夹具约定：N1/N3 用 `tests/fixtures/release/trust.json`（测试公钥）签名，避免先被生产信任根拒绝；N5 用 `--ledger --download-root`；N8/N9 用 `--root`；N4 进 Python runner。

P0 退出检查单：

- [ ] D3 immutable 有结论并记录；D4 域分离 ADR 批准
- [ ] N1–N9 全 exit 3 且 unittest **0 skip**
- [ ] facts `--check` 通过（56），手改 57 必红；docs.yml 已接线
- [ ] contracts `--check` 通过，未登记新类必红
- [ ] 0.1.19 dispatch 走完 plan→build→draft→gate→publish→ledger；tag@C；draft prerelease
- [ ] `verify-public --tag v0.1.19` 绿，账本入库；audit 首跑 0 漂移
- [ ] N1/N6/N7/N8 分支 CI 必红，回退绿
- [ ] errata 存在并被 0.1.19 notes 引用
- [ ] check_docs 通过（本文/errata/ledger README 已登记）

## 6 排期与风险

关键路径 WP2→WP3→WP1→D8→D9；WP5 可 D1 并行。人日：WP1 3–4、WP2 2.5–3、WP3 2–2.5、WP4 2–2.5、WP5 1.5–2、集成 1.5 = **12.5–15.5**；单人 10 天不足 2.5–5.5，按 D7 顺延或减 WP5 为仅 N8。风险：immutable 不可用→ledger/ruleset/audit；私有仓 environment 不生效→ruleset+audit；密钥域分离未批→D4 阻断；0.1.19 滑期→D7。**P0 不允许 skip/waiver 绕 gate**；失败保持 draft。22 项中的 5 项增量在 P1 前只做清单占位，P0 发布 preview，不得宣称 qualified。

## 7 P1/P2（任务级）

P1：S3 测试预算/allowlist/拆 UiTests 前两文件；S4 截图 manifest+`check_visual_manifest.py`+对比门禁；S5 project-status 债表+度量扩 tests/QSS；S6 月度评审；S7 SBOM/秘密扫描/Authenticode；S8 性能预算+`drill-upgrade.ps1`；**`update.json` 2/6→6/6 与客户端 `SignedUpdateMetadata`、ADR0092 同步改**。P2：会话契约/QJson DTO/命令面/UiTests 全拆/跨模块边棘轮；密钥轮换、SBOM 每版、升级矩阵、诊断支持演练。
