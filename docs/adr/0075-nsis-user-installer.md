# ADR0075：NSIS 当前用户 EXE 安装器

状态：接受，2026-12-01；用户报告MSI无法安装，明确指定NSIS。取代ADR0072的MSI实现选择，不改版本目录与恢复协议。不把隔离MSI测试通过当作真实用户可安装。

| 阶段 | 决策与落点 |
|---|---|
| 功能 | Windows x64中文安装/升级/卸载EXE，当前用户权限，开始菜单与程序卸载入口；数据保留 |
| 选型 | NSIS3.13官方便携ZIP锁SHA256，仅在build/_deps解压，不安装工具链到系统 |
| 架构 | NSIS只编排；原生更新器拥有payload校验、不可变目录、原子状态、进程空闲检查、受限清理 |
| 模块 | resources/installer/banapig.nsi拥有界面；scripts/build-installer.ps1拥有构建；prepare_nsis.py拥有锁定下载；test-managed-install.ps1拥有隔离真安装 |
| 协议 | EXE /S /D=<absolute>；HKCU独立产品键；config/install-proof.ini沿用GUID证明；更新器增加--stage-root root source version hash，仍调用同一stage事务 |
| 接口 | 安装welcome/directory/install/finish；静默返回非零失败；升级保留active/previous，只设置pending；未知目录/所有者拒绝，运行中不强杀 |
| 安全 | RequestExecutionLevel user，HKCU only；safeTree拒绝reparse，安装只发布校验后版本；卸载仅删除通过manifest的版本和明确拥有的启动器/快捷方式，保留数据、未知文件和服务；不递归删除整个安装目录 |

NSIS编译器来源https://sourceforge.net/projects/nsis/files/NSIS%203/3.13/nsis-3.13.zip/download，SHA256 ba63dffc4410ee89193e1cb5a41989991bd77c61068da17e3156d136b7b0b3d8。发布工作流改生成installer.exe与sha256，MSI不再生成；已冻结0.1.0既有附件不覆盖，新NSIS安装器可作为额外附件发布。原MSI用户需自行卸载旧包再安装，不增加兼容代码。

验收：NSIS实际编译、独立测试产品静默安装/重复安装/运行中拒绝/未知目录拒绝/GUI启动/安装更新负载/卸载/未知文件及数据保留；发布工具单测、actionlint和远程Windows执行按实记。
