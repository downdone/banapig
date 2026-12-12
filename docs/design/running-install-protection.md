# 应用运行中安装/覆盖的防护设计

状态：设计（2026-12-12）。范围：NSIS 安装、受管更新、便携覆盖、TUN/WireGuard 服务与 launcher；不改业务逻辑、不引入管理员权限。

## 1. 问题与目标

**问题**：当前 `--check-root` 只检测 `root/versions/**/Banapig.exe`（`BootstrapProcess.cpp:16`），根 launcher `root/Banapig.exe`、`root/BanapigUpdater.exe`、安装临界区（check 与 copy 之间）和便携覆盖都没有闭环；服务检查被复用到安装路径，提示却写“卸载”。

**目标**（按优先级）：
1. 运行中的任何本安装根进程都不能被覆盖；安装器要么等待退出，要么明确失败。
2. 安装期间根目录进入维护态，launcher/应用不得启动，消除 TOCTOU。
3. 受管更新继续使用“新版本目录 + 退出后切换”，不覆盖运行版本。
4. 服务（Program Files 下的 TUN/WireGuard）不被安装器误覆盖；安装/卸载提示分开。
5. 便携包尽力而为：应用持锁、README 明示；不承诺约束第三方解压器。
6. 不新增管理员权限；失败可重试、可诊断。

## 2. 第一性原理与不变量

- **I1 单写者**：同一安装根同时只有一个安装/更新写事务。
- **I2 不覆盖运行镜像**：镜像路径位于 root 下的进程存在时，禁止替换 root 内任何可执行文件。
- **I3 维护态排斥启动**：写事务持有 gate 时，launcher 不启动新 GUI；已运行 GUI 必须由用户退出。
- **I4 失败关闭**：无法确认空闲/无法获取锁时，安装失败而不是继续。
- **I5 服务边界**：安装器不写 Program Files 服务目录；服务更新必须由应用在关闭 TUN/WG 后显式执行。

## 3. 设计

### 3.1 进程检测：从“versions 下的 Banapig.exe”扩到“root 下任意镜像”

- 枚举进程（Toolhelp `CreateToolhelp32Snapshot`），先用 `PROCESSENTRY32.szExeFile` 做**候选名过滤**：`Banapig.exe`、`BanapigUpdater.exe`，以及 root 下已知可执行文件名清单；不对系统进程逐个 `OpenProcess`。
- 仅对候选进程用 `QueryFullProcessImageNameW` 取路径；`canonical(image)` 位于 `canonical(root)` 下即运行中；覆盖 root launcher、root updater、`versions/<v>/Banapig.exe`、未来 root 级 exe。
- **拒绝处理**：候选名匹配但 `OpenProcess`/路径解析被拒（权限/保护进程）→ 失败关闭（I4）；非候选系统进程拒绝 → 跳过，不能因此让安装必然失败（实测系统进程拒绝率约 42%）。
- 路径比较钉死为 `GetFinalPathNameByHandleW`（打开进程/文件句柄取 final path），处理大小写、8.3、符号链接；root 由 `safeTree` 拒绝链接。
- 扫描排除统一见 §3.3.1：从扫描进程自身回溯 PPID 祖先前缀；不在本小节另立“安装器 PID 祖先”规则。

### 3.2 根 gate：安装期互斥 + 启动检查

- **gate 名由 updater 输出，NSIS 不复制哈希**：新增 `BanapigUpdater.exe --gate-name <root>`，复用 `Lock` 的 `kind`/哈希推导，
  打印 `Local\Banapig.Maintenance.<hash>`；NSIS 只取回字符串，事件名固定为 `<name>.Stop` 与 `<name>.Ready`。
- **事件归属**：NSIS 在 `CreateProcessW` 之前用 manual-reset、初始未置位创建 `<name>.Ready/.Stop`；助手只 `OpenEvent`，不创建。`--gate-name` 只计算名字、不构造 `Lock`（否则先占一次 gate）。
- **助手**：`BanapigUpdater.exe --gate-hold <root> <installer-pid>` 内部 `Lock(root,L"Maintenance",0)`，然后 `SetEvent(<name>.Ready)`，
  同时等待 `<name>.Stop` 与父进程句柄（`OpenProcess(SYNCHRONIZE, installer-pid)`）。**不能等 stdin**（NSIS Exec 子进程无 stdin）。
- **NSIS 启动/探活**：用 `System::Call CreateProcessW` 启动 `$PLUGINSDIR\bootstrap\BanapigUpdater.exe`（新装 root 下无 updater；
  root 版会被扫描判运行中），保存 `hProcess`；`WaitForSingleObject(<name>.Ready, timeout)` 就绪，`WaitForSingleObject(hProcess,0)`
  探活。**不要用 `OpenMutex`+`Wait` 探测**——那会抢走互斥再关闭，留下 abandoned。结束/失败时 `SetEvent(<name>.Stop)`，有界等待 `hProcess`（如 10s）；超时 `TerminateProcess` 兜底（abandoned 已被 `Lock` 视为取得）。
