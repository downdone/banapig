# 当前验证报告

## 2026-12-15 按钮常规字重 readiness16

Windows 原生外观定向测试 6/6（含初始化及清理），四套主题断言主按钮、按下、禁用、次按钮及轻量按钮的实际字体为 Normal。浅色首页截图确认导入隧道文字已减重。选择器和令牌检查通过。便携包校验见 build/portable16.log，未重跑全量及其他平台。

## 2026-12-15 按钮统一与 readiness15

首次编译发现备份编辑器基类指针无法调用专用方法，改由 TaskFooter 识别唯一提交动作后重建成功。Windows MinGW 定向 CTest 12/12 通过（build/buttons15-tests.log）。原生测试 6/6（含初始化及清理），四套主题验证按钮填充、文字、按下、禁用与分级切换。实看浅色首页的导入隧道已为蓝底白字，深色配置的主按钮为浅蓝底深色字，箭头同色。便携包 11 入口、18 单元、40 文件通过。未逐一人工操作全部弹窗，未跑全量和其他平台，待视觉签收。

## 2026-12-15 暖中性 VI 与 readiness14

Windows MinGW 定向 CTest 9/9 通过。原生截图覆盖浅深色，抽查浅色首页、深色设置与空首页，符合 15.1 的内容面与选中层级。便携包冒烟 11 个入口、18 个单元，完整性检查 40 文件通过。部署工具缺少 catalogs.json，应用与 qtbase 中文通过内嵌资源加载。未重跑全量或其他平台，待人工签收，未发布。

## 2026-12-14 桌面 VI 与 readiness13

首次回归暴露浅色悬停明度差不足及旧固定色值断言。统一选中、动作文字与菜单指示色，浅色悬停明度差从 0.86 调至 2.91。新增配色检查与按下状态样例。最终 Windows MinGW Open 10 项定向检查通过，包括四套外观各 21 对颜色。Windows 原生运行 populated pages、品牌导航、交互轮廓 3 个用例通过，原生与离屏截图在本地对照页分别标注。便携包冒烟覆盖 11 个目的地、18 个单元，40 个文件验证通过。ZIP SHA-256 为 `69e6ad9b7124f3a4a05b5292b9ae0b94d17e4817cd88beb4592e0ebb36278ccc`。未执行全量回归、人工签收或公开发布。

## 2026-12-14 空态与 readiness10

首页与运行规则复用居中空态，活动连接不再提示导入，空配置集合隐藏批量工具。首轮测试暴露了旧空态断言及侧栏流量未响应语言切换，修复后 flat_workspace_tests、ui_components、connection_view_tests、appearance_tests 均通过。Windows 便携包覆盖 11 个目的地、18 个单元和 40 个文件，ZIP SHA-256 为 `7116b0378a5d5f1c579cf9905de7c0de5dc8f4a74ecbc84c4978540dc9204c3c`。未执行全套回归，待人工签收。

## 2026-12-14 退役旧总览与清理历史资产

清理前检查点为 `ddef877`。旧页面已从导航移除，但测试仍直接构造旧视图，冒烟清单也把它列作独立目标。现在历史键只验证兼容跳转，访问检查、流量和节点测速分别通过网站测试、侧栏、首页验证。修正已删除开关的确认次数、重复进入首页的焦点预期和旧流量文案断言。

正式 VI、运行资源及发布截图保留。历史标志探索稿和专用脚本可从检查点恢复。此次源码变更不沿用 readiness7 的打包或稳定性结论。

Windows MinGW Open 构建成功。首次针对性回归的 9 项中，修复后 8 项通过，外观测试剩余旧流量键高亮预期错误。更正后最终 34 项全部通过（含外观、冒烟、翻译、架构、容器绑定、样式、文档和发布工具），合计 42 项。正式品牌 14 项校验通过。未运行全套回归及原生视觉验收。readiness8 便携包冒烟检查覆盖 11 个目的地和 18 个功能单元，40 个文件验证通过，ZIP SHA-256 为 `c8676a15f24119e32737837e28a9e916b200b3177f4e813a603eb15ca123ce7a`。

## 2026-12-14 设置按需创建与 readiness7

readiness5 启动探针显示首次构造设置页时私有内存增加约 8 MiB。改为保留路由槽，首次访问设置或配置预览时创建，独立同步设置，避免重置节点配置。readiness6 的默认回归发现配置预览未能触发，以及 3 个测试提前读取未创建控件。修正入口和断言后重新打包。旧版长测由执行者主动终止，不能计入当前程序证据。

readiness7 Windows mingw-open 全量严格回归 153 项，152 通过、1 项 system_test_guard 受控跳过、0 失败。Windows 原生首页、设置、配置卡片等 5 项通过。NSIS 隔离流程、便携包 40 文件、TLS 与测试程序哈希校验通过。500 节点下分别采样 610 秒。GUI 和托盘私有内存 P95 为 51.64、30.39 MiB，GUI 相比 readiness5 减少 8.22 MiB。托盘平均 CPU 0.0041%。GUI 后四分之一样本平均值仍比前四分之一高 2.77 MiB，短测不能证明长期无增长。

证据见 build/rc7-full.log、build/rc7-native.xml、build/rc7-pack.log、build/rc7-readiness.json。正式资格未通过，无新标签或公开版本。

## 2026-12-14 稳定性人工验收

用户确认已验证稳定性，本轮人工验收通过，无需重复人工验证。用户未指定实测时长或二进制版本。readiness5 的独立自动采样仍在运行，正式打包脚本按同版 72 小时报告单独判定。

## 2026-12-14 清理版 readiness5

删除 4 个无调用接口 trafficLedgerReady、addKeyValue、minimumWidthForMetadata、remapAnchor 及对应声明和过期注释。生产源码 45008 → 44983 行，控制器头文件 531 → 529 行。实施队列移除重复历史，保留原始报告和 ADR，核对 Windows 签名与附件验证顺序。旧版 6 个解包目录与 ZIP 逐字节一致，删除被策略拦截，未计入清理量。

Windows mingw-open 完整构建通过，严格回归同轮 152 通过、1 受控跳过，无失败。原生 5 项通过，审视双开窄窗、配置、设置截图。便携包清单与 TLS、NSIS 隔离安装流程通过。日志见 build/rc-clean-tests.log、build/rc-clean-native.xml、build/rc-clean-pack.log。仅本地预览，未发布。

500 节点 GUI 与托盘分别测量 610 秒，各 42 个样本。GUI 私有内存 P95 59.86 MiB，超过预算 4.86 MiB，末四分之一平均值比首四分之一高 4.75 MiB。托盘 P95 31.35 MiB，平均 CPU 0.0031%。测量与回归并行，不能据此归因于代码删除。新程序单独启动 72 小时托盘采样，旧包证据不混用。完整缺项见 build/rc-clean-readiness.json。

## 2026-12-14 1.0 发布资格审计

Windows mingw-open 构建成功。首次运行 153 项，通过 147 项，失败 5 项，受控系统代理检查跳过。失败涉及首页布局、状态栏、外观、样式选择器与无障碍。修复启动时未走导航、侧栏布局刷新及控件命名，清除过期选择器。复核中发现仅预置路由会漏挂对端表，改为页面注册后导航。测试按实际可见卡片定位，并逐页校验 24 个网站。Windows 原生双开与状态栏用例通过，检查了双开窄窗截图。未执行用户系统代理写入。

采样与测量脚本根据项目版本定位程序并隔离输出。资格场景改用现行节点列表，校验 500 个节点。分发脚本对正式包执行完整证据校验，拒绝仅凭标记通过。修正安装器样式字段数。首次测试卸载报告删除不完整，重试成功，原错误码未记录，根因未确认。为已验证句柄增加有限重试及错误码记录。安装、清理、版本回收与发布工具定向回归通过。

0.1.21-readiness4 启动短测 5 次，就绪 1995–2205 ms，私有内存 7.51–8.39 MiB。500 节点隔离采样 610 秒，GUI 私有内存 P95 56.11 MiB，超过 55 MiB 上限，托盘 35.64 MiB，托盘平均 CPU 0.0032%。托盘 72 小时采样仍在进行，旧版中断样本不计。未取得干净 Windows 10/11、真实系统代理、登录启动、资源管理器重启、睡眠恢复、WireGuard 实机四场景、竞品对比及许可确认的同版完整证据。不得按正式版分发。

定向 11 项通过后重新完整构建，主程序哈希与包一致。第二次全量 151 项通过、1 项受控跳过，ui_components 仍断言旧开关可见。修正为检查已导入未激活配置的选择入口与旧开关隐藏，重建后该项和指标、文档链接、文档隐私共 4 项通过。合计 152 项有通过记录，非同轮全绿。见 build/v1-full-final.log、build/v1-ui-final.log。NSIS 隔离测试产品安装、修复、升级、卸载流程通过，生成预览安装器及 ZIP。包清单、哈希和 TLS 验证通过。资格快照见 build/v1-readiness.json，自动化和原生界面证据按部分完成记录。

## 2026-12-14 项目清理

核对 src、tests 与 CMake 清单，未发现未登记的生产 cpp。旧总览仍由 MainWindow 构建并注册生命周期，跨目标复用的源码用于独立测试。保留两版同摘要的 Mihomo 源码附件及历史证据。删除 5 个无调用函数、未使用的路由分隔符、4 条重复包含、85 个空日志和 55 个 Python 缓存。

Windows mingw-open 主程序、UI 和路由测试构建通过。首次 11 项中 10 项通过，架构边界发现 NodeSelectionHint.h 引入控制器，拆分为前置声明和独立实现后边界、导航、工作区、隧道、翻译及合同检查通过。指标首次报告行数变化，拆分后又报告源文件和直接依赖各增 1，按实测记录 567 文件、44974 行、62 个直接依赖。详见本机 build/cleanup-regression.txt 和 build/cleanup-retest.txt。本轮为定向回归。

## 2026-12-14 全页垂直间距

Windows 原生截图见本机 build/spacing，覆盖首页、配置、活动连接、网站测试、流量、日志和设置。标准密度下首页控制区约 133 → 108 DIP，960×660 的 24 节点样例完整显示 12 → 13 条，Qt 模拟 125% 复核仍为 13 条。840×560 双开样例可容纳 3 个节点和 1 个对端。部分数据页为空状态，未穷举语言和二级弹窗。

定向 CTest 首轮 21/23，修正 ui_components 的弹窗边距和 wireguard_ui 的离线浏览断言后复测通过，另补测 3 项，分次共 26 项通过。见 build/spacing-{regression,extra,final}.txt。dist/Banapig-0.1.21-spacing-preview.zip 通过便携冒烟和 40 文件完整性检查，仅供预览。

## 首页列表密度对照

2026-12-14，Windows 11，Qt 6.10.2，960×660 DIP，150% 缩放，代理单开，24 个模拟节点。按节点行矩形同时完整落入列表和页面视口计数，标准档 36 → 31 DIP，10 → 12 条，无横向滚动。截图 build/density-before/home-density.png 和 build/density-after/home-density.png。8 项定向 CTest 通过，明暗和大字的全组合未重跑。便携包 Banapig-0.1.21-dense-preview.zip 通过 12 个入口、19 个单元冒烟及 40 文件校验，未发布。

## 四入口与紧凑列表预览

2026-12-14，Windows 11 x64，Qt 6.10.2，windows-mingw-open。脚本构建通过。20 项定向 CTest 最终单轮全过（build/vi-regression.txt）。覆盖导航、节点目录与回读、配置列表、日志、规则、工作流、翻译、令牌、DPI 组件、架构、文档及容器绑定。更新了旧多列、底部设置和分类测试，长列表样本增加至 20 个附加项。架构快照 566 个文件、44964 行、584 条跨模块引用，未调高债务上限。

Windows 原生窗口 5 个 UI 用例与 5 个外观用例通过（build/vi-native.txt、build/vi-appear.txt）。首次沙箱截图运行预选写入计数为 0，允许隔离回环的原生复测与 CTest 均通过，未确认首次失败原因。模拟内核校验预选后无提前勾选、就绪后一次写入并回读。截图位于 build/vi-native，检查首页四态、840×560 双开、配置、数据日志、设置暗色窄窗。未测真实代理接管、真实隧道或全量 DPI 语言组合。原型密度收益尚未在原生同样本量化。

本地 dist/Banapig-0.1.21-vi-preview.zip 通过隔离冒烟（12 个入口、19 个单元）和 40 个文件校验，SHA-256 为 f5625e1685b08b077c9d906605881762e33048f08ccc43e782c066def82c26eb。仅为本地预览，未发布。

## 四入口原型评审

Edge 1120×850 视口双开、12 节点相同样本，标准档实测行高 52 → 36 CSS px，完整可见 7 → 10 条。对照截图 build/node-before.png 和 build/node-after.png，仅代表 HTML 原型。

Edge 本地模拟页面检查首页四态、配置、数据子页和设置入口。复核 1120×850 首页和 840×650 配置截图，修正窄窗侧栏换行。原型位于 build/banapig-prototype.html。此处数据仅覆盖设计演示。

## 首页、导航与节点工具栏精简

Windows x64 应用构建通过。使用隔离样本在 Windows 原生窗口复核代理单开、隧道单开、双开、全关、配置集合与独立设置窗口，并以 1.25 倍 Qt 缩放复核窄窗。截图位于 `build/home-compact-native` 和 `build/home-compact-dpi125`。节点测速测试覆盖搜索无匹配时的全目录范围、组外节点和取消。代理协议与级别组合筛选、日志脱敏和重置通过回归。测速验证使用隔离回环内核接口。

15 项定向 CTest 均有通过记录。首轮 14 项通过，规则测试中英文导航仍断言旧名 `Connections`，更新为 `Home` 后单独复测通过。架构源码行数 44852 → 44827，其余指标无漂移。

本地 Windows x64 便携预览通过 40 文件白名单、产物一致性核验及 12 个目的地、19 个入口的隔离冒烟。ZIP SHA-256 为 `1e7b1cbeb7b5a3e80755455435130ad8e75fa3fad23ee28bf8903bd3f811ee9f`。

## 独立设置窗口密度

Windows x64 应用与定向测试构建通过。11 项 CTest、设置外观布局用例及 Windows 原生设置流程均通过。核对 680×480 DIP 默认窗口、三档即时更新、短分组和普通分组的阅读宽度、搜索定位、任务返回、关闭重开及暗色 120% 字号配合 1.25 倍 Qt 缩放的窄窗。初次截图发现切换到较宽分组时正文右边框被裁切，修正后补查正文边界与分类栏间距。截图在 `build/settings-window-final-native` 和 `build/settings-window-final-dpi125`。架构行数 44852，其余指标无漂移。旧发布候选的产物记录供追溯，本轮需重新冻结发布产物。

设置密度便携预览包 `Banapig-0.1.21-settings-density-preview.zip` 通过 40 个文件的白名单及一致性核验，暂存包与独立解压包原生冒烟均覆盖 12 个目的地和 19 个入口。ZIP SHA-256 为 `82b8e5b928f3b2be9bf404838181b30b5e8c634f041c6804c0b8dbf51b5bf755`。

## 0.1.21 Windows 预览候选

2026-12-14，最终候选源码 `37d5259f3eb71dacfd84304965d5df612a34d7bc`。Windows x64 全目标构建通过。默认回归 153 项，152 通过，`system_test_guard` 受控跳过，0 失败。首轮 4 组失败涉及旧隧道摘要中的对端表、节点工具栏测试夹具、服务刷新时序和旧节点可见性断言。修复后先定向复测，再跑最终默认回归。日志为 `build/release-0.1.21-frozen-regression.txt`、`build/release-0.1.21-r2-targeted.txt`、`build/release-0.1.21-r3-wireguard.txt` 和 `build/release-0.1.21-final-default.txt`。

便携包 `Banapig-0.1.21-windows-x64-portable.zip` SHA-256 为 `b8345ccae8740243331654fd6a51df483e4ea59a04449c63401586d6dacba35c`。40 个文件逐项通过一致性核验，解压隔离冒烟覆盖 12 个目的地及 19 个入口。NSIS 测试安装器通过快捷方式、安装选项、修复、运行中拒绝、维护锁、模拟版本切换、卸载、默认数据保留及可选数据删除。两种包装的主程序 SHA-256 均为 `103d85f991ac1a81a26e2683b70401b111aa3bf1de242d7e5eeaacc3d54d77f9`。首次测试安装遇到前次遗留的专用测试注册表标记，备份并确认归属后清理，随后通过。宿主系统代理未写入。日志为 `build/release-0.1.21-r2-smoke.txt` 和 `build/release-0.1.21-r2-installer-test.txt`。

原生截图位于 `build/release-0.1.21-final-review`，涵盖连接四态、三档密度、配置卡片、暗色大字与高 DPI 窄窗。最后一次提交仅更新测试断言，沿用同一 EXE 和 ZIP 字节并将包记录绑定最终提交。视觉签收清单缺失，发布门禁未通过，GitHub 最新公开预览仍为 0.1.20。

## 界面密度与配置卡片

Windows x64 应用与 UI 测试构建通过。原生截图检查设置三档、连接各状态、840×560 DIP 窄窗及额外 1.25 倍 Qt 缩放、配置少量和多条、配置卡明暗色及 100%／120% 字号。核对首次打开直接显示「标准」、菜单显示三档、选择后立即回显并持久化，字号保持独立。首轮截图发现档位标签只在语言切换后初始化，修正后重新截图验证。截图在 `build/ui-density-cards-native` 和 `build/ui-density-cards-dpi125`。

导航、设置即时保存、容器绑定、翻译同步、设计令牌、样式选择器、组件规格、契约和文档链接定向检查通过。架构源码行数 44801，其余指标无漂移。扩大检查发现三个旧配置测试仍要求合并前的独立导入控件可见，外观综合用例的真实内核场景因本机监听检查返回权限拒绝而超时。未执行系统代理接管或发布。

## 连接页三卡布局

Windows x64 构建、8 项定向 CTest 及原生连接场景通过。四种连接状态使用隔离样本截图复核，双开三卡同宽且各自包含标题和内容。840×560 DIP 加 1.25 倍 Qt 缩放时，对端首行可见，无横向溢出，仍有纵向滚动。截图在 `build/connection-cards-native` 和 `build/connection-cards-dpi125`。架构行数 44713 → 44702，其余指标无漂移。

## 统一连接面板与轻量字体

Windows x64 构建及 11 项定向 CTest 通过，字体层级、控件尺寸、设置窄窗和 90%–120% 字号偏好测试通过。默认正文与导航 10 pt，辅助文字 9 pt，区块 11 pt，弹窗 12 pt，主标题 16 pt。百分比偏好保存与恢复通过。

Windows 原生复核代理单开、隧道单开、双开、全关、隧道详情展开及 840×560 DIP 加 1.25 倍缩放的窄窗。设置窗口在「外观与窗口」分别检查 100% 与 120%。首轮发现列表仍绘制旧容器圆角以及隧道单开和全关的顶部空隙，修正后重新截图确认。连接场景使用隔离样本。截图位于 `build/connection-workspace-native` 与 `build/connection-workspace-dpi125`。架构源码行数 44667 → 44713，其余指标无漂移。

## 连接页视觉与交互精修

Windows x64 应用与 UI 用例构建通过，11 项定向 CTest 通过。正常比例与 1.25 倍缩放的原生连接场景通过，检查了四种启用组合、导入空态、少量节点收紧及内核失败时的关闭文案。截图位于 `build/runtime-finish-native` 与 `build/runtime-finish-dpi125`。验证使用隔离样本状态。架构源码行数 44652 → 44667，其余指标无漂移。

## 连接页状态卡与对端正文

Windows x64 应用、UI 用例与工作流用例构建通过。复核双开、代理单开、隧道单开、全关、缺一路配置与无配置的原生截图。双开时节点在前、对端紧随，840×560 DIP 另加 1.25 倍 Qt 缩放时两区可见且无横向滚动。截图见 `build/runtime-peers-native` 和 `build/runtime-peers-dpi125`。

12 项定向 CTest 经测试夹具修正后全部通过。旧对端深链返回与同一张对端表的迁移通过。首轮回归中节点筛选与旧工作区用例未设置已启用的代理观测状态，测试夹具已对齐正文显示条件。原生场景使用隔离样本状态。架构源码行数 44646 → 44652，其余指标无漂移。

## 连接页运行状态栏

Windows x64 应用与 Qt 测试构建通过。原生截图逐张复核双开、详情展开、代理单开、隧道单开、全关、缺隧道和两路无配置，840×560 窄窗加 1.25 倍 Qt 缩放无横向滚动。原生截图在 `build/runtime-strip-native` 和 `build/runtime-strip-dpi125`。10 项定向 CTest 通过，连接页导航回归及唯一导入菜单断言通过。配置目录键盘定位在组合原生运行时出现间歇失败，原生单独运行通过。代理导入用例初次被沙箱内 Windows 监听 PID 查询（错误 5）阻断，隔离数据下复测通过。外观综合用例通过本轮连接页导入检查，后续规则页跳转后的快速导入框可见性断言仍失败。未执行宿主系统代理接管或真实隧道写入。架构源码行数 44644 → 44646，其他指标无漂移。

## 全局轻量密度

Windows x64 应用与 UI、外观、网站测试目标构建通过。默认窗口 920×620 DIP，侧栏 168 DIP，页头 44 DIP。原生截图检查默认连接与配置、独立设置、840×560 暗色 120% 文字侧栏，以及额外 1.25 倍 Qt 缩放下的网站卡片。连接四态、配置滚动、窄窗尺寸、明暗及高对比颜色角色、统一圆角通过定向用例。正文和 32 DIP 基础控件仍使用原可读性规格。

8 项定向 CTest 通过。构建目录的原生冒烟覆盖 12 个目的地与 19 个入口。截图见 `build/ui-density-native`、`build/ui-density-dpi125`、`build/ui-density-smoke`。源码架构基线 44642 → 44644，其余指标无漂移。

## 配置分组高度与页面留白

Windows 原生配置截图复核一组一条、16 条代理配置、空隧道组，以及增加 1.25 倍 Qt 缩放的窄窗。单条时网格仅占一行，多条时共用页面滚动。增删数据、键盘定位末项、配置任务返回及无横向溢出的断言通过。截图位于 `build/profile-density-native` 与 `build/profile-density-dpi125`。

网站测试原生卡片用例覆盖 840×560、940×620、1180×810，结果区余量落在末行之后。活动连接、日志、设置的原生烟测截图及隧道对端布局代码已审视，实时表格保留可扩展阅读区，设置和对端没有同类分割占位。8 项定向 CTest 与 12 个目的地和 19 个入口的原生冒烟通过。架构行数 44605 → 44642，其余指标无漂移。

## 真实内核测速与关联页面

隔离环境以绑定中的 IPv4 回环监听运行 Windows 探针。默认沙箱内 `GetExtendedTcpTable` 的监听表及全表调用均返回 Windows 5（Access denied），缓冲区所需长度为 0。同一个原先失败的 `trayGroupDwellCacheAndSelection` 在沙箱外通过。平台实现保留明确错误码，表增长只触发有界缓冲区重试，PID 数据无法读取时仍拒绝提交。

修复后用仓库固定版 Mihomo 和临时本地 HTTP 目标再次通过该用例。覆盖单节点成功、整组完成、两种取消、整组测速期间切换节点，以及故意延迟目标得到 HTTP 504。目标超时结果落在该节点，内核保持就绪。以本地模拟 API 截断响应时限的用例验证了 `local_api` 分类，原有并发和取消断言通过。未执行宿主代理接管或 WireGuard 写入。

Windows 原生截图复核配置分类、当前卡状态及隧道对端入口，工作区返回和连接四态用例通过。架构源码行数 44602 → 44605，其余指标无漂移。便携预览 `Banapig-0.1.20-connection-aligned-preview.zip` 通过 10 项定向检查、40 文件一致性验证及 12 个目的地和 19 个入口的包内冒烟，SHA-256 为 `164d18de117ae0ef29bd7ac25a0a3c545403128ebbfba25b1934c1f84f65da7d`。

## 连接页紧凑状态卡

Windows x64 构建通过。逐张审视双开收起与展开、代理单开、隧道单开、全关及 840×560 加 1.25 倍 Qt 缩放的窄窗截图。双开时节点区紧接两行状态卡，窄窗无水平溢出。截图位于 `build/connection-compact-screens` 与 `build/connection-compact-dpi125`。原生 Qt 场景通过组测速入口与统一取消按钮的隔离检查，工作区详情返回用例通过。总行数基线从 44648 降到 44602，其余架构指标无漂移。

便携预览包 `Banapig-0.1.20-connection-compact-preview.zip` 的 10 项定向检查及 40 文件完整性校验通过，解压目录冒烟覆盖 12 个目的地与 19 个入口。ZIP SHA-256 为 `e7da3a7294d7447d3617060be55b54cb87647e7afe1a5a2821bd22fd9ce70615`。补充测试中，托盘实核用例两次在测试内核监听端口身份校验处中断，批量延迟用例未收到预期数量的本地回环请求。实核测速端到端结果待验。

## 连接页按启用状态呈现

Windows x64 增量构建通过。原生 Qt 隔离测试运行在 Windows FreeType 插件和额外 1.25 倍 Qt 缩放下，覆盖代理单开、隧道单开、双开、全关、隧道连接中及失败。逐张审视四态原生截图及缩放窄窗，修正了首轮代理控制块额外留白后重新截图。两条启停入口位置稳定，双开保留整宽节点列表，窄窗无横向溢出。截图位于 `build/connection-switch-final` 与 `build/connection-switch-final-dpi125`。架构总行数基线 44642 → 44648，其余字段无漂移。

`distribute.ps1 -Tier Portable -Preset windows-mingw-open` 的 10 项定向测试全部通过。便携包验证了 40 个文件及 ZIP 与构建二进制身份；暂存目录和独立解压目录分别通过 12 个目的地、19 个入口的包内隔离冒烟。正式校验入口按约定使用暂存目录和同名 ZIP，直接用于解压目录时缺少同名 ZIP，改用隔离冒烟核对实际解压后的启动。未执行真实系统代理接管或 WireGuard 启停。ZIP 为 `Banapig-0.1.20-connection-switch-preview.zip`，SHA-256 为 `59ae93d3a080ac9fb78cfc41aad75acc07614e528a0afa5a66d819b733d0316a`。

## 统一连接与配置页

Windows x64 产品及 UI 目标构建成功。原生 Qt 场景通过双开、仅代理、仅隧道和两个兼容配置入口的共同目录检查。原生截图复核两条链路控制、详情切换与配置卡片宽度。定向 CTest 8/8 通过。早期验证暴露重挂载后的配置组未显示以及旧用例中的首页文字，修正后重跑通过。

便携预览包 `Banapig-0.1.20-connection-workspace-preview.zip` 通过 40 文件白名单校验。解压到隔离目录后用 `ci_smoke.ps1` 核对 12 个目的地及 19 条路由，插件仅来自包目录，系统代理和隧道未执行真实切换。ZIP SHA-256 为 `909fbedea8e0d52a03a8aeb594176ee3ca767f3ac656dee299f0e3e507822ad8`。

## 0.1.20 Windows 预览发布与公开回验（2026-12-13）

冻结 commit `4bd633d`（tag `v0.1.20`）。最终默认回归 153 项：152 通过、1 项受控跳过（`system_test_guard`），首轮失败与修复过程见下节；便携包 40 文件，包内冒烟覆盖 12 个目的地、19 条入口；NSIS 测试安装器完成修复、运行中拒绝、维护锁、模拟版本切换、卸载及数据保留，宿主系统代理未写入。原生外观与独立设置定向 7 项通过，从冻结构建生成 28 张截图为 `docs/releases/visual/screenshots/0.1.20`，用户以 downdone 签收（`docs/releases/visual/0.1.20.json`，复审期 2027-03-13）。

以冻结 commit 的构建产物生成 17 项资产：6 个负载及侧车、`source.json`、签名 `update.json`/`.sig`、`finalize` 后的对外 `package-verification.json`（schema 2，含 version，`release_qualified=false`）/`.sig`；签名 key_id `banapig-release-2026-01`，更新域与发布证明域分离。draft Release 480038539 上传后回读 17/17 项大小与 GitHub SHA-256 digest 一致，再发布为 prerelease、latest=false、immutable=false（2026-12-13T02:57:57Z）。Release 事件运行 49059050387 的 `release_preflight` 成功，build/publish 按完整附件跳过。

发布后从 Release API 重新下载全部 17 项：P-256 分离签名有效，`verify-content` 复核 40 文件便携包、EXE `4b2631d…`、Core `951bfd2…`、ZIP `3013623…` 与 15 项资产一致；`release_ledger.py record` 写入 `docs/releases/ledger/0.1.20.json`（17 项，channel preview），`verify-public` 复算通过。公开页：https://github.com/downdone/banapig/releases/tag/v0.1.20

本机下载端点对完整文件多次 `curl` 失败（小文件与 range 请求成功），改用 .NET 流式下载完成 17 项回读。本版仍为 preview：真实系统代理/TUN/WireGuard、Windows 10/11 干净机、72 小时稳定性与 Authenticode 未验。

## 0.1.20 候选首轮回归（2026-12-13）

首轮全量回归 144/153。失败证据保存在本地测试目录。问题集中在旧导航结构、设置页内跳转、紧凑窗默认尺寸等过期断言，以及样式表注释被计入翻译债务。更新断言时保留键盘切换、模态属性、页面保留、滚动和焦点恢复的验证。独立设置和导航的原生补验通过。

隔离安装探针使用 0.1.20 测试产品，便携白名单通过 40 文件、包内冒烟覆盖 12 个目的地和 19 条入口。NSIS 测试覆盖修复、运行中拒绝、维护锁、模拟版本切换、卸载及数据保留，宿主系统代理未写入。

## 独立设置窗口

Windows x64 产品、UI 与外观目标构建成功，定向 CTest 14/14 通过。六个 Windows 原生 Qt 场景覆盖主路由和导航选中态保留、单实例、跨分类搜索、任务编辑器和关闭返回。直接检查默认及窄窗的浅色、深色截图，并验证短分组无可见滚动条。保留内部旧路由的回归覆盖。

本地便携预览 `Banapig-0.1.19-settings-window-preview.zip` 通过 40 个文件的完整性验证。从 ZIP 解压并清除外部 Qt 插件路径后，隔离数据目录的冒烟退出码为 0，Qt 插件搜索仅指向解压目录。未生成正式发行资格记录。

## 紧凑工作台与底部仪表

