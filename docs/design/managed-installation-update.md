# Banapig 安装与分版本更新设计

状态：已实现；Windows当前用户安装，不新增权限服务。实际验收记录见 verification-report；不等同于发布资格。

## 1. 功能定义

安装后固定根入口启动。关于页检查GitHub Release、下载并安装，用户选择重启更新或稍后重开。旧版本运行文件不被替换，安装失败保留active，新版本启动异常且未健康确认时回退previous。用户数据不跟随程序版本回滚。旧便携模式继续下载候选，安装版获得自动安装/重启切换。

分版本程序根包含Banapig.exe启动器、BanapigUpdater.exe、config和versions；当前NSIS卸载入口为根目录Uninstall.exe；已发布Inno卸载记录在config/uninstaller，仅作历史输入。旧Inno中的config/legacy-nsis仅属历史，不作为本轮迁移入口。完整GUI/Qt/核心/许可放versions/<semver>。缓存、状态、卸载证明在config。%LOCALAPPDATA%/Banapig及--data-dir为唯一数据入口，不迁移秘密或覆盖恢复记录。

## 2. 技术选型

Qt6/C++20沿用受限HTTP与worker，复用固定zlib解析有界ZIP。原生静态C++启动器/更新器无Qt运行依赖。用户指定官方NSIS3.13 Unicode/MUI2生成中文安装/卸载EXE（外壳x86、应用负载x64），仅构建时使用，不新增常驻服务；当前用户安装，无自动自启/协议接管或TUN安装。Actions产物发布为Release assets后供客户端取用，不使用过期临时artifact URL。版本事务见ADR0072，当前安装器选型按IN26用户修订恢复NSIS；ADR0091只描述已发布Inno历史。

## 3. 架构设计

AppController串行命令，UI仅命令和结果；ZIP/文件/哈希在bounded worker。UpdateArchive拥有提取边界；ManagedAppUpdate拥有协调；platform/Distribution公开平台契约，Windows Payload/InstallState事务由客户端和native入口复用。启动器是active切换唯一拥有者；更新方只发布pending。mutation mutex串行写入，session mutex和安装根内运行GUI观察阻止旧程序未退出时切版。

启动验证pending再原子写active/previous/trial；无效pending继续旧版本。GUI初始化且事件循环运行后确认健康，不要求联网。未确认健康的异常启动回退previous。重启先经全局草稿守卫和Controller正常退出/恢复，更新器等待旧PID退出，不强杀。

## 4. 模块设计

platform/Distribution.h：无Qt的State/Outcome与平台事务契约；Windows Payload负责SHA/路径/全负载，InstallState负责互斥/原子状态/不可变发布，LauncherMain/UpdaterMain是薄入口。app/UpdateArchive负责ZIP，ManagedAppUpdate协调已验证ZIP到pending；AppUpdateSource/Controller负责网络、取消与重启。package-managed.ps1与NSIS安装器构建脚本拥有产物，CI发布update ZIP、managed ZIP、x64安装EXE和源码。

## 5. 协议设计

config/install-state.ini：schema=1及active/previous/pending/trial固定ASCII键，空值或严格三段semver；有界、重复/未知键拒绝，同目录临时写入Flush后原子替换并回读。版本不可覆盖，同版本仅允许相同清单幂等。根程序协议v1稳定，未来不兼容bootstrap升级需新安装器。

payload.manifest：首行BANAPIG-PAYLOAD-2，第二行version<TAB>semver，后续sha256<TAB>bytes<TAB>relative-path。最多512文件，单个256MiB、总计512MiB，额外文件/哈希/大小不符拒绝。manifest摘要绑定到独立签名元数据及GitHub SHA256共同验证的ZIP。拒绝绝对路径、..、反斜线、ADS、Windows保留名、末尾点空格、大小写重名、symlink/junction和特殊文件。

安装版精确资产Banapig-<version>-windows-x64-update.zip，固定downdone/banapig仓库/HTTPS/资产名/大小/digest。metadata2MiB，ZIP128MiB；拒绝ZIP64、加密、多卷、伪本地头、重叠数据和CRC错误。ZIP流式解压，限制累计512MiB。取消在发布pending前有效；提交后竞争以真实状态为准，不将已安装伪报为取消。

更新器--stage <source> <version> <manifest-sha>、--register、--confirm、--check-idle/--check-uninstall、--restart-after <pid> [GUI args]。普通命令安装根来自更新器自身目录，不接收任意根。原生卸载专用缓存辅助动作以安装证明及严格相对路径约束清理公开版本文件，不删除用户数据。

