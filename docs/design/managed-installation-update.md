# Banapig 安装与分版本更新设计

状态：已实现；Windows当前用户安装，不新增权限服务。实际验收记录见 verification-report；不等同于发布资格。

## 1. 功能定义

安装后固定根入口启动。关于页检查GitHub Release、下载并安装，用户选择重启更新或稍后重开。旧版本运行文件不被替换，安装失败保留active，新版本启动异常且未健康确认时回退previous。用户数据不跟随程序版本回滚。旧便携模式继续下载候选，安装版获得自动安装/重启切换。

分版本程序根包含Banapig.exe启动器、BanapigUpdater.exe、config和versions；原生x64安装器的卸载程序/日志位于config/uninstaller。旧NSIS根Uninstall.exe迁移后保留在config/legacy-nsis且不能再通过新归属证明执行旧清理。完整GUI/Qt/核心/许可放versions/<semver>。缓存、状态、卸载证明在config。%LOCALAPPDATA%/Banapig及--data-dir为唯一数据入口，不迁移秘密或覆盖恢复记录。

## 2. 技术选型

Qt6/C++20沿用受限HTTP与worker，复用固定zlib解析有界ZIP。原生静态C++启动器/更新器无Qt运行依赖。Inno Setup7.1.1官方便携工具链生成中文x64安装/卸载EXE，仅构建时使用，不新增常驻服务；当前用户安装，无自动自启/协议接管或TUN安装。Actions产物发布为Release assets后供客户端取用，不使用过期临时artifact URL。版本事务见ADR0072，当前安装器选型由ADR0091取代ADR0075；下文G轮NSIS记录保留历史上下文，不是新安装器入口。

## 3. 架构设计

AppController串行命令，UI仅命令和结果；ZIP/文件/哈希在bounded worker。UpdateArchive拥有提取边界；ManagedAppUpdate拥有协调；platform/Distribution公开平台契约，Windows Payload/InstallState事务由客户端和native入口复用。启动器是active切换唯一拥有者；更新方只发布pending。mutation mutex串行写入，session mutex和安装根内运行GUI观察阻止旧程序未退出时切版。

启动验证pending再原子写active/previous/trial；无效pending继续旧版本。GUI初始化且事件循环运行后确认健康，不要求联网。未确认健康的异常启动回退previous。重启先经全局草稿守卫和Controller正常退出/恢复，更新器等待旧PID退出，不强杀。

## 4. 模块设计

platform/Distribution.h：无Qt的State/Outcome与平台事务契约；Windows Payload负责SHA/路径/全负载，InstallState负责互斥/原子状态/不可变发布，LauncherMain/UpdaterMain是薄入口。app/UpdateArchive负责ZIP，ManagedAppUpdate协调已验证ZIP到pending；AppUpdateSource/Controller负责网络、取消与重启。package-managed.ps1与Inno安装器构建脚本拥有产物，CI发布update ZIP、managed ZIP、x64安装EXE和源码。

## 5. 协议设计

config/install-state.ini：schema=1及active/previous/pending/trial固定ASCII键，空值或严格三段semver；有界、重复/未知键拒绝，同目录临时写入Flush后原子替换并回读。版本不可覆盖，同版本仅允许相同清单幂等。根程序协议v1稳定，未来不兼容bootstrap升级需新安装器。

payload.manifest：首行BANAPIG-PAYLOAD-1，第二行version<TAB>semver，后续sha256<TAB>bytes<TAB>relative-path。最多512文件，单个256MiB、总计512MiB，额外文件/哈希/大小不符拒绝。manifest摘要绑定到独立签名元数据及GitHub SHA256共同验证的ZIP。拒绝绝对路径、..、反斜线、ADS、Windows保留名、末尾点空格、大小写重名、symlink/junction和特殊文件。

安装版精确资产Banapig-<version>-windows-x64-update.zip，固定downdone/banapig仓库/HTTPS/资产名/大小/digest。metadata2MiB，ZIP128MiB；拒绝ZIP64、加密、多卷、伪本地头、重叠数据和CRC错误。ZIP流式解压，限制累计512MiB。取消在发布pending前有效；提交后竞争以真实状态为准，不将已安装伪报为取消。