VI 配色修订复用侧栏、品牌、导航和流量主题色，保留紧凑尺寸和仪表结构。Windows 定向 CTest 5/5、原生 Qt 场景 5/5 通过。直接审视浅色、深色首页与有读数的侧栏原图。新本地便携包 `Banapig-0.1.19-compact-vi-preview.zip` 校验 40 个文件，包内隔离冒烟退出码为 0。

Windows x64 产品、UI 与外观目标构建成功。CTest 定向 8/8 通过。原生截图发现默认窗侧栏在压窄后隐藏字标，收紧品牌行侧边内距后复核首页，最终原生回归 6 项通过。覆盖 960×660 默认窗口、840×560、120% 字号、明暗、折叠、键盘焦点和填充的链路采样夹具。趋势复用详情有界样本。

本地便携包 `Banapig-0.1.19-compact-workbench-preview.zip` 校验 40 个文件，在移除外部 Qt 插件路径后用隔离目录冒烟，退出码为 0，插件搜索路径仅包含该包。

## 侧栏导航与底部控制区

Windows x64 构建成功。CTest 定向 5/5 通过，Windows Qt 补验 7 个场景通过。直接复核原生截图中的默认及窄窗、浅色及深色、展开及折叠、120% 字号、选中态和真实采样夹具读数。窄窗复核后缩短流量标题，保留链路标识和详情箭头。测试使用隔离数据，未写入宿主代理或系统路由。

本地便携包 `Banapig-0.1.19-sidebar-preview.zip` 校验 40 个文件，包内隔离启动冒烟退出码为 0。

## 首页、配置与日志合并预览

Windows 11 x64 构建覆盖产品、主 UI 与外观测试。使用 Windows Qt 截图检查首页的代理／隧道切换、配置页两种分类和卡片类型、侧栏流量。首轮发现标题受布局挤压和配置工具栏改变筛选位置，调整后复查标题完整、筛选位置固定。卡片同时校验大字号布局和英文状态宽度。回归覆盖配置与日志分类各自记忆、原连接表独立、流量图复用及访问检查入口。Windows CTest 定向集合 12/12 首轮通过，原生 Qt 补验 13 个导航、外观和配置卡场景通过。翻译目录零缺项和孤项，架构规模、容器绑定、样式令牌及文档检查均无新增发现。

本地便携预览 `Banapig-0.1.19-merged-workspace-preview.zip` 按包清单校验 40 个文件，并在临时数据目录运行包内冒烟。该 ZIP 使用本地候选命名与校验文件，未生成发行资格记录。验证未触发宿主代理或 TUN 写入。

## I18N35 规则与国际化基础（2026-12-06，全局迁移进行中）

共用呈现/配置卡片批（2026-12-07）：18文件94候选收口，11条编译断言直接英文，窗口按钮/品牌/弹层/工具条静态属性复用UiText；相对时间、状态形状、订阅用量与模型纯显示用Qt翻译。ProfileRowModel只发dataChanged，卡片复用原syncCard，不reset、不重建或发命令；同一菜单tooltip去掉列表的第二写入者。shared-build产品/主UI/UiText目标成功，shared-reviewed-build产品/主UI成功；首轮shared-native行为3 passed，但原图发现英文Subscription前缀挤掉关键状态，改为状态优先后补宽度断言。shared-reviewed-native为3 passed/1216毫秒，五张明暗/100与120%和英文草稿图已逐张直接审视，待审/失败/更新中/运行状态完整，用户长名可省略，订阅token未显示。

shared-tests七项首轮中六项通过（UiText、工作区配置、状态形状、用量及两目录），subscription_cards旧两处断言仍要求“订阅 · 待审更新”而失败；修订为状态优先契约后，shared-final-tests订阅卡首轮通过19.44秒。该轮ui_components及自动重试暴露failedImportRetainsDraftUntilExplicitRetry旧断言仍要求!wordWrap，和此前6a2aeec已验的纯文本换行合同冲突，未改产品错误/隐私策略。修订为wordWrap与实际heightForWidth完整容纳，保留纯文本/敏感长串不泄露/草稿及操作区位置断言；shared-import-fixture-build重建主UI成功，shared-import-fixture-tests仅复验该失败场景和本批语言/卡片反例，4 passed/0 failed。原完整ui_components失败保留，不伪称本轮整项首轮通过，最终冻结再跑默认集成。

源候选1507→1413、101→83文件、1399→1314种、108→99重复；中文产品1859→1940，英文标准21另计。源码42505行（此前42474）、跨模块边520→522，公共命令/Controller头闭包/债务不增；token、合同237、测试接线与架构分层/规模检查通过。未打便携包，继续全局摘要和其他业务域，不把离线映射草稿记为完成。

技术诊断集中英文化（2026-12-07）：经用途核对，15文件156条平台/权限服务端、Unsupported、隔离测量和安装恢复技术原因直接英文；不加词条或动态源，不改注释、用户数据、协议字段/错误码或算法。ProxyCoordinator接管恢复、TunNative安装操作和快捷键恢复提示明确留待业务摘要批，混合ProfileStore/用量呈现未粗放替换。technical-bulk-build产品、BanapigTunService及引擎/TUN/协议/备份/快捷键/安装入口目标成功；technical-bulk-tests八项首轮全过225.83秒，包含两目录门禁。架构规模零漂移、分层和合同237通过，无新增运行机制；服务只构建未安装/启用，未改宿主代理/路由。Windows外的Unsupported分支未实跑，不宣称跨平台验证。

源码扫描1663→1507候选、116→101文件、1554→1399种、109→108重复；中文产品目录1859及英文标准21不增长。离线复用现有译文候选仅138条，不能用词库匹配代替用途审查；另已准备33个共用/业务UI文件255条待用映射，尚未作为实现/验证成果。本批后继续共用呈现及配置卡片，不为每个文案单独构建。未出新包，全量用途分类和动态收口仍在实施。

后续工作重估（2026-12-07）：只读重算仍1663候选/116文件；枚举全部候选文件清单，复核MainWindow的operationStarted/operationReceipt、AppController begin/finish、状态/首页及通用控件归属，已有源传播不重复估工。按交付域拆12个主条目（9实施、3验收分发），额外2–4项缺陷余量不视为已发现任务；用途全量分类和实际待翻译数量仍未完成，不声称12次提交或给出小时承诺。粗糙整行正则同时命中分支和后方错误文案，不能识别真正的中文行为比较，未用该数估算缺陷；改为紧邻字面量的比较/筛选扫描未命中，也不据此证明没有间接耦合。重估唯一队列归项目状态，本轮未改产品/扫描工具、未新增构建/包。文档链接/导航219份与隐私251份检查通过，diff空白检查通过。

范围/效率方案修订（2026-12-07）：对照现有实现与用户裁决，明确此前1663/116只是扫描候选，四类实际数量未确认；按候选数估算55–60或25–35批不可靠，已撤回。ADR0095新增接替条款：UI与业务摘要翻译、内部技术诊断英文、数据/协议保留；仅需跨异步/缓存且显示期重译的摘要接LocalizedText。已有Qt/绑定/源回执和已验译文保留，不全面回滚或再造框架。当前队列改六个工作包，纯文案按影响分级验证，不逐字符串构建、截图或重复Core回退。只改设计/架构/工作流/队列与本记录，未改产品/工具、未执行用途全量分类、未新增构建或预览包；原始失败及产品证据继续保留。文档链接/导航219份、隐私251份检查通过，git diff --check通过；本片按纯文档验证，不重复产品回归。

内核候选/官方下载源片（2026-12-07）：CoreUpdate与OfficialCoreSource的37条自有摘要全部迁移英文源/中文目录；检查失败前缀嵌套原Result.errorMessage，原data保留，取消结果保留cancelled。PE/x64、哈希/清单、ZIP范围/CRC/预算和官方下载信任条件均未改。source-build产品/官方Core/内核更新目标成功，source-tests六项首轮全过78.51秒：official_core、更新事务/历史/界面及两目录。新增实际SourceFixture反例验证嵌套原因/错误码/取消标记、字面%1、切换语言不新增下载/取消、取消后迟到不重复完成；本地非PE、坏元数据/归档拒绝及输出清空保持，平台writes=0。未执行跨平台Unsupported分支，也无宿主代理写入。

中文产品目录1822→1859、英文标准21另计；源码候选1700→1663，116文件/1554种/109重复。代码42469→42474、跨模块边518→520，其余结构债务不变，架构分层/规模、翻译、合同237、文档219、隐私251及测试接线通过。纯源错误无布局修改，未生成重复截图；无预览包，继续剩余owner及UI缓存迁移。

底层源错误批次（2026-12-07）：CoreDtos/CoreVersionProbe、AtomicFile、YamlFields/ProxyImpact/GeoData共6文件22条自有错误改用各owner的英文源/中文目录，保留校验/大小/深度/预检时限及取消顺序，外部原始原因不反向翻译。首次leaf-build链接失败：新增引擎入口反例错放只链接domain的TranslationTests；移至已链接engine的CoreDtoTests，不放宽目标依赖。leaf-checked-build产品及六测试目标成功。leaf-tests中7项首轮通过（core_dto0.69、translation0.41、proxy_edits20.95、geo3.11、yaml_forms11.68及两目录）；实际错误持有后中英往返、YAML第2行、文件/草稿不变及外部字面量保留通过。Core版本预检取消源往返亦已通过。

core_update整项两次60秒超时，首次及自动重试日志保留在build/i18n35-leaf-tests.log和test-temp失败导出。重试已通过预览宿主9.46秒、真实隔离Core应用/回退33.56秒及停止态应用11.27秒，进入索引失败场景时累计预算耗尽。全部9槽按更新事务/历史版本/界面布局拆成三项，不改60秒、不删槽；leaf-group-tests三项首轮全过74.25秒（55.47/9.47/9.29）。check_test_wiring零未接线/重复，CONTRACT按实际组更新。workflow_depth原90秒混合超时仍保留，23槽另按事务/节点数据/搜索/表面/页面组合分组，结果另结算。

工作流分组结算：group-final-build产品/内核更新/工作流目标成功，i18n35-workflow-group-tests五项首轮全部通过，事务17.05秒、数据14.87秒、搜索0.90秒、表面20.49秒、组合46.85秒。原套件23槽全部保留，各组仍90秒；组合组内taskFirstContentAndAdaptiveCards实际39.98秒，有界完成，未观察到挂死。旧超时反映整套累计时限不能承载这些实跑用例，不能据此推断产品所有性能预算达标。接线检查新增两套显式分组目标的覆盖/重复/未知槽反例并自测通过；此前主UI检查不能覆盖它们，本次已补齐。文档219、合同237、隐私251、功能映射、架构分层和规模零漂移通过，diff无空白错误。

本批中文产品目录1800→1822、英文标准21独立；源码候选1722→1700，118文件/1590种/110重复。代码42464→42469、跨模块边513→518（源类型接入），CTests140→146为两套混合用例分类增加6入口，无新增可执行文件或公共命令；其余债务不增。无布局实现变化、无新预览包，尚未全局迁移完成。

通用回执源传播片（2026-12-07）：Result保留成功提示/失败源；OperationReceipts统一脱敏白名单快照、typed先于兼容通知、FIFO重入顺序、每轮最多32项让出事件循环及销毁停止。Controller的65处拒绝、7处无写入结果与39处直接通知收口，保留原操作ID；运行参数/DNS/提供者首次接入源消费者，主窗口入口改typed但历史QString缓存仍待迁移。替换或脱敏后的文本不能在切换语言时恢复源秘密；已知code、布尔cancelled保留，业务payload清除。

最终构建`build/i18n35-receipts-checked-build.log`成功，覆盖产品及主UI/翻译/外观偏好/DNS/提供者目标。`build/i18n35-receipts-tests.log`十项首轮全过59.65秒：translation、operation_claim、status_bar、feedback_routing、settings_value、appearance_prefs、dns、provider_edits及两目录检查。新增反例验证71项通知分批/重入/销毁、秘密移除和源快照改写；实际异步保存失败后中英切换，前缀/原因均重译、草稿保留且没有再次保存。原生`build/i18n35-receipts-native.txt`为3 passed/1035毫秒，`build/i18n35-receipts-native/runtime-en-failure.png`已直接审视，完整输入/英文失败/footer无裁切。本片未改布局，不追加重复截图。

首次数量检查把多行内联函数体内8空格调用误认private prototype，属于扫描器误计；修正仅匹配类层级4空格并支持多行内联定义，新增嵌套类/函数内调用反例自测通过，未放宽架构债务。源文件556→558、代码42344→42464、Controller头526→531、信号25→26、跨模块边509→513；private prototype仍66，头闭包/公共命令不增长。中文目录1800、英文标准21；待审候选1724→1722，仅两条默认回执源文案迁移，124文件/1610种/112重复。未迁移缓存、底层源错误和混合workflow_depth超时仍在队列；无新预览包，不称全局或发布完成。

提供者编辑收尾片（2026-12-07）：ProviderPolicy校验的8类拒绝保留源Result；维护窗口的标题/计划快照/小时单位/动作、定义窗口的字段/引用目标/校验和ContextNote迁移源，行为/目标caption更新阻断信号，不重载或提交。provider-editors-build产品及相关目标成功。首次原生新用例误用不符合既有数字IP限制的proxy.example.com，保存应禁用，夹具改127.0.0.1，不放宽产品策略；reviewed-native验证两个编辑器的草稿/计划/引用/目标/遮罩、源错误和0网络/操作/平台写入通过。

原图发现定义表单在手动拉高时FormLayout吃掉空余高度，字段与选项分离；父容器显式在内容/footer之间持有剩余空间，补实际相邻间距断言。layout-build产品/提供者目标成功，layout-native3 passed/841毫秒，英文维护及暗色120%定义图已直接审视，字段/选项/错误连续，按原窗口高度保留footer；最终provider-editors-final-tests三项首轮全过17.98秒（提供者17.37及两目录）。中文目录1761→1798、另21英文标准；产品迁移候选1755→1716，扫描口径随后修正为1724，不能把工具发现的旧漏项算新增产品退化。代码行42325→42344、跨模块边506→509，其余结构债务不增；必要CONTRACT235文件通过。

额外整项workflow_depth_tests首次90.08秒超时，自动重试仍90.08秒超时，日志及失败导出保留。重试已完成的函数耗时显示：跨页字体15.75秒、导航16.03秒、页面用途19.60秒，进入taskFirstContentAndAdaptiveCards前累计约69秒；属于混合套件的总预算失败，具体是否有新增性能退化尚未定位，不能称全量回归通过或仅提高阈值放行。提供者定义的实际守护归provider_edits_tests/appearance_prefs_tests，移除不对应其编辑交互的workflow_depth头引用；该超时仍留在最终集成前队列，未删测试或豁免发布。无新预览包。

批量盘点/扫描口径片（2026-12-07）：按当前源码完整枚举旧口径1716候选/123文件/1604种字面量。发现旧TOKENS不认识字符字面量，ProtocolRegistry中contains字符引号使后续13条错误被吞；不认识C++原始字符串又把QSS内带引号/中文注释拆成6段。修正字符/原始字符串token，后者为1个待审非显示候选；新口径1724/124文件/1612种，跨文件重复112不变。仅ProtocolRegistry新增13hash和QSS原始字符串1hash，两个文件当前源码逐字与HEAD核对一致，属于扫描漏项修正，未借此豁免新源码；其他候选基线仍只收紧。

check_translations新增只读--report（schema1分类/相对路径/数量，不输出运行时或原始用户数据），复用原检查器/CTest；self-test新增字符引号、原始字符串含假localized调用、注释及报告统计，直接运行通过。目录检查1819消息（中文1798+英文21）、新口径1724候选、0 findings。已确认10条静态断言与1段CSS注释为非显示内容，仍列候选待按批次处理；未把这些或猜测的数据项直接加入免责白名单。直接字符串比较/contains等强匹配扫描0命中，仅代表静态直连形式，不代表所有动态数据流已验。项目状态改为唯一分类队列，批量方法归ADR0095；完整迁移及预览包仍未完成。

导入与下载表单片（2026-12-07）：ImportDialog标题/来源/隐私动作/字段/校验与共用DownloadPolicyEditor迁移英文源，组合框仅阻断信号改caption，语言刷新不改当前来源或policy；TaskFooter源接口保持pending的Close/普通Cancel。首次import-build因头内工厂仅前声明QLabel导致QLabel*不能转QWidget*，改直接复用既有FormLayout源标签重载，fixed-build成功，不新增标签工厂。

原生选区测试两次失败：第一次在show前建选区，第二次仅processEvents一次仍遭首次显示后队列清除。focus与selection/setText/setEchoMode的本地GDB跟踪记录保留在build，观察到清除经Qt queued MetaCall，未证明由语言回调写正文或echoMode；在语言切换前先稳定窗口/来源队列并验证选区稳定后，中英六次往返通过。此处结论仅是夹具隔离首次显示队列，不能声称修复了Qt内部根因。临时日志已移除，选区断言保留；三类来源/自定义下载参数/私有地址遮罩/输入和0changed、0来源切换、0accepted已验。

settled-native截图发现120%窄窗的本地拒绝提示被ElidedLabel截断，不能用text全文断言冒充完整显示；按ADR改PlainText/wordWrap QLabel，补实际heightForWidth和按钮边界断言。wrap-build产品及两个测试目标成功，wrap-native3 passed/1485毫秒，亮色/暗色大字原图已逐张审视，错误解决路径完整换行，输入未被翻译。最终import-tests四项首轮全过35.26秒（node_links12.62、appearance_prefs22.13及两目录），包含真实固定Core导入和共享下载消费者。中文目录1715→1761，另21英文标准；源候选1801→1755，代码行42300→42325、跨模块边504→506，其他结构债务不增。通用QString业务回执仍待统一源传播，无新预览包。

框架翻译唯一owner片（2026-12-07）：WidgetStyle仍安装旧全中文QtStandardText，补齐Qt框架资源后未删除该入口，未安装真实样式的早期菜单测试不能发现此重复生命周期。删除旧模块/CMake条目和安装调用，Translation唯一拥有框架/产品译器。framework-owner-build产品及节点编辑测试成功；真实样式下中英交替四次并重复install，菜单文字、标准Save、原输入和选中状态通过。原生3 passed/995毫秒，styled-edit-menu-en/zh_CN原图已直接审视，菜单/快捷键完整。完整framework-owner-tests三项首轮全过19.10秒（节点编辑18.59及两目录）。源候选1831→1801由删除废弃词库减少，自有目录数量不变，不计为新增翻译。源文件558→556，代码行42340→42300，其余架构债务不增；未打包。

配置/领域错误源片（2026-12-07，缓存回归已验）：首次config-builder-build使用不存在的banapig_engine_tests目标，Ninja未执行该轮编译；改为实际banapig_tests后产品/规则/翻译构建成功。新增配置拒绝、YAML行列、规则透传/元数据、凭据不回显和中英文错误源往返。config-builder-tests六项首轮全过200.50秒：translation_tests0.35、tun_tests41.00、engine145.99、rules_tests12.61及两目录门禁。该完整engine仅结算其当时输入，后续领域变更另验，不沿用为最终候选资格。

领域纯校验扩展到ProxyEdits/ProviderEdits/MrsSnapshot/Validation/TunPolicy/WireGuardConfig；新单测验证每类错误中英往返、原输入不变及机密不回显。迁移脚本第一次在非中文C++转义上错误使用JSON解码，提前退出且未译门禁阻止后续构建；调整为仅处理中文原始字面值并恢复映射后构建通过。domain-errors-tests首轮五项中翻译/规则集/MRS/TUN通过，proxy_edits_tests失败且重试仍失败：旧链接导入测试要求错误切换语言仍保持英文，与已迁移源错误合同相反。修正为中英往返、草稿保持、0新操作/系统写入，保留首次日志与失败导出；未删隐私/操作断言。随后为连接偏好与流量账本缓存保留源Result并添加外部改写/序列化不变/跨日清除测试，domain-cache-build产品及七测试目标成功，domain-cache-tests八项首轮全过45.78秒：翻译、隔离WireGuard配置、节点覆盖/导入、连接视图、账本/存储及两目录；新的缓存源、外部改写和跨日清除反例通过。中文目录1573→1715，另21英文标准；源债务1980→1831、代码行42312→42340，其余结构债务无增加。无新包。

节点链接业务错误片（2026-12-07）：node-parser-build产品/链接目标及tests-build成功。Invalid与每行包装改保留源值，Controller预览忙/超限/退出拒绝同源，NodeLinksEditor仅renderHint重译缓存错误。新生成策略组固定Node selection，真实Core断言同步该新默认名；已有来源不迁移。新/旧中文名称与Node selection保留名碰撞、往返生成JSON/YAML完全一致已验。

node-parser-native四检查点通过1118毫秒，完整node-parser-tests三项首轮通过12.30秒（链接11.87及目录），含固定Core实际导入/失败保持运行版、原子坏批次、机密不出现在错误。新增语言回调保留输入/definitions、0changed/操作/检查。首图将独立夹具留在紧凑输入模式，出现无意义间距，不算任务效果；夹具按实际独立入口调用既有useTaskPresentation并安装应用主题，native-build后reviewed-native3 passed/1020毫秒，原图已审视。最终完整node-parser-final-tests三项首轮通过11.99秒（链接11.50及目录）。目录1516→1573，源债务2039→1980；代码行42309→42312、跨模块边501→504，其他约束债务不增。原始凭据仍仅在用户草稿中，不属于日志；未构建新预览包。

Qt框架目录片（2026-12-07）：官方6.10.2 qtbase_zh_CN.ts原始269504字节、SHA256=e63a70eedd900438ec1c63877c525bcda5c8292803bf0e228995de09fb9ddeb7，1822消息、0unfinished；独立于自有1516消息统计。官方模块CMake第260–267行声明QT_COMMERCIAL_OR_BSD3，与本机同版SPDX Translations包及该QM条目一致；原始TS保持不改，来源/摘要归资源manifest，Qt Company及贡献者署名/BSD文本加入包白名单。许可本地文本固定LF，Git checkout后摘要不因CRLF漂移。

qt-framework-build产品/QtCore翻译/仅Widgets属性目标成功；四项定向首轮全过0.95秒（translation_tests0.26，ui_text_tests0.21及两目录），包括框架翻译安装/卸载、自有Save覆盖优先、后台100次替换、输入未变和标准菜单双语。目录检查新增第三方源/许可摘要反例并通过self-test，不放宽自有未译门禁。menu-build仅重建截图用例，qt-framework-native3 passed/339毫秒，中英文原生编辑菜单已直接审视，菜单项和快捷键完整。源债务仍2039，未用vendor词条虚报自有迁移；代码行42300→42309，其余结构指标无漂移。windeployqt的no-translations保持，中文框架QM编入产品资源，后续同包启动仍待最终预览；尚无新包。

任务宿主/目录定义片（2026-12-07）：workspace-build前的目录生成助手首次缺import json，未译门禁阻止构建；补助手后成功。宿主源标题原生复验3 passed/4465毫秒，Settings上下文/英文tab/正文实际主窗口图已直接审视。新增languageKeepsTaskContextAndMountedDrafts验证两个原编辑器、查询输入、tab选择、0requested/back/编辑信号和原文对象标题保持。

扩大workspace-tests中诊断/目录通过，flat_workspace_tests首轮25.50秒及诊断重试失败：统一搜索元数据使普通字段覆盖测试误把任务动作归为普通字段（代理运行参数）。catalog-native首次分离时又将renderer一刀切，语言偏好缺行；roles-build另有QVERIFY初始化列表逗号的编译错误，补外层括号。随后roles-native覆盖发现实际可访问名前缀被LanguagePreferenceRow.refresh→ActionRow.setTitle清掉。最终角色由创建者显式inline/task，SettingsCatalog.fields仅普通偏好并补外观/字阶，原任务ID覆盖不删；ActionRow.setTitle保留目录组前缀、同步自有标题元数据。初次失败和错误假设均保留各日志，未删孤儿/全集/可访问性断言。

accessibility-build产品/工作区/诊断成功；accessibility-native4 passed/1630毫秒，最终accessibility-tests三项首轮全部通过20.78秒（flat_workspace_tests20.36及两目录）。诊断沿workspace-tests已通过7.15秒，最终只改行元数据与覆盖测试，未改诊断协议。目录1508→1516，源债务2047→2039；代码行42276→42300、跨模块边498→501，约束债务未增。Qt官方框架翻译仅已取得/核对来源并设计，尚未接入，不计完成；其他页面迁移与完整预览包继续。

出口诊断片（2026-12-07）：outbound-build/rebuild首次暴露ContextNote源重载令旧contextNote({},{})歧义；旧调用显式QString()后重建，final-build产品/诊断目标成功。ContextNote复用原控件并绑定摘要、说明、可访问描述，不复制折叠renderer。OutboundDiagnostics隐藏sidecar保存同轮错误/证据源，JSON协议/Controller包含闭包未扩张；512字符截断改用literal，取消清sidecar，旧token不写回。

outbound-native五检查点全部通过1563毫秒，含真实隔离HTTP服务的cookie_policy启发式源、语言切换0请求/changed、源JSON快照不变、截断后重译不恢复secret-tail、取消/迟到；UI证据往返保留cell/model/document/选中及0reset/回执。完整outbound-tests三项首轮全部通过7.60秒（诊断7.17及目录）。最初仅grab透明嵌入子控件出现黑底，不作为成品效果；重建test后host-native实际主窗口截图已审视，英文证据正文/复制入口完整。宿主仍有一个冻结中文Settings上下文标题，登记下一片共用TaskWorkspace修复，不能声称该图全局双语完整。目录1435→1508，源债务2121→2047；代码行42215→42276、跨模块边494→498，其余债务指标未增。合同/token/分层/隐私/测试映射/功能大纲通过；未打包。

候选差异片（2026-12-07）：profile-changes-build产品/工作流目标、tests-build新增语言测试均成功。VersionChanges瞬时报告使用固定英文类别源值，敏感/预算/顺序比较不变；UI只重译现有单元格、当前详情和缓存源回执，不重新inspect或提交。原生versionChangesAreBoundedPrivateAndStaleSafe共3 passed/1229毫秒，英文原图已审视，类别/摘要/详情/元信息与动作完整。往返保留model/document、当前类别、candidate/generation、0reset/提交；打开的确认框中目标版本保持，Yes/Cancel文字重译并维持默认拒绝，取消与过期确认回归通过。profile-changes-tests三项首轮全部通过37.78秒（workflow_depth_tests37.35及两目录）。目录1390→1435，源债务2167→2121；代码行42181→42215，跨模块边491→494，其他债务约束未增。无预览包，仍继续剩余业务与页面迁移。

连接详情片（2026-12-07）：inspector-build及tests-build产品/连接目标成功。原生三用例5 passed/1737毫秒，长路径复制用例出现一次OpenClipboard警告但断言通过；不据此推定系统剪贴板持续可用。语言往返保持19字段和复制控件身份、真实元数据、策略组值、滚动位置、0规则意图/操作回执；复制保持完整原路径。英文原图发现Destination IP / Port标签自然宽度挤压IPv6，按共享DrawerLabelMinWidth固定键轴并换行后重建axis-build；axis-native4 passed/1599毫秒，修正原图已直接审视，IPv6完整、标签换行、保留单一滚动所有者。axis-tests三项首轮全部通过18.57秒（连接18.14及两目录）；修改前完整连接片亦通过18.25秒，未用其替代轴修复后资格。目录1339→1390，源债务2218→2167；代码行42149→42181，跨模块边488→491，债务门禁未增。产品预览仍待完整迁移，候选差异及其他页面继续。

连接目录片（2026-12-07）：connections-build首次因ActivityTableModel缺少QCoreApplication头失败；补明确include后rebuild测试编译发现新增headerData调用缺DisplayRole，修订测试参数后tests-rebuild产品及连接目标成功。两次首错日志保留，没有改Qt默认参数或产品行为绕过。connections-native五检查点通过10853毫秒，包含源model不reset、稳定索引/原metadata/数字排序、暂停采样的语言往返无HTTP/回执/toggled、选中/列宽/偏好和过滤表达式保持。英文暂停页原图已审视；冻结列宽下长状态会省略，完整值可在tooltip读取，未在语言回调自动改列宽。

connections-tests三项首轮全部通过17.76秒（connection_view_tests17.37及两目录检查）。共享模型只发呈现roles/headerDataChanged，页面分离refreshPresentation，语言不setRows/消费返回书签，选项不changed/applySearch/重启debounce，源错误就地重译。目录1238→1339，源债务2324→2218；详情抽屉仍待下一片，不以目录测试替代详情迁移。无预览包。

网站与搜索片：website-build/final-build及directory-metadata-build产品、网站与工作流目标成功。初次目录刷新有两条Settings缺译（WebDAV/Runtime settings），已补齐；该次PowerShell外部断言失败未阻断后续命令，后续命令加显式LASTEXITCODE检查，未复用未完成目录资格。website-native4 passed，但夹具无活动配置导致截图只有空态，不能算卡片审视；补活动配置和真实WidgetStyle/UiTheme后重做。

website-final-native首次待测刷新断言失败：旧中文快照也含42 ms，等待该值不能证明英文回调已执行；改等待英文Selected node后再检查42 ms和running。网站完整CTest的同一失败及一次诊断重试保留在website-tests.log。search-native首次实际目录标题与测试路径不一致，追溯发现ActionRow没有settingSearchName而依赖手工面包屑；共享ActionRow构造/setTitle维护元数据，自动目录按原控件身份索引，同anchor只合关键词；新增实际owner路径及唯一性断言通过，未恢复旧“常用”分组。

website-reviewed-native4 passed/1813毫秒、search-reviewed-native3 passed/1341毫秒；卡片/打开时快照/目标校验草稿和英文搜索原图已直接审视。截图发现快照拉高同排卡片，改网格卡片顶部对齐后相邻卡片恢复自然高度。语言往返不发请求、不重建卡片、目标model/reset/dataChanged均0、不保存草稿，快照在后续重测时仍为42 ms。website-search-final-tests四项首轮全部通过48.82秒（workflow_depth_tests35.80、website_tests12.60及两目录检查）。目录1176→1238（含21英文标准），源债务2401→2324；代码行42071→42116，跨模块边482→484，机检债务未增。文档/合同/token/隐私/测试映射/功能大纲/分层通过；未打新包，其余页面和错误继续迁移。