- 助手在 **Section 开始**（不是 `.onInit`，避免向导全程锁死应用）启动；助手未 Ready 或 gate 获取失败即安装失败。
- **键推导单一来源**：抽出 `lockName(root, kind)`（lexical + 逐字符 lower + FNV1a，与 `Native.h` 的 `Lock` 完全一致），`--gate-name`、`--gate-hold` 助手、launcher 三处共用；不得各自计算。`Maintenance` 与 Session/Update 只差 kind，不改旧键。
- launcher 启动前用 `Lock(root, L"Maintenance", 0)` 尝试；**拿不到且不是合法 token 的 installer 命令**才返回 125；合法 token 的 installer 命令继续（见下）。
- 应用内 staging 继续用 `Lock(root, L"Update")`，不阻塞安装器进程扫描；安装器在启动前完成扫描。
- **安装器自调用例外（解决自锁）**：安装器写入 `root/config/installer-token`（随机、ACL 继承、用后删除），调用
  `root/Banapig.exe --installer-options <opts> --maintenance-token <token>`。launcher 解析并**剥离** `--maintenance-token`，只用于本进程 gate 校验；
  校验通过后把原始 `--installer-options <opts>` 转给 `versions/<v>/Banapig.exe`，因此 `runInstallerCommand` 的 argc 不变。其他任何调用仍拒绝。
- 死锁规避：安装器先启动 gate 助手，再扫描；launcher 只尝试 gate，不等待安装器；安装器不无限等待 GUI。

### 3.3 安装器时序（NSIS + updater）

1. 解析/校验 root；先删除上次崩溃残留的 `root/config/installer-token`（存在则移入备份或删除，不能 `CREATE_NEW` 卡死）。
2. 取 `--gate-name` 并启动 `--gate-hold` 助手，等 Ready；失败 → “另一个安装/更新正在进行”。
3. **扫描 root 进程**；有 → 提示“请从托盘完全退出 Banapig 后重试”，Stop 助手，失败。
4. 二次校验 root 与 gate 仍持有。
5. `--stage-root` 构建新版本目录（现有逻辑，版本目录不可变）。
6. **在 stage 之后、CopyFiles 之前**由 NSIS 再调一次 `--check-app <root>`（明确固定位置）；有进程则调用
   `--discard-pending <root> <version>` 回滚（显式 root，避免从 PLUGINSDIR 取自身目录）；先校验 state：
   `version` 必须等于 pending 且不等于 active/trial/previous，否则拒绝；删除走 `removeVerifiedPayload`，不得删活动目录。
   步骤 7/8/9 任一失败也必须执行同一回滚。
7. 复制 launcher/updater 采用**原子替换**：先写 `Banapig.exe.new`/`BanapigUpdater.exe.new`，再用
   `MoveFileExW(MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)` 替换；失败保留旧文件并报错，不能半覆盖。
8. 写 `install-proof.ini`/HKCU/快捷方式。
9. 写一次性 token，调 root `Banapig.exe --installer-options <opts> --maintenance-token <token>`；launcher 剥离 token 后转发。
   **失败也删除 token**；不得保留可放行的陈旧 token。
10. 删除 token、`SetEvent(<name>.Stop)`、等待 gate 助手退出、安装器退出。

**卸载清数据**：`Banapig.exe --installer-clear-data` 由安装器启动；`checkIdle` 按 §3.3.1 从扫描进程自身回溯祖先，不能用“安装器 PID 的祖先链”代替（root launcher 不在那条链上）。

### 3.3.1 扫描排除与候选名单

- 扫描从**扫描进程自身**沿 PPID 向上回溯取祖先前缀，排除该前缀（含中间 root launcher）；同时排除 `BANAPIG_INSTALLER_PID`。
  不能只排除安装器 PID 的祖先链——`checkIdle` 跑在 `versions` 子进程里，中间的 root launcher 不在其祖先链上。
- 候选名单复用 `VersionReferences` 的 root 可执行清单（`versionReferences.cpp:16`），加 `BanapigUpdater.exe`；对候选逐个取路径。
- 候选被拒（权限/保护进程）→ fail-closed；非候选系统进程拒绝 → 跳过。
- `launch()` 的转发路径必须使用**GUI-only** 的 `running()`（只认 `versions/**/Banapig.exe`），不得把 root updater 当 GUI 转发。

### 3.4 launcher / 应用启动

- `BootstrapProcess::launch` 顺序固定为：**先做转发检查**（已有 GUI 则转发，不取 gate）→ 取 `Lock(root,L"Maintenance",0)`
  → 持 gate 跨 `CreateProcessW` 返回 → 释放；拿不到 gate 显示“维护中”，返回 125，不启动 GUI。
- 这样既不会在“释放 gate 与 CreateProcessW 之间”被安装器抢入，也不会让第二实例因 gate 一直持到 GUI 退出而无法转发。
- 已运行 GUI 不受 gate 影响；安装器扫描到它并拒绝，由用户退出。
- 应用内更新 `restartAfter` 在旧进程退出后启动 launcher；launcher 正常拿 gate（安装器已退出）。

