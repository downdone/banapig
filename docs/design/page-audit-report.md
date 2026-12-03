# 逐页审计报告（已完成，2026-11-29）

> 状态：reference；背景/专项材料，不单独新增当前约束。当前任务与主题归属见[文档入口](../README.md)。

2026-11-28。范围：**所有界面**，包括导航页与隐藏的对话框/浮层/编辑器；每页从 7 维审计：
UI、UX、布局、颜色、功能、信息、**必要性（necessity）**。每页审计后由独立 agent 复核，
复核可驳回/修正；下表只记录"复核后仍成立"的结论。

## 一、页面清单

### A. 导航页（13）
| # | 页面 | 视图 |
|---|---|---|
| 1 | 运行（代理） | Home |
| 2 | 节点 | ProxyNodes |
| 3 | 代理配置 | ProxyProfiles |
| 4 | 连接 | ProxyConnections |
| 5 | 网站测试 | ProxyTests |
| 6 | 代理日志 | ProxyLogs |
| 7 | 隧道运行 | Tunnel |
| 8 | Peer | TunnelPeers |
| 9 | 隧道配置 | TunnelProfiles |
| 10 | 隧道日志 | TunnelLogs |
| 11 | 总览 | Overview |
| 12 | 设置 | Settings |
| 13 | 规则 | Rules |

### B. 隐藏界面（对话框/浮层/编辑器，26）
导入 ImportDialog、下载策略 DownloadPolicyEditor、DNS DnsDialog、网站目标 WebsiteTargetsDialog、
GeoDataDialog、规则覆盖层 RuleOverlayDialog、策略组 ProviderPolicyDialog、代理链 ProxyChainDialog、
代理绕过 ProxyBypassDialog、ProviderDefinitionDialog、代理编辑器 ProxyEditorDialog、YamlFormEditor、
NodeLinksEditor、TunDialog、备份 BackupDialog、本地备份 LocalBackupDialog、远程备份 RemoteBackupDialog、
内核更新 CoreUpdateDialog、应用更新 AppUpdateDialog、协议 ProtocolSettingsDialog、快捷键 HotkeysDialog、
连接详情 ConnectionDetailsDialog、出口诊断 OutboundDialog、任务 TaskDialog、配置变更 ProfileChangesDialog、
连接列 ConnectionColumnsPopup、节点筛选 NodeFilterPopup、分组选择 GroupPickerPopup、详情抽屉 DetailsDrawer、
任务工作区 TaskWorkspace（容器）。

> 另需审计：影子配置页（旧 `view:profiles`）、Data 空槽是否为死界面。

## 二、方法

1. 每页 1 个审计 agent（7 维、file:line 证据、3–6 条 finding、严重度/影响/建议）；
2. 每页 1 个复核 agent（核对证据、驳回夸大、修 severity）；
3. 批次 ≤5 页（并发上限），逐批入库；
4. 全部完成后做跨页汇总（重复/冲突/缺失/一致性）→ 优化方案 → 方案复核 → 分批实施。

## 三、进度

| 批次 | 单元 | 状态 |
|---|---|---|
| 1 | 运行、节点、代理配置、连接、网站测试 | ✅ 审计+复核 |
| 2 | 代理日志、隧道运行、Peer、隧道配置、隧道日志 | ✅ 审计+复核 |
| 3 | 总览、设置、规则、ImportDialog、DnsDialog(+ProviderDefinition) | ✅ 审计+复核 |
| 4 | 备份/更新/协议/快捷键/连接详情/出口诊断/任务/配置变更 | ⏳ |
| 5 | 其余对话框/编辑器/浮层 + 影子页/Data 空槽 | ⏳ |
| 6 | 跨页汇总 + 优化方案 + 方案复核 | ⏳ |

## 四、复核后成立的主要问题（按严重度）

### 高（必须修）