托盘片：tray-build产品及主UI目标成功；tray-native原生四用例加初始化/清理共6 passed/0 failed，8070毫秒。打开菜单/缓存延迟及测速进行中的中英往返保持QAction身份、activeAction、成员勾选与pending，无新请求、取消或operationFinished；通知不重放。英文组菜单原图已审视，动作、失败与延迟列完整。目录1122→1176，源债务2455→2401；代码行42057→42071，跨模块边481→482（domain状态标签接入QtCore翻译），约束债务指标未增。未构建预览包，其他显示和错误迁移继续。

日志片：静态文字和QAction由UiText绑定，语言回调只更新筛选标签、空态和浮动动作几何；不调用refresh/rebuildView/applyStream，不重置采集timer。导出工具按钮只继承QAction文字，取消重复renderer。logs-build产品/主UI/连接视图目标成功。logs-tests首轮log_pause_clear_ui4.45秒及两项目录通过；log_commands_ui旧夹具仍用未固定语言的“级别”断言而失败，两次结果保留。ConnectionViewTests显式zh_CN后仅重建该目标，log-commands-tests首轮通过4.32秒；未改默认语言或实际命令。

新增代理/隧道暂停文档双语测试：document实例/正文/选择/滚动/查询/level代码/全来源日志保持，contentsChanged/indexChanged/toggled均0；调试流中语言往返无新HTTP请求、原timer继续且不重启、采集保持选中。logs-native为3 passed/0 failed/1185毫秒，代理和隧道英文原图均已直接审视，工具条完整、正文/选择可见。目录1068→1122（1101中文+21英文标准），源债务2509→2455仅收紧；后台历史日志不做反向翻译，其他任务继续，无包。

告警源文本片：AlarmPresentation保留title/explanation源值和兼容显示快照，FeedbackSync仍唯一分类恢复目标；AlarmDialog只绑定呈现，不读Controller或重新分类。技术原因保持原文，原文构造的测试/外部原因不被反向匹配。TaskFooter自定义标准按钮名增加源值重载，在Qt重置标准文字后渲染；Done/完成不被Close覆盖。feedback-source-final-build产品/主UI目标通过；feedback-tests五项首轮全过45.49秒（状态栏、反馈路由、通用控件及两项目录）。新增真实告警语言往返保持技术原文和恢复目标，零点击；原生feedback-native为3 passed/0 failed/799毫秒，英文深色120%原图已直接审视，说明/技术原因/复制/恢复/完成完整可见。

目录1032→1068（1047中文+21英文标准），中文源候选2545→2509；规模/边数由本片度量输出收紧登记，无新增持久或权限协议。其他业务错误、页面及最终打包仍进行中，本片未生成预览包。

上述源绑定/布局追加的最终结算：shared-layout-regression中10/12通过，appearance_prefs_tests暴露一般LayoutRequest触发窗口回弹（Hotkeys主动780×500后被增高582）；appearance_tests曾在brandSignature场景发生SEGV，单场景GDB未复现崩溃，只观察到默认英文下硬编码144侧栏断言失败（实为185），原崩溃根因未确证，不反推成布局原因。窗口重测触发器改为LanguageChange/FontChange，增加主动resize不回弹反例；外观夹具显式中文后宽度实际146，按既有I18N自然宽度合同改为折叠/展开恢复实际初值并继续检查全局上限、所有入口和对齐，没有改产品侧栏宽度。原始回归/重试失败日志均保留。

layout-policy-final中appearance_prefs_tests21.86秒、backup_tests18.00秒首轮通过；旧144断言仍失败并保留后，仅重建外观测试（sidebar-roundtrip-build），最终appearance_tests首轮通过69.79秒，无崩溃。task-policy-native新增几何+手动resize反例为3 passed/0 failed/1371毫秒；core-native为3 passed/0 failed/834毫秒，英文原图已直接审视，历史/维护动作/路径字段完整、选中身份保留。相同源文本机制的13项集成证据沿上段；最终全量冻结仍需一次默认集成，未将本片局部通过当作全量包资格。

当前目录1032消息=1011中文词条+21英文标准；源债务2932→2545，已移除候选的基线棘轮仅收紧子集，剩余显示/后台文本不隐藏。规模554/41582→558/42020（新增LocalizedText/UiText两对文件）、cross-module462→478；新Widgets独立测试目标使CTest139→140、exe60→61、testexe53→54。Controller头仅增服务恢复bool一行，依赖者61/闭包36/直接include23不变；JSON债务448/145/484和层违规0不变。最终文档219/CONTRACT233/隐私250、token/目录/测试接线/功能映射及架构边界通过；其余任务继续，尚无包。

完整迁移追加（进行中）：引入domain/LocalizedText与ui/UiText；源键/按值参数、嵌套参数、百分号原文、最新绑定覆盖、销毁与重入、拒绝编辑正文均有替身测试。Result保留不可变源值且error改写自动失效，脱敏不能经重译恢复；Translator由独立候选替换而非原位load，后台render与主线程100次切换测试通过。QtCore单元与Widgets独立绑定目标不链接引擎/UI整库。新增英文源调用与TS目录的双向提取缺失门禁及错context反例。

稳定状态修正：节点IsGroup/DelayFailed角色取代中文比较；WireGuard服务恢复用显式service_issue/recovery_target；HTTP504、Network TimeoutError及本地计时器用timeout事实。Geo使用scope/policy_code/custom_source，检查结果与本地/远端备份历史缓存原位重译，版本、路径、密码/周期/选择不改；Regions显示名分离自多语匹配TSV，缓存只保存英文源和代码。备份计划/创建恢复及相关profile校验错误、内核管理菜单/详情/历史已迁移；其他Controller错误与独立任务仍未完成，不能称全局交付。

初次文本值构建因QString无QStringList动态arg重载失败（text-bindings-build），改为一次源占位符替换避免用户参数中的%被再次解释；第一次节点模型链接漏接domain（stable-states-build），新增button重载暴露旧button({})歧义（stable-states-rebuild），已显式QString空值。BackupErrors helper原名text与局部text冲突（backup-source-final-build），统一为localized；首次反向层依赖已纠正为domain值，并以隐藏Message实现保持Controller头闭包36、边界0与JSON债务448/145/484不变。所有原始日志保留。

首次12项回归仅Geo/备份新测试在LanguageChange排队回调执行前立即断言而失败（bound-consumers-tests，含两次结果）；改为QTRY等待真实结果，没有改产品数据行为。最终source-binding-qualified-build与13项source-binding-qualified-tests首轮全过88.45秒：翻译值/绑定/节点模型/LinkState、WG、工作流、WebDAV、服务、Geo、备份、网站及目录。Regions原生3 passed/0 failed/574毫秒；Geo原生3 passed/0 failed/930毫秒；备份原生5 passed/0 failed/4385毫秒。均临时数据/假平台，不写宿主代理或路由。

截图source-binding-native审视未通过：remote-plan-en-dark英文120%标签裁切，local-plan-en分区空白过大。第一次去stretch/补行高仍未消除Qt缓存（layout-repair、layout-geometry、layout-diagnostic及layout-invalidation原图/日志保留）；统一行高测量和实际排布后文字不重叠但祖先视口仍裁切（layout-arrangement）。补有限TaskDialog布局后重测及祖先视口断言；task-refit-native为3 passed/0 failed/1360毫秒，已直接审视最终浅色本地与深色120%远端原图，所有字段/底部动作可见、分区不等分留白。扩大会消费同一FormLayout/TaskColumns的回归进行中，未结算最终通过。

一次附加构建在前一构建未结束时启动，Ninja restat因并发占用失败（shared-layout-additional-build）；等待原构建完成后串行重建成功（additional-rebuild），没有改产品或放宽检查。后续构建保持串行。内核管理语言断言及新的共享几何回归包含在shared-layout-regression候选，结果待追加。全量迁移/包资源/最终默认集成仍未完成，无预览包。

第十三片链接导入与移除预览：NodeLinksEditor按稳定Hint枚举及缓存结果重译提示/表头，不改变revision、不发changed、不重查链接。NodeLinksImportDialog与ProxyRemovalDialog分别拥有导入暂存和引用呈现，以current/available/stage回调连接目录；两者不直接依赖Controller，不发布配置。移除缓存Result、kind/name角色就地更新前缀，保留项身份、选择及滚动，最多显示100引用；stage前再次校验新鲜度和可用性。目录仍唯一拥有before/版本/草稿与拨号链裁剪，异步回送保留owner/子窗口QPointer。解析器/Controller原始错误仍是未完成迁移范围。

产品/节点编辑/链接及主UI测试目标构建成功（i18n35-node-tasks-build.log）。首次五项CTest全过35.26秒（node-tasks-tests.log），含workspace_profiles_ui；原生新增两槽含init/cleanup共4 passed、0 failed、1.503秒（node-tasks-native.txt），但截图审视发现紧凑预览上限使独立窗口产生大间距，不作最终视觉资格。新增显式useTaskPresentation只让独立任务的预览列表填剩余高度，紧凑入口默认上限不变；产品及两个受影响测试重建（node-tasks-layout-build），最终原生4 passed、0 failed、1.553秒（node-tasks-final-native.txt）。已直接审视最终英文深色导入/移除图，输入/检查/预览连续、底部动作完整，移除列表保留所选引用；初版图保留。

最终四项CTest首轮全过31.09秒（i18n35-node-tasks-final-tests.log）：链接12.49秒、节点编辑18.31秒与两项翻译目录。新增断言涵盖检查中切语言/改输入、旧结果失效、解析失败原reason且不暴露凭据、表头/项/选中/定义不变且零changed/modelReset、过期/暂时忙阻止stage、修正后只stage一次、无额外freshness读取、100条引用预算及零平台写入。使用隔离假平台/回调替身与现有真实目录集成，不等于系统代理/WG资格。

规模550文件/41463→554文件/41582，新增两对独立UI模块；cross-module458→462为公共TranslationScope及显式Result合同，Controller头依赖者仍61、边界0。QJsonObject行444→448/文件143→145/出现480→484为导入stage定义与移除缓存Result，未新增持久格式/路由/运行依赖，未放宽债务阈值。目录697中文/21英文标准，2932个中文候选待迁移；全局任务仍进行中，无新包/发布。

最终219链接/230CONTRACT/250隐私文件、token/翻译/测试接线/功能映射/架构边界均0发现，度量0 drift；最终浅色导入原图亦已直接审视。新增公开接口仅补ownership/异步回送简短注释，产品行为与已验二进制逻辑不变。

第十二片节点目录与定义编辑：目录重译在原model上更新标题/菜单/空态/呈现回执，不调用refresh/loadEntries；搜索、选中项和滚动保持。EntryEditState枚举分离Unchanged/Edited/Removed与显示文字，颜色不再匹配中文“已移除”；Delegate按当前文字自然宽度安排状态，可访问描述同步。重置/导入/移除的父级回执保留参数，保存失败原reason保持，不反向解析译文。

定义表单抽为独立ProxyDefinitionDialog/ProxyDefinitionDraft，以current与stage回调连接父目录；不依赖Controller或写配置，目录继续拥有saved/draft/expected。复用YamlFormEditor、ContextNote与TaskFooter，名称/YAML一致性、空白/重复/64KiB限制和过期源拒绝保持。ContextNote自己的语言renderer更新帮助入口，setContextNoteText更新内容不改变展开状态。回调替身验证不新鲜不stage、错误跨语言保留、原始YAML/名称不变、重复拒绝及修正后只stage一次；真实节点/组入口、取消和保存失败由现有集成覆盖。导入/移除子任务与其他后端错误仍未迁移。

首轮目录扩大回归暴露workflow_depth_tests旧夹具未固定语言，中文计数/导航/搜索断言遇到英文（i18n35-proxy-directory-tests.log，failures-20261206-182159）。显式zh_CN后仅搜索目标排序断言仍失败（directory-verified-tests，failures-20261206-192823）；期间把预期直接改为可见分组仍失败（workflow-fixture/target），实际输出和源码对照表明同分区Language项先匹配，外观项仍来自手工General面包屑。改为查找可定位的外观结果而不依赖首条排序，单场景3 passed、0 failed、432毫秒（workflow-target-final），流程集首轮通过35.24秒（workflow-final-tests）。手工面包屑与目录owner统一留在I18N35待办，未改产品搜索排序或弱化草稿/定位断言；原始失败保留。

产品/受影响目标重新构建（i18n35-definition-build.log），最终六项CTest首轮全过84.46秒（definition-tests.log）：工作区20.11秒、流程37.91秒、节点编辑19.24秒、YAML表单6.87秒及两项翻译目录。原生目录最终槽含init/cleanup共3 passed、0 failed、1.279秒（proxy-final-native.txt），实际审视最终proxy-directory-en与前轮深色大字目录原图，英文状态/搜索/动作完整，未重建模型或增加平台写入。

定义原生初验3 passed、0 failed、1.940秒（definition-native.txt），审视英文过期与重复错误图；复核发现show前resize被窗口规格覆盖，不作为窄窗资格。补实际宽度断言后640失败，实际720（definition-final-native.txt）；现行textEditorWindow最低720 DIP，测试改按全局下限在show后调整，不修改产品规格。重建夹具后最终3 passed、0 failed、2.090秒（definition-minimum-native.txt），直接审视720 DIP/深色/120%重复错误原图，错误换行与确认/取消完整，凭据仍掩码显示。其内部字段列表沿用唯一滚动面，不称所有字段一屏可见。

规模548文件/41336→550文件/41463，cross-module455→458，Controller依赖者61、边界0和既有规模债务阈值不变；新增两个独立定义组件文件，未新增产品依赖/路由/持久格式。目录664中文词条/21英文标准，余2965个文件内中文候选。全局迁移仍进行中，无新包或发布。

最终219份链接/228份CONTRACT/250份隐私文件、token/翻译/测试接线/功能映射/架构边界均0发现，指标0 drift。目录最终深色大字原图亦已直接审视。

第十一片DNS与共享YAML表单：YamlFields标签按当前语言投影，key/kind/choices不变；共享编辑器只重译标签、固定选项、占位、来源和提示，不调用fill/pump/enqueue、不发activityChanged、不清空待同步patch/凭据或引用选择。复杂字段与失败待同步输入中英往返，原始YAML保持；有限选项按itemData重译。DNS视图/菜单/动作、保存失败包装和已有查询结果重译，最后Result缓存只用于显示，不重新inspect/query。YAML纯解析错误及Controller原始错误仍未迁移，当前不称所有错误已双语。

首次lupdate报告choiceLabel初始化括号多余（i18n35-dns-lupdate.log），构建前修正；最终lupdate无发现、615个既有源词条（dns-lupdate-final.log）。产品/表单/DNS/工作区目标重建成功（i18n35-dns-build/final-build.log）。原生两个新增槽含init/cleanup共4 passed、0 failed、2.640秒（i18n35-dns-native.txt）：保留失败未同步草稿、原始YAML、引用选择、密码掩码/原文、复杂字段禁用、当前DNS视图/来源预览和保存失败草稿，零平台写入。直接审视dns-editor-en、dns-editor-en-dark-narrow及group-en原图，英文标签/固定选项/动作完整；共享字段列表继续由唯一内滚动面拥有，未新增外层滚动或隐藏参数。

最终六项CTest首轮全过39.67秒（i18n35-dns-tests.log）：设置DNS2.36秒、工作区19.21秒、DNS11.88秒、YAML表单5.92秒及两项翻译目录。DNS集成使用本机回环解析器和隔离内核，验证结果中英双向刷新、域名/视图不变、真实请求计数不增加；不写宿主代理/路由，不等于外网DNS或真实接管资格。规模548文件/41271→548文件/41336、cross-module453→455为两个UI容器接入公共TranslationScope；Controller依赖者61及边界0不变。目录615中文词条/21英文标准，余3012个中文候选。全局迁移仍进行中，无新包/发布。

最终只将TS整理为既有稳定顺序以缩小评审diff，翻译资源及受影响目标重建（i18n35-dns-catalog-build.log），新增两槽再验4 passed、0 failed、2.553秒（dns-catalog-final.txt）；未重复生成相同截图。219链接/226CONTRACT/250隐私文件、token/翻译/测试接线/功能映射/架构边界均0发现，度量0 drift。

第十片TUN排版与任务外壳复核：用户指出tun-en整体排版不合格，前片仅确认文字完整，漏审布局；原截图不再作为视觉通过证据。根因是多行路由自然宽度参与FormLayout短字段断点，触发全部标签/字段上下排，加上服务/参数两大卡等分放大高度差。先分离路由块的试版仍有等分空洞，继续改为顶部服务摘要、卡内基础/路由短表单自适应分组及底部全宽路由；短字段用全局语义宽度，空动作容器/空事实不占行。技术事实只显示实际返回且属于当前scope的项，不以缺失冒充成功；维护动作与OS安全闸门不变。早期tun-layout-native/tun-composition-native保留，最终以tun-final-native为准。

最终产品/受影响测试重建（i18n35-tun-layout-final-build.log、tun-narrow-build），原生两槽含init/cleanup共4 passed、0 failed，9.799秒（i18n35-tun-final-native.txt）；25组平铺布局场景涵盖中英文/明暗/100与120%/服务已安装、未安装、读取失败，附加640 DIP英文深色大字窄窗；标签与控件垂直交叠、全部有效字段处于祖先视口、无额外滚动/折叠均有断言。直接审视最终英文常宽、英文窄窗深色120%与中文未安装原图，标题/标签/字段/路由及底部动作完整，原左右空洞已消除。

TaskWorkspace现在监听当前挂载editor的windowTitleChanged，只重绘Tab/标题，独立根任务同步外壳/context标题；后台条目改名不触发requested或切换当前任务，旧实例迟到信号不覆盖替代实例。新增真实代理排除草稿的中英往返、零平台写入与后台/旧实例反例。首轮工作区两次60秒超时（i18n35-task-title-tests.log，failures-20261206-152515），新增夹具清理调用close触发未保存草稿确认；改为直接销毁夹具，不改变产品关闭保护。修订后两槽含init/cleanup共4 passed、0 failed、249毫秒（task-title-cleanup.txt）；原生外壳英文标题图已审视，首次59.383秒native记录保留，不作最终清理性能资格。

最终五项定向CTest首轮全部通过58.09秒（i18n35-tun-layout-verified-tests.log）：TUN36.39秒、设置DNS2.42秒、工作区18.98秒与两项翻译目录检查。219份链接/226份CONTRACT/250份隐私文件、token/翻译/测试接线/功能映射/架构边界均0发现，度量0 drift。

共享服务消费者已重链接（i18n35-shared-service-consumer-build.log），wireguard_ui首轮通过6.58秒（shared-service-consumer-tests.log），仅隔离假平台，不推导真实WireGuard连接资格。

规模548文件/41246→548文件/41271，cross-module453、Controller依赖者61和边界0不变；目录527中文/21英文标准，剩余3101个中文候选。全局国际化仍进行中，没有新包/发布。

第九片TUN：参数、单位、有限选项、动作和纯路由校验改英文源；接口查看器缓存最后观测，语言刷新只重绘表头/启用状态，不重复查询接口。新增中英往返测试保持协议栈、MTU、原始路由草稿和接口选中行，非法/0仍阻止提交，平台写入/服务安装和接口读取次数不增加。首编译漏测试QTableWidget头文件（i18n35-tun-build.log），补齐后产品及相关目标构建成功（tun-final-build）。五项CTest首轮全部通过55.27秒（i18n35-tun-tests.log），其中TUN34.30秒、工作区20.56秒；原生新增槽含init/cleanup共3 passed、0 failed（tun-native.txt），tun-en原图已直接审视，参数/校验/动作完整。服务后端错误和其余编辑器仍未迁移，不以本片推导全局完成。

规模548文件/41207→548文件/41246，cross-module452→453，Controller依赖者61/边界0不变；527中文词条/21英文标准词条，3101个中文候选待迁移。没有新包或发布。

第八片快捷键：动作目录titleSource为英文源，hotkeyActionTitle按稳定ID即时翻译，append-only索引、PortableText及注册协议不变；录制按钮/分组/动作/校验/冲突提示随语言更新，不调用start/stop/configure。新增录制中切换语言、组合键草稿、冲突校验双语及注册次数/平台写入不增加反例。首轮四项CTest通过12.20秒（i18n35-hotkeys-tests.log），扩大工作区五项通过33.60秒（hotkeys-verified-tests）。

首张原生hotkeys-en-recording发现固定宽度按钮裁字；按两态文字测量后第二张发现长标签挤出按钮，进一步让共享SettingRow标签按词换行。最终原生槽含init/cleanup共3 passed、0 failed（hotkeys-final-native.txt），加入field宽度不超过viewport、所有录制按钮完整处于内容rect的断言；最终原图已审视，Cancel/Record完整、长动作换行、录制会话保持。此前两版图保留，不以测试绿代替视觉通过。产品/快捷键/工作区/偏好消费者已重建（hotkeys-wrap/geometry-build）。

规模548文件/41190→548文件/41207、cross-module451→452，Controller依赖者61、边界0不变。488中文词条/21英文标准词条、3141个中文候选待迁移；未打新包或发布。

最终共享行换行修订后六项CTest首轮全部通过57.33秒（i18n35-hotkeys-final-tests.log），其中工作区23.01秒；226份CONTRACT/219链接/250隐私文件与token/翻译/测试接线/架构边界均0发现，度量0 drift。

第七片代理排除：编辑器、默认/保存/丢弃动作、过期提示及三个纯校验错误改英文源/中文TS；分号归一化、大小写去重、64项/2048字符界限、saved_/expected及Controller恢复事务均不变。中英往返保持原文、局部错误不回显输入、无平台写入/登录写入/额外提交；原生localeSwitch槽含init/cleanup共3 passed、0 failed（i18n35-bypass-native.txt），bypass-en已直接审视，正文/动作完整。

首轮五项回归中排除/翻译四项通过，但flat_workspace_tests两次60秒超时，另次复查亦超时；停点不同。独立两槽4 passed、0 failed（bypass-flat-isolated），直接全组26 passed、0 failed但78.246秒（bypass-flat-direct），没有将其当成60秒门禁通过。临时取HEAD中修改前的ProxyBypassDialog/Validation做对照并在finally恢复当前修改；初版脚本缺工具链/字体环境而提前退出，修正后基线门禁21.44秒通过（bypass-baseline-result/build/tests）。恢复当前源码重新构建，最终原门禁五项首轮通过22.87秒，其中工作区20.06秒（i18n35-bypass-restored-tests.log）。前后对照不支持新增功能导致持续回归；超时根因未确定，不冒称已修复性能或提高TIMEOUT。

本片规模548文件/41178→548文件/41190，跨模块450→451；中文456条/英文标准21条，3171个文件内中文候选未迁移。公开版仍0.1.17，无新分发包。

第六片运行参数与丢弃确认：窗口标签、有限选项、文件选择文案、确认动作与失败/冲突包装改英文源；Qt语言刷新保持当前端口/路径和itemData。保存失败原始reason单独保留，本地化包装随语言更新；外部修改仍由原sameRuntime快照判定且禁止提交。产品/UI/翻译/偏好目标重建（i18n35-runtime-build.log），偏好/设置值/翻译与目录共5项CTest首轮通过24.39秒（i18n35-runtime-tests.log）。原生正常语言重译+失败保留、外部冲突两槽含init/cleanup共4 passed、0 failed（i18n35-runtime-native.txt）；直接审视runtime-en-failure，标签/选项/失败原因/确认动作完整，草稿和未授权写入边界保持。上述结果不可推导其他编辑器覆盖；当前443中文/21英文标准词，3184个中文候选待迁移。

本片规模548文件/41161→548文件/41178，cross-module449→450，仅运行参数到公共TranslationScope；原有Controller依赖/边界与规模债务不变。没有新包或发布。

最终测试程序仅将新增不安全findChild链改为requireChild后重建，两槽再次4 passed、0 failed（i18n35-runtime-final.txt）；219链接、226CONTRACT、250隐私文件与token/翻译/架构/测试接线均0发现，指标0 drift。

第五片设置目录：主设置、搜索、DNS摘要、备份入口、应用更新、权限服务与链接关联均改英文源/中文TS，中文词条421、英文标准词条21；余3206个文件内中文候选。TranslationScope的QtCore测试检查事件合并、登记顺序、目标销毁及owner销毁后取消；不链接UI验证其生命周期。搜索在子容器刷新后按元数据重新登记，不读编辑值；图标/行布局/目录搬移改为稳定ID或显式属性。更新保留源键与参数，关联/服务从最后观测重绘，不新增读取或业务命令。

构建i18n35-settings-components/fixtures/owner-build通过，产品及受影响测试均重建；关联/TUN/偏好三项CTest通过，59.32秒（i18n35-settings-editors-tests.log），初次六项目录/规则/DNS/翻译回归通过31.18秒（i18n35-settings-final-tests.log）。语言事务旧测试原只期待裸“语言”，目录重译后正确携带分组上下文，首轮失败已保留settings-tests，改为检查稳定目录标题并等待语言队列，不删可访问上下文。新增测试检查中英双向切换、搜索词/未提交地址/选中值、更新版本提示同步，以及平台写入0、服务和关联读取次数均不增加。

原生settings-visual含两个槽及init/cleanup共4 passed、0 failed；直接审视英文顶部/底部和dark/120%/840×600截图，初版英文关联按钮裁切、托盘组合框省略、窄栏文字与状态灯拥挤均保留。缩短动作名称、有限选项AdjustToContents并增加有上限的本地化导航预算后，settings-budget原生槽含init/cleanup共3 passed、0 failed；新顶部/窄窗原图显示Show window完整、导航文字和灯分离，底部更新/诊断无溢出。设置保留唯一滚动面；截图中语言值来自夹具保存的zh_CN而临时translator为en，真实设置保存入口另由languageMenu槽验证。未把临时语言夹具显示当成偏好写回。

规模实测从546文件/40973行→548文件/41161行，cross-module edges440→449为各UI容器到共用QtCore重译owner；Controller依赖者61及边界违规0不变。updateSidebar归工作区容器实现文件，超600行文件仍2，未放宽债务阈值。其余独立编辑器/业务错误/全局动态刷新和分发仍未完成；本片无新包/发布。

最终owner构建后十项定向CTest首轮全过、97.48秒（i18n35-settings-verified-tests.log）。219份链接/226份CONTRACT/250份隐私文件、token/翻译/测试接线/功能映射/架构边界均0发现，度量0 drift。截图库和失败记录均保留在build，未入源码提交。

第四片Qt标准词条：对照已安装锁定Qt6.10.2翻译上下文，仅手工维护标准按钮/详情入口21条中英文短词；未复制第三方QM或开发DLL。英文同样装载明确词条，避免系统中文默认影响Save/Cancel。两目录编入域库资源，校验覆盖全部TS；提取锚点防止lupdate丢弃框架词条。产品/规则/Core-only翻译目标重建成功（i18n35-standard-final-build.log）；4项CTest首轮通过、10.84秒（i18n35-standard-final-tests.log），Windows原生按钮槽含init/cleanup共3 passed、0 failed（i18n35-standard-native.txt）。目录196条中文及21条英文标准词，源码546文件/40973行；其余标准控件与原生OS对话框语言仍未验，不称全局完成。

第三片共享StatusSentence与控制tooltip：英文源/中文TS累计175条；相同事实中英文词变化，但语义色与用户配置名不变，英文On与中文既有断言均测。产品及相关目标构建成功（i18n35-status-build.log）；translation/rules/catalog/self-test/status_bar五CTest首轮通过，17.31秒（i18n35-status-tests.log），状态词/未知观测/实时投影三槽含init/cleanup共5 passed、0 failed（i18n35-status-projection.txt）。源码546文件/40947行，新增两条QtCore include，无边界方向变化；余3443个中文候选。服务错误内容判断保持原样并列为未完迁移，不把内部判断当成可直接翻译的UI文本。

第二片导航：ViewIds/Route、侧栏双段、页面项、总览状态投影与折叠提示累计157条TS；MainWindow LanguageChange就地更新，不调用navigate。产品/规则/主UI/工作区/Core-only翻译目标重新构建（i18n35-navigation-complete-build.log）。原生语言事务槽含init/cleanup共3 passed、0 failed（i18n35-navigation-native-verified.txt），navigation-en原图已审视，侧栏英文完整、原路由Settings不变；截图设置内容仍中文，明确尚未全页迁移。导航切片实测546文件/40945行，其他架构指标不变。

最终重建后六项定向CTest再次通过（i18n35-navigation-complete-tests.log，33.20秒）；219份链接/225份CONTRACT/250份隐私文件、token、翻译目录、UI测试接线及架构边界均0发现，架构指标0 drift。该结论只覆盖本切片，不替代余下全局迁移或发行资格。

扩大回归首次暴露语言行未登记settingSearchName/settingsEntry，flat_workspace_tests失败；补共享登记并删除重复搜索anchor，再暴露旧目录入口清单漏新增行；同步实际入口清单后六项全部通过（i18n35-navigation-final-tests.log，31.40秒）。原生单槽又发现保存完成信号早于Windows队列中的LanguageChange；断言改为等实际导航文字刷新后检查，未以固定sleep或重建界面规避。首次失败记录navigation-tests/verified-tests/native保留。设置目录现在每次按locale投影，不缓存首次中文/英文结果；中文候选剩3461条，仍需分类迁移。

规则Builder/Delegate共享中文说明与稳定itemData；新增进程名/路径的通配、正则，保留精确匹配。锁定cores/mihomo.exe隔离校验六种规则及非法正则拒绝共7项通过（build/i18n35-core-rules-0da7b8d08f304cd68fdf64c6955055b9/result.json），不监听、不写系统代理。真实正则兼容性由内核判断，不以Qt语法冒充。规则源、用户名称及策略代码不翻译。

QtCore Translation负责system/en/zh_CN与资源，98条完成TS由LinguistTools生成QM编入静态域库；设置语言走既有加密偏好事务，语言单独更新不启动Core或写系统代理/登录项。失败保存保持原偏好；缺失/未知旧值回退system。translation_tests、rules_tests、translation_catalog及self-test最终4/4通过、10.94秒（i18n35-footer-tests.log）；EngineTests语言事务专项含init/cleanup共3 passed、0 failed（i18n35-language-persistence.txt）。未把全局中文候选库存当作已翻译。

原生三槽含init/cleanup共5 passed、0 failed（i18n35-native-verified.txt）；直接审视rule-builder-en/zh及d07-rules-100-960原图，完整英文短名称、中文说明及本地化DIRECT标签可见。规则范围、搜索、表格及输入草稿在语言切换时保持，表头与操作文字更新；不重建单元格delegate。原英文字段过长截断，改为Process name (regex)后重建截图；中文仍保留完整说明。