## 6. 接口设计

关于面板：检查→下载并安装→已安装vX，重启后启用→重启并更新，允许稍后重开。错误原位、失败重试，已有草稿先确认。旧便携保留打开候选。自启/协议新注册使用根启动器；不强占旧路径或外部归属。文件事务通过Distribution契约，原生头仅在platform/windows，非Windows明确Unsupported。

## 7. 安全设计与验收

DM24-G现行扩展：独立签名协议、模块、密钥托管与轮换归[ADR0092](../adr/0092-signed-update-metadata.md)；新客户端先验签再允许候选下载；实际发行闭环和未验范围见验证报告。

GitHub摘要不是代码签名，不宣称已签名。根/版本reparse拒绝；启动前全文件校验。旧版本只按ADR0078的确认历史与运行/配置服务引用执行保守回收，观察不完整不删；卸载先检查运行程序/服务，要求用户先从应用移除该服务，不提权或强制停止。未知文件和用户数据保留。TestProduct使用独立产品GUID/临时安装根及隔离快捷方式目录，不改宿主代理或真实服务。

正常、取消/提交竞争、损坏ZIP/manifest、路径逃逸、并发、未完成安装、同版本冲突、运行中stage、重开切换、启动失败回退、数据保留、单实例唤醒及原生安装/卸载均需实际证据。新版本发布依当前用户授权；冻结版本不可覆盖。UI/源码/隔离安装与正式资格分开报告。

## 构建与使用

1. 按现有 bootstrap/build/test 流程构建，再运行 `scripts/package.ps1` 生成完整便携负载。
2. `scripts/package-managed.ps1 -PayloadDirectory dist/Banapig-<version>-windows-x64-portable` 生成NSIS安装EXE、managed ZIP、update ZIP 和 SHA256。相同 staging 不覆盖，发布版本号不可复用。原生根入口为静态 MinGW 构建；MSVC工具链未完成分发验收。
3. 用户双击 `Banapig-<version>-windows-x64-installer.exe`，默认当前用户 `%LOCALAPPDATA%/Programs/Banapig`，开始菜单入口指向根启动器。安装不更改代理或服务；自启/协议只按明确选择处理。交互完成页可选择启动，静默不启动；NSIS支持 `/S` 和最后一个参数 `/D=`；卸载在 Windows 应用列表进行，用户配置保留。未知或已修改的版本文件保留，避免误删。
4. 设置 → 应用与版本：检查更新 → 下载并安装 → 重启并更新。也可稍后正常关闭并重开。安装完成与切换版本是两个独立步骤；旧版本不在后台被覆盖。
5. `.github/workflows/windows.yml` 将 update ZIP、NSIS安装EXE、managed/portable ZIP 随 Release 发布。更新客户端只取固定仓库 Release asset；尚未发布的新包不会被客户端发现。没有Authenticode签名；更新元数据另按ADR0092签名，GitHub digest继续验证资产一致性。
6. `scripts/build-installer.ps1 -TestProduct` + `scripts/test-managed-install.ps1 -Installer <test-exe>` 使用独立产品证明/HKCU键、隔离安装和快捷方式目录，实际验证安装/根入口/GUI冒烟/更新版本清理/用户数据保留。普通产品不会被测试安装。本轮无需兼容Inno安装：拒绝接管旧Inno目录，先卸载旧版并保留数据后再装NSIS。

首次启动失败且没有 previous 时保留该版本供重试；存在 previous 才回退。启动失败回退在下次启动生效，异常退出当次不会自动重新打开旧GUI。旧版便携进程仍占用相同数据目录时应先正常退出；安装器不强杀旧版。

## 安装向导与选项

当前NSIS实现按IN26用户指定；[ADR0091](../adr/0091-native-x64-installer.md)仅保留Inno历史意图；在线更新签名归[ADR0092](../adr/0092-signed-update-metadata.md)。不再保留与当前实现冲突的“待实现”流程。

