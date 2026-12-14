# 构建与发布验收

本文拥有发布流程和资格门禁。开发命令见 [构建指南](development/build.md)，实际结果见 [验证报告](verification-report.md)。发布产物是预发布或正式合格包，不能由“构建成功”直接推导。

## 运行包契约

`scripts/package-files.json` 是运行包的唯一白名单，当前共 40 文件：主程序、TUN服务、WireGuard helper、固定 mihomo、Qt/MinGW 与 Windows/TLS 插件、qt.conf、简短使用说明、许可/署名和完整性来源清单。缺少或混入额外文件均拒绝打包。

工程文档、开发脚本、依赖源码和测试证据不进入运行 ZIP。`package.ps1` 负责 Qt 部署、PE 版本、固定内核和资格门禁；`package_payload.py` 负责资产暂存和清单前后核对。应用、服务及 mihomo 版本/哈希必须与对应清单一致。

## 源码附件

源码只从已提交的 Banapig 与锁定内核提交执行 git archive，分别生成 ZIP 和 SHA256；source.json 绑定两个提交、固定内核及归档哈希。不得附带未提交文件、工作站配置、订阅、恢复日志或原始诊断。

Banapig 源码归档执行文档隐私检查。第三方完整对应源码与声明仍须按实际组合核对；两份工程源码 ZIP 不表示全部依赖分发义务已完成。许可入口见 [第三方清单](../licenses/README.md)。

## 自动化与触发

| 事件 | 实际行为 | 输出 |
|---|---|---|
| main/PR文档变更 | 文档导航、隐私与工具反例 | 检查结果 |
| main/PR代码变更 | 固定Windows工具链、构建与隔离回归 | 测试证据，不发行 |
| 仅推送标签 | 不触发发布工作流 | 无发行附件 |
| release.published | 先判定附件；空集合构建，完整集合复用，部分/无效集合失败 | 沿同一冻结tag的实际产物 |
| workflow_dispatch | 从所选ref构建验收，publish_assets决定是否上传 | Artifact及按需Release附件 |

[文档工作流](../.github/workflows/docs.yml)不准备Qt/内核。[Windows工作流](../.github/workflows/windows.yml)固定Windows Server 2022、公开Qt 6.10.2、MinGW13.1，Action及依赖有摘要。PR不发布；只有publish job具有写权限。失败或取消不上传；同名附件只接受相同SHA256，不能覆盖冻结字节。

本地P/I/R流程与最小检查由[Codex工作流](development/codex-workflow.md)唯一拥有。按开发平台验收后可直接推送，不等待PR或跨平台CI批准；云端构建策略不因此删减。手动发布的release_tag须与CMake及目标tag提交一致；publish_assets=false只构建验收，run_windows_regression跳过时必须记录实际平台证据。不得以main替代旧tag，文档提交也不改变冻结产品身份。

## 预发布核验

包内冒烟必须用 `scripts/smoke-portable.ps1`：它解压 ZIP、检查 `platforms/` 存在，并把 PATH 收窄到系统目录后启动包内 EXE，避免从开发环境的 Qt 加载插件造成假绿。脚本断言退出码为 0，按 scripts/smoke-units.json 核对每条输入及实际 view/area，并复算每张截图的 SHA-256。目前为 12 个实际目的地、19 条含兼容入口的记录；额外设置交互截图另计。CI 与本地复用 smoke_coverage.py。

0.1.9起必需预发布附件为16项：便携ZIP、受管ZIP、受管更新ZIP、安装EXE、Banapig源码ZIP及固定内核源码ZIP共6份负载，各带SHA256侧车，再加source.json、package-verification.json及独立签名manifest/signature两份。0.1.19起增至17项：`package-verification.json` 必须带 `package-verification.json.sig` 分离签名，缺签与缺记录同样判附件不完整。额外发布说明不计入必需集合。具体命名和事件判定由scripts/ci_release_check.py拥有；测试安装器、旧NSIS迁移夹具与本地预览不上传。

