# 界面状态矩阵

本文是"每个容器在每种状态下是什么样"的**唯一清单**。`scripts/check_ui_states.py` 校验它的完整性：每个容器一行、每行十格、每格要么给出标记选择器，要么写明不适用理由。

## 十态定义

| 状态 | 含义 | 典型标记选择器 |
|---|---|---|
| `empty-none` | 没有对象（未导入配置、未启动内核） | `emptyState` / `homeSetupHint` |
| `empty-filter` | 有对象但筛选/搜索无结果 | `emptyMatch` |
| `loading` | 加载中（骨架屏或占位） | `rulesSkeleton` / `skeletonBlock` |
| `content` | 有内容 | 列表/表格本体 |
| `failed` | 操作失败且有可见原因 | `operationAlarm` / `connectionFeedback` |
| `cancelled` | 用户取消或任务被冻结 | `taskFeedback` |
| `unavailable` | 服务/权限未就绪（TUN 服务未装、只读保护） | `restorePrerequisite` / `tunServiceDetails` |
| `stale` | 数据过期（候选版本、上次成功时间过久） | `profileVersionConfirmation` |
| `dirty` | 有未保存草稿 | `settingsDraftHint` / `proxyEditScope` |
| `disabled` | 控件被禁用（忙碌/只读/无权限） | `statusResolve` 之外的禁用态 |

六态审计映射：`empty-none`+`empty-filter`+`content` → 空/成功；`loading` → 加载；`failed` → 失败；`cancelled` → 取消；`unavailable` → 无权限；`stale`/`dirty`/`disabled` 是界面特有的补充态。

## 矩阵

格值写法：`impl:<选择器>` 表示该状态有可见标记；`N/A:<理由>` 表示该容器不存在这个状态。`N/A:待评审` 记入待办，不计覆盖。

