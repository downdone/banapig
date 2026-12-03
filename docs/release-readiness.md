# 构建与发布验收

本文拥有发布流程和资格门禁。开发命令见 [构建指南](development/build.md)，实际结果见 [验证报告](verification-report.md)。发布产物是预发布或正式合格包，不能由“构建成功”直接推导。

## 运行包契约

`scripts/package-files.json` 是运行包的唯一白名单，当前共 39 文件：主程序、TUN服务、WireGuard helper、固定 mihomo、Qt/MinGW 与 Windows/TLS 插件、qt.conf、简短使用说明、许可/署名和完整性来源清单。缺少或混入额外文件均拒绝打包。

工程文档、开发脚本、依赖源码和测试证据不进入运行 ZIP。`package.ps1` 负责 Qt 部署、PE 版本、固定内核和资格门禁；`package_payload.py` 负责资产暂存和清单前后核对。应用、服务及 mihomo 版本/哈希必须与对应清单一致。

## 源码附件

源码只从已提交的 Banapig 与锁定内核提交执行 git archive，分别生成 ZIP 和 SHA256；source.json 绑定两个提交、固定内核及归档哈希。不得附带未提交文件、工作站配置、订阅、恢复日志或原始诊断。

Banapig 源码归档执行文档隐私检查。第三方完整对应源码与声明仍须按实际组合核对；两份工程源码 ZIP 不表示全部依赖分发义务已完成。许可入口见 [第三方清单](../licenses/README.md)。

## 自动化与触发

| 变更 | 本地最小验证 | CI | 产物 |
|---|---|---|---|
| 仅文档 | 文档链接、隐私与工具测试 | 文档轻检 | 无 |
| 代码/构建脚本 | 受影响测试，提交前确认构建 | 文档轻检 + Windows 构建/完整隔离回归 | 测试证据，无发行 ZIP |
| 标签/显式发布 | 核对版本、提交与已有回归 | Windows 构建/回归、便携打包、原生冒烟、来源和完整性 | 八个预发布附件 |

[文档工作流](../.github/workflows/docs.yml) 对每次 main/PR 变更检查导航、隐私和检查器的失败路径，不准备 Qt/内核。[Windows 工作流](../.github/workflows/windows.yml) 使用 Windows Server 2022、公开 Qt 6.10.2 和 MinGW 13.1 固定输入；Action 固定提交，下载核验 SHA256。代码变更执行版本检查、构建与默认隔离回归；仅标签或显式发布才拉取固定内核源码，继续便携部署、原生冒烟/Schannel、图标、源码附件和上传。

纯文档的 main 推送和 PR 只运行文档工作流；代码变更运行 Windows 工作流。v* 标签或 workflow_dispatch 才触发发布，版本必须匹配 CMake；标签推送不受文档路径过滤影响。写权限仅授予发布 job，PR 不执行发布。失败/取消不上传版本；对已有预发布只补齐缺失附件，已有同名附件的 SHA256 必须一致，禁止静默覆盖。

推荐顺序是定向测试、提交并推送代码、核对该提交的 main/PR 回归结果，再从同一提交发布。手动发布时在 Actions 选择 windows.yml，以目标提交或标签为 ref，release_tag 填入与 CMake 一致的版本。按开发平台验收：Windows 开发机仅要求 Windows 检查，macOS 开发机仅要求 macOS 检查，不要求跨平台回归先通过才推送或发布。macOS 本机检查已通过时，手动发布可将 run_windows_regression 关闭；Windows 构建、便携部署、包内冒烟与附件完整性仍执行，因为它们生成实际分发文件。发布记录须注明实际执行、跳过及未验平台，不把未运行测试标记为通过。成功后标签绑定该构建提交；之后的文档更新可以继续进入 main，不能把新代码覆盖到旧标签冒充原构建。

## 预发布核验

包内冒烟必须用 `scripts/smoke-portable.ps1`：它解压 ZIP、检查 `platforms/` 存在，并把 PATH 收窄到系统目录后启动包内 EXE，避免从开发环境的 Qt 加载插件造成假绿。脚本断言退出码为 0，按 scripts/smoke-units.json 核对每条输入及实际 view/area，并复算每张截图的 SHA-256。目前为 12 个实际目的地、19 条含兼容入口的记录；额外设置交互截图另计。CI 与本地复用 smoke_coverage.py。

