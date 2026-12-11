# 发布方向与剩余事项决策（2026-12-11）

状态：决策记录。依据：用户裁决（1 冻结+勘误、2 阶段 1 后直接发布、3 暂不完整验证先单元测试、4/6 由分析给出、5 便携包验收）与第一性原理方案 `docs/design/remaining-first-principles.md`。

## 1. 决策与解释

| 编号 | 用户决定 | 本次采用的定义 | 不可越过的边界 |
|---|---|---|---|
| 1 | 0.1.18 冻结+勘误 | 不改 0.1.18 附件/发布页；仓库 `docs/releases/errata/0.1.18.md` 为准；0.1.19 notes 引用 | 不得声称 0.1.18 验证记录正确 |
| 2 | 阶段 1 后直接发布 | 阶段 1 完成即发 0.1.19；不额外等 72h/干净机 | 发布通道必须是 **preview**，不得写 qualified/生产可用 |
| 3 | 暂不完整验证，先单元测试 | 以自动化测试（unit/integration）+ 便携包人工验收为证据；不做真实系统/VM 全套 | 真实系统证据缺口必须显式标注并定期复审 |
| 4 | 签名密钥由分析决定 | 见 §2 | 未落 ADR 前不启用 attest 签名 |
| 5 | 验收给便携包 | 用户以 `dist/Banapig-0.1.19-windows-x64-portable.zip` 做人工验收，签收绑定哈希/commit | agent 不自签 |
| 6 | update.json 由分析决定 | 见 §3 | 不改客户端协议就不扩 6/6 |

**核心区分**：*发布（publish）* 是让用户拿到产物；*资格（qualified）* 是声称在特定环境验证过。用户选择“先单元测试+便携验收即发布”，因此本次只能发布 **preview**。这是遵守决定，不是保守。

## 2. 签名密钥：第一性原理与方案

### 必须成立的条件
1. 验证者能用**预置公钥**离线确认：资产集合属于某 commit/版本，且签名后未改。
2. 不同协议（更新元数据 vs 发布证明）不能互相冒用（域分离）。
3. 密钥丢失可恢复、泄露可轮换；单人项目不能因密钥保管失败而永久无法发版。

### 选项
| 方案 | 优点 | 代价/风险 |
|---|---|---|
| A. 复用 update 密钥，两个域 | 单一托管、客户端已信任该公钥；实现最小 | 一把钥匙泄露影响两协议；爆炸半径大 |
| B. attest 独立密钥 | 隔离更好；可分别轮换 | 两套离线备份/托管；丢一把就少一条链；单人负担高 |
| C. 不签名，只做哈希账本 | 最简单 | 无法证明来源；任何镜像可改；不满足 P1 |

### 决策：A（一个 P-256 密钥，两个域）
- 更新域保持 `Banapig.Update.v1`；新增 `Banapig.ReleaseVerification.v1`；签名输入带域前缀，验证端按域校验。
- 公钥仍为 `resources/update-trust.json`；客户端只验更新域，发布验证器只验 attest 域。
- 追加 ADR：密钥托管（离线备份+口令）、轮换、吊销、丢失演练；P0 不换钥。
- **为什么不选 B**：当前没有外部分发方/第三方镜像，独立密钥的安全收益小于“两套托管失败”的可用性风险；当出现外部分发或 qualified 需求时再拆钥（ADR 预留）。

## 3. update.json 6/6：第一性原理与方案

### 必须成立的条件
1. 更新器只需要“它能消费的资产”及其哈希：portable/update。
2. 全资产来源证明属于发布账本，不属于更新决策。
3. 扩协议必须同时改客户端、回滚/降级测试与 ADR，否则会把更新器变成发布清单解析器。

### 选项
| 方案 | 影响 |
|---|---|
| A. 保持 2/6，另设 release attestation/ledger 记 6 资产 | 客户端零改；更新路径稳定；来源证明完整 |
| B. 扩到 6/6，改 `SignedUpdateMetadata` 接受子集 | 需协议版本、客户端迁移、旧版兼容；收益仅是“一个文件” |
| C. 只发 2/6，不做全资产证明 | 源码/安装器无来源绑定，不满足 P1 |

