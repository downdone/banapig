# ADR0087：明确选择的数据清理只删除已知、锁定的应用文件

2026-12-03，G02c实施前设计。扩展ADR0078的摘要绑定及句柄删除机制，不授权通用递归删除。默认卸载仍保留全部数据。

| 阶段 | 决定 |
|---|---|
| 功能 | 卸载可以明确选择删除配置、订阅、凭据、日志和缓存；默认不选。备份、自定义数据位置及未知文件保留。存在未完成代理恢复或权限服务时，返回应用先处理 |
| 选型 | 复用QtCore无界面安装命令与Windows句柄删除；不使用NSIS递归目录删除、PowerShell递归删除或另一份恢复逻辑 |
| 架构 | app/ApplicationDataCleanup拥有固定应用数据格式的白名单和意图；platform/windows/VerifiedRemoval拥有共享文件/祖先句柄及摘要验证，旧版本回收和数据清理复用；InstallerCommand组合固定路径、实例锁和服务观察 |
| 模块 | 每模块独立文件；PayloadRemoval只保留负载清单/完整性裁决，句柄原语先抽取到VerifiedRemoval，随后DataRemoval承接已知文件批次。UI只由卸载选项页拥有明确删除选择 |
| 协议 | --installer-clear-data [--check]不接收数据路径。程序根从自身已验负载推导；数据根固定当前用户GenericDataLocation/Banapig，TestProduct固定安装根的installer-data兄弟目录。config/data-removal.json schema1先于删除，含固定数据根与明确删除意图，不记录配置正文；失败保留以供重试 |
| 接口 | 预检必须检查根/祖先无reparse、instance锁、恢复目录无待恢复文件、权限服务未安装及目录扫描数量上限。已知路径计划绑定尺寸/SHA；平台锁全部祖先和目标后再次验证、检查最终守卫，再按句柄删除。没有通用路径输入或递归删除入口 |
| 安全 | 未知文件不进入计划，备份不进入计划；对硬链接、路径替换、恢复标记和未知服务状态保守拒绝。意图未完成时普通启动拒绝进入运行；卸载可重新执行。测试只在隔离数据根，绝不删除宿主应用数据 |

已知格式来自ProfileStore、WireGuardStore、CoreUpdate、GeoData、Diagnostics及TrafficLedgerStore的现行合同：根索引/账本、UUID版本布局、24位provider缓存名、64位内核缓存目录、固定Geo名与日志轮换。只删除匹配已知布局的文件；不把整棵profiles或用户备份目录当可递归删除的单元。先完整计划再做任何删除，错误返回中文处理路径；不能宣称可恢复已明确删除的数据。

原生验收：已知配置删除且未知/备份保留；恢复记录和占用实例在首次删除前阻断；硬链接/reparse及改变后的摘要拒绝；部分失败留下意图可重试；默认/静默卸载保留、显式选择才删除。完整原生系统资格仍按实际结果登记。

发布前格式收口：新清理记录改为config/data-removal.dat，由storage/InstallerJournal拥有固定BANAPIG-CLEAR-1标记及规范Base64 UTF-8路径；原生配置字节不会进入记录。安装入口记录同属该模块，BANAPIG-INSTALL-1加before/desired两组0–3位掩码。16KiB读取上限、完整字段/尾部检查、精确预期路径；旧本地候选JSON只在存储边界转换，双记录并存保留并拒绝。启动保护检查.dat及旧.json；此决定替代本ADR设计表的原JSON写入方式，删除和恢复安全边界不变。
