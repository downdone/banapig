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
