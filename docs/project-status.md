# 项目状态

## 进行中：H轮统一整改（含G01/G02实施）

移除设置常规成功条；节点菜单名称固定、详细状态进tooltip，共享菜单合并勾选/图标栏；网站测试移除非指定节点的出口诊断捷径（设置原入口保留），保留测试目标管理并把说明放回控件提示。先记录H节设计再修改，定向验证失败/草稿保留、菜单宽度与点击、网站编辑和诊断原入口。执行队列：H01反馈/菜单/网站/滚轮已通过相关自动检查；H02设置即时生效与确认窗口已通过定向和完整外观回归；H03统一反馈合同及19组最终复验通过；G01安装候选和便携证据复用已实际跑通，R待冻结验收；G02a/b快捷方式、自启/关联、完成页和修复偏好已通过隔离自动验收，G02c可选数据删除及类型化恢复记录已编码、原生与19组最终复验通过，最终NSIS待验。以上共同构成本轮终点，不能只完成设计后结束。

## G轮：分发分级与安装体验梳理

G00已完成分析/设计：便携预览P、安装候选I、发布候选R及发布动作分别验收，规范见[分发工作流](development/codex-workflow.md#分发等级2026-12-03用户修订)；安装逐步选项、默认值、升级/静默/卸载边界见[安装体验方案](design/managed-installation-update.md#安装体验审视与选项方案2026-12-03设计完成待实现)。G01已编码，I/P入口及复用已跑通，R待冻结候选验收。G02a/b快捷方式、自启/协议、完成页及偏好已编码并隔离自动验收，未做向导实际鼠标验收；G02c可选数据删除已编码，最终NSIS待验。阶段证据见验证报告H轮与G02a记录，不能称安装方案全部完成。


## 已完成：F轮并发测速便携预览包

从6073aa1构建独立Banapig-0.1.6-concurrent-probes-portable；39项完整性、12目的地/19单元/TLS/托盘冒烟、ZIP逐文件一致性通过，原版19份冻结文件摘要不变。完整回归首轮128通过/1跳过/1失败，快捷键复测通过并保留FLAKY；不称首轮全绿。实际记录见[验证报告](verification-report.md#f轮便携预览包与分发分级2026-12-03)及同名verification.json，不正式安装或发布。

## 已完成：F轮批量测速并发边界（开发构建）

验收：批量测速不持有前台busy，节点切换提交并回读可与测速并行；取消只终止测速请求，不终止成员选择；配置/内核生命周期变化取消旧测速并拒绝迟到结果。复用GroupDelayTests，删除旧独立队列；十组定向检查82.80秒首轮通过，包含慢测速下成员先完成、取消不中断成员请求、迟到结果丢弃及退出取消。结果见[验证报告](verification-report.md#f轮批量测速并发修复2026-12-03)。不修改宿主代理或覆盖0.1.6冻结包，本轮未生成新的分发包。

## 已完成：E轮控件密度、常驻搜索与可恢复反馈（实际桌面验证遗留）

按用户新增截图统一处理：全局尺寸经语义token和共享控件派生，禁止每页另设一套控件规格；节点搜索常驻，来源维护按字段内容分配宽度并合并重复信息。错误按需要决策、字段修正、可重试、持续告警分流；统一代理接管确认入口并保留底层恢复保护。先设计后实施，执行队列见[全路径E轮](design/banapig-ui-ux-program.md#e轮控件密度与可恢复反馈2026-12-03)。0.1.6本地候选完成构建、默认回归后的失败修复、同包完整性与隔离NSIS验收；首轮125通过/1跳过/4失败及十组相关收口见[验证报告](verification-report.md#e轮最终交付结算2026-12-03)。0.1.5冻结身份不改，Computer Use实际验证继续按用户决定遗留，不改宿主代理或正式安装。

## 已完成：D轮软件整改与0.1.5本地交付（实际桌面验证遗留）

D00–D08的分析、设计、实现与对应自动/原生几何验证已收口：字体强调与工具条轮廓、独立配置任务与草稿守卫、紧凑新建/卡片、规则密度/唯一滚动、来源跨入口及设置恢复均已应用。D09完成默认回归后的失败修复、同源候选与归档；首次失败和具体实测范围保留在[验证报告的D轮结算](verification-report.md#d轮最终交付结算2026-12-03)。产品源码冻结1bb7166，0.1.5源码/便携/managed/更新/NSIS及身份清单已生成，0.1.4冻结包不变。

按2026-12-03用户决定，Computer Use实际明暗/120%/窄窗与编辑任务审视遗留，不阻塞本轮其余交付，也不改记为通过。宿主代理、正式安装、用户源配置未改，不发布远端；真实WG连接继续延期，release_qualified=false。源码归档仍标记complete_distribution_sources=false，不代表第三方对应源码发行资格已满足。

## 已完成：C轮软件范围与0.1.4本地交付

[整改清单C00–C19](development/maturity-hardening-plan.md#c轮用户反馈收敛与banapig配置体验重设计2026-12-02)已完成本轮分析、设计、实现及本机验收。保存节点目录不依赖进程，软件管理内部运行，网站测试一次点击准备/取消；配置卡片B、相对更新时间、工具条、批量/原子排序、就地改名与独立隧道选择均落地。设置已审视批量表单：日常字段平铺，快捷键与条件参数同区展开，保留草稿和搜索定位。完整Windows首轮123通过/1跳过/6失败，修复后六组及影响面复验通过，保留首次失败，不称首轮全绿。最终0.1.4便携/更新/NSIS与实际解压/隔离安装入口通过；产品源码冻结66b7fa0并生成同源源码归档，结算记录见[验证报告](verification-report.md#c轮最终交付结算2026-12-02)。本地候选未发布远端、未替换现有安装，release_qualified=false；用户延期的真实WG连接和其他系统资格仍归M15。

## 已完成：当前订阅、配置卡片与反馈归属

首份有效导入在同一快照设为当前，后续导入不抢占；代理卡片单击/回车切换当前，详情与工具独立，程序恢复选中和Ctrl多选不切换。停机选择不启动内核，运行选择沿既有事务并保留独立候选；运行页承接当前。配置页移除结果行，回执统一到底部。代理/隧道共享卡片取消外置蓝线、采用内部当前标记与细轮廓，图标工具32 DIP、最低网格112 DIP。完整engine、九组未变UI/边界检查及修正后的subscription_cards_ui通过；最终原生入口、包内19单元/12目的地、39文件完整性通过。首轮测试失败及复测范围见[验证报告](verification-report.md)。交付独立预览包dist/Banapig-0.1.3-current-preview.zip，未替换安装版本、未发布远端，WG真实连接仍按用户决定延期。

## 已完成：单行导入、高级弹窗与按钮比例

代理导入恢复为单行，高级使用主窗口拥有的紧凑独立弹窗；移除旧内嵌表单，普通输入/按钮36、图标32、导航44 DIP，同族控件统一规则。新导入默认自动判断下载路径，最多三次有界尝试；修复HTTP200后中断被误归为终止错误的问题，未完成数据不入库。用户真实订阅经自动选择系统代理完成订阅、Geo、校验、激活、HTTP204、停止及退出，宿主代理未变。12组相关检查及4项原生导入验收收口，外观矩阵首轮超时/复测通过明确登记；实际结果见[验证报告](verification-report.md)。本次提供独立便携预览包dist/Banapig-0.1.3-import-preview.zip，未替换已归档的0.1.3安装/更新包，不发布远端。

## 成熟度整改连续推进

已完成本轮软件范围：[执行清单](development/maturity-hardening-plan.md)的M01–M14及B01–B09软件整改与0.1.3本机分发闭环。设置以[最终信息架构](design/settings-information-architecture.md)统一11个一级分区、同族展开和必要二级；共享网络权限服务唯一展示，代理TUN、代理DNS与WireGuard配置职责分开。最终产品源码c95f4aa，默认回归发现的八项缺口经修复及19组定向收口，最终NSIS/便携/managed/更新包、源码归档、资产、实际包内页面及隔离安装通过；具体首轮失败与证据见[验证报告](verification-report.md)。真实订阅软件流程已通过，宿主代理未变。B09八向软件命中及右/左/上实际拖动已验，其余方向未宣称实际拖动。M15仍延期或范围外未验：WG真实连接、干净VM、Win10、72小时和签名；保持F2及Codex代理，不发布远端，release_qualified=false。


## 0.1.2整体成熟度代码审计

已完成：[整体成熟度审计](design/maturity-review-0.1.2-20261201.md)评定为工程化Beta，未扫描到近期VI破坏核心架构；列明20条登记依赖债务、旧规则隐藏工作流、生产未用渲染器/方法候选、资源CI过滤与0.1.2说明缺失、更新/控件尾部缺口。复用同源软件验证并重跑结构门禁；本轮未修改产品行为。


## VI 2.0最终主标与全局图标应用

已完成：F2最终主标、正式VI第14节、40个同族功能Glyph及全部软件/安装器物料已应用；Windows构建、默认回归后的精确快照与收尾定向复验、生产字体原生全页/任务/曲线、最终两种同包冒烟及隔离NSIS安装通过。交付为0.1.2本地安装器/便携包与VI2素材包，身份与首次失败见验证报告；未发布GitHub，release_qualified=false。

## 0.1.1 窗口轮廓、导航节奏与安装入口

已完成软件整改及本地交付：0.1.1标准圆角、56 DIP顶栏与导航留白、默认桌面/开始菜单链接已落实；相关UI/原生/同包NSIS链接创建删除/无控制台探测及数据保留验收通过。当前本地安装器dist/Banapig-0.1.1-windows-x64-installer.exe；云端构建发布另外进行中，未记作通过；首次失败和最终摘要见验证报告。

## NSIS EXE 安装器与 Release 自动 Windows 构建

已完成实现、本地验收与分发：NSIS中文EXE已上传0.1.0发布，6个新附件摘要核对通过，原MSI及侧车已撤下；9项定向、21发布工具测试、actionlint和真实隔离安装/更新/卸载/运行拒绝/数据保留通过。release.published自动Windows构建已上线。云端46560193115曾因无控制台版本探测超时失败；0.1.1已修复并通过真实反例验收；未改0.1.0冻结标签，安装器修订源码f3b308a，详见验证报告。

## Banapig 0.1.0：品牌清理、界面修复与独立发布

已完成：源码冻结于150e0dc，远程已切换downdone/banapig，v0.1.0软件预发布已公开，14个附件的大小/SHA256和标签提交已回读核对。轻圆角窗口、卡片/图标/托盘、全新身份与安装更新验收见验证报告；不维护旧仓库，不迁移旧品牌数据；release_qualified=false。

## 全局 VI 线条与轮廓

已完成：VI第11节统一4/10/16/20圆角、1/1.7/2笔画与光学/派生规则，已应用共享QSS和自绘控件；240张Windows原生页面/任务/弹层截图审视通过。默认123项中的新增抓图测试误报修正后完整外观及原生补充回归通过，见验证报告。最终包 dist/Banapig-vi-system-preview.zip，包内12目的地/19单元冒烟通过；release_qualified=false。

## 总览品牌视觉与流量曲线

已完成：按 Banapig VI 第10节落实品牌抬头、金黄/莓粉曲线、总速率/方向分级与简洁摘要空态；保留只读状态和所有入口。7组定向、完整外观复测、8张品牌矩阵与最终包内12目的地/19单元冒烟通过。当前UI预览 dist/Banapig-overview-preview.zip；旧配色断言的首次失败与修复、最终哈希见验证报告。未发布在线负载或覆盖旧安装目录，release_qualified=false。

## 安装器与分版本在线更新

已完成实现与软件验收：[安装更新设计](design/managed-installation-update.md)落实根启动器/更新器、独立版本安装、重启切换与启动失败回退、GitHub精确资产更新及当前用户MSI。最终包 dist/Banapig-1.24.0-windows-x64-installer.msi；完整默认回归的两项门禁漂移修正后定向通过，真实ZIP、隔离MSI安装/GUI/新增版本/卸载和数据保留通过，见验证报告。未发布本轮GitHub资产，未签名、未做干净VM/Win10/长期资格；release_qualified=false。

## Banapig 全页面、全动线与窗口外壳循环重构

已完成本轮实现与软件验收：[执行基准](design/banapig-ui-ux-program.md)已落实UI/UX原则、十二目的地与39项任务的必要性/布局/信息/控件/动线裁决；Banapig VI、暖中性页面、共享工作区切换器、规则搜索分流及一体化应用标题栏已接入。默认121项与最后修订的5组定向回归、原生Qt矩阵和同包两种冒烟通过。当前预览 dist/Banapig-ui-ux-preview.zip，素材 dist/Banapig-VI-kit.zip；最终身份、首轮失败及修复见[验证报告](verification-report.md)首节。真实桌面鼠标拖动/边缘缩放/系统菜单因工具激活失败未验，真实网络与VM系统写入按用户要求跳过；release_qualified=false。

## macOS 提醒事项风格修订

已完成（本轮风格修订）：按用户指定的 macOS 提醒事项参考，去掉绿色全局覆盖，落实白色主区、浅灰侧栏、灰色选中、圆形分类图标、分类标题及柔灰分组面。十组相关回归、十二目的地明暗/大字及二级任务原生检查、同包两种冒烟通过；当前包 dist/Banapig-reminders-style-preview.zip，最终身份与中间包作废记录见[验证报告](verification-report.md)首节。视觉偏好仍以用户实际体验为准。

## 全页视觉重设计：瓷白与薄荷

已完成（本轮软件视觉重设计）：按基准第 20 节实现瓷白/薄荷色系、白侧栏、绿色选中与主行动、统一字阶/圆角/页面留白；总览、节点、配置、连接、网站、日志、隧道及设置共享体系，暗色图例与单色站点标志同步适配。十二目的地及二级任务的原生检查、默认回归后的定向修复、最终同包两种冒烟通过，阶段失败和当前包 dist/Banapig-porcelain-mint-preview.zip 身份见[验证报告](verification-report.md)首节。视觉偏好待用户实际体验反馈；真实网络与正式发行资格仍未验。

## 托盘恢复首帧修复

已完成（本轮软件修复）：定位并修复共享 ActionRow 的副标题在归入布局前被显示为临时顶层小窗。全部行内文本/图标创建时绑定行容器；构造期无额外顶层 Show、轻量重建首帧即恢复尺寸的离屏/Windows 原生回归通过。当前包 dist/Banapig-tray-first-frame-preview.zip，同包两种冒烟与失败记录见[验证报告](verification-report.md)首节。

## 托盘与配置显示反馈修复

已完成（本轮软件修复）：托盘双击合并并防止窗口构建重入；共享配置卡自主响应首次显示/缩放，修复隧道卡片被压成竖条；普通主题改为近白背景、中性侧栏和中性选中面。定向回归、同版原生事件/布局场景及两种包内冒烟通过；当前包 dist/Banapig-feedback-fixes-preview.zip，阶段失败与最终身份见[验证报告](verification-report.md)首节。真实网络和正式发行资格仍未验。

## 导航轻量化修订

已完成（本轮软件范围）：按基准第 17 节移除普通入口卡片框与侧标线，保留彩色图标，以浅选中面、胶囊切区和分组留白建立层级。影响面回归、原生明暗/宽窄/折叠/焦点场景及包内两种冒烟通过；当前预览包为 dist/Banapig-airy-navigation-preview.zip。验证身份与一次截图夹具修正见[验证报告](verification-report.md)首节；真实网络及正式发行资格未验。

## 逐页信息架构与视觉优化

已完成（本轮软件范围）：按基准第 15–16 节完成十二目的地的必要性、信息归属、布局与视觉审视并落实优化。保留十个一级目的地，Peer/运行规则作为二级任务；导航改为共享彩色图标卡片，页面使用 iOS 参考配色与统一容器，宽窄窗/折叠/大字、跨页返回和外观刷新均有通过证据。最终预览包为 dist/Banapig-ios-cards-preview.zip；实际回归、原生目检和同包两种冒烟身份见[验证报告](verification-report.md)首节。审美以用户实际体验反馈为准，真实网络与正式发行资格未取得。

## 双链路 UI/UX 接手设计

已完成（本轮软件整改）：按用户七张截图及后续字体/容器反馈，落实基准第 13–14 节和原则 14；总览、运行页、共享多列配置卡、网站/日志按需帮助、菜单单箭头，以及全页和二级任务的字体/容器统一已实现。原生逐页检查、定向回归、打包完整性及同包两种冒烟通过；最终预览包身份与逐页证据见[验证报告](verification-report.md)首节。审美仍待用户体验反馈，不把自动检查等同于用户认可。

前一阶段：已完成（软件范围）：基准逐屏效果及二级任务已按第 12 节对照关闭；总览、版本/归属、未知回读、Peer、日志隔离和跨页返回补齐。Windows 构建、失败修复后的相关回归、最终原生场景与同包两种冒烟均有证据。交付包与未验范围见[验证报告](verification-report.md)最新节。

本轮范围（2026-11-30 用户决定）：重点完成软件实现和隔离/原生界面验证，跳过真实连接与 VM 系统网络写入验收。正式发行资格仍按实际证据登记。

前一阶段的软件切片及本轮截图整改均已交付；本轮实际终点以上方完成项为准。既有切片 1–2 的入口与测试证据、切片 3 的监听事实、切片 4 的连接偏好回执、切片 5 的跨页与快照说明、切片 6 的映射与原生外观验证、切片 7 的预览包和资格检查器均已交付。默认回归首轮四项失败已修正并定向验证，system_test_guard 跳过。证据、限制和包哈希见[验证报告](verification-report.md)。Codex 后续执行采用[专用工作流](development/codex-workflow.md)。人工读屏、真实系统和长期资格仍未验。

2026-11-30 已交付[五页版实施清单](design/dual-link-ui-implementation.md)。路由与冒烟归 UI/发布，失败证据收集归测试基础设施，监听与握手归 core/domain/app，连接偏好回执和设置计时归 app/UI；各项实现待办及关闭反例详见清单。

2026-11-29 已交付逐屏成品规格。设计基准第 8–10 节给出合成数据、总览宽窄窗、13 个目的地与二级任务的动作、回读、失败和返回效果。实现及原生观感仍按同版候选包验收。

已完成[接手设计版 1](design/dual-link-ui-ux-baseline.md)。两工作区与维护任务已有页面归属、状态语义、六条旅程及分片验收。后续接手负责人已核对本批工作树、运行事实、对象身份、跨页返回与候选包；本轮软件退出判据已满足。真实系统和长期资格保持未验，原有结构债务继续可见。

## 整改进行中（样板间）

按[架构优化项清单](design/architecture-optimization-program.md)的层级顺序整改，用户已授权并行切片；每片仍须独立过门禁并在[验证报告](verification-report.md)留痕。

整改资产已提交到 `feature/showroom-overhaul` 分支（整改提交见 `git log`），原分支 `feature/daymark-ui-alignment` 保持在 `f18acad` 未动。新克隆可直接跑全部结构门禁，见验证报告首节。当前进度：L0–L4 完成；L5 完成——内核补丁清单已按真实源码修正，便携包与包内冒烟通过（40 文件、15 条冒烟路由、exit 0），全量回归 99 条登记、98 条执行通过（`system_test_guard` 禁用） G1 完成：35 条 U40 任务全部映射，`RESERVED` 从 21 条降到 6 条。

未验三项（不得视为通过）：原生截图目检、双链路并发资源实测、发布资格（`release_qualified=false`）。

C 项的评估结论：`hotkeys` 不需要类型迁移。它的校验（`parseHotkeys`）本就在 `domain/HotkeyBindings.cpp`，`ProfileStore` 只是调用；与 `connection_view` 不同，后者此前把规则写在存储层、现已迁入类型。因此 C 的"校验归类型自身"对两处设置都已成立，不为此改动持久化结构。

已接线的契约（接线后旧实现删除，不再并存）：

| 契约 | 接线点 | 证据 |
|---|---|---|
| `app/SessionGate.h` | 控制器统一构造点；13 处判断改为 `blocks()`/`skipsProxyRestore()`/`cleanupPending()` | `leasePending()` 直接调用点 13 → 2（度量脚本断言） |
| `domain/CleanupState.h` | 由 `SessionGate::cleanupState()` 消费 | 闸门的清理判定只经枚举 |
| `domain/ConnectionViewPrefs.h` | `Storage::validateConnectionView` 改为转发，旧内联校验删除 | `connection_view_tests` 16 项全部通过 |
| `domain/ErrorCategory.h` | `AppController::finish` 分类后发出 `operationClassified`；状态栏按类别补恢复提示（只进 tooltip，不改可见文案） | `rejectedConfigEmitsErrorCategory` 断言拒绝类配置导入产出 `Rejected` |

未接线部分（按原则 6 登记）：

| 契约 | 现状 | owner | 退出判据 |
|---|---|---|---|
| `ErrorCategory` 的 6 个运行时码值 | 已登记但全仓无生产者：`DOWNLOAD_FAILED`、`BUSY`、`PORT_CONFLICT`、`READ_ONLY`、`CLEANUP_REQUIRED`、`VERSION_CONFLICT` | app | 在对应真实失败点写入 `data["code"]`，并从 `measure-architecture.py` 的 `EXPECTED_UNWIRED_CODES` 逐条删除 |

| 已退役的 UI 用例（4 条） | `profileRenameStaysWithItsDetails`、`profileRenameDraftBlocksObjectSwitch`、`profileTaskReturnPreservesDetailAndExternalNoticeStaysLocal`、`profileContextCommandKeepsOpenedObject` 断言的是**已移除的内联改名界面**（`profileNameEditor`/`profileTaskStack`/`localProfileList`）；现行改名走「来源与维护」任务的 `profileEditName` 表单 | ui | 若要恢复"草稿随对象切换"的保证，需为任务表单补等价交互与用例 |


该债务由机器看守：脚本统计"在 `ErrorCategory.cpp` 之外不出现的已登记码值"，集合与 `EXPECTED_UNWIRED_CODES` 不一致即失败——**接线后不清债务表同样失败**。

## 历史版本记录（归档）

- 历史 **1.23.0** 汇总 U30–U40 界面改动；当前独立版本为上方0.1.4。已分发 [v1.23.0 Windows x64 预发布](https://github.com/downdone/banapig/releases/tag/v1.23.0)，发行资格标记为 `release_qualified=false`。

## 当前任务

**总览与代理页面精修已完成本地实现与验收。** 补足两条链路的运行摘要，修复稀疏页面排版和侧栏折叠入口，拆分代理节点页并精简运行首行，补充项目原则和设计方法。Windows 默认回归、两档原生缩放与便携包解压冒烟通过。 [设计与验收](design/mihomo-wireguard-ui.md#总览与页面定位精修) · [验证结果](verification-report.md#总览与代理页面精修)

**代理与隧道一级工作区已完成本地实现与验收。** 分段导航、独立链路状态点、总览与按链路查看数据已接入 Qt。代理运行页收起系统接管行，入口归「更多」。Windows 默认回归、两档原生截图与便携包解压冒烟通过。 [设计与验收](design/mihomo-wireguard-ui.md#代理与隧道一级工作区) · [验证结果](verification-report.md#代理与隧道一级工作区)

**双内核界面盲审整改已完成本地实现与验收。** 首页和流量按链路分组，配置卡区分选用与运行，完成服务、版本、节点空态、页签和 Peer 表格精修。Windows 默认回归通过，复核两档原生缩放截图并完成便携预览包解压冒烟。 [根因与设计](design/mihomo-wireguard-ui.md#独立盲审整改) · [验证结果](verification-report.md#双内核盲审整改)

**双内核 Qt 界面已完成本地实现、回归和便携预览。** 同一配置列表按类型分流到专属详情，首页独立操作，数据页分开采样，设置支持权限状态与清理确认。完成宽窄两档、150%／200% DPI 原生截图和包内冒烟。系统网络仍待隔离 VM 验收。 [界面设计](design/mihomo-wireguard-ui.md#qt-交付设计) · [验证结果](verification-report.md#双内核-qt-界面交付)

**Windows 双链路已实现并产出本地便携预览，系统级验收待隔离 VM。** 统一导入后按类型打开详情，首页和托盘独立启停，流量页分别显示 WireGuard Peer 和 Mihomo 代理读数。Windows 服务使用固定资产、单一系统路由租约及恢复记录。SDK、Qt 定向回归和解压冒烟通过。真实 Wintun、三路流量、DNS 与故障恢复尚未执行。 [ADR 0059](adr/0059-wireguard-windows-service-scope.md) · [设计与 DoD](design/mihomo-wireguard-dual-engine.md) · [验证结果](verification-report.md#windows-双链路接入与便携预览)

**U42 侧栏折叠与位置稳定性已完成本机验收。** 60 DIP 折叠栏可正常切页，展开宽度连续变化。5 组定向回归、Windows 原生侧栏用例和本地便携包解压冒烟通过。 [设计与验收](design/u40-visual-interaction-design.md#侧栏折叠与位置稳定性) · [实测记录](verification-report.md#u42-侧栏折叠与位置稳定性)

**U41 底栏告警精修已完成本机验收。** 只读保护直接打开原因与数据目录，定向回归 5 组及原生用例 3 条通过。 [设计与验收](design/u40-visual-interaction-design.md#底栏告警精修) · [实测记录](verification-report.md#u41-底栏告警精修)

**1.23.0 Windows x64 预发布已完成。** 云端 Windows 默认回归 61 组通过，真实系统写入 1 组按门禁跳过。八个公开附件已重新下载并核验，下载的便携包通过本机隔离冒烟。 [实测记录](verification-report.md#v1230-windows-x64-预发布)

**U40 导入栏紧凑精修已完成。** 常规窗口的导入栏从 78 DIP 降至约 48 DIP。3 组定向回归、3 条 Windows 原生用例和便携包校验通过。 [设计与验收](design/u40-visual-interaction-design.md#导入栏紧凑精修) · [实测记录](verification-report.md#u40-导入栏紧凑精修)

**U40 导入栏与配置卡按参考图重排已完成。** 4 组定向回归、4 条 Windows 原生用例和便携包校验通过。 [设计与验收](design/u40-visual-interaction-design.md#导入栏与配置卡按图重排) · [实测记录](verification-report.md#u40-导入栏与配置卡按图重排)

**U40 配置页参考稿精修已完成。** 3 组定向回归、4 条 Windows 原生用例和便携包校验通过。 [设计与验收](design/u40-visual-interaction-design.md#配置页参考稿精修) · [实测记录](verification-report.md#u40-配置页参考稿精修)

**U40 侧栏竖排已完成。** 3 组定向回归、3 条 Windows 原生用例和便携包校验通过。 [设计与验收](design/u40-visual-interaction-design.md#侧栏竖排) · [实测记录](verification-report.md#u40-侧栏竖排)

**U40 Daymark 配色、导航与配置卡已实现并完成原生验收。** 8 组定向回归通过，3 组达到组合时限，相关场景拆分复测通过。本地便携包通过校验。 [设计与验收](design/u40-visual-interaction-design.md#daymark-配色导航与测速卡) · [实测记录](verification-report.md#u40-daymark-配色导航与测速卡)

**U40 配置卡精简与文字完整性修整已完成。** 保留名称、URL 与时间，刷新和更多固定在右上角。8 组定向回归、2 条 Windows 原生用例、截图检查和本地便携预览校验通过。 [改动设计](design/u40-visual-interaction-design.md#配置卡片文字完整性) · [实测记录](verification-report.md#u40-配置卡精简与文字完整性)

**U40 配置卡视觉精修已完成。** 名称、来源和时间集中，状态与操作对齐。8 组定向回归、4 条原生用例和便携预览校验通过。 [实施设计](design/u40-visual-interaction-design.md#配置卡片精修) · [实测记录](verification-report.md#u40-配置卡片精修)

**U40 独立盲评问题修整已完成。** 定向回归、Windows 原生 Qt 用例、便携包路由和资源校验通过。 [实施设计](design/u40-visual-interaction-design.md#独立盲评后精修) · [实测记录](verification-report.md#u40-独立盲评后精修)

**U40 原生首轮精修已完成。** 首次接管、批量更新、候选应用与回滚已实现，定向回归、Windows Qt 用例和便携预览包冒烟通过。U40 整体 DoD 仍有导航任务发现、大字号、读屏及实际系统权限待验收。 [原生实施设计](design/u40-visual-interaction-design.md#原生精修实施设计) · [实测记录](verification-report.md#u40-原生首轮精修)

**U40 当前实现复审已完成。** 以现有 Widgets 为精修底稿，优先补齐首次接管的状态语义、批量更新的范围和候选应用的后果。五区导航仍待任务发现验证。[复审结论](design/u40-visual-interaction-design.md#当前-widgets-实现复审) · [实测记录](verification-report.md#u40-当前-widgets-实现复审)

**D04 已完成文档整理和静态验证。** 合并重复入口，更新当前版本及界面路径，将阶段进度和旧版交互说明集中归档。验收见[验证报告](verification-report.md#d04-文档整理)。

## 后续验收

- 复杂配置编辑的内容密度、完整键盘路径与原生读屏仍需人工复核。
- 受控 Windows 10/11 的代理/PAC、TUN/驱动/路由/DNS、强杀恢复、登录、Explorer 重启、休眠和干净部署仍待验收。
- 跨账户迁移、公网凭据服务、72 小时稳定性、完整资源预算和第三方对应源码仍待验收。完整门禁见[发布验收](release-readiness.md)，各平台的已验范围见[兼容矩阵](compatibility-matrix.md)。
- macOS arm64 开发预览的阶段记录见[历史状态](archive/project-status-history.md#已完成历史)。平台能力以兼容矩阵为准。

已实现范围见[总体架构](architecture.md)、[交互契约](ui-interactions.md)及[需求映射](requirements-traceability.md)。历史阶段进展在[历次实施记录](archive/project-status-history.md)。

## 性能债务（已登记，未实现）

| 项 | 现状 | 影响 | 计划 |
|---|---|---|---|
| `release_gate.py` 的 `performance` 检查 | **无生产者**：没有任何工件能通过 `qualification_summary` 满足 `private_mib_p95 ≤ 55` 等判据 | 发布资格永远 block | `docs/design/performance-audit-plan.md` 的 A4 |
| `release_gate.py` 的 `comparison` 检查 | 同上，`same_core_config_os`/`cold_start_measured` 无产出 | 无法证明"融合更省" | 同方案 `fusion.*` 三项 |
| 运行时探针 | `runtime_probes.implemented=false` | 只有静态基线 | 同方案 A1–A3 |
