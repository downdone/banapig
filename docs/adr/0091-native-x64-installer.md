# ADR0091：原生x64安装器迁移

状态：接受并已实现，2026-12-04；隔离安装全链与旧NSIS迁移通过，真人向导及干净机未验。按用户要求取代ADR0075的NSIS工具选择，保留原受管版本、恢复、数据和权限边界。冻结版本不重做。

| 阶段 | 决策与落点 |
|---|---|
| 功能 | Windows x64当前用户安装、修复、升级和卸载；中文向导、安装位置、快捷方式、自启/关联选择、默认保留数据及静默部署 |
| 选型 | Inno Setup 7.1.1官方x64工具包，SetupArchitecture=x64；工具仅以官方PORTABLE模式展开到build/_deps。WiX/MSIX改变部署所有权过多，第三方NSIS stub增加供应链负担，不采用 |
| 架构 | Inno只负责向导和明确安装入口；既有BanapigUpdater继续拥有空闲检查、manifest校验、不可变版本暂存与受限清理；应用无界面命令继续拥有自启/协议和数据事务 |
| 模块 | resources/installer内独立Inno脚本及共享参数；prepare_inno.py固定工具链，build-installer.ps1生成新安装器；旧NSIS只作为兼容验收夹具保留，不进入新版本分发 |
| 协议 | 继续config/install-proof.ini，但新Inno使用独立固定产品GUID；迁移只接受同产品旧GUID或新GUID，升级提交时轮换，失败保留重试路径。ARP沿用同一Banapig键，只有一个卸载入口；Inno卸载元数据在config/uninstaller，不占受管payload清单 |
| 接口 | 原--check-root/--stage-root/--cleanup-root及--installer-options/--installer-clear-data不变；Inno采用原生静默参数，构建元数据携带kind和卸载相对路径，测试按元数据选调用协议，禁止猜后缀 |
| 安全 | PrivilegesRequired=lowest、HKCU only、不安装服务、不启用代理、不强杀、不递归删安装根。未知/reparse/运行中拒绝；保留旧卸载器于隔离legacy位置，不能让旧卸载入口在新树继续生效；子进程阶段/退出码写日志，失败不得伪成功 |

快捷方式默认桌面/开始菜单开，自启/关联新装默认关；修复保持当前原生值，显式选择高于保存值。完成页可启动，静默绝不启动。删除数据需独立确认，静默仅明确标志可选，仍走现有归属/恢复/实例/服务保护。

Inno不自动跟踪或删除payload和根启动器；安装暂存先验证，卸载先检查与处理应用拥有的入口，再由外置helper清理已验证版本。仅成功后清理已知启动器/自身卸载元数据/快捷方式/产品键；失败保留证明和恢复所需文件。空目录可移除，未知文件保留。

验收要求：实际PE Machine=AMD64的安装/卸载程序；新装、重复修复、旧NSIS→Inno、运行中拒绝、非法目录、选项继承/显式覆盖、数据默认保留/明确删除、外部入口保留、占用失败及重试。TestProduct使用隔离注册表和快捷方式，不能把静默链路推导为真人向导/干净机资格。

来源：[官方SetupArchitecture](https://jrsoftware.org/inno-setup/documentation/topic_setup_setuparchitecture.htm)、[官方稳定工具包](https://github.com/jrsoftware/issrc/releases/tag/is-7_1_1)、[官方便携模式](https://jrsoftware.org/inno-setup/documentation/topic_technotes.htm)。工具包SHA-256由dependencies.lock维护，不在多处复制。

隔离验收完成协议追加：原生卸载启动器返回后，其克隆进程仍可能短暂持有维护互斥并清理自身。测试在发起下一项独立维护前须有界等待互斥对象消失（上限10秒），不能以固定睡眠或关闭生产互斥绕过。真实同时安装/卸载仍应立即拒绝；等待超时保留首失败与原生日志。

## CA25 完成页闭环补充（先设计）

定义：完成页显示实际版本、全新/更新或修复、已选择的桌面/开始菜单/自启/链接入口摘要；提供固定官方本版Release链接。全新安装启动默认勾选，更新/修复默认不勾选，但用户可主动选择；静默模式绝不启动或打开网页。选型/架构/模块继续复用Inno原生FinishedLabel、RunList与既有稳定根启动器，不另造应用设置或运行事务。协议无生产持久格式变化，启动/查看更新仅完成页显式用户动作；绑定编译期版本和固定仓库HTTPS。TestProduct不启动应用或打开网页；不为测试新增生产持久格式。安全：失败不显示成功页；不新增服务/代理/提权，不让测试启动真实GUI，不接受任意浏览地址或任意报告路径。验收新装/修复启动默认值、未选入口不误报、静默零启动、原维护与迁移保护；截图和实际向导资格单独记录。

完成页正文先按原生字体/可用宽度AdjustHeight测量，再移动RunList并归还剩余预算；不得只改Caption而保留一段文字的固定高度。TestProduct保留同一摘要及选择控件，但动作映射到无界面--version，不打开真实GUI或浏览器。

2026-12-04 IN26追加：用户明确要求继续NSIS，本ADR的生产工具选型由安装更新合同IN26用户修订取代；已发布0.1.9/0.1.10 Inno资产不重做，只作为历史/迁移输入保留。应用负载仍x64，NSIS官方外壳x86；不得将SetRegView 64冒称64位安装器。