更新器--stage <source> <version> <manifest-sha>、--register、--confirm、--check-idle/--check-uninstall、--restart-after <pid> [GUI args]。普通命令安装根来自更新器自身目录，不接收任意根。NSIS EXE卸载专用缓存辅助动作以安装证明及严格相对路径约束清理公开版本文件，不删除用户数据。

## 6. 接口设计

关于面板：检查→下载并安装→已安装vX，重启后启用→重启并更新，允许稍后重开。错误原位、失败重试，已有草稿先确认。旧便携保留打开候选。自启/协议新注册使用根启动器；不强占旧路径或外部归属。文件事务通过Distribution契约，原生头仅在platform/windows，非Windows明确Unsupported。

## 7. 安全设计与验收

DM24-G现行扩展：独立签名协议、模块、密钥托管与轮换归[ADR0092](../adr/0092-signed-update-metadata.md)；新客户端先验签再允许候选下载；实际发行闭环和未验范围见验证报告。

GitHub摘要不是代码签名，不宣称已签名。根/版本reparse拒绝；启动前全文件校验。旧版本只按ADR0078的确认历史与运行/配置服务引用执行保守回收，观察不完整不删；卸载先检查运行程序/服务，要求用户先从应用移除该服务，不提权或强制停止。未知文件和用户数据保留。NSIS EXE测试使用独立产品GUID/临时安装根并禁用快捷方式，不改宿主代理或真实服务。

正常、取消/提交竞争、损坏ZIP/manifest、路径逃逸、并发、未完成安装、同版本冲突、运行中stage、重开切换、启动失败回退、数据保留、单实例唤醒及NSIS EXE安装/卸载均需实际证据。新版本发布依当前用户授权；冻结版本不可覆盖。UI/源码/隔离安装与正式资格分开报告。

## 构建与使用

1. 按现有 bootstrap/build/test 流程构建，再运行 `scripts/package.ps1` 生成完整便携负载。
2. `scripts/package-managed.ps1 -PayloadDirectory dist/Banapig-<version>-windows-x64-portable` 生成原生x64安装EXE、managed ZIP、update ZIP 和 SHA256。相同 staging 不覆盖，发布版本号不可复用。原生根入口为静态 MinGW 构建；MSVC工具链未完成分发验收。
3. 用户双击 `Banapig-<version>-windows-x64-installer.exe`，默认当前用户 `%LOCALAPPDATA%/Programs/Banapig`，开始菜单入口指向根启动器。安装不自动启动、不更改代理、自启、协议或服务。NSIS EXE支持 `INSTALLDIR`；卸载在 Windows 应用列表进行，用户配置保留。未知或已修改的版本文件保留，避免误删。
4. 设置 → 应用与版本：检查更新 → 下载并安装 → 重启并更新。也可稍后正常关闭并重开。安装完成与切换版本是两个独立步骤；旧版本不在后台被覆盖。
5. `.github/workflows/windows.yml` 将 update ZIP、NSIS EXE、managed/portable ZIP 随 Release 发布。更新客户端只取固定仓库 Release asset；尚未发布的新包不会被客户端发现。没有Authenticode签名；更新元数据另按ADR0092签名，GitHub digest继续验证资产一致性。
6. `scripts/build-installer.ps1 -TestProduct` + `scripts/test-managed-install.ps1 -Installer <test-exe>` 使用独立产品证明/HKCU键、隔离安装和快捷方式目录，实际验证安装/根入口/GUI冒烟/非NSIS EXE版本清理/用户数据保留。普通产品不会被测试安装。NSIS不再依赖Windows Installer服务，旧MSI链仅为历史证据。

首次启动失败且没有 previous 时保留该版本供重试；存在 previous 才回退。启动失败回退在下次启动生效，异常退出当次不会自动重新打开旧GUI。旧版便携进程仍占用相同数据目录时应先正常退出；安装器不强杀旧版。