1. **总览破坏只读契约**：问题卡"重试"直接 `startCore()/disconnectWireGuard()`，且两张卡的纯导航按钮被同一 idle 门禁用（`MainWindowWorkspaces.cpp:535-543,662-663`）；ADR 0063/plan §10.2 与 plan §四.3 自相矛盾，需先统一文档。
2. **总览 840×560 / 120% 可能溢出**：状态卡横排无断点、状态文字无 Elide、横滚关闭；整页扫描未覆盖 90–120% 与 Overview（`MainWindowWorkspaces.cpp:439-440,480-499`）。
3. **代理错误串到总览代理卡**：`lastError` 是全局的，任意失败操作都会显示在代理卡；同一原因会同时出现在两张卡（`LinkProjection.cpp:30-41`、`AppController.cpp:62/226`）。
4. **节点页测速/取消难发现**：页内无测速/取消按钮，取消藏在"更多›测速操作"两层菜单，进行中无页内状态（`MainWindowProxy.cpp:48-50,129,167`）。
5. **节点切换失败无归因**：busy 时点击直接 return，无灰化/tooltip/状态条（`MainWindowState.cpp:290`、`AppController.cpp:191-203`）。
6. **代理配置页 QSS 选择器静默失效**：8 个 objectName 改名后无 QSS 规则（`ProxyProfilesPage.cpp:55-118`、`ShadowrocketStyleSheet.cpp:20-253`），门禁只做单向检查。
7. **配置页整表重建丢焦点**：每次 `profilesChanged` 无条件 `beginResetModel` + 每行 `new`，输入/选择状态丢失（`ProfileCardList.cpp:163,261-267`）。
8. **隧道配置同样整表重建**：T1/T2 复核确认，细节同 7。
9. **连接页三个动作控件构建即隐藏**：`detailsButton_/copyButton_/closeButton_` 永远不可见；断开只能右键/详情（`ProxyConnectionsPage.cpp:149-158`），单测却固定了"不可见"。
10. **连接页暂停空态 CTA 失效**："刷新"只拉 proxyGroups，不刷新连接；暂停时 refreshConnections 直接 return（`ProxyConnectionsPage.cpp:346,357`、`AppControllerLiveViews.cpp:270-271`）。
11. **日志页级别下拉语义混淆**：级别同时承担来源/订阅/视图，隧道页任何具体级别都会过滤掉全部 wireguard 行；清空清全局并让两页同时刷新（`LogPanel.cpp:61-62,178-184`、`Diagnostics.cpp:37-43`）。
12. **日志页两个工作区动作/状态完全复制**：导出、目录、暂停、回到最新、清空在两实例重复；导出含 app/error 行但页面不显示（`LogPanel.cpp:51-137`）。
13. **规则页无产品级入口**：只能设置搜索/启动页/冒烟到达；与 RuleOverlayDialog 双编辑面各持 expected；内核实际规则视图在对话框无对应物（`MainWindowData.cpp:116-137`、`RuleOverlayDialog.cpp:45-95`）。
14. **设置页 11 行孤儿编辑器**：30 个 settingRow 中 11 个不在任何任务页、19 个可达；隐藏控件仍存在双份事实（`MainWindowSettings.cpp`）。
15. **设置即时项失败无回滚**：忙碌/失败时控件不恢复、失败后不刷新，违背 ADR 0044（`MainWindowSettings.cpp:79-81`、`FeedbackSync.cpp:23-24`）。

### 中（应修）

- 总览流量横轴按样本索引而非时间，两序列时间窗可差 12.5 倍；图例缓存颜色不随主题重取（`OverviewTrafficPanel.cpp:104-108,169-171`）。
- 总览"导入配置"在隧道卡也打开订阅导入对话框，`.conf` 只能靠内容探测（`MainWindowWorkspaces.cpp:492-498`）。
- 设置页搜索命中目录行却不滚动/高亮；目录切换无可访问名（`MainWindowSettings.cpp:285-289`、`SettingRow.h`）。
- 规则对话框表单只支持 7/14 种规则类型；类型列 135/145px 截断；error 属性无 QSS；限额无已用计数（`RuleOverlayDialog.cpp:45-153`）。
- 导入对话框：同一对话框两种呈现（模态 vs 任务内嵌）、标题三套、WireGuard 导入绕过预览（`ImportDialog.cpp:45-110`、`AppControllerProfiles.cpp:95-104`）。
- DNS 对话框：撤销无确认、保存结果按布尔归属、失败原因不落页（`DnsDialog.cpp:57-107`）。
- 隧道运行页：空态/错误与总览重复、状态色与失败同色、系统路由只读展示缺失（`MainWindowWireGuard.cpp:253-271,362-365`）。
- Peer 页：空态死路、缺公钥/Endpoint（域数据需扩）、"迁移未完成"占位（`MainWindowWorkspaces.cpp:299-305,380-386`）。
- 隧道配置页：非主流程落点、空态无 Primary、行内"检查更新"恒禁用（`TunnelProfilesPage.cpp:29-56`、`ProfileCardWidget.cpp:203`）。
- 网站测试页：内联快照被挤在单列宽、被拒原因不落页、空闲汇总与"还没有配置"矛盾（`WebsiteTestsPage.cpp:114-118,160-188`）。