首次lupdate缺匹配Qt6Qml开发依赖，改用已安装同版本开发工具路径；未向运行包增加该DLL。早期测试上下文误写为非命名空间类，修订准确Qt上下文。动态刷新首轮rules_tests失败：QDialogButtonBox在子控件LanguageChange覆盖父级“Save rules”；公共TaskFooter增加显式动作文字保留，修复后4项通过，原始i18n35-live-tests.log及native-final失败证据保留。测试另加locale作用域回退，防止失败污染后续测试。

架构HEAD对照541文件/40675行→546文件/40925行；新增域QtCore翻译owner、独立规则Builder与callback语言行，Controller依赖者仍61，边界违例0；cross-module edges438→440，CTest136→139。中文源码候选3540条尚含内部比较/搜索词，需分类后逐片迁移；导航、其他页面、错误、全局重译及Qt标准资源尚未完成。没有新打包或发布，公开版仍0.1.17；其他平台、宿主网络接管与长期资格未跑。

## RT34 连接进程与隧道启用（2026-12-06，本地完成，未发布）

根因及范围：ActivityTableModel已支持metadata.process与processPath文件名回退，字段为空显示“—”，不是列宽隐藏。固定内核源码归档证明默认find-process-mode=strict，只在进程规则需要时查找；受控合成未覆盖此字段。ConfigBuilder现统一always，来源同名字段记managed_fields，原始YAML/规则不变，不在UI增加OS查询。隔离固定内核实测同一回环CONNECT：strict返回空进程/路径，always返回python.exe及路径（build/rt34-core-probe-5fcc046f959248bb8dac7a44d9cbf0f2/result.json、rt34-process-probe.log），system_proxy_writes=false；新配置需经既有重建/重启事务采用，旧连接不能补出当时未采集的进程。远程来源或受保护进程仍可能无法识别，不以缺失冒充成功。

隧道已有配置仍显示“选择配置”，源于blocked让tunnelControlView切到错误的fallback；同时Controller以ProxyState::Owned硬拒绝WireGuard，SessionGate与UI反向禁止任何租约下的系统代理。按ADR0094现保留选中配置开关，blocked只禁用并显示实际原因，兼容入口也不再按配置数量误称选择；健康active分流允许独立系统代理及既有意图恢复，connecting/pending、代理TUN、路由/服务/删除保护仍保留。全隧道/候选仍需查看配置。WireGuard不修改WinINet，不自动关闭另一链路或修改绕过规则。

构建rt34-final-build.log与rt34-followup-build.log通过；补兼容入口调用共享helper首编译漏include而失败（rt34-home-build.log），补显式LinkHelpers include后rt34-home-final-build.log通过。最终产品及相关测试均重建。配置三槽5 passed/0 failed（含init/cleanup，rt34-final-process.txt）；SessionGate单独13 passed/0 failed；StrictFlaky的session_gate_tests、wireguard_profile_tests、wireguard_ui三项首轮全过，8.37秒（rt34-final-regression.log），已加入服务失败保留Owned代理快照、零平台写入反例。最终两个UI消费者槽4 passed/0 failed（含init/cleanup，rt34-ui-final.txt）。引擎完整CTest首轮通过，142.94秒，XML 93 pass/0 fail（rt34-engine-regression.log、engine-tests.xml）。

connection_view_tests首轮受限环境60秒超时，自动复测仍超时，失败XML显示模拟回环connectionsCurrent未成立；原始rt34-regression.log及build/test-temp/failures-20261206-104420保留。获得本机回环通信权限后同一重建程序首轮通过，19.49秒（rt34-connection-native-permission.log），未以超时重试冒充首轮全绿。独立内核探针首版还误写YAML流式规则及受限socket失败，修正规则引号并在允许回环环境复验；未修改内核二进制或宿主网络配置。

原生selectedTunnelKeepsConnectControlWhenBlocked覆盖明暗/100与120%/1040×720及840×560/ready与TUN blocked，3 passed/0 failed（含init/cleanup，rt34-native-final.txt），八张rt34-native-final截图生成并直接审视浅色正常与深色大字正常/阻塞原图。初版截图夹具只改UiTheme，stateChanged按Controller偏好恢复系统主题，导致深色标签错误；已在真实偏好owner设置主题和文字比例，原rt34-native保留不作最终深色证据。开关保持可见、文字完整、不退回“选择配置”。

架构实际HEAD归档对照：541文件/40664行→541文件/40675行（rt34-architecture-before/after.json），仅增11行净产品逻辑，债务阈值不放宽。边界检查OK、指标0 drift、token 0 hits、224份CONTRACT/218份Markdown链接/249份隐私文件检查均0发现。实现/自动检查和原生截图已完成；未打新包或发布，公开版仍0.1.17。真实系统代理+WG路由/DNS并行、握手、干净机、其他平台及长期/性能资格未跑，不能由纯闸门测试推导。

## NS33 0.1.17发布与公开回验（2026-12-06）

最终冻结8b324aab7b595ca3c57265303ab0c413ca3ae7a9（v0.1.17）；Windows流水线47538258522成功：全目标构建、135项默认回归零失败（713.35秒，system_test_guard按受控资格规则跳过）、39文件包内完整性与原生启动、Schannel TLS/托盘/页面覆盖、NSIS全链、源码及独立更新签名均通过。installer-smoke/660026035865434dae32a7bb1726bbe9/result.json确认安装、修复、99.0.0在线版本、运行中拒绝、快捷方式Unicode目标、卸载、默认数据保留/恢复记录拒删及显式清理；system_proxy_writes=false。证据为build/ns33-ci17-complete.log、ns33-ci17-evidence及ns33-ci17-result.json；已审视包内设置搜索截图，导航配色与常驻状态灯完整。

16份不可变附件已独立验证侧车SHA、五ZIP CRC、运行负载/固定Core身份、源码提交及关键修改文件逐字节一致性、P256签名和preview通道（build/ns33-ci-verified-assets.json）。公开Release470481323、tag v0.1.17及远端全部大小/digest与该集合一致，保持prerelease、latest=false；发布事件47543817079成功确认完整附件并跳过重复构建/上传。

公开后通过Release资产API重新下载16附件，逐字节SHA/大小和五ZIP CRC全部通过（build/ns33-public-download、ns33-remote-verified.json）。首次GitHub草稿创建500后确认无Release再重试；浏览器下载入口连接错误及单连接慢，改为有界分段下载，核对范围/ETag与整体摘要，不重编或改变固定附件。草稿按列表ID回读，公开后按tag回读。dist已保存同一附件集合，通用package-verification历史文件未覆盖，本版证据另存Banapig-0.1.17-package-verification.json。

NS31/NS32至此随0.1.17发布；下方本地及失败记录保留为发生时事实。0.1.16未公开且标签不改写。实际平台为本机Windows11定向原生检查及Windows Server2022完整发行检查，其他平台未跑；真实接管/TUN/WG、干净Win10/11、72小时、正式性能和Authenticode资格不由本轮推导。

## NS33 0.1.16首次发行回归（2026-12-05，未公开）

冻结d257a17，Windows流水线47534220789全目标构建通过；默认135项用时794.54秒，仅wireguard_ui失败，system_test_guard按受控规则跳过，其余通过。该组自动复测仍失败，包内/安装/签名/上传均未执行，0.1.16标签保留且不公开。原始日志build/ns33-ci-failed.log及Artifact镜像build/ns33-ci-evidence保留。

失败精确位于UiTests::wireGuardCardAndTrafficUseTypedDetails:467：夹具仅设Core Running/ready=true，仍断言导航“运行中”，但新合同以实际接管为准，且原夹具继承环境External快照，实际为“其他代理已开启”。NS32定向检查未覆盖此旧组，是本轮受影响测试定位遗漏；不能称产品全部回归已通过。修订显式设只读测试快照ProxyState::Disabled，展开/折叠与可访问名断言“未开启”，结束恢复快照；不写OS、不放宽断言、不把新产品恢复成旧错误语义。其余observedStatus引用已全量搜索核对。新冻结候选待局部复测后重新发行验收。

本地scripts/build.ps1重建banapig_ui_tests成功（ns33-ui-fixture-build.log），scripts/test.ps1 -Preset windows-mingw-open -TestRegex '^wireguard_ui$' -StrictFlaky首轮通过，1/1 CTest、7.16秒（ns33-wireguard-retest.log）。新候选改0.1.17，产品逻辑仍为NS31/32；重新完整发行验收，旧0.1.16标签不改写。

## NS32 导航工作区运行状态（2026-12-05，本地完成，未发布）

根因：Idle提前return导致关闭状态不可见；共享12DIP形状缩入6DIP后主体更小；导航另推导Core ready为运行中，与首页实际接管投影矛盾。改为复用overviewProxyStatus/overviewTunnelStatus，删去重复推导；WorkspaceSwitcher常驻12DIP标记和全局12%底晕token，开启绿实点、未开启灰点、过渡环和失败方框，保持颜色之外的形状区分。状态独立于路由选中，tooltip仅给简短状态；未知只提示“查看运行状态”。

`scripts/build.ps1 -Preset windows-mingw-open -Targets Banapig,banapig_appearance_tests,banapig_workflow_depth_tests`通过（build/ns32-build.log）。原生Windows appearance五槽（NS31三槽加navigationReflectsObservedUseInsteadOfCoreReadiness、navigationStatusLightsStayVisibleAcrossSelectionAndTheme）7 passed/0 failed，workflow导航/键盘槽3 passed/0 failed（均含init/cleanup；build/ns32-native.txt、ns32-switcher-native.txt）。反例涵盖ready但未接管不显示开启、Owned与TUN观测开启、进入设置仍保留状态、启动/失败/未知、零平台写入；标记矩阵覆盖Ready/Idle/Busy/Error、明暗与折叠，不依赖真实网络或写宿主代理。

build/ns32-native中8张状态灯/过渡失败图，以及全窗口明暗/100与120%/短屏/折叠截图已生成；直接审视浅色完整导航、深色大字短屏、明暗两段Ready/Idle和折叠Busy/Error原图，状态位置固定、光晕克制、与文字/功能轮廓不重叠。所有导航颜色、禁用与高对比回归保持通过。token 0 hits、224份CONTRACT与215份Markdown链接检查0发现；合并重复投影后规模541文件/40664行，架构指标0 drift，原有债务阈值不放宽。

NS31/32均为本地实现及针对性原生验收，未执行新版本分发或公开发布，公开版仍0.1.15；真实系统接管/WG、其他平台与长期性能资格不在本轮范围。

## NS31 导航线形功能色（2026-12-05，本地完成，未发布）

共享UiIcons::navigation接受显式功能色角色；全局token提供明暗各六种柔和轮廓色和同色系选中色。代理/隧道双段沿用蓝/紫，禁用统一Disabled，高对比沿用Ink/Focus；保留原有路径、尺寸、材质、状态与入口。功能色不表示节点健康。

`scripts/build.ps1 -Preset windows-mingw-open -Targets Banapig,banapig_appearance_tests,banapig_workflow_depth_tests`成功（build/ns31-build.log）。Windows原生Qt平台执行appearance三槽navigationColorsRespectRoleThemeAndAccessibility、navigationMaterialAndShortScreenBudget、brandSignatureAndNavigationFeedbackShareVi：5 passed/0 failed（含init/cleanup，build/ns31-native.txt）；workflow的navigationShellKeepsHierarchyAcrossWidths：3 passed/0 failed（含init/cleanup，build/ns31-switcher-native.txt）。断言覆盖明暗、100/120%、840×560与1040×720、展开/折叠、双段/键盘、选中/禁用、高对比/缓存恢复，以及所有功能色在侧栏底面的至少3:1对比度。

截图build/ns31-native与build/ns31-switcher由隔离数据生成；已直接审视浅色1040展开、深色120%短屏、浅色短屏折叠与明暗六色普通/选中/禁用色板，色彩可辨、轮廓完整、底面中性。没有增加彩色底块或改变设置徽标。编译后仅删除重复cmath include并补色板顺序注释，不改变已验产品逻辑。规模从NS30的541文件/40658行到541文件/40672行，仅结算新增色板与显式角色，不放宽债务阈值。token检查0 hits、224份CONTRACT及215份Markdown链接检查0发现；规模检查首轮因补注释多1行拦截，按实际差异结算后复测。

本轮为局部样式验收，不执行发布候选全回归、打包或公开发布；公开版仍为0.1.15。未改宿主代理，其他平台、真实接管/WG、干净机及长期性能资格不在本次范围。

## NS30 实施验收（2026-12-05，0.1.12候选）

产品构建ns30-build.log通过。原生v1明暗/100%与120%/三尺寸及折叠检查通过；截图发现Settings外轮廓生成时以QPainterPath::isEmpty判断首点，moveTo不使path非空，导致全部顶点被覆盖为moveTo。已改为显式首顶点判断并新增齿轮外环像素断言。新增短屏测试首编译引用不存在的持久字段sidebarCollapsed，修正为导航既有只读属性；原始失败保留ns30-build2.log。

ns30-native-v2.txt：短屏/缓存/高对比、导航选中与设置布局通过；旧品牌回归仍假设折叠前后品牌等高，因短屏批准的40→32DIP预算失败，修订为按SidebarLayout差值验证。build/ns30-ui-v2生成原生明暗/100与120/840×560与1040×720展开折叠16张，已直接审视短屏折叠与深色大字原图；齿轮、入口、文本及细边缘完整。两槽缓存上限262144字节由测试验证；没有将其当作帧率/内存专题性能资格。

ns30-build3/4增量构建通过；ns30-native-v3.txt品牌/键盘/折叠回归复测3 passed、0 failed。其他v2通过证据保持。发布候选默认回归、同包/安装/UI及远端资产回验尚待执行。宿主代理未改，其他平台、真实接管/WG、干净Win10/11和72小时不在本轮资格。

### NS30 线形导航与首轮发布回归纠正

用户复核后选择“保留双段切换，导航改精细线形”，作为最终产品目标；先前彩色方块导航候选不发布。导航现复用路径但独立22DIP/1.65DIP光学线宽及On/Off/Disabled，设置徽标不变；ns30-line-build.log构建通过，ns30-line-native.txt三项原生用例（加init/cleanup共5 passed）通过，明暗/文字比例/短屏/折叠16图及设置分区截图生成，已审视设置浅色原图、深色大字运行页；缓存/高对比和图标透明角/On-Off/禁用差异有断言。

原彩色候选a28592d首轮默认135项有17失败，原始证据build/test-temp/failures-20261205-134257、ns30-release.log；不把后续复测当首次全绿。两项断言仍依赖旧行高36/分段器外缘像素，已改为44统一行高及实际选中segment内部采样。其余网络组反复出现本地连接失败/地址已用；只读系统统计观察到Foxmail PID28488持有约11035连接、整体CLOSE_WAIT11047及FIN_WAIT_210999。此为共同资源压力证据，需退出后复测才能归因，未关闭用户进程/代理，已请求用户正常退出Foxmail。

architecture_metrics还拦截了此前OV27–NS30累计规模未结算：从公开版0868f49实际归档扫描527文件/40167行/2个600行以上文件，到当前541文件/40658行/2个大文件（ns30-architecture-before/final.json）。14文件为新增UI容器/设置/布局/材质模块；原MainWindow603行含已过期组标题高度计算，移除无效计算及过期注释后600行。只更新两项规模基线，不放宽大文件、Controller、JSON或依赖债务；measure-architecture --check现0 drift。最终发布仍待新候选验收。

最终线形构建ns30-line-final-build.log成功，ns30-line-final-native.txt五项原生用例加init/cleanup共7 passed/0 failed；ns30-switcher-native.txt工作区切换/键盘/明暗/宽度/折叠检查3 passed/0 failed。最终截图已审视浅色大字焦点、深色选中/折叠、设置/菜单代表图。离屏appearance_tests的实际网络用例仍失败（规则写入0次、网站候选端口身份无法核对），不是布局通过的替代。check_ui_tokens 0 hits、224 CONTRACT 0发现、212文档链接0发现、243隐私文件0发现和14品牌资源校验通过。ns30-ui-final-regression.txt：navigationVisualHierarchyAndSelection与prototypeSystemPagesAndResponsiveInspector加init/cleanup共4 passed/0 failed；已清除余下旧Selection/RowStandard断言，布局/行为未为过测试放宽。继续只读复核仍约1.1万CLOSE_WAIT；尚未将连接压力定为全部失败唯一根因。

### NS30 最终冻结与独立Windows候选

线形导航源码冻结6706ec8（tag v0.1.12），ns30-final-all-build.log全目标构建成功。本机P/I预览Banapig-0.1.12-ns30-line-preview：39文件白名单、ZIP/EXE/Core一致性通过，包内隔离启动/Schannel TLS/托盘及页面覆盖通过（build/distribution-runs同名目录payload.json/smoke）。此不是公开发布包。

本地隔离安装首轮在已安装在线版本99.0.0后的正常卸载失败，stdout为Verified file removal incomplete；原测试保留proof、launcher及Uninstall。未直接删除文件，按原路径/摘要正常重试remove.exe后maintenance=0三项、exit0。通过build/ns30-resume-isolated-install.ps1接续原后续断言（不是重写首轮为通过），ns30-install-resume.log证明默认保留、外部入口保留、恢复记录拒删和显式已知数据清理全部通过。尚未确认首次删除失败的具体文件或Windows错误，不将其未经验证归为网络压力。

NSIS独立原生UI：scripts/test-installer-ui.ps1对预览test installer验收通过，build/installer-ui/ad1d5730b84b4747b7593c862bfe3bcf/result.json；21张新装/修复/许可/往返/选项/摘要/三阶段/完成/卸载图生成，联系表及选项原图已直接审视；安装器sha256 ad5af4274fa21736d0e1e42654b4d07177c6f968393601a92394b4946c894e36。仅测试产品命名空间，system_proxy_writes=false。

为避免宿主资源压力阻塞完整资格，启动现有Windows流水线47487877695，checkout冻结v0.1.12、run_windows_regression=true、publish_assets=false。本机失败记录保留，独立Windows Server 2022检查不得称本机首轮全绿、干净Win10/11或其他平台。完成后仅发布该候选的已验不可变附件，不以本地预览替换其负载。

### NS30 0.1.12首次独立发行失败与0.1.13修订

Windows流水线47487877695默认集成135项完成，100% tests passed，system_test_guard按受控资格规则跳过；实际总耗时787.06秒，原始文件build/ns30-ci-evidence/test-temp及windows-ci/Testing/Temporary/LastTest.log。随后Package阶段在test-managed-install.ps1:74的Desktop快捷方式断言失败，签名及公开上传均未执行，未产生公开0.1.12。原tag 6706ec8不改写，后续版本改0.1.13。

旧断言按原始字符串比较路径，缺少实际值输出。build/shortcut-path-probe真实WScript实验：TargetPath把混合斜杠改为反斜杠，而WorkingDirectory保留原写法；原始字符串可不等、规范化目标相等。这证实该校验缺陷，尚未取得原CI的快捷方式原始值，不能将原CI唯一根因写为已完全确认。修订将测试根规范化、TargetPath/WorkingDirectory分别规范化比较，继续拒绝空值和错误目录，并保存实际值/预期值供CI取证。对实际修改函数执行四个场景：等价目标、等价工作目录通过，错误目录、空路径拒绝，全部通过；原始错误不会被忽略。无安装器行为或权限放宽。

release_tools 40例通过，文档链接及CONTRACT/隐私检查通过。修订脚本再次对本地0.1.12隔离负载运行，两个快捷方式的实际/预期路径均完全一致（b29530cd7115446cb17d111695c4aa5e/shortcut-verification.json），后续正常卸载仍出现Verified file removal incomplete；该失败单独保留ns30-installer-path-final.log，不伪称修订脚本整轮通过。卸载仍保留重试入口，产品删除边界未放宽。新0.1.13使用独立Windows环境完整重新验收。

### NS30 0.1.13独立验收：取得Unicode实际值后修正归因

47491820845全目标构建及完整默认回归再次通过，但安装Desktop校验仍失败。新增shortcut-verification.json已取得实际值：target与working_directory中的“中文 安装目录”被读取为“?? ????”；expected_directory为完整中文。因此分隔符修订没有解决此CI问题，不能把此前本机分隔符实验写成其唯一根因。原0.1.13不公开，标签34922a3保留。

根据官方IShellLinkW合同，新增只读Unicode适配器，与固定NSIS微复现共享；同时保留WScript自动化读取作对照。ns30-unicode-local.log本地中文系统两个接口均保持中文，说明本机成功不能验证英文系统。新增仅探针的Windows工作流路径以先取得同环境A/W证据，避免再用整套产品编译定位一个路径问题；默认发布仍要求完整回归与安装资格。产品运行代码及删除边界未变。

### NS30 Unicode根因闭环与0.1.14候选

仅探针运行47495044565成功：同一英文Windows Server 2022、同一固定NSIS产生的同一.lnk，显式IShellLinkW读取target与working_directory均为完整“中文 安装目录”，WScript.Shell读取两个字段均为“?? ????”。原始result.json位于build/ns30-unicode-ci。结合本机中文系统两接口都正确，根因已定位为验收自动化适配器的代码页转换，不能称安装器写坏或认为路径分隔符修订已解决该问题。

安装验收改用共享tests/windows/ShortcutReader.cs的显式Unicode只读接口，仍按规范化身份拒绝错误目录/空路径；探针不执行目标、不写宿主入口，且进入默认Windows完整构建前检查。原生产品代码/安装器行为未改变。发行工具40例通过；原0.1.12/0.1.13标签与失败证据保留，不公开、不覆盖。最终版本改0.1.14，冻结226bf1b；独立Windows运行47495317192已通过Unicode前置守卫与全目标构建，完整默认集成正在执行，尚未签名或发布。

### NS30 0.1.14：产品与安装资格通过，源码洁净检查保留阻塞

47495317192全目标构建、Unicode前置守卫、完整135项默认集成、39文件包内完整性/启动及NSIS全链均通过。shortcut-verification.json实际target/working_directory保留完整中文；安装result.json确认快捷方式、修复、运行中拒绝、99.0.0在线版本、卸载、默认数据保留/恢复拒删与显式清理全部通过，system_proxy_writes=false。

随后package-source拒绝“source archive requires a clean tracked working tree”。该守卫有效，未被跳过，签名/公开上传未执行。现通过输入准备的独立短前置检查定位哪个阶段修改跟踪文件；不对未取得的Git状态猜测根因，也不重置未知修改来伪造干净输入。原始证据build/ns30-ci14-failed.log及ns30-ci14-evidence保留。

### NS30 输入准备脏树根因与修订

前置运行47497978799定位到唯一受跟踪状态cores/manifest.json，diff无语义差异。ci_prepare调用开发bootstrap，后者用PowerShell重新序列化manifest并写Windows行尾；该流程对冻结CI输入没有必要。改为下载摘要锁定Core后，只读核验现有manifest的版本/来源/提交/摘要及实际-v输出，绝不修复或重写源码。新增三项回归验证原字节不变、错来源/摘要拒绝、实际版本不符拒绝；release_tools共43例通过。源码洁净守卫仍开启，并提前到昂贵构建前；待独立前置运行证明Git状态为空。

### NS30 冻结输入前置通过与0.1.15

47505857826在英文Windows上Unicode探针及只读依赖准备/源码洁净检查全部success。前两次快速诊断中空状态文件未创建、空文件null读取均为诊断脚本自身问题，已保留47505352380/47505636468原始日志；最终按捕获Git状态数组数量判定，空报告仍显式写出。未放宽源码归档保护。0.1.14旧标签不改写，最终版本0.1.15；产品UI实现不再变更。

### NS30 0.1.15最终发行资格与公开记录

最终源码842e1b4c05d717fd37286c79295256826c31d26a（v0.1.15），Windows运行47506061874 success。全目标构建、Unicode/冻结源码前置、135项默认集成0失败（受控system_test_guard按规则跳过，786.86秒）、39文件包内完整性/Schannel/托盘/入口覆盖、NSIS安装/修复/99.0.0在线版本/运行中拒绝/卸载/默认保留/恢复拒删/显式数据清理全部通过；实际证据build/ns30-ci15-evidence。无宿主系统代理写入。

build/ns30-ci-release-assets下载原始CI发行资产，ns30-verify-ci-assets.py核对16附件、五ZIP CRC、六负载SHA侧车、源码提交及Core提交、包内EXE/Core/manifest身份，并用客户端内置公钥独立验证P256域分离签名。程序SHA256为5b49821c3e2ab03c3214c1ed0488f319c3a72c16c4153a12a8b6f5203182852d；便携ZIP为5d3904ad616b64a720b10e2a5dc5d3cc7d7ebc8ba7c7d5eaae050da18c50f201。GitHub draft按ID470229114验证16附件远端大小/SHA与提交一致后，于2026-12-05公开预发布：https://github.com/downdone/banapig/releases/tag/v0.1.15。公开事件47510405542 success，完整附件被复用、未重编覆盖。16个公开附件已从browser_download_url重新下载，全部大小/SHA与冻结本地一致，五ZIP CRC通过；证据build/ns30-public-verification.json、ns30-remote-verified.json。网络TLS EOF首次失败保留ns30-public-download.log，对相同资产重试后通过；没有将截断下载算通过。发行产物复制到dist时，通用历史package-verification.json未覆盖，本版证据另存Banapig-0.1.15-package-verification.json。

本机原生UI/NSIS交互截图与独立Windows Server 2022流水线分别结算；不声称Win10/11干净机、真实代理/TUN/WG端到端、72小时、其他平台或完整性能预算。更新元数据P256签名不等于Windows Authenticode。原0.1.12/0.1.13安装校验、0.1.14源码归档、本机网络压力及卸载首次失败均保留，不追记为首次全绿。

## NS30 导航设计复核（2026-12-05，仅设计）

核对NavigationItem/NavigationButton、MainWindow内SidebarNavigationDelegate、workspaceNavigation、WorkspaceSwitcher、BrandSignature和实际token使用，发现总览使用44DIP、工作区/设置使用RowStandard的尺寸入口分裂，及12DIP行间距/窄栏预算/图标语义覆盖不足。UI组合NS30已记录详细几何、状态、六个图形语义、响应式预算、模块归属和实施验收；没有修改产品代码。

build/ns30-design/render.py基于批准F2符号/字标路径和设计几何生成navigation-concept.png（1840×1660），已直接审视浅色代理、深色隧道、窄栏120%及折叠四个构图。图中状态点为示意数据；Pillow绘制不等同Qt/Windows字体与实际控件预算，未称原生效果/行为验收。产品仍为NS29，本轮不构建/打包/发布；待实现和Qt验收已登记项目状态。

文档链接检查211文件0发现、隐私检查242文件0发现、git diff --check通过；setup.inf/setup.rpt未修改。

NS30方向确认后的精修：检查初稿发现分段宽度(W−24)/2造成右侧少4DIP内边距、GlobePulse叠加白色遮罩不适配暗色，以及预览字标M子路径被错误连接。设计渲染改为对称(W−28)/2、无背景遮罩、按SVG子路径/原始描边绘制；实际产品代码未涉及这些预览问题。另明确44DIP点击区/40DIP可见选中面、真实强调字重、去停用灰点、三点分支/闭合齿轮和座内光学修正，已写入UI组合精修裁决。build/ns30-design/render-refined.py生成navigation-refined.png（1840×1660），已直接审视四形态；初稿保留。此阶段没有运行产品构建或新Qt测试。

圆角追加复核：读取WidgetStyle::drawPrimitive/drawControl，菜单外壳实际为PopupRadius16、菜单条目ControlRadius10。NS30分段轨道原10/内选中7缺少容器派生关系，已在设计中改为16/12，并去掉预览侧栏画板的12DIP圆角，防止误当软件外壳。render-radius.py生成navigation-radius.png，仍为设计稿；产品未改。

配色/选中再次修订：按导航功能图标理解用户“logo”反馈，未修改F2品牌母版。参考其iOS截图改为实色圆角方块/白符号，复用NS29现有分类色并补Indigo/Orange角色；中性白/灰选中面和细轮廓、Ink强调字重承载路由，图标跨选中状态保持原色。render-ios-color.py生成navigation-ios-color.png（1840×1660），已直接审视明暗/窄栏/折叠四形态，文档目标同步替代早期提案。白符号与六个预览底色按相对亮度计算均大于3:1；未执行Qt效果或产品行为检查，不能由静态设计稿推定高级感或最终可用性通过。

材质/对齐候选：render-material.py生成navigation-material.png（1840×1660），直接审视左排与居中对照、深色/折叠；低对比背景预先模糊后叠中性色面，符号/文字后绘保持清楚。此为静态设计比较，不是Qt运行时/系统背景模糊效果，也没有CPU/内存资格。侧栏总览推荐左排，真实模糊需先选型验证，未修改产品。

## NS29 标题与分类图标设计复核（2026-12-05，仅设计）

对照NS28最新原生图、MainWindowSettings/TaskSection、ActionRow/SettingRow、UiIcons/ShadowrocketStyle及DNS/备份/更新分区继承结构。确认标题角色、图标全中性及Glyph隐式配色是设计覆盖问题；另识别包装层改变将使直接父节点元数据和TaskSection动态转换截图失效，已列为迁移条件。详细设计及角色/对齐/尺寸/映射/状态/验收在UI组合NS29，VI、IA、总体架构仅登记各自事实。该阶段仅完成设计，尚未运行产品构建或新增效果验证；后续实施结果见本页末NS29结算，不能用NS28的通过替代。本轮只检查设计文档及链接/隐私，不修改宿主系统、软件代码或发行资产。

实际文档核验：check_docs.py检查211份Markdown、0发现；check_document_privacy.py检查242文件、0发现；git diff --check通过。未修改setup.inf/setup.rpt。

最新设计及产品验收：NS30（本页上方，最终线形导航及0.1.15公开记录）。历史未发布描述按发生时点保留，不替代最新结算。当前施工状态只看[项目状态](project-status.md)。

本页保留当前MU22/DM24/OV23至CA25的实际证据；[早期完整证据](archive/verification-history.md)归档0.1.7/0.1.8与更早UI阶段的首次失败、复测和资格边界。下文按发生顺序记录，“进行中”等描述不替代后续结算；设计、自动测试、截图效果和真实系统资格分别判断。

## MU22 首次失败、内存与自动更新（2026-12-04，执行中）

### A 首次卸载失败根因边界