发布后重新下载核对字节、侧车SHA、包白名单、源码提交及tag；记录实际运行链接。预发布保持prerelease、latest=false、release_qualified=false。结构齐备、软件验收和正式系统资格是三种事实。

## 正式发行门禁

`package.ps1 -Release -EvidenceManifest <evidence.json>` 要求完整且通过的证据与 EXE/Core/依赖指纹绑定，缺失或失败即拒绝。资格包括 Windows 10/11 干净部署、真实系统代理/PAC/冲突与异常恢复、登录/Explorer/休眠、TUN 服务/驱动/路由/DNS、72 小时稳定性、资源预算和第三方分发材料。

默认测试不修改宿主代理。真实 OS 写入只在受控 VM 显式启用 --system-proxy-test；写前持久化加密恢复意图，只恢复仍属于测试写入者的状态。短期采样、offscreen、模拟与单次 CI 均不能替代正式系统/长期资格。

## preview 发布链（0.1.19 起）

0.1.19 的发布顺序固定为：阶段 1 验收签收 → 从冻结 commit 构建全部资产（`package.ps1` 生成包记录、`sign-update.ps1` 签更新元数据）→ `finalize` 合并对外 `package-verification.json` → `sign-verification.ps1` 签该记录 → draft Release → 上传并回读 → 发布后账本与公网复算。任何一步失败即停，不跳过、不用旧 dist 字节补位。

1. **验收与冻结**：先完成阶段 1（用户对便携包的人工签收，绑定 commit/EXE/SHA-256）；记录 `git rev-parse HEAD` 并确认追踪文件无未提交改动。签收前不得构建发布候选。
2. **构建与包记录**：从该 commit 重新构建 portable/managed/update/installer/source，不复用任何既有 dist 文件；同版本旧资产必须先移出 `dist`，否则会被最终记录绑定成错版。同一版本只构建一次发布字节。`package.ps1` 在 ZIP 与 `.sha256` 之后默认调用 `release_verification.py generate`（不带 `--assets-dir`，channel 为 preview；`-Release` 时用 qualified 并与 `package-manifest.release_qualified` 互相校验），输出 `dist/Banapig-<版本>-package-verification.json`，只绑定本次包的每个文件、ZIP 与 commit。它只接受规范 OutputName `Banapig-<版本>-windows-x64-portable`，本地时间戳名必须显式 `-SkipVerification`。目标已存在、追踪文件有未提交改动、Python 或 git 不可用、生成失败均使打包失败。
3. **update.json**：沿用 `sign-update.ps1`，只写 portable/update 两项（2/6），客户端协议不变；其余资产的来源证明由 verification 与账本承担。
4. **finalize**：managed/update/installer/source、侧车、`source.json` 与已签 update 元数据齐备后，执行 `python scripts/release_verification.py finalize --base dist/Banapig-<版本>-package-verification.json --assets-dir dist --output dist/package-verification.json`，把包记录与 15 项发布资产合并为**对外验证记录**（资产名沿用 CI/客户端既有名称，内容 schema 2 且含 version；版本化副本可选，不参与发布）。`finalize` 拒绝输出到已存在文件：发布前必须先把旧的 `dist/package-verification.json` 及其 `.sig` 移出。`distribute.ps1` 只在 ReleaseCandidate 且 OutputName 为规范名时执行该步与签名；非 RC 的时间戳包不生成对外记录。
5. **签名**：`pwsh scripts/sign-verification.ps1 -File dist/package-verification.json -ProtectedKeyFile build/update-signing-key.dpapi`。签名域为 `Banapig.ReleaseVerification.v1`，更新域保持 `Banapig.Update.v1`；公钥仍为 `resources/update-trust.json`（ADR0092）。签名信封已存在即失败。
6. **上传**：draft Release（prerelease=true、latest=false）先上传 6 个负载及侧车、source.json、`package-verification.json` 及 `.sig`（内容含 version）、update.json 及 `.sig`（共 17 项），回读大小与 SHA-256 后再 publish。
7. **发布后**：从 Release 重新下载全部 17 项，用 `release_ledger.py record` 写 `docs/releases/ledger/<版本>.json`（拒绝覆盖已有账本），再以 `verify-public` 复算公开字节；失败记录保留，不回填通过。格式与具体命令见[发布账本](releases/ledger/README.md)。

