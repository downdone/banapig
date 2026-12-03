# Banapig 安装与分版本更新设计

状态：已实现；Windows当前用户安装，不新增权限服务。实际验收记录见 verification-report；不等同于发布资格。

## 1. 功能定义

安装后固定根入口启动。关于页检查GitHub Release、下载并安装，用户选择重启更新或稍后重开。旧版本运行文件不被替换，安装失败保留active，新版本启动异常且未健康确认时回退previous。用户数据不跟随程序版本回滚。旧便携模式继续下载候选，安装版获得自动安装/重启切换。

分版本程序根包含Banapig.exe启动器、BanapigUpdater.exe、config和versions；NSIS安装后额外包含Uninstall.exe。完整GUI/Qt/核心/许可放versions/<semver>。缓存、状态、卸载证明在config。%LOCALAPPDATA%/Banapig及--data-dir为唯一数据入口，不迁移秘密或覆盖恢复记录。

## 2. 技术选型

Qt6/C++20沿用受限HTTP与worker，复用固定zlib解析有界ZIP。原生静态C++启动器/更新器无Qt运行依赖。NSIS3.13便携编译器生成中文EXE安装器，仅构建时使用，不新增常驻服务；当前用户安装，无自动自启/协议接管或TUN安装。Actions产物发布为Release assets后供客户端取用，不使用过期临时artifact URL。版本事务见ADR0072；当前安装器选型由ADR0075取代。

## 3. 架构设计

AppController串行命令，UI仅命令和结果；ZIP/文件/哈希在bounded worker。UpdateArchive拥有提取边界；ManagedAppUpdate拥有协调；platform/Distribution公开平台契约，Windows Payload/InstallState事务由客户端和native入口复用。启动器是active切换唯一拥有者；更新方只发布pending。mutation mutex串行写入，session mutex和安装根内运行GUI观察阻止旧程序未退出时切版。

启动验证pending再原子写active/previous/trial；无效pending继续旧版本。GUI初始化且事件循环运行后确认健康，不要求联网。未确认健康的异常启动回退previous。重启先经全局草稿守卫和Controller正常退出/恢复，更新器等待旧PID退出，不强杀。

## 4. 模块设计

platform/Distribution.h：无Qt的State/Outcome与平台事务契约；Windows Payload负责SHA/路径/全负载，InstallState负责互斥/原子状态/不可变发布，LauncherMain/UpdaterMain是薄入口。app/UpdateArchive负责ZIP，ManagedAppUpdate协调已验证ZIP到pending；AppUpdateSource/Controller负责网络、取消与重启。package-managed.ps1与NSIS EXE作者脚本拥有产物，CI发布update ZIP、managed ZIP、NSIS EXE和源码。

## 5. 协议设计

config/install-state.ini：schema=1及active/previous/pending/trial固定ASCII键，空值或严格三段semver；有界、重复/未知键拒绝，同目录临时写入Flush后原子替换并回读。版本不可覆盖，同版本仅允许相同清单幂等。根程序协议v1稳定，未来不兼容bootstrap升级需新安装器。

payload.manifest：首行BANAPIG-PAYLOAD-1，第二行version<TAB>semver，后续sha256<TAB>bytes<TAB>relative-path。最多512文件，单个256MiB、总计512MiB，额外文件/哈希/大小不符拒绝。manifest摘要绑定到已验GitHub SHA256的ZIP。拒绝绝对路径、..、反斜线、ADS、Windows保留名、末尾点空格、大小写重名、symlink/junction和特殊文件。

安装版精确资产Banapig-<version>-windows-x64-update.zip，固定downdone/banapig仓库/HTTPS/资产名/大小/digest。metadata2MiB，ZIP128MiB；拒绝ZIP64、加密、多卷、伪本地头、重叠数据和CRC错误。ZIP流式解压，限制累计512MiB。取消在发布pending前有效；提交后竞争以真实状态为准，不将已安装伪报为取消。

更新器--stage <source> <version> <manifest-sha>、--register、--confirm、--check-idle/--check-uninstall、--restart-after <pid> [GUI args]。普通命令安装根来自更新器自身目录，不接收任意根。NSIS EXE卸载专用缓存辅助动作以安装证明及严格相对路径约束清理公开版本文件，不删除用户数据。

## 6. 接口设计

关于面板：检查→下载并安装→已安装vX，重启后启用→重启并更新，允许稍后重开。错误原位、失败重试，已有草稿先确认。旧便携保留打开候选。自启/协议新注册使用根启动器；不强占旧路径或外部归属。文件事务通过Distribution契约，原生头仅在platform/windows，非Windows明确Unsupported。

## 7. 安全设计与验收

GitHub摘要不是代码签名，不宣称已签名。根/版本reparse拒绝；启动前全文件校验。旧版本只按ADR0078的确认历史与运行/配置服务引用执行保守回收，观察不完整不删；卸载先检查运行程序/服务，要求用户先从应用移除该服务，不提权或强制停止。未知文件和用户数据保留。NSIS EXE测试使用独立产品GUID/临时安装根并禁用快捷方式，不改宿主代理或真实服务。

正常、取消/提交竞争、损坏ZIP/manifest、路径逃逸、并发、未完成安装、同版本冲突、运行中stage、重开切换、启动失败回退、数据保留、单实例唤醒及NSIS EXE安装/卸载均需实际证据。GitHub本轮只读检查，未授权外部发布。UI/源码/隔离安装与正式资格分开报告。

## 构建与使用

1. 按现有 bootstrap/build/test 流程构建，再运行 `scripts/package.ps1` 生成完整便携负载。
2. `scripts/package-managed.ps1 -PayloadDirectory dist/Banapig-<version>-windows-x64-portable` 生成 NSIS EXE、managed ZIP、update ZIP 和 SHA256。相同 staging 不覆盖，发布版本号不可复用。原生根入口为静态 MinGW 构建；MSVC工具链未完成分发验收。
3. 用户双击 `Banapig-<version>-windows-x64-installer.exe`，默认当前用户 `%LOCALAPPDATA%/Programs/Banapig`，开始菜单入口指向根启动器。安装不自动启动、不更改代理、自启、协议或服务。NSIS EXE支持 `INSTALLDIR`；卸载在 Windows 应用列表进行，用户配置保留。未知或已修改的版本文件保留，避免误删。
4. 设置 → 应用与版本：检查更新 → 下载并安装 → 重启并更新。也可稍后正常关闭并重开。安装完成与切换版本是两个独立步骤；旧版本不在后台被覆盖。
5. `.github/workflows/windows.yml` 将 update ZIP、NSIS EXE、managed/portable ZIP 随 Release 发布。更新客户端只取固定仓库 Release asset；尚未发布的新包不会被客户端发现。代码未签名，GitHub digest只验证资产一致性。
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