| 容器 | empty-none | empty-filter | loading | content | failed | cancelled | unavailable | stale | dirty | disabled |
|---|---|---|---|---|---|---|---|---|---|---|
| `view:home` | impl:homeNodeEmptySpace | N/A:首页无筛选 | N/A:首页无异步加载 | impl:homeCurrentNode | impl:homeControlHint | N/A:首页无取消 | impl:homeSetupHint | impl:homeTakeoverStatus | N/A:首页无草稿 | impl:homeControlValue |
| `view:overview` | N/A:总览恒有内容 | N/A:总览无筛选 | N/A:总览无加载 | impl:overviewProxyStatus | N/A:总览无失败态 | N/A:总览无取消 | N/A:总览无权限态 | impl:overviewTunnelStatus | N/A:总览无草稿 | N/A:总览只读展示 |
| `view:profiles` | impl:profileCollectionHeading | N/A:该容器没有独立的无匹配标记 | N/A:列表无加载态 | impl:profileList | impl:profileSubmitHint | N/A:列表无取消 | impl:profileImportField | impl:providerApplyCandidate | N/A:列表无草稿 | impl:profileUseAction |
| `view:rules` | impl:rulesRuntimeEmpty | N/A:该容器没有独立的无匹配标记 | impl:rulesSkeleton | impl:rulesProfiles | impl:newRuleError | N/A:规则无取消 | impl:rulesRuntimeEmpty | N/A:规则无过期态 | impl:customRulesEditor | impl:newRuleTarget |
| `view:data` | N/A:数据页恒有面板 | N/A:该容器没有独立的无匹配标记 | impl:skeletonBlock | impl:dataPanels | impl:closeAllConnections | impl:taskFeedback | N/A:数据页无权限态 | N/A:数据页无过期态 | N/A:数据页无草稿 | impl:logLevelFilter |
| `view:settings` | N/A:设置恒有内容 | N/A:该容器没有独立的无匹配标记 | N/A:设置无加载态 | impl:settingsCanvas | N/A:设置页的失败在状态栏呈现 | N/A:设置无取消 | N/A:该行禁用态由设置页统一处理 | N/A:设置无过期态 | impl:settingsDraftHint | impl:applySettings |
| `view:tunnel` | impl:workspaceTunnelEmpty | N/A:隧道无筛选 | impl:tunnelWorkspaceToggle | impl:workspaceTunnelStatus | impl:wireGuardNotice | impl:wireGuardImportStatus | impl:tunnelWorkspaceAction | N/A:隧道无过期态 | impl:wireGuardNotice | impl:tunnelWorkspaceToggle |
| `data:traffic` | N/A:流量页无空态 | N/A:流量无筛选 | impl:skeletonBlock | impl:trafficPanel | N/A:流量无失败态 | N/A:流量无取消 | N/A:流量无权限态 | N/A:流量无过期态 | N/A:流量无草稿 | N/A:流量只读展示 |
| `data:connections` | impl:logEmptyState | N/A:该容器没有独立的无匹配标记 | N/A:连接无加载态 | impl:connectionDetails | impl:closeAllConnections | N/A:连接无取消 | N/A:连接无权限态 | N/A:连接无过期态 | N/A:连接无草稿 | impl:closeSelectedConnection |
| `data:tests` | impl:websiteCard | N/A:测试无筛选 | impl:websiteDelay | impl:websiteExplanation | impl:websiteExplanation | impl:copyWebsiteResult | N/A:测试无权限态 | impl:websiteDelay | N/A:测试无草稿 | impl:removeWebsiteTarget |
| `data:logs` | impl:logSearch | N/A:日志无筛选 | N/A:日志无加载态 | impl:dataPanels | N/A:日志无失败态 | N/A:日志无取消 | N/A:日志无权限态 | N/A:日志无过期态 | N/A:日志无草稿 | impl:logLevelFilter |
| `settings:startup` | N/A:设置任务复用设置页 | N/A:同左 | N/A:同左 | impl:startupPage | N/A:同左 | N/A:同左 | N/A:同左 | N/A:同左 | impl:settingsDraftHint | impl:silentStart |
| `settings:network` | N/A:设置任务复用设置页 | N/A:同左 | N/A:同左 | impl:mixedPort | N/A:同左 | N/A:同左 | N/A:同左 | N/A:同左 | impl:settingsDraftHint | impl:mixedPort |
| `settings:engine` | N/A:设置任务复用设置页 | N/A:同左 | N/A:同左 | impl:coreLogLevel | N/A:同左 | N/A:同左 | impl:manageTunService | N/A:同左 | impl:settingsDraftHint | impl:coreLogLevel |
| `settings:tools` | N/A:设置任务复用设置页 | N/A:同左 | N/A:同左 | impl:configureHotkeys | N/A:同左 | N/A:同左 | N/A:同左 | N/A:同左 | impl:settingsDraftHint | impl:configureHotkeys |
| `settings:backup` | impl:localBackupHint | N/A:同左 | N/A:同左 | impl:localBackupDialog | impl:remoteBackupHint | N/A:同左 | impl:restorePrerequisite | N/A:同左 | impl:settingsDraftHint | impl:restoreLocalBackup |
| `settings:tun` | N/A:设置任务复用设置页 | N/A:同左 | N/A:同左 | impl:tunServiceDetails | impl:retryTunCleanup | N/A:同左 | impl:manageTunService | N/A:同左 | impl:tunEnabledDraft | impl:tunStrictRoute |
| `settings:about` | N/A:设置任务复用设置页 | N/A:同左 | N/A:同左 | impl:aboutTask | N/A:同左 | N/A:同左 | N/A:同左 | impl:appUpdateDialog | N/A:同左 | N/A:只读展示 |
| `settings:hotkeys` | impl:hotkeyScroll | N/A:同左 | N/A:同左 | impl:hotkeyScroll | impl:newRuleError | N/A:同左 | N/A:同左 | N/A:同左 | impl:settingsDraftHint | impl:hotkeyScroll |
| `profile:source` | N/A:任务页无空态 | N/A:任务页无筛选 | N/A:任务页无加载态 | impl:profileEditSource | impl:profileEditName | N/A:任务页无取消 | N/A:任务页无权限态 | impl:profileAutoUpdate | impl:profileEditName | impl:profileUpdateHours |
| `profile:versions` | N/A:任务页无空态 | N/A:任务页无筛选 | N/A:任务页无加载态 | impl:profileChangesDialog | impl:versionChangesDetails | N/A:任务页无取消 | N/A:任务页无权限态 | impl:reloadComparedVersion | N/A:任务页无草稿 | impl:profilePolicyDialog |
| `profile:nodes` | N/A:任务页无空态 | N/A:该容器没有独立的无匹配标记 | N/A:任务页无加载态 | impl:proxyEditorTabs | impl:proxyEntryFeedback | N/A:任务页无取消 | N/A:任务页无权限态 | impl:proxyReadStatus | impl:proxyEditScope | impl:addProxyEntry |
| `profile:rules` | N/A:任务页无空态 | N/A:该容器没有独立的无匹配标记 | N/A:任务页无加载态 | impl:ruleBuilder | impl:newRuleError | N/A:任务页无取消 | N/A:任务页无权限态 | N/A:规则任务无过期态 | impl:ruleBuilder | impl:removeRuleProvider |
| `profile:dns` | N/A:任务页无空态 | N/A:任务页无筛选 | N/A:任务页无加载态 | impl:dnsViews | impl:dnsQueryResult | N/A:任务页无取消 | N/A:任务页无权限态 | impl:effectiveDnsPreview | N/A:任务页无草稿 | impl:retryDnsSource |
| `profile:chain` | N/A:任务页无空态 | N/A:任务页无筛选 | N/A:任务页无加载态 | impl:proxyChainDialog | N/A:拨号链无失败态 | N/A:任务页无取消 | N/A:任务页无权限态 | N/A:拨号链无过期态 | N/A:任务页无草稿 | impl:proxyChainDialog |
| `profile:providers` | N/A:任务页无空态 | N/A:任务页无筛选 | N/A:任务页无加载态 | impl:providersTable | impl:providerVersion | N/A:任务页无取消 | N/A:任务页无权限态 | impl:providerVersion | N/A:任务页无草稿 | impl:refreshAllProviders |
| `profile:compatibility` | N/A:任务页无空态 | N/A:任务页无筛选 | N/A:任务页无加载态 | impl:compatibilityReport | impl:compatibilityReport | N/A:任务页无取消 | N/A:任务页无权限态 | N/A:兼容性无过期态 | N/A:任务页无草稿 | N/A:只读报告 |
| `proxy:run` | impl:workspaceTunnelEmpty | N/A:工作区无筛选 | impl:overviewProxyStatus | impl:overviewProxyProfile | impl:overviewProxyRoute | N/A:工作区无取消 | impl:overviewProxyRoute | N/A:工作区无过期态 | N/A:工作区无草稿 | impl:overviewProxyStatus |
| `proxy:members` | N/A:成员页恒有内容 | N/A:成员页由总览呈现，无独立空匹配标记 | N/A:成员页无加载态 | impl:workspaceMembers | impl:workspaceMembers | N/A:成员页无取消 | N/A:成员页无权限态 | impl:workspaceMembers | N/A:成员页无草稿 | impl:workspaceMembers |
| `tunnel:run` | impl:workspaceTunnelEmpty | N/A:隧道无筛选 | impl:workspaceTunnelPage | impl:workspaceTunnelStatus | impl:wireGuardNotice | impl:wireGuardImportStatus | impl:tunnelWorkspaceAction | N/A:隧道无过期态 | N/A:隧道无草稿 | impl:workspaceTunnelPage |
| `tunnel:members` | N/A:成员页恒有内容 | N/A:隧道无筛选 | N/A:成员页无加载态 | impl:workspaceTunnelPeers | impl:workspaceTunnelStatus | N/A:成员页无取消 | N/A:成员页无权限态 | impl:workspaceTunnelPeerDetails | N/A:成员页无草稿 | impl:workspaceTunnelPeers |
| `tray:menu` | N/A:托盘菜单恒有内容 | N/A:托盘无筛选 | N/A:托盘无加载态 | impl:trayStatusHeader | N/A:托盘无失败态 | N/A:托盘无取消 | impl:trayTunSwitch | N/A:托盘无过期态 | N/A:托盘无草稿 | impl:trayProxyMaster |

## 门禁的边界

`check_ui_states.py` 只验证**引用完整性**：容器行齐全、十格合法、`impl:` 的选择器真实存在。
它无法判断"这个选择器是否真的代表该状态"——那是评审的事。因此新增格值时仍需读一遍对应代码，
不能只靠门禁通过。

## 维护方式

- 新增容器必须在本文加一行，否则 `check_ui_states.py` 失败。
- 标记选择器必须在 `src/ui` 里真实存在（门禁会验证），否则按拼写错误处理。
- `N/A:待评审` 仅用于尚未定案的格，计入待办、不计入覆盖；评审后必须给出确定结论。