包记录 `Banapig-<版本>-package-verification.json` 是构建中间证据，不签名、不上传，也不得被引用为发布验证记录；对外只有 `finalize` 产出的 `dist/package-verification.json`（schema 2，含 version）及其 `.sig`。版本化副本只可作本地归档，事件预检不要求。

`distribute.ps1` 默认生成预览包。只有 ReleaseCandidate 可申请正式资格，须提供含布尔字段 `release_qualified=true` 的完整证据清单。打包时由 release_gate 复核各项证据及二进制身份，校验运行指纹，最终记录须与包内资格一致。

preview 只表示“用户可获取产物”，不等于 qualified、生产可用或任何环境已验证。真实系统代理/TUN/WireGuard、Windows 10/11 干净机、72 小时自动采样与 Authenticode 不能由预发布推定通过。人工验收记录见[验证报告](verification-report.md)。`update.json` 只覆盖 portable/update 两项；对外验证记录沿用 `package-verification.json` 资产名（schema 2 含 version），旧 16 项集合与错版内容不得再用。事件预检的必需附件集合由 `scripts/ci_release_check.py` 拥有，0.1.19 起要求 `package-verification.json.sig`；Windows 工作流调用 `scripts/stage-release-assets.ps1`，先签更新元数据，再生成并签署包证明，核验附件与包内容。缺签拒绝发布。事件预检不代替本地验收或正式资格。

0.1.18 附件冻结，其 `package-verification.json` 是 0.1.7 错版；0.1.19 不以该文件为依据，见[勘误](releases/errata/0.1.18.md)。

## 文档与隐私

公开说明只保留通用产品路径、技术契约、真实匿名结果和必要项目链接。私人身份、绝对工作站路径、真实来源/配置、私人使用记录及会话附件不分发。文档链接/导航及隐私检查在提交和源码打包前执行；自动规则不代替人工复核。

新建公开仓库以已审阅的干净初始快照建立，后续变更正常提交。第三方许可署名必须保留；不得为消除个人信息破坏许可材料或夸大验证结果。

WireGuard 正式资格要求 wireguard_split、wireguard_dns、wireguard_coexistence、wireguard_recovery 四项材料，除外层 EXE/Core/材料哈希校验，还绑定运行时指纹及 GUI、服务、helper、mihomo、Wintun 资产。每项附受控 VM 身份和 before/during/after 网络快照；三路请求含 request_id 与目的端观测，双栈分流含 Peer 观测，DNS 含恢复确认，异常恢复含断开、服务异常、切网、外部改动及日志归属。合成材料只验证检查器的拒绝行为。


## Release 发布事件构建（2026-12-01）

现行流程为release_preflight→build→publish。release_preflight只读事件和冻结tag：无附件允许构建；相应版本必需附件齐备且大小/摘要有效才允许跳过；部分、重复或无效附件直接失败，不能由“有一个附件”推导已本地验收。完整事件元数据仍不代替R级本地资格或远端字节核验。

空Release检出tag源码并验证版本，执行Windows构建/隔离回归、同源便携/受管/更新/NSIS安装器、包内原生冒烟、隔离安装卸载及非本NSIS归属拒绝、源码归档。build只读仓库；publish传递实际checkout SHA并在上传前回读tag，保留已发布Release正文及正式/预发布属性。同名不同摘要拒绝，失败保留诊断Artifact。按tag串行且不取消在途发布；既有冻结tag不移动。

