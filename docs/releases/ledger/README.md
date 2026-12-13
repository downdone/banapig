# 发布账本

本目录保存每个已发布版本的**发布后账本**：把版本/tag/commit 绑定到公开字节，包括对外验证记录 `package-verification.json`（schema 2 含 version）及其分离签名。它是“发布事实”的证据，不是资格结论。

## 边界

- 账本证明“哪个 commit 的哪些字节被公开上传、复算是否一致”，不证明 Windows 10/11、干净机、真实系统代理/TUN/WireGuard、72 小时稳定性或 Authenticode。
- `qualified.state` 由 verification 的资格字段与 `channel` 推导：当前 `generate` 只写 `channel`，预览记录为 `preview`；verification 声明 qualified 而 channel 不是 `qualified` 时 `record` 直接失败。真正的资格仍由 `scripts/release_gate.py` 的证据判定与具名人工签收决定，账本不授予资格。
- `update.json` 仍只覆盖 portable/update 两项；账本记录全部发布资产，但不扩写客户端更新协议。
- `release_ledger.py` 只记录/复算字节、verification 摘要与 `.sig` 信封里的 `key_id`，**不验证 ECDSA 签名**；签名由 `scripts/release_verification.py verify` 校验。`key_id` 只从 `.sig` 读取，没有命令行覆盖参数。
- 本目录只放 `README.md` 与 `<版本>.json`；不放私钥、DPAPI 密钥、原始日志、订阅或本机路径。

## 文件与写入者

- 文件名固定为 `docs/releases/ledger/<版本>.json`（由 `scripts/release_ledger.py` 的 `ledger_path` 决定），一个版本一个文件。
- 由**发布执行者**在 publish 之后、用重新下载的公开字节写入；执行 agent 可以运行命令与起草，但不得代签，也不得填写未实际下载的哈希。
- `record` 拒绝覆盖既有账本（exit 3）；发布前用 `check-name` 确认账本不存在且同名 tag 未指向别的提交。
- `check-name` 只读**本地 git tag**，不访问网络、不 fetch、不查询 GitHub Release；远端已创建但本地未 fetch 的 tag 会被判为不存在，发布前需先 fetch 或人工确认远端状态。
- 发现账本本身错误时，不改写历史：新建同版本勘误记录或撤下错误账本并说明原因，同时在验证报告记录；发布页或附件出错另写 `docs/releases/errata/<版本>.md`。

## 格式（schema 1）

账本由 `release_ledger.py record` 生成，字段如下（顺序与缩进以脚本输出为准）：

```json
{
  "schema": 1,
  "version": "0.1.19",
  "tag": "v0.1.19",
  "commit": "<40 位小写提交哈希>",
  "channel": "preview",
  "release_id": 123456789,
  "published_at": "2026-12-11T12:00:00+08:00",
  "immutable": true,
  "assets": [
    { "name": "Banapig-0.1.19-source-mihomo.zip", "bytes": 1710884, "sha256": "<64 位小写哈希>" }
  ],
  "verification": {
    "sha256": "<64 位小写哈希>",
    "key_id": "banapig-release-2026-01"
  },
  "qualified": { "state": "preview" },
  "byte_recheck": { "mismatches": [] }
}
```

字段约束：

- `assets` 恰好 17 项且按名称排序：规范 15 名必须与 `Banapig-<版本>-...` 完全一致（6 个负载、6 个 `.sha256` 侧车、`source.json`、`update.json`、`update.json.sig`），加对外 `package-verification.json` 与其 `.sig` 本身。大小写不敏感去重，拒绝 `A/a` 别名；缺项、多项、非规范名均失败。verification 与签名必须同时存在于 `--assets-dir` 且字节一致。
- `commit` 必须是完整 40 位提交；`channel` 只允许 `preview`/`qualified`；`qualified.state` 为 `qualified` 而 channel 不是 `qualified` 时 `record` 直接失败。
- `release_id` 可为数字或空；`published_at` 接受带时区的 ISO 时间字符串，未提供时记为 `null`；`immutable` 为 `true`/`false`/未提供。
- `verification.key_id` 只取自签名信封，不接受命令行覆盖；`verification.sha256` 是 verification 原始字节的摘要。`verify-public` 会核对它与 17 项中的 verification 资产，并核对 `.sig` 信封里的 `key_id`。
- `byte_recheck.mismatches` 记录已知不一致项；为空数组表示记录时全部一致。

## 如何复算

1. 从 Release 重新下载全部 17 项附件到空目录（不覆盖本地候选），核对每项的字节数与 SHA-256 与账本 `assets[]` 一致。
2. 校验对外验证记录签名（资产名 `package-verification.json`，内容 schema 2 含 version；域 `Banapig.ReleaseVerification.v1`，公钥来自 `resources/update-trust.json`）：
   `python scripts/release_verification.py verify --file <下载目录>/package-verification.json --sig <下载目录>/package-verification.json.sig --trust-root resources/update-trust.json`
3. 复算验证记录的内容身份（包内文件、便携 ZIP、15 项资产）：
   `python scripts/release_verification.py verify-content --file <下载目录>/package-verification.json --package-dir dist/Banapig-0.1.19-windows-x64-portable --assets-dir <下载目录>`
4. 记录账本（publish 之后执行；`record` 会重读 `--assets-dir` 的公开字节，且要求记录与 `.sig` 也在该目录）：
   `python scripts/release_ledger.py record --verification <下载目录>/package-verification.json --sig <下载目录>/package-verification.json.sig --assets-dir <下载目录> --version 0.1.19 --tag v0.1.19 --commit <40 位提交> --output docs/releases/ledger/0.1.19.json --channel preview --release-id <Release ID> --published-at <带时区时间> --immutable true`
5. 用账本复算公开字节（只读、不联网；强制 17 项规范集合、`verification.sha256` 与信封 `key_id` 一致）：
   `python scripts/release_ledger.py verify-public --ledger docs/releases/ledger/0.1.19.json --download-root <下载目录>`
6. 发布前预检：`python scripts/release_ledger.py check-name --version 0.1.19 --tag v0.1.19 --commit <40 位提交>`；账本已存在或 tag 指向别的提交即失败。只查本地 git tag（不联网），未 fetch 的远端 tag 可能被误判为不存在。
7. 把实际命令、执行者、时间与结果记入验证报告。复算失败时保留失败项，不删改账本冒充通过。

## 当前状态

`0.1.20.json` 为 2026-12-13 发布后写入：冻结 4bd633d、17 项资产、release id 480038539、channel preview，`verify-public` 已从公开下载复算通过；0.1.19 的同名记录保留为上一预览版。0.1.18 的附件已冻结且其 `package-verification.json` 是错版记录，见[勘误](../errata/0.1.18.md)，不补写账本追认；账本只能在实际发布并重新下载后写入，不得预填。