### 必要性结论（复核后）

- **规则页**：必要性 3/5；不能直接删——F-U40-21"内核实际规则"唯一承载面；应先决定"升级为唯一编辑器"或"迁走只读视图后退役"。
- **两个日志页**：必要性 2/5（功能清单登记为单一容器 `data:logs`）；但拆页是 ADR/plan 决策，合并属设计变更，须先改契约。
- **总览**：必要性 4/5（默认落地 + Data 退役后唯一流量视图）；缺"独有的合并摘要"。
- **Peer / 隧道配置**：必要性 4/5（ADR 0063 强制独立页；当前是"迁移未完成"而非多余）。
- **隐藏界面**：待批次 4/5 结论。

## 五、待办

1. 批次 4/5 审计所有隐藏对话框（含 Necessity：该不该存在、是否该合并/信息该挪走）。
2. 跨页汇总（重复/冲突/缺失/一致性）→ 优化方案（每条含改动、理由、影响面、验收、批次）。
3. 方案独立复核 → 分批实施（每批复核）→ 系统复核。
## 六、批次 4：备份与更新界面（复核后）

| 页面 | 主要成立问题 |
|---|---|
| 备份对话框 | ① 临时恢复页与声明页同名 objectName 会撞 mount 键（high）；② 远程下载完成只存信号、session 状态无路径副本（medium）；③ 本地列表忙碌时无文本/全局进度；④ 嵌套滚动 + 240/360 硬上限；⑤ `backupSelection` 无 QSS 规则；⑥ 设置页 4 个备份按钮行不在任何任务页（不可达的死入口） |
| 远程备份 | ① 下载完成回调以 `isVisible()` 为交付条件，内嵌切页后恢复预览静默丢失；② 刷新失败按规格应"保留旧行+过期标记"，实现会清空；③ "最近修改"列填的是文件名，时间无本地化；④ 零行空表无空态；⑤ 可访问名被内部驼峰名覆盖；⑥ 设置行 currentValue 为空 |
| 内核更新 | ① TUN 不兼容未禁用主按钮，恢复指引误导（high）；② 无容器标识/状态矩阵（结构性盲区）；③ 当前版本/路径信息分散、措辞三套；④ a11y 名称缺失；⑤ 历史表 112px 仅约 2–3 行；⑥ hint 无错误语义色 |
| 应用更新 | ① "关于"与"更新"两窗重复版本/入口，F28 容器映射对不上（high）；② 5 个常驻按钮 4 个初始禁用；③ 失败后"打开候选包"不再恢复，仅能重下（high，随 lightweight 模式不同）；④ 候选与 release 只在内存，完全退出后不可寻回；⑤ 按钮不随 busy/readOnly/exiting 同步；⑥ 布局死 resize、按钮等分拉宽 |

**必要性**：备份/远程备份/内核更新/应用更新均为登记能力（F23–F28），必要性 3–4/5；问题是**形态与入口**（重复窗、隐藏行、不可达入口），不是删除。

## 七、批次 5：本地备份/协议/快捷键/连接详情（复核后）