重新读取PT21首失败现场和NSIS/updater路径：当时原始维护子进程仅以退出码传递，NSIS Pop到Detail后丢弃，且UninstallCleanup catch把文件系统异常压成统一失败。因此无法从保留现场追溯当时共享冲突、权限或目录异常；后续成功不能证明某一假设。缺失诊断是可证的工程根因，历史触发原因仍未确证，不能写成“杀毒/锁/迭代器已修复”。

新增固定阶段/native码和维护stdout到NSIS详情，其他命令只输出通用失败，避免把std::filesystem带路径的异常写入安装日志。另发现可复现缺陷：removeVerifiedPayload准备失败时返回success+removed=false，cleanup过去忽略removed仍返回成功。现在拒绝“锁住或变化的负载”，保留证明和版本，给重试方向；不强删未知文件、不解锁用户进程。新增临时文件读租约反例确认失败时完整负载与证明保留，释放后重试清理成功。

mu22-a-tests.log保留新沙箱环境下目录跳转/服务查询夹具失败及自动重试；不能作为产品回归。经显式受控原生执行，mu22-a-native-tests.log的version_gc_tests/managed_install_tests全部通过46.29秒，含新增确定性占用反例。不改变宿主系统代理，不安装服务。PT21首失败现场继续保留。

### B 内存生命周期

复用真实Qt窗口、1000生成节点、只读平台，每进程5次shown→hidden→dispose→reopen；保持缓存3进程、显式清缓存实验3进程、正式回收3进程。raw JSON与Qt日志在build/mu22-memory，results.json汇总所有原始点。不是吞吐或进程树/长期资格。

| private MiB（三进程中位数） | 之前 | 生命周期回收后 |
|---|---:|---:|
| Controller/无窗口 | 8.26 | 8.09 |
| 首次显示 | 42.88 | 42.58 |
| 首次仅隐藏 | 43.12 | 42.61 |
| 首次释放窗口 | 28.36 | 22.51 |
| 第五次重开 | 44.73 | 43.82 |
| 第五次释放窗口 | 28.91 | 24.45 |

982控件在隐藏时全部存活，dispose后widget归零但UiIcons全局QIcon缓存仍持有位图。只在窗口实际销毁/dispose清此缓存，然后清QPixmapCache；托盘既有图标保持Qt共享引用，业务Controller/网络/书签不销毁。首次释放中位数减少5.85MiB，第五次减少4.46MiB；此5轮不足以判断常驻趋势；后续30轮结果另记，不能据此证明无泄漏。缓存实验数值区间和正式组接近，不把全部Qt/字体/分配器保留都误判泄漏，也不调用EmptyWorkingSet。初轮生命周期JSON未写入程序SHA，只能与当次构建日志/源码增量联合追溯，不提升为可跨版本复用的正式证据；后续夹具补齐身份。

### C GitHub 实际证据

只读GitHub API确认仓库Actions enabled，两个workflow active、默认token read，publish job显式contents:write。0.1.8 release事件实际已成功运行47243381742：release_preflight成功、build/publish因15完整附件而skip。修正PT21“尚未观察到运行”的时点记录，不声称空Release全链路已验。普通push47242390895的Windows build成功、默认回归失败，诊断artifact在build/mu22-ci-evidence；AppearanceTests.cpp:221比较原PNG和平台QPixmap往返图像失败，无其它像素差异附件，表示差异是已定位的比较风险，精确触发差值待新的CI图证。

修复比较双方都转为平台QPixmap/预乘格式，仍逐帧精确比较而非扩大容差。workflow_dispatch checkout指定tag，默认回归StrictFlaky，保留ctest首失败/收集材料，上传后回读所有附件digest/size。35个release_tools用例和actionlint本地通过（mu22-release-tools.log），真实新工作流构建/资产上传另记，不覆盖0.1.8。

### D 每日检查、提醒与整合验证

ADR0090先定义时序记录/协议/所有权，再实现app/AppUpdateSchedule与storage/UpdateCheckStamp独立模块。存储只写magic+UTC毫秒、64字节上限，读取后原子写，损坏/未知/符号链接拒绝覆盖；明确清应用数据时沿原归属/恢复守卫删除已知更新时间戳。启动延迟10秒，复用现有provider维护时钟，不增加常驻timer；按24小时尝试节流，跨启动/小幅回拨重新计时、大幅未来记录可恢复。人工请求绕过节流，先接受的人工请求撤销排队后台请求；失败不弹错或重复重试，不自动下载。Controller仍拥有更新源/命令串行，退出/只读/资格与smoke不启动调度。

Controller只增加两个语义事件（版本字符串/无参数就绪），没有扩散QJsonObject协议；JSON行444/文件143/次数480、Controller公开原型126保持，新增4个源文件为509，两个事件25，普通代码规模/5条显式依赖边据实更新。初稿新增timer被资源棘轮拦截，改为共享时钟；初稿跨层JSON事件被棘轮拦截，改为窄语义事件，未放宽债务上限。初构建缺Completion所属头编译失败，补domain/Completion，日志mu22-updates-build.log保留，修复构建与最终增量通过。

更新区与托盘消费同一结果：就绪受管候选为“立即重启/重启后启用”，便携候选为“打开更新包”；重启仍由用户触发并沿原草稿/退出恢复链路。不在已可见更新区重复弹气泡。AppUpdateDialog关闭不会取消其它后台检查，普通偏好没有新增应用/撤销按钮。纯被动提醒/菜单仅导航设置，不强制重启。

mu22-targeted-tests.log的11项首轮9通过，ui_components/appearance_tests因新沙箱无法读测试子进程TCP监听PID而失败，重试仍失败（首次材料failures-20261204-101615及ctest-c5ca2511160f47c1a0b3625ae6a9a9d0.log）。未放宽身份校验或更改代理替身；受控原生复验两组98.89秒全部通过（mu22-ui-native-tests.log）。mu22-final-native-tests.log的application_data_cleanup/version_gc/managed_install三组65.91秒通过，含读租约失败/重试与更新时间戳清理；mu22-schedule-race-tests.log的app_update_tests最终2.14秒通过，包含日期节流、跨启动、离线静默、未知格式/上限/尾部拒绝、销毁迟到、准入、待写时间戳时人工检查抢先与无重复请求。默认压力未混入常规CTest。

mu22-native.txt的更新就绪事件/无自动退出和品牌逐尺寸用例通过，含初始化清理4 PASS、0.99秒。3张原生图逐张审视：便携就绪动作与说明正确，明暗图标atlas状态/轮廓无裁切；第一张是更新内容renderer而非完整主窗。缓存清理后的既有窗口重开/路由/托盘/控件回归由ui_components覆盖。最终生命周期夹具补程序SHA/Qt/规模/周期，3进程身份061943142851a1f70b01665b394325470ca3447b433f97772b66845c67bf78d3：首次释放中位23.84MiB、第五次25.35MiB，分别比原组28.36/28.91少4.52/3.56MiB；显示42.84/第五次44.89MiB。此前生产实验22.51/24.45为另一3进程组，不能择优替换最终组。此后只增加人工抢先的调度计数守卫，smoke关闭此调度；不把前后不同程序身份的样本提升为发行资格。

CONTRACT、205文档导航/236文档隐私、结构/资源/样式门禁通过；python -m unittest调用architecture脚本得到0 tests不计验证，已用其直接入口得到Architecture boundaries: OK。Updater无效证明探针验证非零退出且stdout为固定Uninstall cleanup precondition failed，不包含用户路径。NSIS新TraceMaintenanceResult同时写交互详情和重定向stdout，避免静默验收继续丢原因；原沙箱makensis启动失败“系统DLL重定位”，属于32位进程沙箱条件，原日志保留，受控原生编译/安装结果另续。

MU22安装诊断闭环：受控原生NSIS 3.13编译通过，诊断测试EXE33,214,932 bytes（独立新名，非发行包）。mu22-installer-tests.log的原始完整安装/修复/选项/陌生目录/外部关联/运行中拒绝/更新暂存/卸载/默认保留/主动清理与恢复journal守卫全部通过，结果在build/installer-smoke/10dc19b180c9416f9df781709d369381/result.json。检索该次stdout，15个探针确实捕获maintenance=，两个运行拒绝明确输出Exit Banapig before installation or removal。没有因为静默模式再次丢掉这些子进程原因。诊断fixture复用0.1.8冻结的真实负载，仅替换新updater及NSIS脚本以定位维护路径，不宣称它是新软件完整发行候选；正式安装目录/服务/宿主代理未改。

源码按11a0ec5（维护失败/占用反例）、24dd512（窗口缓存回收）、71b503c（每日更新与交付链路）三片提交并推送main；无关setup.inf/setup.rpt未纳入。旧0.1.8便携ZIP复算仍为1c97aea706148319a6428e14cb5cf6ce9d4279dbbb21ccf63013523aae7c4e42，标签和公开附件不变。本轮没有创建新Release或伪称当前0.1.8已获得新代码；能力随下一个新版本交付。真实GitHub文档运行47252406894成功，Windows运行47252406919已启动，最终结果待续。

MU22内存长测补充：30轮×3进程原始long-1..3.json仍出现释放点波动/上移，不能沿5轮样本称常驻稳定。代码追溯确认WindowChrome的QPointer值清空不删除裸地址键，新增销毁清理及重复注册守卫。registry-1..3.json程序SHA=815b339f616845681109db6e2141ab24c5d33ae0c3c7baf392d63addea5d31d2，全部90个释放点widget=0、topbar_entries=0，Controller子对象固定19，qApp子对象50–51且未随轮数增长。首次释放三进程中位23.49MiB、第五次25.28MiB、第三十次29.14MiB；第三十次进程间24.91–29.88MiB。前5轮相较原缓存组减少4.87/3.63MiB；没有原缓存30轮对照，不外推30轮收益，仍未证明余下private保留属于分配器还是未观测原生资源，不宣称无泄漏或固定预算通过。新默认旁表重复注册/30次销毁用例与perf_gui通过1.03秒，源文件规模39151→39155，其他结构/JSON/接口指标不变。

MU22真实流水线47252406919结束为failure：默认134项中ui_interactions首轮SEGFAULT，重试通过；StrictFlaky正确拒绝假绿。appearance_tests本轮通过。首失败截断XML已保存在build/mu22-new-ci-evidence/test-temp/failures-20261204-030130，重试XML与LastTest.log不得覆盖首失败结论。缺少原生栈，尚不能归因Qt或产品；本机隔离调试追溯中。发布job正确跳过，未上传新附件。先前watch命令TLS握手超时仅是监控查询失败，不是本次运行失败原因。

MU22云端首失败已本机确证并修复：gdb原生栈mu22-ui-gdb3.log为MainWindow::event在基类DeferredDelete销毁后继续testAttribute，属于真实释放后访问，非仅测试断言/Qt偶发；首轮gdb命令行多词解析失败只有停点无栈，另用命令文件获取完整栈，不将空栈称定位成功。非帧事件现在直接返回基类，Show/WinIdChange后处理以QPointer防重入销毁；缩放准备保留。mu22-deferred-delete-tests.log最终perf_gui/ui_interactions/ui_components三项首次全部通过74.16秒（1.56/18.66/53.92），未重试。新默认测试覆盖实际GuiHost关闭/延迟删除，30轮登记表生命周期用例也在其中。最终普通源规模39161，其余架构数字/JSON/接口债务均不变，资源0 drift/0 hint、样式0 hits、边界/CONTRACT/文档/隐私通过。该事件修复不改变布局，不另生成同样截图冒充新视觉验收。

MU22远端闭环：e39654f对应Windows运行47257339738的build最终success，默认回归使用StrictFlaky；文档运行47257339679 success。publish因普通push正确skip，没有新Release资产上传，也未覆盖0.1.8。原47252406919释放后访问崩溃保留为首次失败；修复后本机及远端均通过，不将这次结果追记为首轮全绿。

## DM24 共享组件与Daymark规则适配（2026-12-04，验证中）

根因追溯：固定ControlHeight不能代表放大后的字体实际需求；通用QSS垂直收进传播到已有固定导航/卡片槽和嵌套输入，发生重复计入；数值框同时由原生style和QSS分配步进空间，导致单位被裁；表单仅按Qt极小minimumWidth判断是否可维持双列，未定义可读预算；菜单测量和绘制各自计算尾列，快捷键/箭头缺少共同预算；子任务只相对父窗居中而未夹紧到可用屏幕。样本本身的固定HBox也曾阻止窄窗，不能把夹具限制归因产品表单。

实现将尺寸统一为全局token→UiTheme字体度量→共享renderer/语义宽度→容器；数值框由同一QStyle拥有几何、命中与绘制，QSS只清理内部文本编辑器。导航、纯图标和嵌套输入明确自己的容器合同，不能靠放宽裁切断言结算。表单创建静态C5及其注释/字符串/全局限定反例已通过，生产未发现裸new QFormLayout。菜单checked保留勾选，背景只属于当前活动项。

首失败保留：dm24-refine-native.txt固定宽度旧断言失败；dm24-native.txt暴露原步进裁字及120%窄窗；dm24-layout-native.txt揭示样本HBox最小宽度；dm24-prefs.txt揭示文件输入/浏览按钮中心差1；dm24-all-appearance.txt揭示卡片32槽被33控件撑破；dm24-component-ctest.log揭示图标宽度误扣垂直收进和导航重复外边距；dm24-ui-regressions.log的快速导入复合框重复计入间距另行修复。dm24-icon-role-build.log曾因测试程序仍运行而链接拒绝，等待测试结束后再重建，不把它记产品构建缺陷。编译目标误写banapig_design_system_tests也已纠正，该CTest实际复用banapig_ui_tests。

当前原生维护证据：dm24-final-maintenance.txt的真实ProfileTaskWindow内运行参数、提供者继承/覆盖/收回、本地/WebDAV备份全部通过；dm24-final-maintenance内24张明暗100/120%图已逐张审视，标题紧凑、字段/动作完整、两区布局和状态切换可见。生成程序SHA及最终整合结果待本片冻结补入；组件样本仍在补窄窗标签上置断言，未提前宣告整片完成。

逐图复核撤回dm24-approved-native/dm24-content-verified的窄窗视觉通过：120%长标签末行仍被字段覆盖，边界及heightForWidth单独断言曾漏检。dm24-parent-trace.txt捕获240×520宿主的自然尺寸452、按宽度需求505，表单只分配241而需要294；问题来自父子自然/最小/按宽度测量合同不一致，不能归罪于字体或增加隐藏滚动。临时几何调试不含字段值，已从生产源码删除；新增文字高度和标签字段不重叠断言。修订实现仍须重新生成并审视，不以dm24-final-regressions.log的12项中间通过冒充最终候选（当时部分程序尚未重链最新表单）。

DM24-A–E最终结算：FormLayout明确允许父容器纵向工作面积，内部仍靠上排列；统一最小/自然/按宽度预算，并保留上次排列宽度（QLayout失效会清空geometry）。顶部对齐父容器保留，分别实测无stretch文字不裁切及末尾stretch紧凑组合，不以去掉失败触发条件让测试转绿。最新dm24-final-compact共12图、dm24-final-object-forms共24图全部逐张审视；240宽、120%两行长标签及其字段完整、没有重叠，菜单尾列和步进单位完整。dm24-closed-ui-regressions.log：12/12首次通过251.72秒、StrictFlaky开启，无复测。覆盖TUN、flat workspace、design system、UI交互、订阅卡、导航、工作区、即时设置、共享组件、内核更新及两个完整外观目标；不据此宣称真实系统接管/长期资格。

最终身份见build/dm24-ui-evidence.json：GUI ee6885f7185831dd6406c846dc10d907900c30eeac818ba451542a1a10a1938e；appearance f22d5a09f4eb19e16ea60c0e349f5c83dc32e14cb3762ab2ad259501b4d94020；prefs f0717705ad18f24f4f321f612a4166b100298f6fae4e3fc725b4d3fcd0dfff54；UI fa70a435263ec37bc5c5f6be009d3535b4cc843ac0a690bfb3464ebce121ef6a。Qt6.10.2/Windows FreeType，明暗100/120%输入由测试固定；36图摘要及实际像素尺寸逐张记录。文档206、CONTRACT208、token/QSS/组件与反例检查通过；普通源行39300，其他结构指标无变化。安装器迁移、更新安全及OV23仍是后续任务，本片未发布或打包。

### DM24-F 原生x64安装器（实施及隔离验证中）

固定官方Inno Setup7.1.1，仅PORTABLE展开build/_deps；ISCC版本实际7.1.1，工具包/编译器实际PE均AMD64。缓存摘要覆盖全部编译器DLL、模板和stub，不仅ISCC.exe；PE边界及stub篡改反例在release_tools中，37用例通过。旧NSIS构建入口改为只允许TestProduct，默认构建与CI改为Inno，未覆盖0.1.8冻结附件。

安装首失败保留：dm24-inno-install-chain.log错误报“Foreign protocol was overwritten”，实际独立注册表仍是精确外部夹具标记；真实故障是Inno ssPostInstall普通异常不导致退出失败。按官方Abort事件合同将受保护操作移到ssInstall，显式Abort；卸载同样限定usUninstall中止，不能继续删除自己的重试入口。旧失败夹具经新安装器修复并卸载，未知文件及外部标记均保留到显式夹具清理。

第二次dm24-inno-guarded-chain.log的“Unowned directory was not rejected”实际是InitializeWizard覆盖了显式/DIR，操作仍落在旧安装目录；foreign/keep.txt未写坏。改为DefaultDirName的受管默认值，命令行仍由Inno原生解析，显式位置优先。两次首次失败和逐探针stdout/stderr/Inno日志留在各自build/installer-smoke目录，不被后续通过覆盖。

dm24-inno-directory-chain.log现已全链通过：原生x64安装/卸载、GUI/托盘、选择/继承/逆向选择、invalid拒绝、自启/协议观察保持及外部归属保护、未知目录/运行中安装卸载拒绝、在线新版本暂存、占用payload失败并保留证明/启动器/卸载器后重试、默认保留/明确删除、恢复阻止数据删除及未知文件/备份保留。原始结果在build/installer-smoke/12727f29026749cfa79069a1c31e5d2b/result.json。installer_integration/application_data_cleanup两项首次通过0.55秒。原生互斥补充及旧NSIS→Inno迁移仍须复验，未提前结算F；便携/受管fixture明确为本地0.1.8开发夹具，不是对公开版本的重发。

DM24-F结算：最新dm24-inno-reviewed-test.exe SHA256=ea93a519f750e9b0ba3c9a686024c7019730a261043c09d656ea91ae5ff50b1f，实际旧NSIS→Inno迁移、proof轮换、旧卸载器拒绝、选项保留、单ARP入口、安装/卸载共同维护互斥拒绝、未知文件保留及原生卸载通过；结果build/installer-migration/43db1ae3ba48463a8d07a21e428fc834/result.json，命令日志dm24-native-migration-complete.log。中间dm24-native-migration-mutex.log失败来自测试变量install/installRoot笔误，实际文件未变；修正后紧接运行的dm24-native-migration-final.log在旧安装入口失败，未记录原退出码，不能确证原因。后续增加探针退出码并在测试入口有界等候上一原生卸载克隆释放互斥，不放宽产品互斥；最新链首次通过。release_tools37、distribution_evidence11、CONTRACT208、文档206及隐私237、PowerShell语法通过。仅隔离静默链，未宣称真人向导、干净机器或宿主系统接管通过；用户无关setup文件保留。

### DM24-G 独立签名元数据

用户确认独立密钥/Actions Secret；首次配置脚本错误地访问.NET嵌套NamedCurves，ECDsa工厂返回null，未生成材料/写Secret；改用嵌套类型后成功。私钥未进入源码、包、日志或参数，仅当次DPAPI临时材料与GitHub Secret；公钥资源由CMake内置，测试已知私钥不在生产信任集。默认/PR不注入Secret，发布签名步骤才注入；没有Secret或公钥不匹配即失败，不降级无签名。

签名模块使用独立纯协议+平台密码契约，未扩散JSON接口。最初AppUpdateSource头引入协议类型造成Controller闭包37，被门禁拒绝；改为前置声明与私有策略对象，闭包仍36。JSON债务仍444行/143文件/480次，不放宽；普通规模514文件，新增5个接口/实现，边增加2，源行以本次measure输出为准。

首轮dm24-signed-update-tests.log两次失败：15ms传输与QTRY轮询可能在观察第三阶段前完成，测试误认已验证候选为未验证。改为手动推进替身，逐阶段取消/迟到确定性验证；未放宽产品行为。dm24-signature-verified-tests.log app_update_tests首次通过2.57秒，包含真实CNG已知正确/改字节/错key、签名身份/大小/摘要/渠道、三阶段取消/迟到、缺签名拒绝；生产公钥与.NET工具签出的独立fixture实际交叉验证通过（显式fixture环境启用，非skip）。release_tools38通过，包括0.1.9起缺少manifest/signature任一附件拒绝；旧冻结版本保留原完整性规则。真实新Release/CI Secret执行和远端附件核对仍归H，不提前称已完成发行或Authenticode签名。

### OV23 首页快捷控制与当前节点

按ADR0093取代只读总览：共享LinkHelpers拥有代理/隧道开关投影及候选复审判定，运行页与总览同源；状态不再把ready称已开启，外部/未知/Owned/TUN分开。OverviewNodeSummary复用Controller代次/节点/全局目标缓存与现有有界测速，不新增网络/定时器；明确测速/取消，切换后不会冒用其它节点结果，直连/拒绝不测，不抢占外部队列。规则模式提示当前策略组实际成员，不把多规则链路伪称单一路由。移除大品牌横幅及无消费者模块，标签轴归同一grid。

首次构建dm24-overview-build.log缺TunnelMetrics完整头，dm24-overview-corrected-build.log测试mapTo空花括号重载歧义；均已修复。dm24-overview-behavior.txt旧用例假定宿主无外部代理而失败，改隔离ConsentPlatform固定外部状态；最终dm24-overview-verified-behavior.txt八项+初始化清理10PASS。首份状态截图虽名dark却被Controller偏好刷新回浅色，已撤回该组资格，夹具同步真实偏好并断言实际主题/字号。

当前节点首测dm24-current-node-behavior.txt把已有连接指标请求误当测速；修正为只数delay端点。沙箱内dm24-current-node-final-behavior.txt延迟失败，未凭此放宽超时；原生dm24-current-node-native-behavior.txt确证真实直连项误启用，修复共享measurableNode守卫。dm24-home-final-behavior.txt实际本机HTTP替身测试成功/失败/取消/节点切换/外部队列/直连未知/关闭隐藏，以及投影与确认取消，共5PASS、0FAIL、2.44秒；替身OS写入0。受限环境Ninja缓存recompaction Permission denied已用获准本机构建解决，未记产品功能失败。

dm24-home-approved-appearance.txt原生明暗100/120%、840/1440宽、已接管/外部/未知、有实际叶子和37ms缓存，以及有节点120%窄窗，3PASS、0FAIL、5.57秒。最终16张图逐张审视：无横向溢出，开关/动作居中无重叠，节点完整且延迟/测试操作可见，品牌不占首屏，流量双链路独立。840×560/120%保留必要纵向滚动，不谎称所有内容一屏；真实WG按用户延期。身份与16图摘要在build/dm24-home-evidence.json；该证据绑定当次测试程序，不冒充0.1.9发行EXE。普通规模514文件/39584行、跨层边429、JSON债务444/143/480和Controller闭包36保持；新增独立节点摘要消费者使Controller头消费者快照58→59（普通规模，非债务上限），测试/工具链和发行资格另由H结算。

OV23追加范围：用户指出“状态待确认”不可理解，并要求首页支持网站访问与排障。此前16图仅证明原布局/技术状态呈现，不代表新方案已验收。0.1.9 R级包装在全目标构建阶段按进程身份停止，未进入新包/标签/发布；已有构建子进程可完成，不据此称完整回归通过。签名提交3411568的GitHub Windows运行47280353572已实际success；该结果不包含后续总览改动。


### OV23 追加：首页访问检查与直接解决路径

按ADR0093先补七阶段设计，再新增AccessCheckSession与OverviewAccessCheck。复用既有下载证书/公网地址校验、CoreApi.delay、Controller命令和接管确认；当前电脑访问失败才串行做同目标直连/当前节点对照，最多3次、各5秒、响应2MiB。更换配置/核心代次/节点/代理观察或目标配置会撤销旧结果，进入/刷新首页不发请求。未知代理不擅自当关闭；当前访问成功与指定节点成功分开。默认文案仅任务结论和相关操作；原始错误不进入首页，内部“状态待确认”退出。重新检查通过串行门真正调用只读ProxyCoordinator.inspect，验证零OS写入。

首次ov23-access-build.log在构建期间刷新接口更新导致旧对象链接失败，未记通过；随后完整重建相关消费者，ov23-access-reviewed-build.log完成。ov23-access-unit-final.log实际access_check_tests通过1.40秒，覆盖六组证据、0ms节点成功、未知代理、坏目标、无节点、取消/上下文变化/销毁后迟到和请求边界。ov23-access-ui-behavior.log实际overview_readonly_tests通过5.00秒：原命令/错误来源隔离、当前节点测速及真正代理重新检查，隔离平台写入0。

原生ov23-access-final-appearance.txt实际3PASS、0FAIL、5.85秒；build/ov23-access-final内22图全部逐张审视，明暗100/120%、宽窄窗、代理自有/外部/未知、访问成功/应开启代理/全失败。发现首轮网站入口铺满且缺操作感，改为左对齐紧凑次级按钮及统一Section标题；启用代理主操作复用确认。最终无控件重叠、无横向滚动；小窗口仍使用整页纵向滚动，不冒称全部一屏。结果状态截图为隔离证据夹具，不是公网/真实WG资格。首次ov23-access-review截图非最终版本，最终身份另存ov23-access-evidence.json。

普通规模结算见build/ov23-access-metrics-final.json：{"source_files": [514, 518], "source_lines": [39584, 39836], "cross_module_edges": [429, 436], "controller_header_dependents": [59, 60], "ctest_cases": [135, 136], "executables": [58, 59], "test_executables": [51, 52]}；只更新普通规模快照，JSON债务444/143/480、Controller命令和闭包上限不放宽。功能主入口仍F-U40-36/view:overview，完整指定节点网站测试页不复制。发布整合仍归H，未据局部验收宣布发布。

冻结补验：ov23-access-freeze-tests.log所选7项全部首次通过，10.24秒。将用户自定义目标结果强制PlainText后，ov23-access-frozen-appearance.txt实际3PASS、5.76秒；22张PNG与已逐张审视的final目录逐文件SHA256完全相同，故复用效果审视。ov23-access-evidence.json绑定最终三个测试EXE和图像摘要；不据此冒称发行EXE已验。

### OV23 最终追加：全目标小卡、性能横幅、一屏与流量趋势

按ADR0093追加设计后实施：AccessCheckBatch复用共享网站配置，默认12/最多24、并发3，逐项/全测、取消保留完成项；每会话终态释放下载器及TLS池，延迟/过期结果不穿越上下文。首页与指定节点网站页只共享目标，当前电脑访问和指定节点测试含义不混淆。OverviewAccessCard/Details/Banner及页面生命周期各有独立文件；可见时复用HomeMetrics，隐藏停止，不新增轮询器。失败结果通过紧凑ProfileTaskWindow承载，只提供任务结论与恢复动作，进入/刷新不发访问请求。

默认语言同步投影、托盘与工作区：未知不暴露内部读取状态，不冒充关闭开关，通过“检查连接”实际只读重新检查；技术原因留详情。网站目标保存值已回显，不再常驻“操作完成”。品牌横幅使用批准VI浅渐变，高对比回退Surface；上传/下载范围是本地代理，内存明确为代理内存，不将独立隧道相加。底部只保留两链路今日上传/下载、HH:mm:ss采样时间戳及有界真实曲线，删除重复实时速度、本次累计和数轴。无样本不画假趋势，未连接没有虚假零速结论。

首次问题保留：ov23-language-final.txt因猜错Qt槽名未运行用例，修正后的ov23-language-verified.txt实际6PASS/0FAIL/1.31秒；ov23-home-final-behavior.log中工作流旧文案断言首次失败，ov23-status-workflow-fixed.txt修正后实际3PASS/0FAIL/1.156秒，其余overview/page_lifecycle/access/home_probe四项均通过。分页第二页首次严格几何发现6DIP溢出，改为全局紧排token重新分配空间；小卡高度改用Caption真实字体度量避免隐藏页面首polish漂移。初版失败详情误挂整页，最终改为独立Message窗口；这些失败不记为通过。

最终ov23-final-host-build.log相关消费者构建完成，ov23-final-host-tests.log的overview_readonly_tests实际通过5.84秒（regex另一个不存在名称未选中，不称两项）。验证卡片完整目标/编辑同源、无隐式测速、指标范围、恢复窗口及零OS写入。ov23-summary-trend-build.log亦已重建工作流消费者；批量访问取消/迟到/并发/下载器释放由access_check_tests覆盖，完整发行回归另记H。

最终原生ov23-complete-reviewed-appearance.txt实际3PASS/0FAIL/7.91秒；build/ov23-complete-reviewed内28张图全部逐张审视：明暗100/120%、840×560与1440×900、代理自有/外部/未知、节点及37ms、Google成功/两类失败、紧凑恢复窗口、24自定义网站两页。断言首页横纵scroll maximum均0（未强行隐藏滚动条），短屏默认12卡两行、自定义12卡分页，全部测试仍覆盖全部24；10次隔离采样证明实际趋势与时间戳可见。最终测试EXE及28图SHA身份见build/ov23-final-home-evidence.json；隔离样本不是公网或真实WG资格。

普通规模518→527文件、39836→40123行、跨模块边436→438、Controller头消费者60→61；只更新规模快照，Controller525行/126公开原型/闭包36及JSON444/143/480债务限值不放宽。完整前后见build/ov23-final-metrics.json。0.1.9此前两次候选在用户追加范围后停止，旧回归未跑完、未形成发行产物；本次冻结再执行R级整合，不能复用中断任务冒称全通过。

### OV23 用户否决后的纠正：独立双链路图表

用户明确否决标题栏sparkline，前一节28图的图表视觉资格撤回。根因是定义/落地/验收映射不完整：把一屏几何当效果验收，用独立组件的最低图高测试代替首页实际消费者，而首页又选了32DIP标题栏模式。按ADR0093先改定义：独立绘图区及参考线、代理/隧道图例、今日上传/下载、实际时间刻度和采样时间；有效绘图区至少64DIP，与一屏是并列条件，不能互相替代。