| 步骤 | 选项与默认值 |
|---|---|
| 欢迎/许可 | 当前用户安装；不提供未支持的所有用户或无人值守服务选项 |
| 位置 | 当前用户Programs目录；修复沿已有位置；拒绝未知非空目录、reparse与运行中的负载；原生页面提供浏览和空间预算 |
| 快捷方式与入口 | 桌面/开始菜单默认开启，修复继承已保存选择；登录启动/banapig链接新装默认关闭，修复默认保持当前原生值；显式选择优先，不能覆盖外部协议归属 |
| 安装 | 先校验/暂存不可变payload，再注册所选入口；失败保留重试路径，不强杀、不替换运行文件 |
| 完成 | 实际版本/安装或修复与所选入口摘要；启动新装默认勾选、更新/修复默认不勾选但可自行选择；本版本官方更新说明默认不勾选；静默不启动、不打开网页 |
| 首次使用 | 配置导入与TUN权限在应用中按需决定，安装器不导入私人数据、不启用流量接管 |
| 卸载 | 默认保留数据；明确确认才清理已知应用数据，未知文件/备份保留；恢复、实例、服务或归属未确认则拒绝危险删除 |

不增加PATH、文件夹右键或强制固定任务栏。创建Programs快捷方式不等于Windows固定入口。完成页闭环增量设计及实际向导资格以ADR0091和验证报告为准。

## 入口事务与持久边界

`--installer-options <-1保持/0关/1开> <-1保持/0关/1开>`复用InstallerIntegration与平台原生观察，不初始化Controller/GUI或内核。InstallerCommand验证自身安装身份、数据根、实例锁；先持久化意图，再写原生入口并回读，失败回滚，回滚未确认保留journal。修复不按陈旧安装偏好重新开启用户已关闭的功能。

持久记录由storage/InstallerJournal单独拥有：IntegrationIntent为entry与两组布尔数组，CleanupIntent只含已确认数据根；固定magic/schema、规范Base64 UTF-8路径、0–3布尔位，总量16KiB严格拒绝畸形格式。旧JSON只在storage兼容适配并先恢复再删除。app不拥有字典格式，UI不接触storage；详见[ADR0087](../adr/0087-owned-application-data-removal.md)。

健康确认发生于GUI事件循环运行后，退出码0不替代确认，失败保留trial，下次启动才回退previous；无previous则保留供重试。确认历史与垃圾回收为独立worker；GC不能回滚健康事实，保守回收协议唯一归[ADR0078](../adr/0078-verified-version-garbage-collection.md)。

## 日检查、CI与验收

AppUpdateSchedule使用既有Controller调度及可控时钟；worker先原子写UTC尝试时间，24小时节流，人工可绕过，时钟回拨有界，同源串行、退出取消。后台不下载、不接管、不自动重启，失败静默。暂存且验证成功后提醒用户：受管版重启启用，便携版打开独立候选包。就绪提醒由现有设置/托盘共用renderer。

Release published事件覆盖预发布：空资产构建，完整资产校验并复用，部分资产拒绝；派发检出指定tag，不覆盖冻结版本；失败保留Artifact。分发P/I/R和证据复用只归[工作流](../development/codex-workflow.md)，实际运行归[验证报告](../verification-report.md)。

隔离测试验证新装/修复/旧NSIS迁移、选项覆盖/继承、外部归属、占用拒绝及重试、默认保留/明确清理。原生卸载启动器返回后，其克隆可能仍持有互斥；下一独立场景须有界等维护互斥消失，不能固定睡眠或绕过生产并发拒绝。静默链路不代表真人向导、干净机或真实网络资格。

## IN26 完整NSIS向导UI（2026-12-04）

用户最后裁决：继续NSIS，直接发布，不要求兼容Inno。冻结0.1.9/0.1.10 Inno资产保留；本轮0.1.11拒绝接管其目录，先卸载旧版并保留数据，再安装NSIS。官方外壳x86、应用负载x64如实区分。

### 分析与原则审视

根因是工具模板与产品VI之间缺少完整适配：通用安装盘图、大标题和固定坐标各自拥有布局；选项和摘要没有共享呈现；提取完成不代表校验/注册结束。旧轮只修完成页文字高度，未覆盖完整流程。按工程11/14/15先定义流程、容器和状态，再落实共享renderer与token，不靠加常驻解释。

### 七阶段设计