| 页面 | 主要成立问题 |
|---|---|
| 本地备份 | ① 计划状态缺失、失败无归因（high）；② 首开引导不足：保存静默禁用、空表无空态/动作（high 上限）；③ 状态提示无错误语义色、损坏行"需检查"无原因；④ 列宽策略与同族不一致、时间列冗余；⑤ 备份三件套视觉语法不统一；⑥ 快照浏览唯一入口（必要性 4/5） |
| 协议设置 | ① 冲突即双键禁用且不显示占用方，违反 F31.4/G19（high）；② 写入结果 OperationId 归属丢失，无关操作可提前复位 saving_；③ 强制嵌入导致既有尺寸/结构失效、Close 与返回语义重复；④ 状态行无错误语义、不显示写入目标；⑤ 主操作无 Primary/默认按钮 |
| 快捷键 | ① 任一冲突整组回滚、无逐行归因（high）；② 录制到非法组合无覆盖；③ 缺少显式清除入口与行内可访问名；④ 失败/成功无视觉区分、无逐行错误状态；⑤ 双表单列宽不一致 + 双层滚动；⑥ 设置目录行不映射注册状态（必要性保留） |
| 连接详情 | ① 与 DetailsDrawer 契约相反的 QDialog 包装、独立窗口入口被永久隐藏、19 字段骨架重复（high）；② 620×510 尺寸与 350 抽屉复用不匹配（840×560 双层滚动，high）；③ 断开后回执与"已回读"自相矛盾；④ 回执串台/不按 OperationId 过滤；⑤ 19 个复制按钮、状态行无主题语义；⑥ 抽屉时间未本地化、与本机时间轴不可对照 |

**必要性**：本地备份/协议/快捷键/连接详情均有唯一承载能力，保留；问题是包装（QDialog vs Drawer）、入口（隐藏控件）与信息层级。

## 八、批次 6–7：诊断/任务/策略/编辑器/隧道与目标（复核后）

| 页面 | 主要成立问题 |
|---|---|
| 出口诊断 | ① 单项重测会先 `cancel()` 清空全部结果，且清空前无提示；② 证据快照自动关闭时机与结果清空同分支；③ IP 页无结果时仍显示伪造占位；④ 失败无语义色、无 Primary/默认按钮；⑤ 与网站测试页同容器、服务数据不同源（必要性 3/5） |
| 任务容器 | ① 子任务 pending 时关闭/Esc 静默被吞；② 960 宽度字面量、嵌入后尺寸不受控；③ taskFeedback 无样式/无 a11y、位置在面板之上；④ 任务工作区未登记容器/状态矩阵（三条验收：pending 静默、宽度、反馈样式） |
| 策略组 | ① 后台操作回执不按 OperationId 过滤，60s 自动刷新期可锁死（high）；② 中文 UA/自定义主机/静默变灰；③ 标题与归属不符、ResetRole 按钮 |
| 代理链 | ① 列表只有名字，无搜索/状态列（high）；② 保存只比较 dialers，不校验 candidate/active（high）；③ 读取失败无重试；④ 空态/错误态/样式缺口 |
| 配置变更 | ① 关闭/Esc 在应用中被静默吞、begin 拒绝不带 operationId；② 失败文案位置与矩阵不符；③ 反馈位置与骨架相反；④ 丢失选择缺语义色（必要性 4/5） |
| 代理绕过 | ① 非法文本仍启用保存（low）；② 冲突文案承诺与重开即弃稿矛盾；③ 恢复默认无确认/撤销；④ 设置页该行是孤儿行（不可达） |
| 代理编辑器 | ① reset 清空 proxyEdits 但留下指向空节点的 dialers，保存必失败（high）；② 过滤另一页签不可见且无计数；③ 固定像素/双滚动；④ hint 无错误色；⑤ tooltip 只构造时计算 |
| TunDialog | ① 内核未就绪时点击静默空转（high）；② 回执不按 OperationId 归属；③ 关闭不随 waiting 禁用、错误在折叠区外；④ 两个 Primary、MTU 无单位、双滚动；⑤ 与 WireGuard 面板清理入口重复 |
| 网站目标 | ① 保存不比较初始值、不接 busy 门控，保留旧会话且落盘（high）；② 错误合并成一句、无行级提示；③ 上移/下移无 objectName/禁用态；④ 图标/名称可编辑但 id 不可见；⑤ 整表替换无确认（必要性 3/5） |

**必要性**：均为登记能力（F19/F20/F25/F29/F32/F33 等）的唯一承载面，必要性 3–4/5；问题集中在**回执归属、静默拒绝、重复入口、信息层级**，不是删除。

## 九、批次 8–9：浮层/抽屉/策略/影子页/空槽（复核后）