Panel/Chart继续各自拥有容器和renderer，去除标题行重挂及多档density数字开关。每链路最多60个真实时间样本，同一回执替换，回拨重建，不自行采样。两线共用最近120秒实际时间轴；后启动的隧道不能把自己的索引拉满整个宽度。标题时间与图表末端绑定同一快照；没有近期已知速率不冒充0。正常窗保留较大视图，短屏保留64DIP绘图区并用既有紧排token调整容器、网站Logo/结果同行、链路卡按内容预算并排。导航使用共享图标按钮角色，并分别对应导入/检查/进入；图例与今日用量上下排列，不截断单位。Panel/Chart补充CONTRACT头及必要简短意图注释。

首次构建ov23-chart-view-build.log因测试把无Q_OBJECT纯绘图组件当QObject元对象类型查找而失败，改用QWidget查找后dynamic_cast。构建互斥未等待旧进程结束，ov23-chart-view-corrected-build.log出现Ninja recompaction Permission denied；后续串行重建，未记产品行为通过。第一版独立图表的原生几何失败12/62DIP；第二版虽几何通过但截图出现用量单位裁切和标题挤压，视觉资格未授予。改为独立双行图例和共享图标按钮预算，保留绘图面积；短屏8DIP溢出通过全局紧排内距回收。先前ov23-chart-final-regressions.log中18项的17项通过，appearance_tests在自动截图环境仍多8DIP，两次失败均保留在failures-20261204-172202；最后调整横幅与短屏面板纵向内距，不隐藏滚动、不降低图高。

首次R级Windows默认集成ov23-final-release-candidate.log选135项：129通过、5失败、1系统资格守卫跳过，870.15秒；失败复验仍5项失败104.86秒。失败包括旧TUN/托盘文案断言、闲置隧道隐藏字段旧值、原外观空态/旧文案/分页几何、源文件在用户追加期间变化造成规模快照漂移，以及新增自定义卡片测试使用未声明裸选择器。修正对应断言/具名查找，不放宽债务上限；独立模块通过可按相同未变范围复用，不伪造默认集成通过收据。原R未生成0.1.9包/标签/发布。

最终构建ov23-chart-release-build.log完成全部运行与测试目标。ov23-chart-protocol-checks.log五项全部通过7.04秒，包含overview_traffic、token、颜色、CONTRACT和选择器；新增错位反例检查后启动隧道的真实有色像素不得出现在早先代理时间区，重复回执/时钟回拨、实际首页64DIP和文字完整性亦有断言。最终短屏内距修订后的ov23-chart-offscreen.txt实际4PASS/0FAIL/11.845秒，ov23-chart-frozen-native.txt实际4PASS/0FAIL/12.056秒，含额外默认可见标签不得暴露“未确认”、采样时间/横轴端点一致等检查。

最终36张原生图在build/ov23-chart-frozen：明暗100/120%、840×560与1440×900、双链路完整两分钟波形、单链路/未知/外部/自有、空态、目标成功/失败与恢复窗、自定义24网站两页。原图保持不变，四图对照用于逐项审视，关键窄窗大字/双线另看原图；既有图的视觉结论不冒充这次新图。首页横纵scroll maximum均0，绘图区在标题和图例下方，今日文字完整。实际两链路样本为隔离替身，不是公网/真实WG资格；本次没有Computer Use和宿主系统代理写入。图像/EXE SHA绑定build/ov23-chart-frozen-evidence.json。

普通规模527文件保持、40123→40164行，跨模块边438及Controller头消费者61保持；CONTRACT头覆盖与真实时间/最小绘图面积有守护。JSON444/143/480、Controller525行/126公开原型/闭包36等债务上限不放宽。前后输出见build/ov23-chart-final-metrics.json。最终受影响及文档/功能映射复验、安装包与公开发布结算仍归DM24-H，未据本节直接授予发行资格。

OV23最终冻结结算：ov23-chart-freeze-checks.log实际18/18全部首次通过，78.85秒；其中完整appearance_tests通过48.72秒，首页5.48秒，流量1.81秒，架构规模/功能outline/文档/隐私/声明/资源/token/颜色/状态/无障碍/用词/选择器/测试映射均通过。至此原默认集成五个失败项均有对应修复与最终通过证据；129个首通过项按未变影响面复用，系统资格守卫1项跳过不改记。未创建伪装为一次默认全绿的缓存收据。

最后内距修订后的36原图在build/ov23-chart-frozen、九张四图对照在build/ov23-chart-frozen-contact，全部逐项审视；另查看原尺寸120%明色窄窗双链路及深色宽窗双链路，确认图例、今日用量单位、独立绘图区、共同实际时间轴和标题时间对应。缺少运行配置的隔离状态显示—，不泄漏“运行配置未确认”；图标分别为导入Folder、检查Refresh、进入ChevronRight。冻结二进制/36图摘要由ov23-chart-frozen-evidence.json绑定，后续发行仅复制/验收同一负载。

### DM24-H 包内追加与维护完成协议

031db70首次便携候选白名单39文件、12目的地/19单元隔离启动通过；ZIP SHA为1afe9e4facfe232d410d3be9906a9b8a1fca0c6380d559416e850fc387117ed9。但包内1040×720截图揭示外部代理长状态与文字动作挤压标题，资格撤回，不发布、不覆盖该候选。修复按ADR0093以每张卡片实际宽度选择共享图标动作，并在宽度变化后重新投影；新增1040×720明暗100/120%关闭/外部8图，完整状态与标题宽度、零滚动均断言。ov23-middle-native.txt实际3PASS/0FAIL/12.728秒，8中间尺寸图全部对照审视，并查看120%明色和100%深色原图，原有流量视图保持。原overview_readonly旧断言要求按钮文字，图标模式改验证可访问名称与实际图标；命令/只读回读语义不放宽。

安装验收首失败证据保留在ov23-chart-release-packaging.log与installer-smoke/ccd2c8a8bbc44aa096acab6efe882991：重装于17:35:41.725因维护互斥存在拒绝，而前次卸载克隆于17:35:41.758才清理完成，.816关闭日志；明确为测试只等待启动器、不等待真实维护所有权释放。生产即时拒绝并发正确，不改生产互斥。隔离RunExe在下一独立维护前增加最多10秒等待互斥对象退出（与既有migration测试一致），超时保留诊断；真正并发拒绝仍由migration反例负责。ov23-installer-completion-retest.log同一test-installer EXE完整实际通过：安装/修复/选项与外部入口保留/运行中拒绝/占用卸载重试/在线暂存/默认数据保留/待恢复阻止数据删除/显式清理/未知文件与备份保留，system_proxy_writes=false，结果根installer-smoke/57f076917095409e8153390ba3b69906。不是新UI负载资格，最终新负载仍复验同包及安装。

中间尺寸复验首轮ov23-middle-regressions.log：完整appearance_tests通过60.97秒，其余token/CONTRACT/文档/颜色/发布工具通过；overview_readonly/ui_components仍断言图标化后空的text，首轮与自动一次复验均失败，保留failures-20261204-190351。仅改为验证同一动作accessibleName、非空图标及原点击目标/命令行为，不将旧断言直接删除。原031db70候选与九个附件/侧车完整移至dist/withdrawn-0.1.9-031db70，withdrawn.json逐个保存SHA/尺寸，非删除或覆盖；后续同版候选用新提交身份，公开tag尚不存在。

最终动作语义复验：ov23-middle-contract-build.log重建UI程序后，ov23-middle-contract-tests.log实际2/2首次通过45.38秒（首页6.72秒、共享UI38.65秒），点击仍路由原命令/目标，未知状态只读检查零OS写入。完整外观/其余工具采用ov23-middle-regressions.log未变范围通过证据，不重复跑内核全集；普通规模40164→40167行、其他规模及债务上限不变，前后见ov23-middle-metrics.json。中间尺寸8图/原生3PASS另存，冻结新提交后仅生成并验收新身份负载。

### DM24-H v0.1.9实际交付

冻结60329246ad2178754ddf34e69c6a3a8fc74aae3e，同版此前未公开的031db70候选按提交归档保留；6032924未覆盖旧字节。ov23-middle-release-packaging.log实际完成package/ci_smoke/ci_release_check、原生test安装全链、生产x64安装器、旧NSIS夹具迁移、源码归档隐私与签名。新便携ZIP SHA256=e91640c4e166ab8c20a2e8da155a792fc1da237514330272a85cb2e55309fb35，应用EXE=9c0db6294a057add25602fa830fa04acf788a7c41e4b32126b871bdd4aa0e35c，39文件与当前构建逐字节一致；包内12目的地/19单元及TLS/托盘通过。smoke/screenshots/page-8.png实际审视标题/状态完整且独立图表空态可见。原图证据位于build/distribution-runs/Banapig-0.1.9-windows-x64-portable-middle-fixed。

新负载installer-smoke/2fd210877e724c71938babc08e54046d/result.json全部实际true：原生安装/修复/选项/外部入口/占用失败重试/运行中拒绝/在线暂存/默认保留/恢复阻止清理/明确数据删除/未知文件和备份保护，system_proxy_writes=false。installer-migration/7d69c88a09d84841a1477305e572dd75/result.json实际证明旧→新、证明轮换、旧入口拒绝、单一卸载、选择继承、真正并发维护拒绝、未知文件与原生卸载通过。生产安装器PE=AMD64，摘要20c1884b7921aa6a23b99ce0e0f4e5c737ea4b136d8ca75ef5b39f955a6b18b2；旧NSIS只测试，不发布。源码隐私240检查0发现，与source.json冻结提交一致。

本地build/ov23-prepare-publish.py验证16附件：五ZIP CRC、六负载SHA侧车、源码身份；使用独立发布公钥再次验P-256域分离签名，校验manifest版本/平台/资产大小摘要。无私钥进入附件，非Windows Authenticode。打包级结果release_qualified=false保留：非稳定版资格，不伪称Win10/11干净机、真实代理/TUN/WG、72小时或端到端性能预算。初次135默认集成失败与后续对应复验按原记录，未伪造一次全绿收据。

已授权公开预发布：https://github.com/downdone/banapig/releases/tag/v0.1.9；Release ID469054012。先上传draft，build/ov23-draft-verified.json证明16附件远端SHA/大小与本地一致，才发布；公开tag已回读为冻结6032924，build/ov23-remote-tag.json及ov23-published-release.json留证。Release事件47323416645实际success，preflight成功判完整不可变附件，build跳过不重编；不把此结果称为远端Windows回归通过。push事件47322406392仍in_progress、文档47322406254success。公开下载字节回验待下一条结算。Windows本机检查有效，macOS/Linux未跑；未改变宿主代理与延期真实WG。

公开字节最终结算：gh release download大附件长时间停留在传输阶段，未据此授予通过。保留初始目录后，以带no-cache查询的公开下载地址重新取得16附件；build/ov23-public-no-cache.log全部逐项VERIFIED，build/ov23-public-verification.json实际记录16/16 SHA256/大小一致、五ZIP CRC全部通过，实际文件在build/ov23-public-no-cache。期间分段下载的独立尝试保留URLError重试日志；完整公开下载先完成，已停止本任务冗余分段进程，未删除其部分文件、未改变发行字节、未把未完成分段尝试记通过。公开下载字节相同也闭合签名manifest/侧车/来源与本地验签身份。

本轮交付已完成：v0.1.9 Windows x64预发布、16附件、便携/受管/更新/原生x64安装/源码同源，冻结版本未覆盖。最终结果为本机已实现/自动行为通过/原生及包内视觉已审视/预发布资产已回验；真实系统代理/TUN/WG、干净Win10/11、72小时、端到端预算、其他平台仍未授予资格。19:00单次续跑已在本聊天承接并停用；不再重复发布或新增自动任务。

## CA25 历史对话闭环（2026-12-04）

逐组核对历史要求与现行代码/入口/证据，任务矩阵归project-status。发现两类确切遗漏：安装完成页缺少实际摘要/查看更新/修复自主启动；现行任务与安装合同残留重复施工进展、旧NSIS及“待实现”等过期事实。已先补ADR0091七阶段增量设计，再补原生完成页；文档合并精简，ADR历史只追加现状，不改原意图。

文档/发布工具初验：`python scripts/check_docs.py` 210文档0发现，`python tests/test_release_tools.py` 38通过7.913秒；原生Inno首个隔离原型编译通过34.187秒。原型使用0.1.9既有负载、独立命名，不能算0.1.10同包交付。真实向导、最终全回归和新版本发行尚未结算。错误调用不存在的check_documentation.py已改用仓库实际check_docs.py，不记前者通过。

明确未验项和裁决：真实网络/WG、干净Win10/11、72小时、其他平台与Authenticode保留；Computer Use已由用户改为截图审视，不作为遗漏门槛；任意卡片图标是已裁决不引入的建议；历史0.1.8首失败证据不足不伪造根因。0.1.9公开16附件校验事实不受本轮影响。

CA25向导首失败已保留：`build/ca25-wizard-fresh.png`实际六行摘要被原生FinishedLabel旧101像素预算裁掉。并非编译问题；修复为AdjustHeight测量正文后重排RunList，`build/ca25-wizard-fixed-fresh.png`显示完整六行及两个选项，新装启动勾选、查看更新未勾选。原型隔离产品只执行--version，不启动GUI/网页；真正生产动作URL和根启动器绑定由脚本审视，不将原型0.1.9负载冒充0.1.10资格。

CA25修复向导截图`build/ca25-wizard-fixed-repair.png`已逐图审视：摘要完整，实际已更新或修复，自启/链接标明保持原设置；启动和更新说明均默认不勾选，两个动作仍可见。原型新装/修复与卸载均使用隔离产品，没有宿主系统代理写入。任务队列/安装合同去重，并将0.1.7/0.1.8过程证据归入既有archive owner，210文档链接/登记0发现；没有删除首次失败。最终0.1.10同包仍在执行。

## CA25 最终发布结算（2026-12-04）

历史对话全部要求按项目状态CA25矩阵核对；本轮确切漏项为原生安装完成页及文档事实漂移，已补齐。其余已实现项复用原合同/证据并随本次默认集成验证；已裁决不引入的建议与明确延期资格不伪装成漏实现或已验。