### 决策：A
- `update.json` 保持 portable/update 两项，签名域不变。
- 新增 `Banapig-0.1.19-attestation.json`（或 ledger）覆盖 6 个负载 + 侧车 + source，签名域 `ReleaseVerification.v1`。
- 客户端不改；P1 由 attestation/ledger 满足。若未来更新器需要校验安装器/源码，再升协议版本并同改客户端（P2）。

## 4. 阶段 1 的范围（按用户决定收窄）

### 证据
- 自动化：`150` 项集成（149 过/1 受控跳过）+ 定向 `engine`/`ui_components` 等；全部通过后冻结 commit。
- 便携包：`Banapig-0.1.19-windows-x64-portable.zip`，用户人工验收。
- 缺陷接受：D4 真机 SCM、D6 compare 夹具、D7 hover 实现不做，写入接受清单（范围/影响/复审日期）。
- 不做的：VM/TUN/WG/72h/干净机/Authenticode；这些是 preview 的已知缺口。

### 便携包验收清单（用户执行）
1. 解压到空目录，启动 `Banapig.exe`，确认版本 0.1.19。
2. 导航：默认中性方块、仅当前项着色；明/暗、折叠、120% 下无遮挡。
3. 托盘：策略组全部可见；大组“全部节点”子菜单可切换；与主窗口一致。
4. 设置：分类徽标仍为彩色；确认框按钮/默认 No；切换语言不重启、无汉字残留。
5. 核心链路：导入配置/启动内核/系统代理开关（如环境允许）；失败时有可读提示。
6. 记录：便携包 SHA-256、commit、系统版本、问题清单；签收人=用户。

### 签收产物
`docs/releases/visual/0.1.19.json`（新）：`version/tag/commit/portable_sha256`、`signed_by`（用户）、`date`、`conclusion`、`issues[]`、`expires_at`。agent 只生成模板，不代签。

## 5. 发布运行手册（阶段 1 通过后）

1. **冻结**：确认 commit/tag 候选；工作树干净；记录 `git rev-parse HEAD`。
2. **构建**：从该 commit 构建 portable/managed/update/installer/source；不重用旧 dist 字节。
3. **同一性**：生成 `Banapig-0.1.19-verification.json`（version/tag/commit/channel=preview、17 资产哈希、zip 内文件）；生成 attestation 并签名（域 `ReleaseVerification.v1`）。
4. **更新协议**：`update.json` 仅 portable/update，签名（域 `Update.v1`）。
5. **发布**：创建 tag（若未建）→ draft Release（prerelease=true）→ 上传资产+verification+attestation+ledger → 检查哈希 → publish。
6. **回验**：发布后下载每个资产，复算哈希与签名；记录到 `docs/releases/ledger/0.1.19.json`。
7. **文案**：release body 明确“preview、未做真实系统/72h/干净机；0.1.18 附件冻结、见勘误”。

## 6. 残余风险与复审

| 风险 | 影响 | 复审 |
|---|---|---|
| 无真实系统证据 | TUN/WG/代理可能只在 mock 正确 | 0.1.20 前或用户提供 VM 时 |
| D4 真机未验 | 服务重启策略可能不符 SCM | 下次服务变更前 |
| D6 compare 无夹具 | 回归可能漏 | 下一测试波次 |
| D7 hover 未实现 | 与设计预期不符 | 视觉签收时决定 |
| 无 Authenticode | SmartScreen/企业分发受限 | 正式分发前 |
| 截图仅用户验收 | 覆盖有限 | 每次发布前更新 manifest |

## 7. 不应声称

- 不声称 qualified、生产可用、72h/干净机/Win10 已验证。
- 不声称 0.1.18 附件已更正。
- 不声称 update.json 覆盖全部资产（它只覆盖 2 项；全量在 attestation/ledger）。