| 阶段 | 决策 |
|---|---|
| 功能定义 | 新装/修复/升级/卸载完整任务，知道当前步骤、位置、所选入口和恢复路径，不增加空选项 |
| 选型 | 固定官方NSIS3.13 Unicode/MUI2/nsDialogs，系统同族控件/字体DPI/键盘行为；不引入皮肤插件或另一个GUI框架。Inno原型撤出，未交付 |
| 架构 | 主nsi保留安全事务；UI只编辑四个固定整数并呈现真实结果；updater、Launcher和InstallerIntegration继续拥有校验/版本/入口，不新增产品GUID或持久格式 |
| 模块 | InstallerUi.nsh统一欢迎/确认/完成/原生进度与标签；InstallationOptions维护选项，UninstallDataOptions维护数据决策；installer_ui_tokens.py从ShadowrocketStyle生成字体/间距，禁止第二套配色表 |
| 协议 | 原NSIS产品证明、/S、最后一个/D=及四入口CLI不变；不迁移/归档Inno卸载器，未知/非本NSIS证明拒绝；R不再执行NSIS→Inno迁移 |
| 接口 | 选项从相同值生成确认与完成摘要；原生返回保持草稿；helper显示实际阶段、不伪百分比；失败给具体恢复动作，已失败不显示成功页 |
| 安全 | 不提权、不强杀、不改代理/服务、不删未知文件；静默不弹/不启动/不开网页；测试只允许固定TestProduct、专用目录/注册表，版本和摘要先核对 |

### 页面与视觉方案

| 阶段 | 内容与动作 |
|---|---|
| 欢迎 | 小品牌标志、短任务标题/版本/当前用户范围；去模板插图与长教程；下一步、取消 |
| 许可 | 保留完整GPL与明确“我接受”；法律全文允许阅读滚动 |
| 位置 | 路径、浏览及空间预算，原位检查归属/运行状态；失败指出换空目录或完全退出；Inno版先卸载保留数据 |
| 选项 | 快捷方式与启动/链接两组平铺，复选框和三态选择列同高对齐；新装自启/关联关，修复保持当前，不藏高级项 |
| 确认 | 同一快照的版本、可复制只读路径、四入口摘要；无无意义横向滚动；返回修改不丢选择；安装/更新或修复 |
| 进度 | 实际检查、提取、校验、保存入口阶段；不定进度覆盖helper工作，只有真正结束才100%，不可取消事务不提供假取消 |
| 完成 | 简短标题，实际入口摘要及路径；新装启动默认勾选，修复默认不选但可自行选择；查看本版更新默认不选；静默不运行 |
| 卸载 | 确认→数据选项→阶段→紧凑完成；默认保留，删除需独立确认及原安全预检；正确报告实际保留/删除，未知文件和备份始终保留 |
| 失败/取消 | 同一次失败只有一份短原因和下一步，预检允许返回处理；未提交取消沿原生退出，无成功页，不把技术日志写进正文 |

样式依赖全局token的原生适配，位置使用随原生字体缩放的DLU，不复制Qt QSS或发明颜色；标题用同一语义字阶。自定义区段所有静态文字由UiLabel拥有，使用原生内容面背景，避免透明子控件依赖父缓存导致重绘/打印遗漏。NSIS工具品牌页脚移除，应用品牌保留。原生高对比/系统行为优先，不宣称实现自定义暗色皮肤。

验收必须包含实际新装/修复/交互卸载、许可接受、返回保持、未选摘要、静默与所有权拒绝、取消/失败和截图审视。长路径可复制，短内容无多余滚动。未实际跑的DPI/主题/干净机如实未验，图片生成或自动通过不代替效果。构建P/I/R深度仍归工作流；发布只上传本机验证的不可变附件。

参考：[NSIS MUI2](https://nsis.sourceforge.io/Docs/Modern%20UI%202/Readme.html)、[官方nsDialogs](https://nsis.sourceforge.io/Docs/nsDialogs/Readme.html)。

快捷方式验收按Windows规范化路径身份比较TargetPath和WorkingDirectory，不以斜杠写法判错；空路径、其他目录或其他程序仍拒绝。测试根在创建前规范化，实际值/预期值写入隔离shortcut-verification.json，流水线失败附件只收集固定测试报告和维护stdout/stderr，不打包用户配置。

中文快捷方式验收以显式IShellLinkW/IPersistFile只读接口为准；WScript.Shell返回值仅用于对照诊断，不作为Unicode路径真值。tests/windows/ShortcutReader.cs由安装验收与固定NSIS微复现共享，微复现只在build创建文本和.lnk，不执行快捷方式目标、不写用户入口；独立Windows探针可先于昂贵产品构建运行。接口依据[Microsoft IShellLinkW文档](https://learn.microsoft.com/en-us/windows/win32/api/shobjidl_core/nn-shobjidl_core-ishelllinkw)，实际A/W差异须有同环境结果，不凭本机中文系统推定英文系统通过。

CI依赖准备只读核验受跟踪Core manifest的版本、来源、提交、摘要及真实-v输出，不调用会重写元数据的开发bootstrap入口。源码归档仍拒绝任意受跟踪变更，并报告具体状态；前置洁净检查在完整构建前执行，不通过reset/checkout掩盖未知改动。