- 冻结源码/公开tag：`d2894e5df5c8a6ba2d533d872e3f7c202ae1b775` / `v0.1.10`，源归档身份一致；[公开预发布](https://github.com/downdone/banapig/releases/tag/v0.1.10)，Release 469108663。旧0.1.9未覆盖，未分发TestProduct/legacy夹具。
- `build/ca25-release.log`：全目标构建、一次默认集成134通过/1受控系统跳过/0失败，799.18秒，StrictFlaky，没有以重试隐藏失败；便携39文件白名单/摘要、12目的地/19单元包内冒烟通过。App SHA256 `d38591ca8495d01c29d100794eb9deb727808402b341760dc0875f877d0e3c75`，Core仍为锁定输入，未写宿主系统代理。
- 首页原生补验：`build/ca25-home-native.log` 两个实际控件测试共4PASS/0FAIL，14.926秒，生成44图；本轮审视8张受版本宽度/尺寸影响的原图（明暗120%、840/1040/1440及双链路图），其余未变组合复用0.1.9既有审视，不声称44张全部重新逐图审视。另审视实际包内page-0运行空态、page-8总览；`view:home`是历史运行页ID，真实总览为`view:overview`，按路由记录查找，不以截图序号猜页面。
- 最终隔离向导：`build/ca25-final-wizard-fresh.png`显示0.1.10及桌面关闭/开始菜单开启，启动默认勾选；`build/ca25-final-wizard-repair-visible.png`保持桌面关闭，启动/查看更新均未勾选。repair的首次隐藏窗口PrintWindow图仍是旧绘制，UIA/持久值均已关闭；显式显示自身窗口并重绘后画面一致。保留旧图及UIA JSON，不把隐藏缓存图当产品状态证据。最终原生向导卸载退出0；TestProduct动作仅--version，不实际打开生产GUI/浏览器，生产绑定经脚本审视。
- 原生安装全链：`build/installer-smoke/7cf823d5aa464306aa666e2cef7506d0/result.json`全部语义项true；安装/卸载PE均AMD64，选项继承/覆盖、外部归属保护、占用拒绝/重试、已知数据显式清理/默认保留、未知文件保留通过，system_proxy_writes=false。旧NSIS迁移`build/installer-migration/c614ce631e6241418ab9a44edcd632c3/result.json`八项true，单一卸载入口/证明轮换/并发拒绝通过。
- 本地16附件：`build/ca25-prepare-publish.py`校验六负载/六侧车/源码身份、五ZIP CRC及独立P-256签名与compiled trust root互操作通过。冻结便携SHA256 `fe2c6b02332d31092cbd7a77e2153f4ee9dfc26110dc4c6b7d36e5ac7983523c`；原生安装器SHA256 `f05be20a053ddffd634212cd1d2a2c84a11021db70bdf688061f8bc97404a456`。
- 远端tag确指冻结提交，16附件大小/SHA256与本地完全一致。实际全部公开下载后再次逐字节核对与五ZIP CRC通过：`build/ca25-public-verification.json`。初次下载`managed.zip.sha256`连续TLS EOF使初次批处理退出1，保留`ca25-public-download.log`；带防缓存查询重试成功，`ca25-public-retry.log`及最终独立全文件核对收据通过，不篡改首失败。
- GitHub文档检查47331120635成功；Release事件47331299554成功，release_preflight验证完整不可变附件后build/publish跳过。push的Windows回归47331120703仍在运行，未记通过；按用户平台发布策略，本机Windows检查与已验证资产满足本次预发布，不等待其它平台或CI批准。

当前本轮软件/文档/发行任务已结算；真实接管/TUN/WireGuard端到端、干净Win10/11、72小时、端到端性能预算、其他平台和Windows Authenticode未获得资格。源码记录complete_distribution_sources=false仍保留，第三方完整对应源码/通知尚非正式发行资格；本次为预发布，不将隔离/软件测试推导为正式资格。无新增宿主代理/服务操作，用户原有setup.inf/setup.rpt未触碰。

## IN26 NSIS安装流程UI（2026-12-04，已发布）

用户依次要求完整流程先分析/设计/实现、改回NSIS、无需兼容Inno并直接发布。设计归安装更新IN26；Inno UI原型撤出、未交付，未引入新GUID或迁移代码，应用安装命令保持原状。0.1.11目标：官方NSIS外壳x86+应用x64，不覆盖旧0.1.10。

- 新UI独立InstallerUi.nsh，原选项/数据模块复用，确认/完成共用同一值摘要；许可明确接受，位置保护、默认数据保留不变。原生进度覆盖真正helper阶段，不拿提取100%当完成；紧凑完成与卸载页，无工具品牌页脚。
- 初次Inno原型编译的脚本语法/回调/路径错误原记录在in26-build-v1*；撤出后不作资格。NSIS编译沙箱32位DLL重定位拒绝，非产品32位负载错误；官方锁定编译器在授权外执行正常。缺少明确Qt/MinGW环境的CLI探测失败，保留in26-portable*首失败；显式环境后新命名候选包通过。
- 安装/数据保护定向首轮受沙箱文件/进程限制失败；in26-tests-native.log在原生授权环境2/2通过13.33秒，保留首失败，不改原安全逻辑。发布工具39通过，211文档0发现。
- 原生UI驱动首轮误判包括隐藏窗口不被UIA枚举、非活动NSIS按钮模拟不分发、instfiles“安装完成”被当最终动作页、卸载第一页实际为“下一步”；逐项修正为校验PID/路径的原生动作、显式最终动作辨识，未放松结果断言。
- v3完整交互：build/installer-ui/35902a37506c4574b59b2b863eddd14c/result.json及6df9e366e8684ad68249eb4f952a8a06、a34e4a7e9b064e1a82ef43af002e3eda均实跑新装/修复/许可/返回保持/确认-结果匹配/交互卸载通过，system_proxy_writes=false；透明Static的原生打印不完整，不能把这些图片算视觉通过。
- v4统一UiLabel原生内容面背景后，build/installer-ui/66373a134c0f4cdf9534061bbf74209a实际图片已恢复全部静态文字；已审视fresh-options/fresh-finished，分组、标签、四项摘要均完整。其余原图审视和最终短字段预算、I全链/R交付尚未结算。原生打印截图不等同于DWM合成/所有主题/DPI实跑；不使用Computer Use。
- v5的21张向导原图分四张总览审视，右侧短选择框、许可/目录/确认/完成/卸载均完整；审视发现真实进度条仍为提取百分比，原因是从外层窗口取控件而非MUI内层进度页，未把这一轮记作进度效果通过。v6改取MUI持有的真实进度条，UI驱动通过Win32子窗口枚举断言PBS_MARQUEE（UIA进度元素可能没有原生句柄）；build/installer-ui/5b0f553932dc49ef9d3aab94df92a971/result.json完整新装/修复/交互卸载通过，安装器SHA256 ae6f6064e3ba62d4f5817b9a1a7a54cebb8cbdb841db441d27386abeac883394。已另看三个真实阶段及选项/完成/修复确认/卸载数据原图，忙碌动画与阶段文字一致。最初UIA句柄误判失败和其残留测试窗口的清理失败保留在in26-nsis-ui-v6相关日志，校验测试PID/路径后关闭并清理同一隔离产品，未操作生产实例。

### IN26 最终交付

- 冻结源码/公开tag为e1930aee41772598fa5625bfbf38344234f60cde / v0.1.11，[公开预发布](https://github.com/downdone/banapig/releases/tag/v0.1.11)，Release 469208762。历史0.1.10和其他冻结资产不改写，未上传TestProduct夹具。
- build/in26-release-frozen.log：全目标构建后一次默认集成134通过/1受控系统跳过/0失败，805.29秒，StrictFlaky。运行期间仅NSIS进度及驱动发生修正，输入身份检查拒绝生成旧输入收据，保留原始退出1；未伪造缓存通过。最终进度由v6真实向导补验，流水线删除已取消的Inno迁移后，39项发布工具测试再通过（build/in26-final-release-tools.log，7.152秒），未重复整套产品测试。
- build/in26-release-packaging.log从最终干净源码继续R打包：39文件白名单/摘要、12目的地/19单元包内冒烟通过，最终App SHA256 f49f41a70b86384ffe1ad609f590dac671d77d666d953512cfbe52ee52604343。正式负载清单与v6截图夹具均为a1d9e540b02ba7c0048eb3a12bead502ec780221d681d29000e8bcbd406c3d7c，安装UI/编译器输入一致；生产与测试身份隔离。
- build/installer-smoke/ac078fdfffb74118b67aa83de104228d/result.json全部语义项true：新装/修复、占用拒绝与重试、入口继承和外部所有权、快捷方式、在线版本、默认保留/显式清理/恢复阻止清理及未知文件保留。另有Inno归属根拒绝反例；未运行旧Inno覆盖迁移，system_proxy_writes=false。
- 六负载/六摘要侧车/源码记录/更新元数据及签名/验收记录共16附件；build/in26-prepare-publish.py核对五ZIP CRC、P-256更新签名与compiled trust root、源码归档身份、平台/版本/大小/摘要通过。便携SHA256 7c083874e49ff5a00b424639c3144abd7bac0612c90ad8b99f9d41ecf76a4e4a；生产NSIS安装器d73877182a1c12ddab9aad850649f7b35ba4384bd977241bcc2094e7636e332a。官方NSIS安装/卸载外壳为x86，应用负载为x64，未称原生64位安装器。
- 远端tag指向冻结提交，16附件大小/摘要一致。初次公开下载因TLS中断，package-verification.json三次失败使批次退出1，curl重试也失败，日志in26-public-download/in26-public-curl-retry保留；无需鉴权的GitHub公开附件API补齐该文件成功。build/in26-verify-public-files.py对16个实际下载文件独立全部回验及五ZIP CRC通过，最终收据build/in26-public-verification.json，不把上传元数据核对冒充下载通过。
- GitHub文档检查47345472828成功；Release事件47345749714的release_preflight成功，完整资产已冻结，因此build/publish跳过，证据build/in26-release-workflow.json。push的Windows回归47345472839查询时仍在运行，未记通过；按用户平台发布策略不等待跨平台或远端批准。

本轮实施、原生行为、指定截图审视与预发布已完成。真实接管/TUN/WireGuard、干净Win10/11、72小时、端到端性能预算、其他平台、所有安装器主题/DPI及Windows Authenticode未获得资格；complete_distribution_sources=false仍保留第三方对应源码/通知的正式发行资格边界。未操作宿主系统代理/服务，用户setup.inf/setup.rpt未触碰。


## OV27 首页视觉与舒适响应式（2026-12-05，已实现/本机验证，未发布）

用户确认默认舒适、尺寸变化有限收紧且有上下限，要求品牌横幅与全页视觉整体设计；实施中又指出流量区两列两行占空间，已并入同一切片。先分析/七阶段设计记录于UI组合合同OV27，ADR0093追加用户修订，未重写历史决策。

- 根因：原固定672DIP阈值把大量常用窗口推入4DIP内边距/1DIP区间距的紧排档；横幅与网站沿用工具条的贪心换行，没有品牌构图与均衡末行；图表固定高度/尾部stretch没有按真实height-for-width分配。不是字体族或系统DPI错误，本轮不改全局字体/DPI/开关按钮尺寸。
- 落地：design/OverviewLayout从全局controlHeight/panelGap派生单一首页尺寸规则；默认区间距最大24、最小8DIP，模块边距12–20DIP，横幅偏好64–96DIP且服从实际文字最小高度，正文最大1280DIP居中，绘图区不小于原两控件高度+时间轴预算。MainWindowOverview只分配预算；OverviewBanner使用批准品牌、柔和底色和低对比弧形，版本沿字标轴对齐，四等列指标有主次；OverviewTargetGrid均衡分列；TrafficPanel保留原图例/标签，summaryOnly只移动现有renderer为自然宽度横向组，宽度不足整组换行，不复制流量数据。
- 原始失败：ov27-build.log中遗留的row/stats旧变量导致首编译失败，v2已修正。ov27-appearance-v1.txt为直接offscreen运行且未设Windows字体目录，截图缺字，不能当视觉效果证据；后续显式QT_QPA_FONTDIR并使用windows:fontengine=freetype。v2/v3保留旧最小窗强制无滚动断言的40/80DIP溢出失败；用户已确认最低尺寸/大字号优先可读可滚动，ADR追加该裁决，未隐藏滚动条，正常尺寸仍严格断言无滚动。1920宽原生请求被屏幕限制，最终改用实际可实现的1640×1000，不以文件名伪称1920实跑。
- 最终构建：ov27-build-v6.log四目标Banapig/appearance/UI/traffic成功；仅补充横向摘要回归后ov27-final-test-build.log重建traffic测试。最终产品仅UI层与设计投影变化，无新的网络、采样定时器或权限操作。
- 原生验证：QT_QPA_PLATFORM=windows:fontengine=freetype、QT_QPA_FONTDIR指向Windows系统Fonts目录、BANAPIG_UI_SCREENSHOTS=build/ov27-ui-final；appearance三个首页用例合计5PASS（含init/cleanup）、0失败，19.865秒，ov27-appearance-final.txt。真实DPR=1.5；16个主题/字号/尺寸组合，正常1040×720与1440×900滚动范围0；宽窗1640×1000内容1280DIP达到上限。空态840×560在100%/120%滚动35/54DIP，运行/自定义场景可能更多，明确是可读下限后的页面滚动，不称所有尺寸一屏。
- 截图效果：最终目录70张（含调试overflow图），没有宣称全部重新逐图合格。已直接审视最终运行态overview-observed-light-1、中等120%外部代理overview-middle-light-120-2、双链路暗色overview-dual-traffic-dark-120-1440、宽窗暗色ov27-dark-100-1640、最小窗节点/自定义第二页原图；横向摘要名称与所属用量同一行、不再半幅分列，时间戳右上、真实时间轴与两条独立曲线保留。Banner/空态的未变组合另复用v4同实现的原图审视；真实主题/DPR资格只涵盖本机，不以截图生成推导其它平台/全部DPI。
- 自动回归：scripts/test.ps1 -Preset windows-mingw-open -TestRegex '^(appearance_tests|overview_readonly_tests|overview_traffic_tests|ui_tokens|ui_test_wiring|architecture_boundaries)$' -StrictFlaky：6/6通过，68.97秒，ov27-regression.log；包含完整appearance（58.14秒）、显式节点/网站操作与只读守护、双链路/跨日/真实时间轴，以及新增“图例和自身用量同一行、第二组不强制从半幅开始、窄窗整组不裁切”反例。无宿主系统代理/服务写入。
- 文档链接211文件0发现、隐私242文件0发现、CONTRACT223文件0发现、token检查0命中，diff检查通过。用户setup.inf/setup.rpt未动；本轮没有创建安装/便携包，也未覆盖或发布0.1.11资产。

## NS28 导航与设置精修（2026-12-05，已实现/本机验证，未发布）

设计与七阶段交付集中在UI组合合同NS28，VI及设置IA只记录各自归属事实。iOS参考提取为稳定行骨架、组内分隔/组间留白、单项去重复标题；不复制手机字号、全屏宽度或额外彩色图标底板。

- 根因与落地：旧字标以文字比例扩大位图，图标混用彩色tile和线性icon，工作区选中背景用估算几何，设置行分隔线固定偏移，长设置正文缺少独立宽度容器。现以原批准F2路径导出矢量SVG，在QtBase内用限定资源适配器绘制，不增加QtSvg依赖；导航/设置统一中性线性图标与ControlRadius。工作区选中背景跟随真实子控件，运行点独立；共享ActionRow/SettingRow统一22DIP槽、18DIP图标、12DIP间距和40DIP行下限，均由全局token派生。ReadingFrame承载最大960DIP设置正文与同轴搜索，缩窄后允许恢复宽度。快捷键/代理TUN单项卡去重复组标题，保留路由/搜索/无障碍元数据，名称不重复朗读。
- 首轮真实布局失败：ns28-native-v1.txt的图标/文字轴严格相等断言遇到Qt取整35/34DIP；同时原图发现AlignHCenter让正文收缩到自然宽度。ReadingFrame显式分配可用宽度并阻止上次子控件宽度成为主窗最小宽度；光学轴容许1DIP取整，仍断言窗口实际尺寸、正文宽度、无横向滚动和缩放前后字标尺寸不变。没有只放宽断言来掩盖窄正文。
- 构建：ns28-build.log、ns28-build-v2.log、ns28-final-build.log、ns28-final-polish-build.log记录相应增量构建；最后测试语义修订只重建flat_workspace，日志ns28-a11y-test-build.log。生产代码最终构建成功。
- 自动检查：scripts/test.ps1使用windows-mingw-open及StrictFlaky；ns28-regression.log的appearance_tests、ui_components、settings_inline_ui、settings_value_tests、settings_dns_ui、navigation_contract_tests、flat_workspace_tests、ui_tokens、architecture_boundaries、ui_test_wiring通过，release_tools因资产旧预期12/实际14失败。更新合法资产数，并增加“篡改字标路径且重算manifest仍拒绝”的反例；ns28-polish-regression.log的release_tools通过（40个Python用例），navigation_contract/settings_inline也通过。该次flat_workspace的旧假设要求所有名称含层级分隔符，与去重复单项名称冲突而失败；改为逐行核对section/title及13个实际入口，ns28-a11y-regression.log最终1/1通过，21.62秒。原始失败及自动重试保存在test-temp，未称一次全绿；相关11项最终均有通过证据，未运行本次范围之外的整套发布回归。
- 原生截图：windows:fontengine=freetype，字体目录为SystemRoot Fonts；ns28-native-final.txt三项实际用例加init/cleanup合计5PASS、0失败、12.829秒。明暗×100%/120%×1440×900、1040×720、840×640，DPR1.5；build/ns28-ui-final含80张PNG。只读替身、无宿主代理或服务写入；旧用例保留Unsupported平台反例，新视觉夹具显式使用正常协议读回，避免把替身错误当默认设计。
- 效果审视：直接审视最终settings-light-100-1440、settings-dark-120-1040、navigation-light-100-1040、section-dark-100-4、section-light-100-10原图；单项卡没有重复标题，分隔线沿名称起点，末端控件与入口同轴，窄窗大字未横向溢出，底部更新/文件目录与普通设置共用图标骨架。另复用同实现v2四张分组联系表与折叠深色原图；部分section抓图因隐藏组或滚动范围而内容重复，不据80文件数声称80个独立场景全审。长设置页保留单一纵向滚动，不假称一屏。
- 边界：Windows本机UI行为与图像，未进行干净机、其它DPI/平台、真实系统接管或长期资格。本轮未打包、未发布，公开版仍0.1.11；setup.inf/setup.rpt未修改。
- 最终静态检查：文档链接211文件、隐私242文件、CONTRACT223文件均0发现，token检查0命中，品牌14资产完整性通过，git diff --check通过。

### NS28 设置留白追加修订（2026-12-05）

用户指出快捷键卡空白过高属实：前轮给所有目录卡统一24DIP边距，没有区分无标题单行入口。保持40DIP行下限/字体/控件不变，目录组合统一为水平16DIP、带标题上下16DIP、无标题上下8DIP，组间16→12DIP；在100%下单行卡含边框由约90→58DIP，正文可见内容增多。没有改变其它任务窗口的TaskSection默认边距。

构建命令scripts/build.ps1 -Preset windows-mingw-open -Targets Banapig,banapig_appearance_tests成功（ns28-spacing-build.log）；原生定向执行navigationAndSettingsHaveBoundedComfortableLayout，首轮高度断言未计卡片两侧边框而失败，记录ns28-spacing-native.txt，产品未改，预算纳入2×BorderStroke后重建测试（ns28-spacing-test-build.log）。ns28-spacing-native-final.txt最终3PASS（含init/cleanup）、0失败、10.279秒；覆盖明暗×100%/120%×1440、1040、840三尺寸的现有宽度/缩放/布局及新增单行卡高度上限，替身平台写入0。build/ns28-spacing-ui原生截图中已直接审视light-100-1440与dark-120-840，确认单行卡与邻组留白降低，大字窄窗没有横向溢出；未宣称全部生成截图均审视。token、文档链接/隐私检查通过，本地修订未打包/发布。

## NS29 全目录标题/图标实施结算（2026-12-05）

先行设计复核在本页开头，具体视觉合同归UI组合NS29。已完成SettingsGroup/SettingsIcon两个独立模块（.h/.cpp），外观/启动/快捷键/网络/TUN/DNS/权限服务/备份/内核/更新/文件目录统一迁移；TaskSection默认行为不改。UiIcons新增显式BadgeTone的圆角方形徽标及TextSize/Window/WindowHidden/Tray/Keyboard/Archive/Cloud/Chip八个原创Glyph；设置目录提供功能映射，复制等动作仍线性，导航选中Brand强调。搜索、分类窗口标题及无障碍上下文读取所属分组身份，避免卡片包装层变化破坏入口。无新业务线程、采样或持久协议。

构建：scripts/build.ps1 -Preset windows-mingw-open，目标Banapig、banapig_appearance_tests、banapig_ui_tests、banapig_flat_workspace_tests；ns29-build.log/ns29-final-build.log/ns29-polish-build.log保存增量过程并成功。首次批量编辑脚本默认以GBK读取UTF-8源而中止，改显式UTF-8后重跑，未通过忽略解码错误丢字符。产品原图发现Caption自动字体绑定会抹掉小标题强调字重；共享SettingsGroup改为从全局Caption/EmphasisWeight组合并随主题刷新，新增实际字重断言，最终通过。测试语义修订后分别重建（ns29-regression-fix-build.log、ns29-state-test-build.log）；没有替换平台身份校验或放宽产品安全判断。

首轮CTest：scripts/test.ps1 -Preset windows-mingw-open -TestRegex '^(appearance_tests|ui_components|settings_inline_ui|settings_dns_ui|flat_workspace_tests|navigation_contract_tests|ui_tokens|ui_test_wiring|architecture_boundaries|feature_outline)$' -StrictFlaky，ns29-regression.log记录6/10通过、4项失败，131.69秒，自动重试同四项仍失败。实际问题为旧测试限定QFrame（现容器QWidget）、目录行预期遗漏备份两项和许可展开；改为既有分组身份及实际16条入口，仍检查唯一性/名称/可达性，不删除覆盖。另有trayGroupDwellCacheAndSelection、ruleListAndHomeSelectionRequireExplicitApply、websiteResponseCardsUseRealFixtureAndButtons在受限运行中失败：WindowsServices::ownsTcpPort的GetExtendedTcpTable未能返回监听归属，未提交候选/接管代理。没有原始API数值码，不能声称具体Windows错误码；受限运行与原生复测分别保留。首轮诊断ctest-4f637ee097354d1f839341488eaad675.log及failures-20261205-103211在test-temp。

定向复验：原生沙箱外运行同一scripts/test.ps1及StrictFlaky，ns29-native-regression.log的flat_workspace_tests/navigation_contract_tests/ui_components为3/3通过，67.34秒（22.78/3.18/41.35秒）；ns29-appearance-regression.log的完整appearance_tests为1/1通过，65.73秒。未改上述端口身份产品代码或内核夹具，原先端口失败相关用例也通过；这支持受限执行环境差异，不能反推之前用户运行失败原因。其余6项沿用同产品代码首轮通过，相关10项最终均有通过证据，不称一次全绿。另直接运行lightweightLifecycleAndQuickReopen，ns29-lightweight.txt为3PASS含init/cleanup、0失败、3.282秒；不是长期内存资格。

原生效果：QT_QPA_PLATFORM=windows:fontengine=freetype，字体目录SystemRoot Fonts；ns29-native-states.txt两实际用例加init/cleanup为4PASS、0失败、11.333秒。新增守护显式色调与图形分离、禁用→启用复原、高对比不依赖彩色底板、标题在卡外/强调字重/对齐、单项卡高度上限、页面实际尺寸与无横向滚动、原生搜索结果/定位及只读平台写入0。主题明暗×100%/120%×1440×900、1040×720、840×640，DPR1.5；build/ns29-ui-final最终84张PNG（保留共享用例ns28前缀，不表示旧程序）。已审视最终首屏、两主题八Glyph正常/禁用图例、焦点、深色搜索结果、定位、窄窗与底部更新/文件代表原图，以及覆盖全部11分组的三张联系表；部分分组抓图会重复包含邻组，不用文件数量代替逐场景资格。hover/空搜索/折叠也有截图，行为由相关测试守护。没有Computer Use。

空间收益以相同1440×900、DPR1.5原生截图比较：ns28-spacing-ui与ns29-ui-final的settings-light-100-1440，竖线x=1480处快捷键白色内容段均84物理像素；其下沿从y=1038移至963，前置分组累计节约75物理像素（50DIP），单项本身未缩小。此为截图中的首屏累计排版变化，不宣称全部分组都精确节约相同高度。两主题8个分类底色与白色符号按相对亮度计算最小4.80:1，高于设计3:1目标；这不是其它显示器/全部高对比主题的实测资格。

未打包、未发布，公开版仍0.1.11；未写宿主系统代理或安装服务，测试内核仅隔离临时数据/本地夹具。Windows本机范围之外、真实系统接管/长期/干净机资格不由本轮推定。setup.inf/setup.rpt未修改。

最终静态核验：文档链接211文件0发现、隐私242文件0发现、token检查0命中、CONTRACT223文件0发现、feature_outline与architecture_boundaries通过、git diff --check通过。build/ns29-evidence.json记录基线提交、UI源码覆盖层逐文件摘要、四个最终二进制SHA-256及Qt/编译器身份和84张截图数，避免以0.1.11资源版本号复用证据。


### I18N35：全局业务摘要与显示缓存（2026-12-07）

14个Controller实现文件共334候选按用途处理：277条业务摘要英文源/Qt，57条技术原因为直接英文；反馈外壳11候选同批迁移。operationStarted改为Result notice（原ID/触发时机/背景静默不变）；begin/beginPreferences及覆盖校验helper传播源值。MainWindow完成回执和页面缓存保持源，原始错误快照与显示源分开；语言事件只重绘，不重走反馈路由/updateState。连接提示只refreshPresentation，行数据仍由观测信号更新。

首次build/i18n35-feedback-owner-build.log发现覆盖校验helper仍接受QString；第二次checked-build发现配置页两个旧反馈调用签名。均在原消费者修复，未新增兼容绕道。build/i18n35-feedback-owner-final-build.log构建产品、主UI、引擎、外观/偏好与协议目标通过。build/i18n35-feedback-owner-tests.log：engine、operation_claim、status_bar_tests、feedback_routing_tests、protocol_tests、appearance_prefs_tests和两个目录门禁共8项首轮通过，185.68秒（引擎147.42秒）。真实页面用例新增中英往返：连接行及QPersistentModelIndex、选择、错误原快照保持，零modelReset/selectionChanged/额外started/finished；开始提示可重译且不重放操作。

候选1413→1068（68文件，986唯一字面量，82跨文件重复），目录2249条（2228中文+21英语标准文本）。源行42505→42531、跨模块边522→533，规模据实更新；Controller命令/信号数量与债务上限不变。CONTRACT237、token0、测试接线0、架构0漂移、翻译0findings。无宿主代理/服务/路由写入，不等同全局迁移、视觉集中验收或便携包完成。

原生Qt复验build/i18n35-feedback-owner-native.txt：pageFeedbackKeepsToneAcrossPages及初始化/清理3检查点通过（2569ms），同一连接页中英往返与零重放成立。文档219、隐私251均0findings；纯反馈机制无视觉token/容器变化，集中双语视觉验收仍待后续冻结。


### I18N35：页面组件集中迁移与效果复核（2026-12-08）

178个页面/控件候选及6个提供者显示状态已处理；raw QSS中的中文注释明确归非UI，保留。首页banner/访问卡/详情/当前节点/流量及两工作区集合、提供者列表、代理链复用UiText/TranslationScope。locale只刷新原快照；访问不重建卡片、流量不appendSample、提供者不inspect/清行、链预览不改draft或combo数据。配置页本地拒绝携带Result源到原反馈路由。轻量重开成功提示移除，原用例改为静默回显；不靠更改运行状态表达成功。

构建首次误写不存在的banapig_overview_tests目标（page-components-build.log），修正为overview_traffic_tests；checked-build发现局部refresh lambda遮蔽，改显式this->refresh。final-build产品/主UI/引擎/外观/流量/协议/代理链与访问目标通过。10项定向首轮8通过、ui_components和proxy_chain_tests失败且重试仍失败（page-components-tests.log）：前者旧夹具要求已移除的成功提示，后者未固定语言而断言中文；均保留原操作/循环/草稿/取消覆盖。复核构建另发现夹具initTestCase重复，合并原初始化后reviewed-final-build通过。page-components-reviewed-tests.log两项均通过，65.07秒（48.06/17.00）。引擎providerSnapshotsAndProtocolBoundary单槽3检查点53ms通过，冻结/篡改反例改断言稳定码。

原生page-components-native.txt的5检查点3033ms通过，首轮3张原图逐张审视：访问详情文字/动作正常，但提供者下拉框英文截断；流量区截图处于重排过渡帧。提供者两选择器改AdjustToContents，继续原WrapLayout窄窗换行；流量新增标题/汇总真实字体宽度QTRY断言，未改容器或增加截图掩盖。reviewed-native.txt 4检查点4812ms通过，settle后重出的总览/提供者原图均已直接审视：流量标题及两链路汇总完整，下拉选项完整。主窗口卡片残留中文及长状态省略仍归后续503候选编排迁移，不能称整页英文/整体视觉已通过。

提供者kind共用renderer最终接受显式type/kind码而非新增JSON参数，kind-contract-build及provider-kind-contract-tests复验。候选1068→884（47文件、829唯一、55跨文件重复）；目录2428条=2407中文+21英文标准。源行42531→42616，跨模块边533→544；JSON债务与Controller命令/信号数量不增加。token/测试接线/CONTRACT237及翻译门禁通过；原始失败不抹除。所有数据隔离，不改宿主代理/服务/路由，未打预览包、未公开新版本。

### I18N35：测试稳定化与门禁加固（2026-12-09）

收口片按[实施方案](development/i18n35-hardening-plan.md)的 U1–U5 执行：测试只断言稳定事实（意图、布尔标记、错误码），产品失败消息改回“源+参数”，并补三道门禁。产品行为、协议键、预算、取消/迟到、脱敏与草稿规则未改；未写宿主代理/服务/路由。

首失败与修正：①`session_gate` 的直接改法是给测试加 `Translation` 并在 `initTestCase` 切中文，但该 target 只链 `Qt6::Core/Test`，`banapig_session_gate_tests` 链接失败（undefined reference）。改为断言 `blocks()`、原因非空、五类原因互异、隧道启用与“已请求TUN的激活”同因同文案；不引入译者依赖，13ms 通过。②`app_update` 的新反例首轮 8050ms 超时，复测仍失败。根因不是环境延迟：`noteManualAttempt` 在 `loaded_==false` 时直接返回，未保存本次人工时间，读完成后也无落盘路径。已在 `AppUpdateSchedule` 增加待写人工时间，读完成、写完成与后台检查完成三处串行刷新，且不与进行中的写/检查重叠；同一用例 8050ms→2.92s 通过。此前把 7950ms 只归为夹具的结论不完整，保留本次首失败。③`engine`/`geo` 的断言原绑定“经本地代理”“Direct/Request timed out”等文案，改为 `download_route`、`transport_error`、`cancelled/timed_out` 与错误非空；`Result.data` 只在进程内加布尔标记，`OperationReceipts` 仅保留 bool `cancelled`，`timed_out` 不进入回执，未进持久格式或服务协议。④`Profile::updateError` 原写入当前语言的 `r.error`，改为 `renderEnglish()`；同时把 `CoreManager` 校验失败改为 `LocalizedText` 源，否则“英文呈现”仍是渲染后的中文。Display 仍显示该字段（英文技术原文），切语言不再改变已持久内容。

门禁：`check_translations.py` 升到 schema 2——逐文件双向差集、`expected_total` 单调、`--update-baseline`，并把裸 `tr()`/`QT_TR_NOOP` 纳入“源必须在目录”；基线由 884 条/47 文件重生成 504 条/14 文件，严格模式 0 findings，自测覆盖新增/陈旧/总数不符。新增 `check_translation_catalog_sync.py`（源码键↔目录，2489 键对 2541 条，0 missing/0 orphan；本机 `lupdate.exe` 依赖缺失的 `Qt6Qml.dll`，故不把 lupdate 放进门禁）与 `check_i18n_source_rules.py`（`fail(translate)`、`.error` 改写、英文硬编码 UI sink；中文 sink 已由债务棘轮守护，不重复记账；允许清单 17 条，登记品牌名、`Peer` 协议词、WireGuard 格式提示与回执唯一改写点，只减不增）。CMake 只增 5 个 `add_test`。目录消息 2558→2562（新增 8 键、移除 4 键），placeholder/重复/未译检查通过。

定向回归 11/11 通过（engine 144.56s、app_update 2.92s、translation、catalog、sync、rules 及各自自测）。默认集成 149 项：144 通过、5 失败，首轮与复测结果均保留（`build/i18n35-hardening-integration.log`）。

失败归因（文件级证据，不更新基线、不删断言放行）：①`architecture_metrics` 三项漂移中，`ctest_cases` 146→150 属本片新增的 4 个门禁；`source_lines` 42616→42683 与 `cross_module_edges` 544→562 来自未提交的 380 候选批，需该批自行结算规模。②`profile_navigation_ui` 在 `UiTests.cpp:1574`：中文界面搜索“外观”后 `appearanceRow` 的 `located` 为假，单独运行同一用例可复现，属设置搜索/页面批遗留。③`ui_a11y_names`：8 个控件缺可访问名（ConnectionOptions、LogPanel、ProxyConnectionsPage、ProxyProfilesPage、TunnelProfilesPage、WindowControls）。④`ui_state_matrix`：4 条选择器归属（proxyEntryFeedback、ruleBuilder、newRuleError）只在单页定义却被多页引用。⑤`ui_selector_contract`：`overviewAccessCard_google` 为动态 objectName，被批内新增用例 `UiTests.cpp:2624` 直接引用，基线禁止新增条目。以上文件均不在本片改动内，登记为下一单元 U9，本片不声称默认集成通过。

未做运行时“英文模式遍历控件无汉字”扫描与包内 QM 断言，二者仍列发布前门禁；本片无界面布局改动，未重出截图。

### I18N35：U9 集成遗留修复（2026-12-09）

首轮默认集成 5 项失败已全部收口，逐项结论如下；未删除断言、未扩大豁免，产品行为仅新增一处搜索排序。

①`profile_navigation_ui`（`UiTests.cpp:1574`）：根因不是语言环境。中文下搜索“外观”命中 4 条——该分区名为“外观与窗口”，按插入顺序首条是 Language 行，`locate(0)` 因此标在语言行。修复：`SettingsSearch::refresh` 对命中做稳定排序，名称命中（标题等于查询或以“› 查询”结尾）优先于仅分区命中；`profile_navigation_ui` 由失败转为 2.99s 通过。该排序对多词查询不改变原匹配集合。

②`ui_a11y_names`：8 条均为**检查器盲区**，不是产品缺口。`ConnectionOptions` 两个按钮分别有 `setText(translate(...))` 与 `UiText::set(...,"text",...)`；其余 6 个控件的紧邻行已有 `UiText::set(...,"accessibleName",...)`。先按检查器提示补写 8 处 `setAccessibleName` 后确认重复写入违背单一 owner，故全部回退产品源码，改为扩展 `check_a11y_names.py`：识别 `UiText::set(w,"text"/"accessibleName")` 与 `setText(translate(...))`，并补自测夹具。现为 0 无名称控件、0 新增。

③`ui_state_matrix`：3 个选择器（`proxyEntryFeedback`、`ruleBuilder`、`newRuleError`）不是跨页越界，而是页面组合中的组件文件未登记 owner（`ProxyDefinitionDialog` 由 `ProxyEditorDialog` 实例化；`RuleBuilderPanel` 由 `RuleOverlayDialog` 组合）。在 `check_ui_states.py` 的 `SHARED_SELECTORS` 按名字精确登记并注明所属页面，未动 PENDING 基线、未做文件级共享。

④`ui_selector_contract`：`overviewAccessCard_google` 是动态 objectName（前缀 + 目标名），批内新增用例按字面量直接引用。改为 `findChildren<QWidget*>()` 按前缀 + 精确名枚举，并保留同一实例 `QCOMPARE` 断言；基线未新增条目。

⑤`architecture_metrics`：`ctest_cases 146→150` 为本片 4 个门禁；`source_lines 42616→42695`、`cross_module_edges 544→562` 随未提交 380 候选批的源传播结算。已按“规模据实更新、债务上限不变”更新 `measure-architecture.py` 并注明依据，现 0 drift。

门禁复算：`check_a11y_names`（含自测）、`check_ui_states`、`check_ui_selectors`、`check_translations`、`check_translation_catalog_sync` 全部 0 findings；此前失败的 5 项 CTest 复跑 5/5 通过（总 12.31s）。默认集成已在最终代码上重跑：**149 项，148 通过、1 受控跳过（system_test_guard）、0 失败，总 829.59 秒**（日志 `build/i18n35-hardening-integration2.log`）。首轮 5 项失败与本次修复均保留；运行时英文模式遍历与包内 QM 断言仍列发布前门禁。

### I18N35：M0 共享前置与 M1 外壳迁移（2026-12-09）

按[第二阶段方案](development/i18n35-hardening-plan.md)执行 M0 与 M1：M0 先冻结共享点（ProfileSetupCopy、NodeRowModel、静态检查、判据夹具、默认配置名），M1 迁移外壳/状态/导航 59 条。五个实现单元各自完成后由独立 agent 只读复核，复核发现的问题在同一轮修正。

M0（4 单元）：①`ProfileSetupCopy` 改为 `LocalizedText`，5 个调用点（Home、Overview、ProxyConnectionsPage、WebsiteTests）改 `UiText` 绑定，无新增目录键；复核发现空态判定 `setupEmpty` 与 `needsSetup` 不等价，已统一并由按钮文案链沿用同一判定。②`NodeRowModel` 只存源值、绘制时 render，新增 `refreshPresentation()`；复核确认无 reset/选中变化，但语言切换会与 `ProxyTableModel` 各发一次全量 `dataChanged`（低危，登记）。③静态检查：QMessageBox 正文与 `tr()` context 补齐；复核发现“整行放行”会漏报，已收窄为按实参放行并支持 `QStringLiteral`，示例占位符/品牌名登记 29 条只减允许清单。④新增 `tests/LanguageRoundTrip.h` 并在 `ConnectionViewTests` 接入（语言往返 + 模型不 reset 两条断言），夹具进入编译门禁；D1 默认名改为创建时按当前语言生成，既有配置不动。

M1（1 单元）：`MainWindow.cpp`/`MainWindowState.cpp`/`MainWindowNavigation.cpp` 59 条候选归零；`probeProgress` 改存 `probeDone/probeTotal`，tooltip 按当前语言单条生成；新增 52 条英文源与中文词条（目录 2616 条 = 2595 中文 + 21 英文标准），债基线 504→443（11 文件）。复核确认 52/52 源一致、占位符一致、无 navigate/重建/命令/网络，外部错误原文保留；遗留两项：代理开关 tooltip 仍是计算字符串、未绑定源（随 M2 的代理域迁移处理），状态告警按钮与测速按钮缺语言往返断言（登记为 M1 验收缺口，不冒充通过）。

中途集成暴露两项旧断言：`overview_traffic_tests` 统计回执文案“流量账本”、`core_update_tests` 断言“运行版本与预检不一致”，二者都把测试绑在中文文案上；已改为稳定事实（恰一次失败回执；失败非空且状态/路径已还原），产品文案分类不变。

验证：构建全绿；`overview_traffic_tests` 2.14s、`core_update_tests` 31.74s、`connection_view_tests` 19.67s（含新增用例）、此前 13 项定向套件 13/13；`check_translations` 0 findings、`translation_catalog_sync` 0/0、`i18n_source_rules` 0 unlisted/0 stale、`check_docs` 220 份 0 findings。默认集成在冻结代码上重跑（日志 `build/i18n-M0M1-integration4.log`）：149 项首轮 148 通过、1 失败——`service_tests` 对 outbound 证据措辞的断言；改为“证据存在 + 状态/地区为稳定事实”后影响面复测通过，首轮失败保留。M1 在该状态冻结；`architecture_metrics` 基线据实更新为 42756 行/565 边（静态 ctest 150，Windows 运行 149，差在仅非 Windows 注册的 `ui_refinement_tests`）。M1 的两项验收缺口（代理 tooltip、告警/测速断言）与 M2–M6 剩余 443 条进入下一批。

### I18N35：主窗口 M2–M6 与 M7 渲染门禁（2026-12-09/10）

M2–M6 按域完成，每批独立实现、独立复核（三个复核 agent 均给 PASS），过渡期发现并修正的问题同批记录：

| 批次 | 文件（原候选） | 新增键 | 复核结论 | 同批修正 |
|---|---|---|---|---|
| M2 总览/首页 | Home 52、Overview 42 | 94 | PASS | 出口快照改单条格式串；语言刷新只重投影；显式 objectName 恢复选择器可检性（`overviewProxyEndpoint` 等 8 个） |
| M3 代理/详情 | Proxy 78、NodeDetails 21、State tooltip（原候选 98，统计去重差 1） | 89 | PASS（本域） | 代理开关 tooltip 改 `UiText` 绑定；组/详情只重绘、无 reset |
| M4 配置/导入 | ProfileActions 78、ProfileImport 20、Profiles 1 | 101 | PASS | 删除确认/错误码/来源快照/上次更新四处拼接改格式串+参数；兼容报告缓存只重渲染 |
| M5 隧道/WG | WireGuard 97 | 99 | PASS（附建议） | `valueRow` 改 QLabel+UiText（修编译）；导入预览 peers 文案改绑定；权限/回读/取消顺序未变 |
| M6 规则/数据 | Data 43、RulesState 12 | 53 | PASS | 两层嵌套句改 `arg(LocalizedText)`；`ruleDraftOrigin` 增语言往返断言（切 en 文案变化且 0 命令） |

结果：源码中文候选 **443→1**（仅剩 `ShadowrocketStyleSheet.cpp` 的 QSS 注释，非 UI）；目录 **3052 条**（3031 中文 + 21 英文标准），`SYNC 0/0`、0 unfinished；债基线 1 条/1 文件。M2/M3 实施后先跑 13 项定向套件 13/13，M4–M6 全量构建通过。首轮 M2–M6 整轮集成 149 项有 2 项门禁失败（architecture 规模、`overviewProxyEndpoint` 选择器），均属预期结算：前者据实更新为 43290 行/576 边，后者以显式 `setObjectName` 恢复静态可见；未放宽任何基线。

M7 首批：新增“英文模式新建界面无汉字”渲染扫描（遍历 QLabel/QAbstractButton/QLineEdit 的 text/toolTip/accessibleName/placeholder，空 profile 场景，0 违例）与“包内 `:/i18n/*.qm` 可加载”断言（zh/base、en 标准词、Qt 框架三份资源存在，QTranslator 可载入）；中文句子拼接为 0（8 处 `+ " · "` 为英文分隔符）；另 5 处中文标点连接符（；，：）改为 ASCII 分隔，避免中英混排。**已知缺口**：把同一扫描用于“zh 界面构造后切 en”，仍会暴露设置分区前缀（`本地代理 › Core version`）、滚动按钮、图例点、搜索提示等**非 503 范围**的存量第二渲染点；这些属设置页 214 处既有模式与共享控件，未在本阶段强改，登记为后续单项。

默认集成在最终代码上重跑：**149 项，148 通过、1 受控跳过（system_test_guard）、0 失败，837.75 秒**（日志 `build/i18n-final-integration.log`；此前 832.21 秒为标点/QM 断言收紧前的运行）。主窗口 503 条迁移的阶段目标达成：源码候选仅剩 QSS 注释 1 条，M0–M6 全部通过复核，M7 的英文渲染与 QM 门禁已接入。发布前仍未验：M2–M6 原生截图矩阵、非 503 范围第二渲染点、复数文案、D1 默认名往返。

### I18N35：M7 收尾补齐与残留渲染点（2026-12-10）

“中文界面构造后切 en”的扫描暴露了非 503 范围的存量第二渲染点，已逐项修复：①设置行可访问名的分区前缀改为从最近 `SettingsGroup` 实时取当前语言并回写，语言 bind 末尾统一重算（不重建行、不改选中/搜索输入）；②流量图例色块改 `UiText` 绑定；③设置搜索计数按钮 tooltip 在 `refresh()` 按三态重设；④连接视图动作按钮同步刷新 text/toolTip/accessibleName；⑤总览隧道卡标题 tooltip 随 refresh 重设，Peer 区标题用 `UiText`；⑥`LinkHelpers` 新增 `proxyTakeoverHint` 源，状态栏与首页共用，删除对 `toolTip()` 的反读。上述均无新目录键，未新增命令/网络/OS 写。

新增两道门禁：`englishUiAfterLanguageSwitchHasNoChinese`（构造后切 en，遍历 text/toolTip/accessibleName/placeholder，0 违例；仅豁免 Qt 自绘滚动条 `ScrollLeftButton`/`ScrollRightButton` 两个框架内部名）与 `wireguard_profile_language_ui`（D1：默认名随创建语言、既有名语言往返不变、0 保存/平台写入，0.75 秒通过）。新建即英文的无汉字扫描与包内 QM 三份可加载断言保留。

结算：删除 1 条因 tooltip 重构而孤立的词条，目录 3051 条；允许清单由 31 收紧到 29；架构基线据实更新为 43327 行/577 边/62 可执行/55 测试可执行（新增 D1 测试目标），静态 CTest 151、Windows 运行 150。默认集成：**150 项，149 通过、1 受控跳过、0 失败，841.59 秒**（`build/i18n-final2-integration.log`）。截图矩阵：以 `BANAPIG_UI_SCREENSHOTS` 跑 6 套件生成 681 张（含 en/zh、明暗、100/120%、窄宽）；本会话模型不支持图像输入，未做人工视觉审视，该矩阵列为发布前未验。

### 0.1.18 发布候选（2026-12-10，本地构建，未发布）

版本由 0.1.17 升到 0.1.18（CMake 单一来源）；在最终代码上重跑默认集成：**150 项，149 通过、1 受控跳过、0 失败，850.27 秒**（`build/i18n-0.1.18-integration.log`）。

已产出的本地候选（`dist/`，SHA-256 侧车同目录）：
- `Banapig-0.1.18-windows-x64-portable.zip`：4556f2d4dd53ea35e27b8ecbcd37cbc4d9c5274e834b4cd98d38ec9c8181d5f1；包内 40 文件白名单/完整性通过。
- `Banapig-0.1.18-windows-x64-managed.zip`：9b840945960e1e88931cdfd08dbd5f02249bc2ebd39efc1edb1e04c9c4e83f91。
- `Banapig-0.1.18-windows-x64-update.zip`：a26bcdcaccdb50dee7c959df22aed0ab1ce63069a5e6e87ed7b31b19adb43dc2。
- `Banapig-0.1.18-windows-x64-installer.exe`：40790a6d38dcd9b3c873b4304ab30eac16cb494004fb8a0f3c906904a00a0636。

注：上列 `4556f2d4…` 为发布便携包字节；发布后本地 `dist/` 的 0.1.18 便携包已重压为 `d4f83bbd…`，两者不可混用，见[勘误](releases/errata/0.1.18.md)。

包内冒烟：`smoke-portable.ps1` 通过（12 目的地/19 单元，`Portable smoke: OK`；独立日志 `build/smoke-portable-0.1.18.log`）。

安装/升级/卸载隔离验收：以 `-TestProduct` 生成 0.1.18 测试安装器并通过 `test-managed-install.ps1`——桌面/开始菜单快捷方式及目标、无控制台版本探针、安装/修复/卸载、未知目录与运行中安装/卸载拒绝、数据与未知文件保留、`system_proxy_writes=false` 全部为真（`build/install-smoke-0.1.18.log`）。

未完成/受阻：①无 `BANAPIG_UPDATE_SIGNING_KEY`，`sign-update.ps1` 拒绝无签名回退；若由 CI 签名，需确认仓库 Secret 与工作流可用；②源码归档需已提交 revision（当前 115 个路径未提交），未生成；③GitHub 直连可用（`git push --dry-run` 通过 credential manager），但无 `gh`/API token，无法创建 Release；④截图矩阵 681 张已生成，本会话无图像输入能力，未人工审视。以上为“未验/受阻”，不写成已发布或 release-qualified。

### I18N35：复数文案按“标签: 数值”收口（2026-12-10）

英文作为源语言时，`1 peers/1 items` 这类计数句没有复数形态可依赖；本批不引入 numerus/Qt plural 框架，统一改为语言中性的“标签: 数值”形式，目录与中文语义同步。两轮共处理 25 类源（首批 18 类、复核补漏 7 类：DNS servers、affected connections、saved selections、consecutive failures、copies、referenced nodes、hops），代码与 `banapig_zh_CN.ts` 同时替换，占位符顺序与参数表达式未变。

复核结论：批次 18 类 PASS；第二轮补漏后 `src/` 与目录中 `%1 <复数名词>` 为 0；`check_translations` 3051 条/0 findings、`sync 0/0`；中文侧修正 4 条语义（源规则/跳过快照/更新配置/节点计数）与 peer 行。`ProxyProfilesPage` 的“可更新项/跳过快照”拼接改为仅在 skipped 时加分隔空格，避免尾随空格。

测试侧同步：两处仍绑定旧中文的断言（`WorkflowDepthTests` 的跳过快照/已保存选择、`ProviderEditsTests` 的连续失败）改为从同一目录取期望值，保留原稳定事实断言。未做：Qt numerusform 机制未引入（当前已无需要）；其他语言未加。默认集成在最终代码上重跑：150 项，149 通过、1 受控跳过、0 失败，850.27 秒（`build/i18n-0.1.18-final.log`）。

### 0.1.18 发布与回验（2026-12-10）

公开发布：**GitHub Release `v0.1.18`（预发布）**，https://github.com/downdone/banapig/releases/tag/v0.1.18 。annotated tag `v0.1.18` 指向提交 `3c9ed1f4fcf00414628541e418f088a8aa070bd7`；分支 `fix/memory-daily-updates` 已推送到该提交。

资产：16 项全部上传并与当时本地逐项比对 **size + SHA-256 一致**（API `assets.digest`）。6 个负载（portable/managed/update/installer/source/source-mihomo）各带 `.sha256`，另有 `source.json`、`package-verification.json`、`Banapig-0.1.18-update.json` 与 `.sig`（DPAPI 本地密钥 `banapig-release-2026-01` 签名，与 `resources/update-trust.json` 匹配）。

发布工作流 `Windows build and release`（run 48352019174，event=release）完成：`release_preflight` 判定资产完整并复用，`build`/`publish` 跳过，conclusion=success；未重编或覆盖冻结字节。

本地验收：默认集成 150 项 149 通过/1 跳过/0 失败（821.26→850.27 秒两次运行，最终 `build/i18n-0.1.18-final.log`）；portable 冒烟 12 目的地/19 单元通过；隔离安装链（测试产品、快捷方式/修复/拒绝/数据保留/0 系统代理写入）通过；门禁全绿（翻译债 1 条 QSS、sync 0/0、源码规则 0、a11y 0、架构 0 drift、文档 220/0）。

**公开资产回验（2026-12-10，经 127.0.0.1:7897 代理）**：16 项资产全部重新下载，逐个 SHA-256 与当时本地 dist 留证及 GitHub `assets.digest` 比对一致、字节数一致，**0 失败**（逐项日志 `build/release-redownload-0.1.18.log`）；该回验只证明附件字节一致，`package-verification.json` 内容为 0.1.7 错版（39 文件、zip `10a87d79…`），不得用于 0.1.18 资格/升级校验，见[勘误](releases/errata/0.1.18.md)。此前 0 字节停滞的原因是 127.0.0.1:17890 代理不可用，改用 7897 后正常。截图矩阵 681 张未人工审视；真实系统代理/TUN/WireGuard、干净 Win10/11、72 小时与其他平台仍未验。发布为预发布（prerelease=true），不声称 release-qualified 或 Windows Authenticode。

### 导航图标 N2：与菜单同配方的方框（2026-12-10，未发布）

用户裁决：菜单不改，导航适配。导航由彩色线稿改为与设置分类徽标同配方的 24px 实色圆角方块：radius 6、inset 4、白色 16px 图形、1.5 笔画；六色填充 `#5450b8/#0a6cc4/#7a45c0/#0b7a6b/#a3661a/#5a6a79`，白字对比均 ≥4.5；槽位 28→32、gap 10→8、icon 22→24。选中态方块加深 10%，整行 pill 与 Ink 字重仍是主选中语义；高对比回退为中性线稿（不实色填充）。**菜单、下拉、设置徽标与卡片菜单未改。**

验证：`AppearanceTests` 的导航断言改为新契约（六色白字对比、色相/选中/禁用差异、高对比各色一致）；导航相关 6 个套件 6/6 通过（flat_workspace 28.32s、workflow_surface 7.79s、navigation_contract 1.99s、profile_navigation 2.81s、node_view_navigation 0.93s、workspace_profiles 2.47s）；全量集成 150 项仅 `architecture_metrics` 因新增 12 行漂移，据实更新基线后定向复测通过。截图：`docs/design/previews/nav-n2-{light,dark}-full.png` 与 `nav-n2-colors-{light,dark}.png`（明暗、100%、1040 宽；120%/折叠图在本地截图目录，未由本会话人工审视）。

未验：截图仍需人工视觉确认；120%/折叠/Switcher 的真实观感未审视；本次为未发布改动，不进入 0.1.18 已发布资产。

### 导航最终配色：中性底 + 单一选中色（2026-12-10，待确认）

经全局色彩分析与两轮独立复核，N2 的六色实底被判定为“静止态 6 个无分工彩块 + 选中 1.04 行面”的主要噪声源。最终实现改为：未选中方块 `Control` 底 + `Secondary` 线稿；选中方块用该分区 `navigationBadge` 实色 + 白字；禁用中性底 + Disabled 线稿；高对比回退线稿；整行 pill（#ffffff）与 700 字重保留为辅助线索。菜单、下拉、设置分类徽标、卡片菜单均未改。

验证：`AppearanceTests` 断言更新为“静止中性跨色相同、选中跨色不同、白字对比按选中填充、高对比各色相同”；`appearance_tests` 定向复测 96.23s 通过。全量集成 150 项中仅两项因环境/规模变化失败：`appearance_tests` 并行负载下 100s 超时（复测 94.49s 通过）、`architecture_metrics` 源行 +1 漂移；已将上限改为 140s（注释说明只调上限）、基线更新为 43340 并定向复测通过，其余 148 项首轮通过。效果图：`docs/design/previews/nav-final-{light,dark}.png`、`nav-final-{light,dark}-rail.png`（1040 宽，展开/折叠）。设计说明见 `docs/design/navigation-icon-variants.md` 第 8 节。

### 0.1.19 本地候选：导航配色收敛（2026-12-10，未发布）

版本升至 0.1.19；导航采用“中性底 + 唯一选中色”最终方案（见 `docs/design/navigation-icon-variants.md` 第 8 节）。便携包已构建：`dist/Banapig-0.1.19-windows-x64-portable.zip`（SHA-256 `034bb94391832d8fa69f6ee6fde7f2b795d6ca07353935ffa8a1880accd55cfa`），包内冒烟通过（12 目的地/19 单元，`build/smoke-portable-0.1.19.log`）。本轮 A 侧产物：portable（`c4e9a3c1…`）、managed（`19352068…`）、update（`31fa51dc…`）、installer（`6c19f606…`）均已构建；`Banapig-0.1.19-update.json` 已用本地 DPAPI 密钥签名（banapig-release-2026-01）；source/source-mihomo 已生成；测试安装器 `test-managed-install` 通过（数据保留/快捷方式/拒绝路径/0 系统代理写入，`build/install-smoke-0.1.19.log`）。**证据链已本地跑通（未发布）**：package.ps1 先生成中间件 `Banapig-0.1.19-package-verification.json`（40 files/0 assets）；15 项资产齐备后 `release_verification.py finalize` 生成 `dist/package-verification.json`（schema 2、40 files/15 assets、commit d6a8d04、channel preview、finalized=true），`sign-verification.ps1` 用 `banapig-release-2026-01` 签名（域 `Banapig.ReleaseVerification.v1\0`），`verify` 通过；`release_ledger.py record` 在本地临时目录生成 17 项账本并 `verify-public` 对本地 17 资产复算通过；**账本不入库，发布后从公网资产复算再写入 `docs/releases/ledger/0.1.19.json`**。旧 `dist/package-verification.json`（39 文件/0.1.7）已被正确记录替换；发布时 tag 应指向 commit 432066c（source 归档同源）。

### 托盘策略组全量展开（2026-12-10，未发布）

用户反馈托盘策略组“每次只展示几个、其余必须回主窗口”，确认是 2026-11-19 subscription-first 工作区引入的 5 组/6 节点上限（`TrayController.cpp` 原 306/307/320/321 行）。修正：策略组不再限 5 组；每组保留 6 个快捷节点（当前、收藏、其余），另加“All nodes (N)”子菜单展开该组全部成员，避免大组撑成整屏菜单（`AppearanceTests` 的 20 项上限保留）；去掉“回到主窗口查看全部”动作。托盘标题改为“Policy groups / 策略组”。

验证：`ui_components` 46.11s 通过（断言全部策略组、快捷 6 项、All nodes 子菜单成员数=组内全部）；`appearance_tests` 76.60s 通过（大组仍不超 20 项、子菜单可展开）；翻译同步 3051 条、0 findings。全量集成 150 项：149 通过、1 受控跳过、0 失败，935.13 秒（`build/i18n-trayfull-integration.log`）；便携包已重出并通过冒烟（`build/smoke-portable-0.1.19-wave1.log`）。

### 0.1.19 候选：缺陷与改进 wave 1（2026-12-11）

本轮实现并逐项复核（`build/review/{tun,bindings,token-contract,docs}.md`）：

- **D4 TUN 服务自恢复**：安装/修复路径配置 failure actions（RESTART 5/15/60 秒 + `SC_ACTION_NONE`，`cActions=4`，重置 86400 秒）；空串显式清空 reboot/command；新建配置失败时删除服务并区分“删除失败保留 root”（32）与成功（29）；已存在服务校验命令+owner+`safePath` 后只修策略。ADR0036 增补 `sc qfailure`/三次重启/第四次停止/stop 不重启/重装只改策略的真机步骤，标注未验证。
- **D6 容器静态绑定**：`openProfileTask` 五个分支在 mount 前显式 `bindContainer`；新增 `ProfileChangesDialog::create()` 唯一入口，ProvidersDialog compare 与 candidate 共用；`check_container_binding` 从 5 未绑定降为 0 findings；UiTests 增 rules/dns/chain/providers/versions 断言；compare 入口与工厂共用同一绑定，compare 按钮的专属 UI 夹具仍未补（已知测试缺口）。
- **I3 WireGuard 会话契约**：`WireGuardSession.h/.cpp` 补/统一 CONTRACT（owner=core，租约与回读清理不变量，tests=wireguard_profile_tests/wireguard_ui，spec=ADR0059）。
- **I5 QSS token 化**：20 处像素字面量替换为已有/新增语义 token（8 个新 token 集中在 ControlMetrics），逐条求值 0 像素差；translation-debt 的 QSS 哈希随 ASCII 更新。
- **D3/D7 文档**：新增 `docs/releases/errata/0.1.18.md`（冻结附件、不得用于资格/升级校验、0.1.19 记录由 CI 生成）；0.1.19 notes 以 `v0.1.19` 绝对链接引用；导航 hover 文档改为“行底色、图标不换色”。

验证：targeted 6 项通过（ui_components、subscription_cards_ui、tun_tests、appearance_tests、ui_tokens、contract_headers，221.35 秒，uild/wave1-targeted.log）；翻译 0 findings、docs 226/0、container binding 0、架构基线更新为 43434 后 0 drift；全量集成见 `build/i18n-wave1-integration.log`。未完成/延后：D5 脱敏策略（需隐私评审）、I4 确认框组件化、I6 性能预算、I7 update.json 6/6（需客户端+ADR0092）、I1 视觉签收仍待人工。


### 0.1.19 候选：软件侧 wave 2（D5 + I4，2026-12-11）

- **D5 日志脱敏**：`redact()` 在 4608 字符窗口内先匹配后截断，新增 JWT、`ghp_`/`github_pat_`、`sk-`（20–512，需数字/大写）、`AKIA`+16、独立 `Bearer` 形状；`secretsTruncated()` 改为“最近一次 setSecrets 溢出数”，并进入 `Snapshot`/诊断导出 JSON。测试新增跨 4096 边界的 JWT/ghp/Bearer、164 字符 sk-、误杀样例与重复注册；`engine` 145.95 秒通过。
- **I4 确认框组件化**：新增 `UiDialogs::confirm`（仍用 QMessageBox Question/Yes|No/默认 No/AutoText，可带 objectName 与 TranslationScope），迁移 12 处 `QMessageBox::question`；`profileVersionConfirmation` 自定义富确认框保持不变。新增 `confirmDialogHelperDefaultsToNo` 并接入 `ui_components`，47.98 秒通过；`check_test_wiring` 0。
- 验证：wave 2 targeted（engine、ui_components、backup、flat_workspace、connection_view、profile_navigation）全绿；架构基线更新为 560 文件/43498 行/579 边后 0 drift；翻译 3054/0、docs 226/0、contract 239/0。
- 未做：确认框语言往返/Esc/空 objectName 的直接断言；D4 真机 SCM、D6 compare 夹具、D7 hover 实现、I6/I7 仍延后。

### 0.1.19 发布链集成与产物记录（2026-12-11，已发布 preview）

**发布结果**：2026-12-11 已创建 tag `v0.1.19`（annotated 指向 commit `432066c`）并发布 GitHub Release [v0.1.19](https://github.com/downdone/banapig/releases/tag/v0.1.19)（release id 478374355，prerelease=true，immutable=false）。17 项附件上传后逐项 API digest/大小与本地一致；从公网重新下载 17 项后 `verify-public` 17/17 通过，账本写入 `docs/releases/ledger/0.1.19.json`。发布正文明确 preview、真实系统/72h/干净机/视觉人工审视未验。

**两阶段证据**：
1. `package.ps1` 在 ZIP+侧车后生成中间件 `dist/Banapig-0.1.19-package-verification.json`（schema 2、40 files、`assets=[]`、`finalized=false`）；要求 clean tracked tree、规范 OutputName、已存在即失败。
2. 全部负载/侧车/source.json/已签 update 元数据齐备后，`release_verification.py finalize --base <中间件> --assets-dir dist --output dist/package-verification.json` 生成对外记录：schema 2、40 files、15 assets、`finalized=true`、commit `432066c`、channel `preview`、`release_qualified=false`。
3. `sign-verification.ps1` 以 `banapig-release-2026-01` 签名（域 `Banapig.ReleaseVerification.v1\0`），`verify` 通过（verification SHA-256 `96a2b87d…`）。
4. `release_ledger.py record` 在本地临时目录生成 17 项账本，`verify-public` 对本地 17 资产复算通过；**账本不入库**，发布后从公网资产复算再写 `docs/releases/ledger/0.1.19.json`。

**产物（2026-12-11，commit d6a8d04）**：

| 资产 | 字节 | SHA-256 |
|---|---|---|
| portable.zip | 49143066 | `034bb94391832d8fa69f6ee6fde7f2b795d6ca07353935ffa8a1880accd55cfa` |
| managed.zip | 51104332 | `8d58a18d425f61130d6aa638baf8d3c202f1a1947d1bb34e43085ea56ee72b27` |
| update.zip | 49145276 | `75dddbe32f83804f67b52e232bc683dec92510d36105117c45e38361ccb1c216` |
| installer.exe | 34907905 | `e080d9bce0e058b07d33795a765a052570d20eb8653a1fa084d1104541f8ced5` |
| source.zip | 8885584 | `03c6b5004b2565ea86c9528264bd34dbd6e418f9083242fc4d3756f176cc3305` |
| source-mihomo.zip | 1710884 | `06c8332a24dbc9a8daf82c88214ac2640ff4fcf7fe760daebc633a6134d0124e` |
| source.json | 744 | `7b42677be528fd98e691aed25ad146486b330a539025e9a4b188198334e62ed7` |
| update.json | 422 | `266ce10af117de2c9387e61dc948282aec0d01177f7f0a5b92b57b6179399acc` |
| update.json.sig | 189 | `38bf93cf7808cc800317cfa790317355cec3f09752f8d675a1daa7db2ee6e339` |
| package-verification.json | 9605 | `32fcbb42b879ef8d9a2fceea32a8f0f9772f9ba32733a3f8a288e82df933b25b` |

包内 40 文件（39 负载 + `package-manifest.json`）：`Banapig.exe` `282aad34…`、`cores/mihomo.exe` `951bfd2f…`、runtime fingerprint `25a3d830…`、`release_qualified=false`。`update.json` 只含 portable/update 两项，`channel=preview`。

**已验证**：`check_translations` 0 findings、`check_docs` 230/0、`check_document_privacy` 262/0；发布工具 Python 66 项（verification 22、ledger 31、visual 13）与 CTest 4 项通过；portable 冒烟 OK（`build/smoke-portable-0.1.19-e2e.log`）；installer 隔离链此前通过。

**该次发布时登记的后续事项**：
- 用户以 portable `c4e9a3c1…` 做视觉验收并写 `docs/releases/visual/0.1.19.json`（当前只有模板，agent 不代签）；`check_visual_manifest.py` 在无签收时 exit 3。
- `windows.yml` 仍只上传旧 verification、不产 `.sig`；0.1.19 起 CI 预检要求 17 项（含 `.sig`），事件路径未接通。
- `distribute.ps1` 的 qualified 通道未向 `package.ps1` 传 `-Release`，本版只能 preview。
- 真实系统代理/TUN/WG、干净 Win10/11、72h、Authenticode 未验。

**旧记录**：0.1.18 的错版 `package-verification.json`（39 文件/0.1.7）已不在 `dist`；0.1.18 附件冻结，见 `docs/releases/errata/0.1.18.md`。

## 收尾精简实施（2026-12-12）

S06：项目状态移除已过期的 I18N35 扫描和工作估算，改用已交付状态及其设计、验证入口。0.1.19 发布结果与已复算账本一致，保留 0.1.18 勘误。文档链接及导航 231 份、文档隐私 263 份，各 0 发现。


S08：复用已冻结 0.1.19 预览版负载做独立演练。首轮从非规范名称路径读取便携 ZIP 失败，按产物命名约定调整隔离目录后重新定稿。共用脚本由原始负载生成 17 项附件，验签和内容检查通过，包含便携包内 40 个文件。发布工具回归 97 项通过，首次新增负例断言少写 CLI 错误前缀，按实际 CLI 协议修复后通过；完整复用通过，异版、缺签名附件、摘要不符、错签均拒绝。静态结构登记 154 项、Windows 可运行登记 153 项，一项仅在非 Windows 注册。此处为隔离演练，GitHub Actions 的远端触发和真实 Secrets 验证另属发布记录。

S01–S05：首轮整合编译在运行页发现一个工具栏动作还引用已去重的代理回调，修订为调用统一入口后重建。首次失败保存在 `build/closing-ui-build.log`。随后编译捕获托盘单击回调也须调用统一投影，在下一次构建中修复。

S07 受限环境首轮回归：占用镜像与根锁测试通过。现有文件联接夹具和清理用例分别在创建重解析点和维护检查处失败，正在用同一测试输入复验。

S03 原生首轮：常规 1040×720、1440×900 一屏通过，840×560 与 120% 使用有界纵向回退，未出现横向滚动。无配置样例的旧断言误把隐藏开关的占位几何计入重叠，分别验空态导入和已选配置可见控件。S09 默认沙箱监听成功但模拟请求未到达，放开隔离回环后同一节点夹具首个试验通过，未使用真实代理。


S09：行列表／卡片各用 100/500/1,000 节点、每种 3 次独立进程，对同一目录和模拟 API 完成搜索、定位、键盘焦点、测速与节点选择回读。首次绘制中位数（行/卡片）为 573/519、617/561、613/636 ms，搜索 6.5–8.5 ms，定位 8–16 ms。不同规模没有一致胜者，保留两种视图和逐组显示偏好。原始结果归 `build/closing-benchmarks/nodes-*.json`。

S10：代理日志页预创建与首次进页构造各 10 个独立进程。按需构造减少 30 个控件及约 0.71 MiB 私有内存；首屏 p50/p95 从 505/575 ms 变为 510/643 ms，首次进日志从 7.5/10.7 ms 变为 13.7/16.7 ms，重开可直达，实例在切页中保留。考虑首屏尾部损失及内存量级，保留预创建；按需实验分支去除。原始结果归 `build/closing-benchmarks/logs-*.json`。S11 首次对照发现连接页未从测试初始 busy 状态解锁，修订夹具后复跑。

S11 正式对照使用合法连接 ID，并断言连接页确实接受整份快照。100／5,000 项的单次响应为 21,338／1,082,838 字节，解析 p50/p95 为 0.227/0.363 ms 与 13.114/16.414 ms。两个数量级下，首页和连接页单独可见时每 2.2 秒各发 2 次请求，双可见对照发 4 次，暂停与隐藏各 0 次。单独可见的首次结果约为首页 59/62 ms、连接页 47/153 ms。暂停后快照保持，关闭连接页后清除可见快照。两个视图在实际路由中互斥，保留独立可见性与频率。今日累计继续使用独立账本和回退采样。原始数据见 `build/closing-benchmarks/sampling-*-verified.json`。

S12：节点行和卡片各自拥有绘制与焦点逻辑，共用 `ProxyModel`、筛选和切换命令，保留两种呈现。旧键由 `Route` 转换，旧数字由 `ViewIds` 转换，保留兼容输入。应用更新准备和内核版本编辑器此前都可能与窗口级处理重复呈现同一回执，现使用原操作归属与同一结构化回执。无编辑器认领的内核失败继续由现有告警入口承接。

S13：按冻结便携包测得 40 个文件、49,143,066 字节，TUN／WireGuard 相关内容约占 4.92 MiB。WebDAV、拨号链、Provider、Geo 与隧道负载的依赖、旧数据约束及处置决定见[功能与发布体积决定](design/remaining-first-principles.md#106-功能与发布体积决定s13)。

定向任务验证以新建隔离目录、同一网站目标与缺失的已验证旧配置为初始条件。计数从总览或对应对象页开始，按用户发起的点击／回车计数，打开确认后的选项单列；输入文字与自动路由不计为点击。旧路径依据 `8d8f408` 的入口绑定复核，新路径依据 Qt 用例并结合路由绑定复核。

| 路径 | 旧路径 | 当前路径 | 失败后的下一步 |
|---|---|---|---|
| 首次导入并开启 | 已观测代理状态时，导入进入配置页、提交、返回总览、启用。4 次动作、2 次跨页、0 次额外确认。系统状态未知时，总览只提供检查连接 | 4 次动作、2 次跨页、0 次额外确认。空配置时总览始终可进入同一导入入口，去掉先检查系统状态的分支 | 修改保留的来源，再提交。若已有外部系统代理，仍需额外确认接管 |
| 当前网站失败，检查指定节点 | 点网站、选更换节点、从运行页再进入网站测试、重新找目标并点重测。5 次动作、2 次跨页、0 次确认 | 点网站、选择指定节点测试、选择或沿用建议节点、点目标重测。沿用建议时 3 次动作、1 次跨页、0 次确认 | 直接重试，或进入已定位目标的指定节点测试。切换或关闭会使旧结果失效 |
| 订阅更新后回滚 | 配置对象菜单、来源维护、版本操作、回滚、确认。4 次动作、0 次主页面跨页、1 次确认 | 配置对象路径与确认次数相同。应用启动确认失败与维护保留分别展示，避免把维护提示误当成回滚失败 | 取消保留原版本。失败后留在原窗口，保留原活动版本和回滚重试入口 |

S07 隔离 NSIS 复验通过。首轮新安装成功，同版本修复因本机维护助手将保留现状的 `-1` 误判为非法选项而失败。修复后，通过有占用时的启动拒绝、双安装竞争、已运行 GUI 时拒装和拒卸、写入阶段受阻后原启动器仍可用及重试、在线版本入库、默认保留数据和显式清理。测试入口为 `scripts/test-managed-install.ps1`，结果见 `build/installer-smoke/3ae99415f4094542809995843eb34e53/result.json`，该轮安装器 SHA-256 `C95B47E5F2834F8846A7E87B6AA1911D32D10BD44CE4203DB43F2AEE4FFABAAB`。系统代理写入为零。后续 UI 布局修订不改变安装协议，整包仍需按最终候选再确认。

S03 截图审视区分空态和有数据两种窗口。空态原生截图初验通过，有节点与流量的短窗初版裁掉时间轴。降低短窗横幅高度、缩短操作名后仍超出 7 个逻辑像素，调整短窗区块间距再验。全量首轮另有总览刷新性能回归，1,000 次重复状态通知触发了 1 次布局请求，动作现改为只渲染最终投影。中间增量构建与运行中的用例曾争用测试 EXE，相关记录保留在 `build/closing-installer-repair-build.log` 和 `build/closing-geometry-final-build.log`。

Windows 默认集成首轮登记 153 项，149 项通过。失败项是总览刷新、外观套件超时、翻译目录两处孤立用语、托盘状态矩阵引用已移除开关。修订后使用仓库测试入口一次复跑 6 项全部通过，包含完整外观套件 126.21 秒和安装防护夹具 18.41 秒，见 `build/closing-broad-retry.log`。增量基线为 561 个源码文件、43,922 行与 580 条跨模块边，债务上限没有放宽。

任务路径定向运行 `build/closing-verified-task-paths.log`，七个场景和 Qt 入口／退出检查均通过。回滚失败的夹具首跑在取消后未等待确认框销毁，第二次触发只定位了旧确认框，因此没有提交。等待窗口释放后重新确认，验证失败留在编辑器、原版本保持、回滚动作可重试。应用下载验证失败可重试，错误归更新任务；候选路径和启动确认失败另由独立用例验证。系统代理启停与接管使用内存平台和隔离配置，实际宿主未写入。

原生 Qt 审视覆盖 1040×720、1440×900 和 840×560，明暗主题、100%／120% 与中文／英文。在 `build/closing-candidate-qt-shots/overview-dual-traffic-dark-120-840.png` 中两条区分线型的曲线、完整时间轴、即时值与累计同时可读。另一次语言截图发现英文继承中文行宽，按钮和趋势标题裁字。切换语言后重新分配布局，`build/closing-localization-final.log` 断言通过；逐张检查 `build/closing-localization-shots/overview-node-narrow-en-{light,dark}.png`，标题、操作、图例和时间轴完整，总览无滚动。最窄英文侧栏的较长导航名仍按既有策略省略。设置搜索、失败草稿、英文访问检查及启动确认窗口亦对照了实际截图。此次使用 Qt 自绘截图，未使用 Computer Use。

设置归口使用 `settings_receipt_timing`、`settings_inline_ui`、`settings_value_tests`、`tray_quick_menu_ui` 和 `feedback_routing_tests` 核查。按入口检查模板与行为时保留旧数据读取、确认取消、滚轮抑制、失败回读和切语言草稿；[唯一编辑所有者表](design/settings-information-architecture.md#收尾归口s04-与-s05)记录设置、托盘及运行入口的关系。访问检查用 `access_check_tests` 和 `website_tests` 验证不混合当前链路与指定节点、迟到无效化与取消。回滚、候选完整性及启动确认对应 `core_history_tests`、`app_update_tests` 与 `managed_install_tests`。

最终工作树候选基于 `8d8f408` 的本地改动。`Banapig-0.1.19-s13-preview.zip` 为 49,186,592 字节、40 个文件，SHA-256 `fbd639242f5dc2f40feb2660b71764dd4244c9a667737aaafc872384b9d20d97`。ZIP CRC 和包内可执行文件均回验，与本地编译的应用 SHA-256 `f9c0b3f9057199f620be285759411c7a76fbf9915d4013c2936162b26659e596` 一致。清理 PATH 后启动，Schannel 与托盘就绪，12 个入口及 19 个冒烟单元通过。语言布局收口后的完整外观与相关门禁 5 项通过，见 `build/closing-s13-regression.log`。

同一应用 SHA-256 写入最终 NSIS 的受管 payload 清单。隔离测试安装包 SHA-256 `918451cdd7ca5b02030026c92aa13b26bf01fe174c71dff4031ab085dab4a115`，实际结果位于 `build/installer-smoke/f415c7f4ad9947c3bcd504db1e0478b3/result.json`。安装、稳定启动、安装期间拒启、修复重试、被占用时拒绝安装／卸载、在线版本入库、快捷方式与集成选择、卸载数据保留和显式清理均通过。`system_proxy_writes=false`。本地预览未上传 GitHub。真实系统代理、TUN／WireGuard、干净机、72 小时稳定性及正式发行资格交给既有受控验证和发布流程结算。