## 0.1.0 单一品牌身份（ADR0074）

当前只接受 BANAPIG-PAYLOAD-2、BanapigTunService.exe、BanapigWireGuard.exe；启动器拒绝旧负载，不存在旧文件名回退。数据目录、权限服务、管道、注册表和安装产品 GUID 全部采用新身份；不提供旧安装或旧数据迁移。新产品的版本事务、启动失败回退和恢复日志仍然保留。发布与在线更新统一使用 downdone/banapig，旧仓库不再维护。

0.1.1：桌面和开始菜单Programs根目录均默认创建Banapig.lnk，指向稳定根启动器。TestProduct只重定向快捷方式目录，使用同一创建/删除代码验证目标及工作目录，不再跳过这条真实动线。固定到开始菜单由用户在Windows中确认。

版本探测（--version/-v）在创建QApplication前直接输出并退出；安装验收显式重定向标准输出/错误。无控制台环境也不得出现Qt版本信息对话框阻塞安装或CI。


## 启动确认整改（ADR0077 / M09）

初始化的安装确认选项由main显式选择，隔离smoke/qualification关闭。StartupHealth在事件循环运行后回送确认结果；Controller独立保存失败告警，主窗口状态栏和应用更新面板按需显示。退出码0不代替显式确认，失败或快速退出保留trial供下次启动回退；原生读写失败不被吞掉。此节是设计目标，实施完成与实际运行证据以成熟度清单和verification-report为准。


## 确认历史与回收设计（ADR0078 / M10）

健康确认与GC为两个独立worker事务。前者成功即结束trial并发布健康事实；后者用确认历史、完整四字段状态和运行/已配置服务引用挑选可删版本，尝试无等待安装锁并支持退出取消。GC失败只产生维护暂缓告警，不回滚健康确认。具体记录格式、句柄删除与反例由ADR0078唯一维护；本机故障夹具和实际目录跳转/运行子进程验证已通过，完整宿主观察资格仍未获得（见验证报告）。

## 安装体验审视与选项方案（2026-12-03，设计完成、待实现）

现状只有欢迎、目录、复制、完成四步；桌面和开始菜单快捷方式被无条件创建，完成页只显示固定文案，无启动选择。缺少可选任务、升级偏好保留和按用户选择显示结果；不能通过文案声称这些新选择已落地。