### 3.5 服务边界与提示

- 拆分检查并**同步 NSIS/UpdaterMain 接口**：
  - 新增 `--check-app <root>`（只查 root 进程）与 `--check-uninstall <root>`（root 进程 + TUN 服务注册/路径），均显式接收 root；
    安装/修复用 `--check-app "$INSTDIR"`，卸载用 `--check-uninstall "$INSTDIR"`（`banapig.nsi:257`）。
  - `UpdaterMain.cpp:6/:18` 的 maintenance 分支按新签名解析；从 PLUGINSDIR 调用时 root 仍由参数传入，不能取自身目录。
- 安装/升级不再因 Program Files 的 TUN 服务被 “before uninstalling” 文案误拦；卸载仍要求先移除服务。
- 应用内更新/启用 TUN 前增加预检：若服务已存在且版本/哈希不符，提示“先在设置中移除服务”，不静默覆盖。
- 安装器永远不写 `%ProgramFiles%\BanapigTun`；服务二进制只由 TUN 安装流程（UAC）更新。

### 3.6 便携包

- 应用启动时尝试 `Lock(root, L"Portable", 0)`（既有命名互斥）；获取失败仅提示“应用正在运行”，不阻断启动（便携没有写事务，锁是尽力提示）。
- 便携 README 明示：覆盖/解压前必须完全退出；第三方解压器不检查互斥，无法完全阻止。
- 不把便携锁升级为 gate（便携没有安装器写事务）；只做尽力检测。

### 3.7 错误与可诊断性

固定错误：
- `app-running`：`Exit Banapig from the tray before installing or updating.`（中英）
- `maintenance-busy`：`Another install or update is in progress for this installation.`
- `service-present`（仅卸载）：`Remove the Banapig TUN service in Settings before uninstalling.`
- `lock-unavailable`：`Cannot secure the installation root; close other installers and retry.`
token 文件加入 `UninstallCleanup.cpp` 的已知文件清单（gate 助手是进程，不能写入文件清单）；安装器写 `%LOCALAPPDATA%\Banapig\logs\installer.log`（owner=当前用户、上限 1 MiB、轮转 2 份）：时间、root、gate 状态、候选进程（仅路径/PID）、失败原因；不写秘密/完整命令行。

## 4. 测试

| 用例 | 方法 | 期望 |
|---|---|---|
| root launcher 运行 | 启动 `root/Banapig.exe` 但不启动 GUI（夹具） | 安装拒绝 `app-running` |
| updater 运行 | 启动 `root/BanapigUpdater.exe --help` 或夹具 | 拒绝 |
| GUI 运行 | 现有 | 拒绝 |
| 安装中途启动 | gate 持有后尝试 `launch` | launcher 拒绝 `maintenance-busy` |
| token 残留 | `config/installer-token` 预置 | 步骤 1 清理，安装可继续 |
| token 放行 | 无 token/错 token 调 installer-options | 拒绝 |
| gate 就绪 | 助手未 Ready 即扫描 | 安装失败 |
| discard 安全 | active==version 时 discard | 拒绝，不删活动目录 |
| 复制前竞态 | stage 后、CopyFiles 前启动夹具 | `--discard-pending` 回滚，拒绝 |
| gate 助手 | `--gate-hold` 运行/被杀 | launcher 125；助手退出后恢复 |
| 原子替换 | 注入 MoveFileEx 失败 | 旧 launcher 保留，安装失败 |
| 服务已注册 | `--check-app`（安装） | 不因服务失败 |
| 服务已注册 | `--check-uninstall` | 拒绝 `service-present` |
| 便携锁 | 应用运行后解压/启动第二实例 | 提示应用运行中 |
| 候选查询失败 | 注入候选进程路径查询被拒 | 失败关闭 |
| 跨会话 | 另一用户会话安装 | 不在本设计范围（per-user），不承诺 |

## 5. 兼容与回滚

- 旧安装器/launcher 不识别 gate：新安装器仍用进程扫描保护；旧 launcher 不检查 gate，因此升级到新版本时以“扫描 + 原子替换”为准，gate 只约束新 launcher；0.1.20 起完整支持。
- 回滚：删除 gate 获取/启动检查，保留进程扫描扩展；不影响版本目录与更新协议。
- 无新权限、无服务写入、无持久格式变化。

## 6. 验收标准

1. root launcher/updater/GUI 任一运行，安装/覆盖均拒绝且文案正确。
2. gate 持有期间 launcher 不能启动；释放后正常。
3. 复制前二次扫描能挡住“检查后启动”的夹具。
4. 安装不再因 TUN 服务误报卸载文案；卸载仍要求移除服务。
5. 便携运行中第二实例/解压有明确提示（尽力）。
6. 上述测试进入 `managed_install_tests`/`tun_tests`/安装器隔离链。