安装器按用户IN26裁决使用锁定官方NSIS3.13，应用负载x64、安装/卸载外壳x86明确区分；不生成MSI，不兼容直接覆盖Inno目录。0.1.9/0.1.10冻结Inno资产保留，不重做。隔离测试使用独立测试产品。工作流本地验收包括actionlint、发布工具正常/失败夹具；GitHub实际事件、真实安装升级与正式系统资格分别记录，不能由本地语法检查推导。

## M20 验证缓存的输入闭包

缓存只是避免重复执行相同检查，不是新的资格来源。功能定义：同一测试选择仅在实际输入相同且发现信息完整时复用；技术选型：复用CTest JSON发现与Python哈希，不解析CMake文本、不引入服务；架构：distribution_evidence只读收集，distribute继续拥有构建/执行/记录；模块：现有脚本与其独立Python测试；协议：收据schema升级，旧收据不授予新规则复用，绑定选中测试的名称、命令、属性、实际测试/解释器程序与Qt插件；接口保留identity/query/record，缺失发现/程序时query=missing、record拒绝；安全：不执行测试命令、不打印环境或秘密、不写OS，发现命令有限超时，失败关闭复用。

实际Qt runtime与全部平台/TLS/样式等插件变化必须失效，编译器和产品/Core输入继续绑定；未选中测试程序单独重建不应让无关选择失效。仅文档解释变更不失效。CTest元数据变化不能拿旧的选择文本充数；不存在测试或程序、损坏元数据与发现失败均不能授予复用。反例覆盖同路径替换测试程序/插件、命令属性改变、未选中程序、缺失程序、旧/坏收据。

M20追加发布风险：windows.yml原条件仅看release.assets[0]是否存在，部分附件也会跳过build/publish，留下假完成。功能为已本地验证版本的完整附件判定；沿用Python/GitHub事件JSON及只读预检，不新增下载或发布工具；现有ci_release_check拥有canonical附件集合，工作流只消费build_required；协议为empty→build、complete→reuse、partial/duplicate/invalid→fail，输出不能代表release-qualified；接口输入当前版本与release事件，返回构建决定；安全保留固定tag、只读job及原publish写权限，不删除/覆盖/补传远端附件。

预检只核对事件中的当前版本必需附件名、非零大小与GitHub提供的SHA256格式，不能证明远端字节、对应源码和长期资格已通过；既有本地R验收/远端摘要核对仍必需。部分附件要求先由发布者完成不可变产物/摘要核对，不能在同名旧资产上自动重编或静默跳过。测试用隔离事件夹具覆盖空/完整/缺项/重复/无digest/错tag；GitHub实际事件执行另记未验。

## MU22 自动发布路径核对

现行published事件覆盖正式及预发布：发布空资产Release自动构建冻结tag、完整Windows回归/包内/安装验收，然后上传运行/更新/安装/源码附件。已有完整资产只复用，部分资产拒绝；不重编覆盖旧版本。workflow_dispatch同样checkout用户给的tag，不再检出当前默认分支后仅校验版本。上传后回读每个资产digest/size，失败与首次回归日志进入Artifact；StrictFlaky不能把重试绿静默当首轮成功。

实际0.1.8发布预检已在GitHub成功，build/publish按完整附件而跳过，证明了复用事件路径，不能当作空Release云端全链路构建通过。MU22读取到同提交push构建已完成、外观回归失败，资产未发布；PNG原始非预乘图像与平台QPixmap往返的表示差异是所指比较风险，使用同一平台预乘表示比较仍须保留逐帧精确像素断言，不能扩大容差跳过真实图标回归。修复后的云端结果另记验证报告。

独立更新签名：协议/轮换归ADR0092；发布构建仅签名步骤注入BANAPIG_UPDATE_SIGNING_KEY Secret，缺失必须失败。新版本必须同时上传Banapig-版本-update.json及.sig并回读远端大小/摘要；0.1.8及更早冻结版本仍沿原附件集合，不补签、不覆盖。签名不等于Authenticode或正式系统资格。
