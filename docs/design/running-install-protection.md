# 应用运行中安装/覆盖的防护设计

状态：现行实现合同（2026-12-12），实际验收见验证报告。范围：NSIS 安装、受管更新、便携覆盖、TUN/WireGuard 服务与 launcher；不改业务逻辑、不引入管理员权限。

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
- **拒绝处理**：候选名匹配但 `OpenProcess` 或路径解析被拒时，原则上停止。仅当 SCM 确认该 PID 是注册的独立 TUN 服务，且可解析的注册镜像位于安装根之外时，排除该服务。读取配置受服务 ACL 限制时，读取系统保存的服务 ImagePath。非候选系统进程拒绝 → 跳过，不能因此让安装必然失败（实测系统进程拒绝率约 42%）。
- 路径比较钉死为 `GetFinalPathNameByHandleW`（打开进程/文件句柄取 final path），处理大小写、8.3、符号链接；root 由 `safeTree` 拒绝链接。
- 从扫描进程自身回溯 PPID，排除当前维护进程及其祖先，避免把卸载数据命令通过的 Launcher 当成另一个实例。

### 3.2 根 gate 与安装临界区

NSIS 的安装 Section 在线程内持有按根目录计算的 Windows 互斥锁，名称由随包 updater 输出，已有 InstallerMutex 继续约束同产品向导和卸载。Section 开始取得互斥锁后再判断安装证明和占用，成功完成后释放，异常结束由系统释放。应用 Launcher 在版本提升与创建进程的临界区使用同一互斥锁，转发给已运行 GUI 前也检查此锁。成功创建进程即释放。待退出更新的 staged 发布也通过同一 gate。同版本修复沿用 `-1` 保留、`0` 关闭、`1` 开启的现有启动项协议。

### 3.3 安装写入与恢复

安装器取得根锁后写入已校验的安装证明，使首次中断能沿原路径重试。随包 updater 的安装操作在替换两个引导程序之前重查运行占用。引导程序先复制到同目录带唯一名的临时文件，准备好原文件副本，再以原子重命名替换。第二个替换失败时复原第一个，原活动 payload 和配置不参与替换。版本文件能完整校验后驻留于不可变目录，根引导程序就绪后才发布 pending。失败前已校验的未引用目录可供同版本重试并由现有清理处理。

安装器参数通过随包 updater 调用指定版本的无界面入口，复用版本校验、固定参数和原归属检查。正常 Launcher 没有绕过根锁的选项。卸载检查继续保留服务归属校验，安装只查本根的镜像。数据清理由其原有安装器命令和所有权合同保护。新 launcher 受 gate 约束。升级来自旧 launcher 时，由互斥内的两次进程检查和原子替换拒绝被占用的可执行文件。

### 3.6 便携包

- 便携 README 明示：覆盖/解压前必须完全退出；第三方解压器不检查互斥，无法完全阻止。
- 便携包没有安装器写事务，应用的会话锁不能约束第三方解压器。

### 3.7 错误与可诊断性

固定错误：
- `app-running`：`Exit Banapig from the tray before installing or updating.`（中英）
- `maintenance-busy`：`Another install or update is in progress for this installation.`
- `service-present`（仅卸载）：`Remove the Banapig TUN service in Settings before uninstalling.`
- `lock-unavailable`：`Cannot secure the installation root; close other installers and retry.`
失败原因由现有安装器维护输出承接，只输出固定诊断文案。

## 4. 测试

| 用例 | 方法 | 期望 |
|---|---|---|
| root launcher 运行 | 启动 `root/Banapig.exe` 但不启动 GUI（夹具） | 安装拒绝 `app-running` |
| updater 运行 | 启动 `root/BanapigUpdater.exe --help` 或夹具 | 拒绝 |
| GUI 运行 | 现有 | 拒绝 |
| 安装中途启动 | gate 持有后尝试 `launch` | launcher 拒绝 `maintenance-busy` |
| 复制前竞态 | 预备完成后、替换前启动旧版夹具 | 不发布新 pending，原活动版保留 |
| 根锁中断 | 在隔离进程持有根锁时停止该持锁进程 | launcher 125；锁释放后恢复 |
| 原子替换 | 注入 MoveFileEx 失败 | 旧 launcher 保留，安装失败 |
| 服务已注册 | `--check-app`（安装） | 不因服务失败 |
| 服务已注册 | `--check-uninstall` | 拒绝 `service-present` |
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