参考：[NSIS MUI2](https://nsis.sourceforge.io/Docs/Modern%20UI%202/Readme.html)提供组件/目录/开始菜单与完成页动作；[VS Code实际安装脚本](https://github.com/microsoft/vscode/blob/main/build/win32/code.iss)把桌面、关联、PATH等独立列为任务。提取可选任务和明确默认值，不复制与VPN无关的PATH、文件夹右键菜单。微软[固定任务栏契约](https://learn.microsoft.com/en-us/windows/apps/develop/windows-integration/pin-to-taskbar)要求用户明确操作，并明确不由安装器调用固定API；创建Programs入口不等于固定到开始菜单。

| 步骤 | 用户看到的内容与可选项 | 默认与边界 |
|---|---|---|
| 进入安装/升级 | 产品名、目标版本、当前已装版本；全新安装/升级/同版修复状态；许可证入口 | 当前用户安装固定显示，不假装已支持所有用户；不为介绍增加单独多页说明 |
| 安装位置 | 可编辑路径、浏览、可用/所需空间；数据目录与程序目录区分 | 当前用户Programs目录；升级沿现有目录，不允许把未知非空目录收编。路径问题在本页修正；不先复制再报错 |
| 安装选项 | 创建桌面快捷方式；创建开始菜单入口；开机启动；接收banapig订阅导入链接 | 开始菜单默认开、桌面默认开（沿用产品入口便利性，用户可取消）；自启/协议默认关。升级沿实际已有选择，不把取消过的桌面图标重新补回；不覆盖其它程序的协议归属 |
| 安装进行中 | 当前阶段：校验→复制→注册所选入口；总进度、可取消阶段及失败恢复动作 | 仅实际提交不可取消的短阶段禁用取消；保留已有版本/数据。阻塞时给“重试/返回修改/取消”，不强杀应用 |
| 安装完成 | 实际完成项摘要；“启动Banapig”；“查看本版本更新” | 全新交互安装默认勾选启动；更新/修复默认不自动启动，沿用户明确选择。静默安装永不自动启动或接管流量；启动使用稳定根入口 |
| 应用首次运行 | 按任务导入配置；需要TUN/隧道权限时再在应用中明确安装权限服务 | 安装器不默认安装/启用特权服务、不启用代理、不导入私人订阅。服务是运行功能的权限决策，不能伪装成必须组件 |
| 卸载 | 显示安装位置；默认保留配置/订阅/历史；可主动选择删除应用数据 | 彻底删除是独立明确确认；先校验数据目录、归属与当前代理/服务状态，恢复或清理未确认则阻止危险删除。未知文件永远保留；不得把通用递归删除暴露给任意路径 |

自启和协议选项必须复用应用既有平台合同/归属检查；安装器不能另写一套绕过真实状态回读的业务逻辑。“所有用户安装”、任意数据迁移、无人值守服务部署均非本轮默认范围，不提供空选项。固定开始/任务栏只可在应用中提供用户主动触发的系统能力/指引，不靠修改Shell内部数据实现。

工程顺序：G02a先实现桌面/开始菜单可选、完成页启动、选择持久化与静默参数；G02b复用现有合同接入自启/协议及升级归属保护；G02c在数据归属与恢复合同完备后增加彻底卸载，默认保留先维持。每片必须验证勾选/不选、返回页面状态、升级保留、静默不弹不启动及中途失败。没有实现的选项不进入安装器。

统一行高、标签对齐、短文案和清晰主按钮；NSIS原生向导视觉与Banapig品牌资源一致，不新增WebView、QML或第二套设置界面。后续能力实施按功能→选型→架构→模块→持久协议→接口→安全七阶段补齐相应合同后编码，本节当前只交付信息架构与默认值裁决。

## G01/G02实施合同（2026-12-03）

分级入口distribute.ps1只编排既有build/test/package/smoke。P默认增量GUI/权限helper，测试按TestRegex及TestTargets明确选择；相同生产输入、工具链配置、二进制摘要和测试选择的通过证据可复用。I在P上增bootstrap及隔离NSIS；R全构建/默认回归/源码归档，但不自动上传。每阶段失败停止，失败结果不能写入通过缓存；包名已存在则拒绝，不覆盖冻结产物。Python distribution_evidence只拥有身份/证据缓存，不拥有构建或上传。CLI参数与JSON schema=1有界，仅仓库build/dist输出，不接受任意Shell字符串。

安装选项首先通过NSIS nsDialogs统一页、FileFunc命令行解析、install-proof偏好持久化实现。升级优先已保存选项，显式CLI高于保存值；/S不运行完成页动作。桌面/开始菜单默认开、自启/协议默认关。自启/协议只经应用复用既有平台归属检查与真实回读，隔离测试使用独立注册表命名空间；应用不启动内核、不访问订阅、不修改代理。安装器不安装服务。

数据删除保留必须恢复的日志/会话，不允许任意目录删除；未确认恢复时给用户返回应用清理的路径。卸载默认保留，显式数据删除必须检查专用路径、instance锁、恢复日志、reparse与已知文件归属；未知文件保留。不能因用户选彻底删除绕过上述保护。

### G02b接入设计（实施前，2026-12-03）

| 阶段 | 本片交付 |
|---|---|
| 功能 | 安装明确选择开机启动/banapig链接关联；默认关闭；修复继承选择；卸载只移除本安装拥有的入口；外部归属不覆盖 |
| 选型 | QtCore无界面命令复用PlatformServices；不在NSIS复制注册表业务，不初始化AppController或GUI，以免启动恢复/内核/代理 |
| 架构 | InstallerIntegration在app层拥有临时安装事务；WindowsServices只做既有注册/回读。应用启动仍以原生观察为准，不另写用户设置索引 |
| 模块 | app/InstallerIntegration拥有带日志的双入口事务，app/InstallerCommand拥有固定命令参数/安装身份/实例锁及worker编排；WindowsServices提供布尔隔离测试命名空间，禁止传任意注册表路径 |
| 协议 | --installer-options <-1保持当前/0关闭/1开启> <-1保持当前/0关闭/1开启>；根从本程序versions目录和安装状态推导；config/installer-integration.json schema1记录entry、before及desired布尔，原子落盘先于原生写入；失败回滚，未确认回滚保留日志 |
| 接口 | reconcileInstallerIntegration(journal,entry,autoStart,protocol,platform)为worker合同；全预检→记意图→写入并回读→提交移除日志。旧未完成日志先保守恢复，外部冲突阻止开启但停用不删外部项 |
| 安全 | 只接受产品/测试产品固定证明与完整校验的自身负载；验证安装树、数据根和instance锁。TestProduct使用Software/BanapigInstallerIntegration-test及安装临时兄弟目录；不碰宿主Run/Classes、代理/服务/订阅。退出码有界，不把原生细节或秘密打印出来 |

验收先用平台替身验证第二步失败回滚、回滚失败日志保留、重试恢复、冲突不覆盖；再用隔离TestProduct验真实注册/回读、取消选择/修复/卸载、外部归属拒绝。安装主流程失败必须停住并给出返回设置的路径，不能写入“成功选项”。

G02b修复模式细化：自启和关联采用同族下拉“保持当前/关闭/开启”，首次安装默认关闭，修复/升级默认保持当前原生观察，避免把用户在应用里关闭的功能按旧安装偏好重新打开；显式CLI仍只接受0/1。快捷方式沿G02a保存选择。稳定根启动器将安装命令视为无界面诊断，优先完整pending负载且不提升trial；运行中拒绝。卸载通过同一入口关闭自身拥有的注册，外部归属保留。测试命名空间与产品注册键分开，卸载后仍能验证外部标记未被移除。

### G02c实施与界面裁决

卸载新增独立“应用数据”页：默认不选删除，选择后明确确认不可撤销，再执行无界面--check预检。/S默认保留；明确/DELETE_DATA=1表示调用方已选择删除，仍完整执行同样恢复/实例/服务/文件保护。错误在向导内给出返回应用完成恢复、移除服务、退出后重试的路径，不能把失败写成卸载成功。已知格式计划和句柄删除实现按ADR0087。实际验收范围见验证报告。

最终R入口只使用与更新客户端合同一致的canonical版本名：portable、managed、update及installer分别固定后缀；源码固定Banapig-version-source，不把临时候选名字误传给源码或更新器。P/I允许自定义不可覆盖的候选名。冻结本地附件已上传草稿再发布时，release事件不会重编译相同标签的另一套二进制。

### 发布前恢复记录边界收口

结构门禁发现安装入口和清理意图的QJsonObject向app事务传播，增加了跨层无类型字典。采用storage/InstallerJournal统一有类型记录：IntegrationIntent为entry及两组固定布尔数组，CleanupIntent只含已确认数据根。格式为固定magic/schema行、规范Base64 UTF-8路径和0–3的布尔位掩码，读取总量16KiB、字段数量/尾部/编码严格校验；新文件后缀.dat。旧未发布候选的JSON只在storage读适配器内转换为类型，先恢复再删除旧记录；未知版本/外来路径保留且拒绝。不改变原生写前记意图、回滚或数据删除边界。app不拥有JSON格式，UI不接触storage。对旧记录恢复、畸形记录拒绝及清理标记双格式启动保护增加反例后再冻结。


### G轮实施结算（2026-12-03）

前述设计与G02a/b/c现均已编码并隔离自动验收，P/I入口及复用、R同包验收/源码归档、15附件公开预发布及下载回验完成。用户的实际桌面向导验收继续遗留，不能用静默验收替代。首次失败、夹具修复、最终来源与资格边界只在[验证报告](../verification-report.md#017最终发布结算2026-12-03)维护，冻结版本不随main的开发校验修复改变。

## MU22 增量设计（实施前，2026-12-04）

七阶段增量：功能是可诊断卸载、Release自动交付及每日发现/准备后重启提醒；选型复用原生updater/NSIS、GitHub Actions和Qt Controller定时调度，无新服务；架构继续Controller唯一状态写入、UI仅导航/明确重启，后台检查不得占前台busy；模块先使用既有AppUpdateSource、AppControllerAppUpdate、TrayController/更新renderer，独立调度策略必须有单独文件及可控时钟测试；协议每日节流记录只存UTC尝试时间，原子小文件由worker读取/写入，不记录来源/令牌；接口人工检查绕过日节流但同源串行，下载仍需用户明确触发；安全拒绝重叠/退出/只读、时钟回拨有界、失败静默，后台不下载/不接管/不自动重启。更新完成指校验并暂存成功，受管installed才给“重启后启用”，便携仅给“更新包已准备好”。

A先补证：旧remove.exe首失败未捕获updater错误/Win32码，保留现场无法追溯当时文件共享冲突；不能断言杀毒或迭代器就是原因。新增固定阶段/原生错误码输出（不带路径/配置）供安装器详情与测试记录，不把异常吞成单句；占用失败必须保留证明和未删文件，重试恢复通过才可结算。未知文件、校验/恢复与归属保护不放宽。

C保留published事件（覆盖正式与预发布），空资产构建/完整资产校验后复用/部分拒绝，不能重编覆盖0.1.8。核对Actions权限、冻结tag及GITHUB_TOKEN产生事件不递归触发的限制；发布包上传完成以资产清单和远端摘要为准，客户端只接受完整可验证目标资产。工作流失败必须有证据Artifact。

## 安装器架构复审（2026-12-04，迁移已决策、实现未完成）

用户要求：NSIS若官方提供64位安装器就采用，否则比较替代方案。核对固定官方3.13 ZIP的Stubs只有x86（ANSI/Unicode），当前x64资产名指应用负载；不能把SetRegView 64或64位编译器当成安装/卸载程序已64位，也不把沙箱32位进程失败误判为应用32位。

| 方案 | 判断与代价 |
|---|---|
| Inno Setup 7，SetupArchitecture=x64 | 首选评估。官方7.1.1稳定版可生成真正x64 Setup/Uninstall，支持单EXE、当前用户和任务选项；复用既有受管负载/updater，不将版本事务搬入安装脚本 |
| WiX x64 MSI/Burn | 可选，官方支持x64 bundle；适合企业MSI部署，但需重审Windows Installer与现有受管版本/清理所有权，迁移面较大 |
| 自建/第三方x64 NSIS | 技术上可选，但增加stub/插件构建、供应链与版本维护，不作为默认方案 |
| MSIX | 独立部署模式，涉及包身份、签名及服务/更新模型，不能仅为改变安装器位数直接替换现有分版本协议 |

迁移已由[ADR0091](../adr/0091-native-x64-installer.md)接受，取代ADR0075对应选型，明确旧NSIS产品识别、单一卸载入口、偏好继承、未知文件/用户数据保留、运行中拒绝及失败重试；独立TestProduct仍须完整验收旧→新升级和新卸载。不重写0.1.8附件，不将现有NSIS日志字段改名冒充迁移完成。

来源：[Inno官方稳定下载](https://jrsoftware.org/inno-setup/downloads)、[SetupArchitecture](https://jrsoftware.org/inno-setup/documentation/topic_setup_setuparchitecture.htm)、[WiX架构FAQ](https://docs.firegiant.com/wix/whatsnew/faqs/)、[MSIX部署约束](https://learn.microsoft.com/en-us/windows/uwp/porting/desktop-to-uwp-prepare)。