| 页面 | 主要成立问题 |
|---|---|
| GeoDataDialog | ① 回执不按 OperationId 归属，120s 下载期易被无关结果顶替（high）；② 导入无清单/确认，整目录替换；③ 运行版本状态不可比对、来源仅在 tooltip；④ 关闭后写事务继续跑、无取消；⑤ 表格未走 styleTable |
| NodeLinksEditor | ① 继承独立窗时代 70–110DIP 高度上限，在嵌入/弹窗中浪费高度；② pending 时取消被静默吞；③ 预览未命名/无空态；④ 失败 hint 无错误色；⑤ 上限仅失败时可见 |
| ConnectionColumnsPopup | ① 页脚按钮可见文案缺失；② 目标列降为 9pt；③ 描边对比度 1.29–1.35:1（暗色）；④ "恢复默认顺序"是唯一清排序入口；⑤ 固定 480 高与页脚预算紧 |
| NodeFilterPopup | ① 空态"清除筛选"是死动作（high）；② 无重置、失效值静默回落（high）；③ 标签/单位缺失；④ 240 字面量、同表面底色；⑤ 复选框命中区/a11y |
| GroupPickerPopup | ① 空态底部空白 26–31DIP；② 无 Esc/焦点归还/外点关闭（与同族不一致）；③ 组名 Elide 无 tooltip；④ 圆角/内距字面量、描边 1.29:1；⑤ 换组入口与标题按钮重复 |
| DetailsDrawer | ① 350/16/46 魔法几何，side 模式在 1092 断点附近压页面；② 连接详情内容用对话框塞进抽屉；③ side 模式旁边页面仍可点、抽屉不刷新；④ 快照过期不刷新；⑤ 键名/分隔线无像素断言 |
| DownloadPolicyEditor | ① 端口默认 0 被夹成 1，域名/IP/端口无提示（medium）；② 宿主把无效统一归因 UA；③ dirty 不含 policy；④ 滚轮无焦点保护；⑤ 三处宿主无分组标题 |
| 影子配置页 | ① 与两个新配置页重复但保留独特能力（排序/批量更新/高级新增）；② 所有导入/拖放/首页 + 仍落影子页；③ 页面级回执缺失；④ 菜单/计数分叉；⑤ 提示无错误语义 |
| Data 空槽 | ① 不可达空页占视图号；② 死分支/旧映射；③ 功能映射仍指向已退役 data:* 容器（门禁假绿）；④ 无说明面板（不可达）；⑤ 冒烟清单含空槽 |
| YamlFormEditor | ① 未声明滚动所有权；② 错误反馈只在底部；③ 数值字段规则不全；④ 来源/覆盖标签缺解释；⑤ 模式切换与 a11y |

## 十、跨页共性（汇总去重）

1. **反馈/回执归属**：至少 12 个界面不按 OperationId 认领结果（Tun、Geo、Protocol、Policy、连接详情、DNS、备份、网站目标…），根因是 `finish()` 广播 + 对话框只判 ok/message。
2. **静默拒绝/空转**：任务关闭、节点切换、Tun 未就绪、规则校验、设置即时项失败、日志级别——共同缺少"为什么没生效"的可见归因。
3. **重复入口/容器**：规则页 vs 覆盖层；两个日志页；关于 vs 更新；备份 4 个隐藏行；设置 11 个孤儿编辑器；连接详情 QDialog vs Drawer；影子配置页；分组/筛选弹层壳重复。
4. **信息层级/单位/语义色**：MTU 无单位、端口无标签、错误 hint 无 error 语义色、名称与归属不一致（"配置"/"WireGuard"三套叫法）。
5. **布局/滚动/尺寸**：编辑器硬尺寸 + TaskWorkspace 二次滚动；总览/Peer/抽屉未覆盖 840×560 与 120%；浮层字面量尺寸。
6. **可恢复性**：出口结果、更新候选、远端下载路径、备份计划状态、协议占用方——丢失后不可寻回。
7. **可访问性**：初始焦点、Enter/Esc、可通过键盘触发的隐藏动作、名称/描述缺失。
8. **测试/门禁盲区**：新页面缺像素/几何断言；状态矩阵与功能映射仍指向退役容器；容器绑定对空占位假绿。


## 收口（2026-11-29）

批次 4–9 均已完成审计+复核；优化方案 P1–P6 已实施并进入系统复核。剩余开放项见
`page-optimization-plan.md` §十九 与 `verification-report.md` 最终验收节。