每个预发布应包含：

- Windows x64 便携 ZIP 与 SHA256。
- Banapig、固定内核源码 ZIP 及各自 SHA256。
- source.json 和 package-verification.json。

共八个附件；发布后重新下载，核对 ZIP 字节、侧车 SHA、包白名单、来源提交和标签。记录对应实际运行链接与结果。预发布保持 prerelease、latest=false、release_qualified=false，不把它标为正式合格包。

## 正式发行门禁

`package.ps1 -Release -EvidenceManifest <evidence.json>` 要求完整且通过的证据与 EXE/Core/依赖指纹绑定，缺失或失败即拒绝。资格包括 Windows 10/11 干净部署、真实系统代理/PAC/冲突与异常恢复、登录/Explorer/休眠、TUN 服务/驱动/路由/DNS、72 小时稳定性、资源预算和第三方分发材料。

默认测试不修改宿主代理。真实 OS 写入只在受控 VM 显式启用 --system-proxy-test；写前持久化加密恢复意图，只恢复仍属于测试写入者的状态。短期采样、offscreen、模拟与单次 CI 均不能替代正式系统/长期资格。

## 文档与隐私

公开说明只保留通用产品路径、技术契约、真实匿名结果和必要项目链接。私人身份、绝对工作站路径、真实来源/配置、私人使用记录及会话附件不分发。文档链接/导航及隐私检查在提交和源码打包前执行；自动规则不代替人工复核。

新建公开仓库以已审阅的干净初始快照建立，后续变更正常提交。第三方许可署名必须保留；不得为消除个人信息破坏许可材料或夸大验证结果。

WireGuard 正式资格要求 wireguard_split、wireguard_dns、wireguard_coexistence、wireguard_recovery 四项材料，除外层 EXE/Core/材料哈希校验，还绑定运行时指纹及 GUI、服务、helper、mihomo、Wintun 资产。每项附受控 VM 身份和 before/during/after 网络快照；三路请求含 request_id 与目的端观测，双栈分流含 Peer 观测，DNS 含恢复确认，异常恢复含断开、服务异常、切网、外部改动及日志归属。合成材料只验证检查器的拒绝行为。


## Release 发布事件构建（2026-12-01）

功能沿用既有Windows发布链：GitHub Release点击Publish（含预发布）后，由release.published触发，检出该tag对应源码，校验tag与CMake版本一致，Windows2022编译/完整隔离测试/便携与NSIS EXE打包/包内原生冒烟/安装卸载/源码归档，成功后回传同一个Release。普通main/PR仍只构建测试；不再用tag push预先发布，避免双次构建。标签必须包含本版工作流，已冻结0.1.0不移动标签。

模块仍为windows.yml的build/publish，两者传递实际checkout SHA，上传前确认tag仍绑定该SHA；build只读仓库，publish独享contents:write。已发布Release保持原正文、正式/预发布属性，不改写为预发布。同名已存在附件仅允许摘要完全一致，拒绝替换不同内容，失败保留诊断Artifact。构建/发布按标签串行且不取消在途发布，不被main新提交取消。

手动入口release_tag沿用CMake精确校验，新增publish_assets开关（默认true）；false仍执行完整构建/产物验收和Artifact上传，但不改远程Release，用于验证当前工作流。手动入口检出所选workflow ref；发布已有标签必须指向相同源码，否则拒绝，不能用main偷偷替代冻结版本。

验收为actionlint、发布工具单测和新工作流实际Windows运行；没有创建伪造版本或重新发布既有0.1.0来制造事件证据。

当前安装器产物为Banapig-<version>-windows-x64-installer.exe，NSIS编译器固定版本与SHA256见dependencies.lock.json。发布入口不再生成MSI，隔离安装测试使用独立测试产品EXE及元数据。

2026-12-03分级发布补充：已在Windows完成R级本地验收并将不可变附件上传草稿后发布时，release.published事件检测附件已存在即跳过重编译，避免相同标签生成另一套字节。空附件Release及显式workflow_dispatch仍走云端构建/验收；用户授权的本地发布必须先完成摘要清单、源码归档与同包安装验收，再发布草稿并核对远端digest，不用工作流跳过替代验收。
