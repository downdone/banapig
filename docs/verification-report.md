# 当前验证报告

本页只维护当前轮次和最近交付；[早期完整证据](archive/verification-history.md)保留首次失败、复测与未验范围。设计不等于实现，自动验证不等于截图效果检查。

### 0.1.7 最终失败项与影响面复验（发布前）

build/h017-final-repair-build.log 全目标增量构建通过；build/h017-final-repair-tests.log 中19组首轮全部通过，164.47秒。包含TUN、安装集成事务、数据清理与旧日志兼容、UI组件/平铺/外观、反馈归属、架构边界与指标自测、QSS、容器绑定、CONTRACT、选择器/接线、文档、分发证据和发布工具。完整默认回归首次128通过/1门控跳过/4失败的记录保留；四个失败及受影响路径已定向复验，不改记首轮全绿，也不重复未变的全套检查。

最终证据复用基于完整回归及上述修复复验组成，绑定最终源码/工具链/运行二进制摘要，并在本地收据记录两份实际日志。产品冻结后执行R级同包、NSIS隔离和源码归档，尚未发布。桌面Computer Use、真实WG与宿主接管/恢复、Win10/干净机器、签名/长期资格仍未执行。


R级首次实际打包的便携39文件、12目的地/19单元冒烟通过。build/h017-release-candidate.log 的NSIS验收在默认卸载后第二次安装夹具失败：首段已故意保留personal.txt，随后同目录重新安装被外来非空目录保护正确拒绝。测试第二段改用同一隔离测试根下的新安装目录，数据目录继续固定installer-data；不修改产品保护或现有包字节。失败产物与日志保留，后续从同一候选续验安装/正式安装器构建/源码归档，不重复未变产品回归。


build/h017-installer-repair.log 已通过完整隔离NSIS复验：快捷方式选项与修复保留、自启/协议实际状态保留与外来所有者保护、运行中拒绝、在线99.0.0暂存、默认保留数据、主动清理已知数据、恢复日志阻止删除、备份/未知文件保留均为true。隔离测试根5b4f23be274a47a1baad84bbc4f5f6a3，system_proxy_writes=false。产品二进制及便携/managed/update包与初次候选完全相同，仅测试夹具与验证记录更新；最终源码归档将包含该修正。


发布后源码push云端47040067569在品牌预检失败：旧manifest使用工作副本CRLF字节摘要，仓库强制LF检出后相同Python源码被误判变化。PNG/ICO字节未变；设计修复仅在品牌校验工具统一文本换行语义，兼容既有LF/CRLF来源摘要，新生成记录采用LF，真实源码修改和素材篡改仍拒绝。添加LF、CRLF往返及实际修改反例，不修改已发布v0.1.7标签/附件。云端release事件47040157497按已存在不可变附件规则跳过重复构建；不记作云端构建通过。


品牌换行修复：本机check_brand_assets确认12项素材闭合；build/h017-brand-repair-tests.log 的release_tools及documentation_tools两组首轮通过，6.06秒；新增反例覆盖旧CRLF记录/新LF记录、两种检出以及真实源码变化拒绝。该改动只属于发布后开发校验工具，不改变GUI/服务/Core/素材字节或冻结附件。


## 0.1.7最终发布结算（2026-12-03）

软件实现与本机自动验收完成，并按用户授权发布[Windows x64预发布v0.1.7](https://github.com/downdone/banapig/releases/tag/v0.1.7)。设置即时/确认窗口、统一反馈与滚轮、节点菜单、网站测试职责以及分发P/I/R和安装逐步选项已落地。不是仅设计完成。首次完整回归128通过、1门控跳过、4失败；修复后19组相关检查164.47秒全部通过。NSIS初次夹具错误及修复后的完整通过记录保留如前，不改记首轮全绿。

最终R级闭环：复用相同产品验证输入，39文件白名单/ZIP字节一致、12实际目的地/19单元、TLS/托盘解码通过；同包隔离安装/修复/卸载、快捷方式、自启/链接归属、在线暂存、默认保留与主动清理及恢复保护通过。R入口首次中断后，修正测试夹具，从同一产品包继续执行完整NSIS复验、正式安装器和源码归档，没有替换候选字节或重跑未变的完整回归。应用源码1357/Core1055个Git对象、ZIP提交注释和侧车逐项核对。

冻结提交：`dea63073f8b0ceb12252d549c59442b96573bbd2`；Core：`4ec827bcef5df96560a00dfe71d6945527a07ee3`。15个GitHub附件digest与本地匹配；全部15附件重新下载并复算SHA256通过，远端标签解析提交与冻结源码一致。实际证据：build/h017-final-verification.log、build/h017-installer-repair.log、build/h017-published.json及build/h017-remote-verification.json。CLI直连和大附件下载停滞保留日志，改为请求级7897代理回验；没有修改系统或持久Git代理配置，也未正式安装本产品。

| 交付 | SHA256 |
|---|---|
| Banapig-0.1.7-windows-x64-portable.zip | 10a87d799d89969620e913debc4046342fd77029252e1c360e7fa07ae4feebba |
| Banapig-0.1.7-windows-x64-managed.zip | b0c50a1c813c94d19b16a3c26db753d84de5d0b3bbf5302b25d698d23ade06ad |
| Banapig-0.1.7-windows-x64-update.zip | c33f646ea7e1cb8ddcfd75cc31848b83d2ca8cf6b716379872b94a0786e5328f |
| Banapig-0.1.7-windows-x64-installer.exe | f7b97b51eb5b53d10c0a96cc772cfb2ecdd771d4a5fbd20fb6385e8729fb3dab |
| Banapig-0.1.7-source.zip | c3d5af3d1bc211258511f9af43f336f806d2f382abb15561545552a278a53e13 |
| Banapig-0.1.7-source-mihomo.zip | 06c8332a24dbc9a8daf82c88214ac2640ff4fcf7fe760daebc633a6134d0124e |

云端push47040067569的品牌CRLF/LF预检误判已由main提交d8d9cf6修复；本地两组6.06秒通过，新云端47040838956的品牌预检已观察通过，后续完整云端流程尚未结算，不声称云端全绿。release事件47040157497按已存在附件规则跳过重复构建。冻结源码归档保留原身份，其品牌预检兼容修复位置已在Release正文披露；GUI/服务/Core/素材不受该工具修复影响，已发布附件与标签不改。

Computer Use实际明暗/120%/窄窗和编辑任务、真实WG连接仍按用户决定遗留；真实宿主接管/恢复、Win10/干净机器、签名、72小时和性能资格未验。release_qualified=false，complete_distribution_sources=false；第三方完整对应源码资格未宣称满足。旧0.1.5/0.1.6冻结交付未覆盖；无关setup.inf/setup.rpt保持未跟踪。


## DS3系统方案设计记录（2026-12-03）

根据用户0.1.7截图审视共享窗口/行/菜单/反馈实现，并确认旧规范与代码在导航、标题、字重等数值存在冲突。已将整改提升到ui-component-specification的DS3全局方案，明确唯一所有者、角色/派生/状态/窗口/反馈/验收与迁移顺序；旧行高文档注明历史范围，全路径I轮转为证据引用，不再维护第二套解决方案。本次仅修改设计和状态文档，没有实施UI、生成新包或发布。本次文档链接/导航检查244份Markdown、隐私检查275项均为0发现，git diff --check通过；设计不等于视觉验证，CU与真实WG延期保持原状态。


### DS3验收方式修订与失效复盘（2026-12-03）

用户明确视觉验收直接截图检查，无需Computer Use；当前方案已移除CU依赖，旧版本历史未验事实不改。多轮整改失效根因已记录在控件规范DS3第10节：角色误用、外壳职责错误、旧渲染未退出、状态分类未修正、视觉证据缺口及规范/完成判断漂移。当前为设计/复盘文档变更，未宣称已修复界面或完成新截图审视。


## 多人协作注释原则（2026-12-03）

用户新增的必要简短注释要求已纳入工程原则15，并同步AGENTS原则数量/入口。明确必要场景、通常1–3行、解释意图和限制、与CONTRACT分工、同步维护及diff自查；不以注释数量或自动语义判断冒充质量验证。本次仅文档变更，未批量修改代码或重复运行产品构建。


### DS3定义完整性审视（2026-12-03）

已对照VI第11、14.13及后续按钮/卡片/D02修订：并非VI完全未覆盖，而是窗口/组件完整合同缺失、多轮替代规则累积、已有规则执行偏离及效果验收不足并存。补充控件规范第11节的分类和完整性矩阵要求。DS3字重提案原拟Windows600未充分复用VI D02实测依据，现修正为沿用EmphasisWeight，不以设计系统整改回退既有字重裁决。本次为文档审视，未改产品或宣称视觉通过。


## 文档系统整理（2026-12-03）

按用户授权梳理、合并、删除与压缩文档，而非仅增加目录。首次盘点docs内217份Markdown，当前174份；删除56个被替代的早期施工稿、重复行高规范和废弃HTML原型，新建4份必要的合并历史记录和1份机器登记JSON。docs/README按15个主题owner指向当前合同；其余分为proposal/reference/evidence/history/template等状态，参考和历史不得覆盖现行约束。所有新状态均说明事实归属，DS3仍是未实施提案。

当前阅读面实际压缩（UTF-8字节，整理前→收口前测量）：项目状态32367→3483，验证报告581301→8591（随后追加本节），组件规范51221→19992，VI61173→9869，UI组合合同115727→3954，路由分层稿123249→1307。VI保留批准F2/图标/色彩语言及D02字重依据；组件目标只在DS3，不再与旧尺寸修订混排。当前状态不复制所有历史结算；逐轮UI实施与完整旧验证证据归archive。删除材料的旧路径/替代位置与Git来源提交已登记，原文可按冻结Git对象追溯，不新增逐文件跳转空壳。

保全证据build/docs-preservation.json：原规格内容不变，全部ADR除本地链接外正文意图不变，原验证报告388个标题和409个build证据引用全部仍在当前/历史报告中。源码28份CONTRACT spec目标均保留并登记为现行合同/正式决策；生产源文件、资源、用户配置和已发布0.1.7附件未改。阶段与来源身份不因精简抹除，失败/延期资格仍保留。

门禁沿scripts/check_docs.py扩展，不另造一套文档框架：检查Markdown链接/章节锚点/导航、登记覆盖、主题单一owner、废弃路径不复活，以及代码CONTRACT不能依赖历史/提案。新增反例覆盖漏登记、重复owner、历史owner、废弃路径复活、CONTRACT指向历史、文件仍在但章节改名；7个工具用例通过。清理实际修复15处此前未检测的断章节引用。状态/归属检查只能保障结构，不声称自动识别所有自然语言语义冲突。

验证：build/documentation-reorganization-tests.log中13项首轮通过（3.09秒）；加入章节检查及最终状态链接后，build/documentation-reorganization-final-tests.log首次12通过/1失败，自动重试仍失败（状态页先引用本节、结算尚未写入），记录保留于failures-20261203-142722。补齐本节后只复验相关文档检查，最终结果待下条记录；未重跑无关产品构建/默认回归。临时盘点/路径脚本首次绝对路径登记与写入错误均在构建目录保留，已修正相对路径，不降低门禁。当前工作树保留此前DS3设计/原则15修改及无关setup.inf/setup.rpt。


最终补充：保留机器消费者check_visual_tokens.py所依赖的u32路径，只留下34个token字段引用，删除其已被批准VI取代的视觉正文；工程/架构改为引用批准VI，证据原则登记为现行合同。修正两处旧历史章节引用，不保留错误跳转。最终依赖检查见build/documentation-reorganization-complete-tests.log；本轮不改变产品源码或已发布字节。


收口结果：build/documentation-reorganization-closure-tests.log的13项通过（3.67秒）；后续机读索引精简后的build/documentation-reorganization-complete-tests.log同13项通过（3.63秒），visual_token_index与自测另在build/documentation-token-index-tests.log两项通过。7个文档工具反例、零断文件/章节链接、登记覆盖/owner/CONTRACT及隐私、功能映射、状态矩阵全部通过；git diff --check通过。未重跑产品构建。文档系统整理完成，下一项仍是DS3合同/样本实施，而非新一轮文档扩写。


## 工作流精简与实施准备（2026-12-03）

根据用户要求再次复核现行文档，工作流收敛为定范围、设计/实施、按影响验证、结算四步；保留新能力七阶段、必要ADR、默认不委派、失败/取消/回读/恢复边界、一次默认集成/影响面复验、实际程序截图、P/I/R证据复用和不可变发布。删除重复复核/自主执行表述与文档整理施工细节；工程方法的执行流程改为引用工作流，不削减15条原则，不修改AGENTS产品合同。

项目状态重编为此前对话的唯一实施队列：DS00–DS09覆盖定义/调用盘点、四类样本、窗口与配置尺寸/标题、菜单/焦点、设置行形状/色彩、表单/卡片密度、维护与错误反馈、全消费者迁移/旧代码退出、截图/行为/架构回归及分发。既有品牌、真实订阅软件流程、当前订阅/离线浏览、内部运行管理、并发测速、即时设置/滚轮、分发/安装等明确为已交付的回归基线；真实WG与正式系统/长期资格仍延期。截图检查不需要CU，现有代理成功/失败恢复约束保留。本轮只准备实施，未修改产品代码或启动新版本。

实际精简规模和检查结果在下条收口；工作流不能因篇幅变短丢掉安全/证据边界，状态清单不复制DS3数值或另建任务文档。


准备收口：工作流UTF-8体积9346→5376字节（减少约42%），工程方法不再重复执行主线；任务汇总复用项目状态，未增加新文档。build/workflow-implementation-preparation-tests.log中13项首轮全部通过（3.74秒），包含链接/章节/登记、隐私、声明、CONTRACT、功能映射、状态矩阵及反例。git diff --check通过；src/resources/CMake无变更，故未编译或重跑产品回归。实施准备完成，DS00是下一项，未将规划标为已实现。


## DS3实施与样本验证（2026-12-03）

DS00调用盘点build/ds3-consumers.json包含3个窗口宿主入口、6处展开、4类PopupShell和24类TaskDialog。ADR0088先定义TaskWindowSpec及MenuToggleItem合同，再实施窗口规格/标题、菜单和ActionRow/展开状态。首轮样本构建build/ds3-samples-build.log因新菜单实现缺少QEvent完整头文件而失败；补显式include后重新构建，保留失败日志，不将尚未运行的样本称通过。


样本首轮行为通过（ds3-samples-tests.log 2.11秒），但截图复看发现短表单无意义留白；改为内容布局计算后，ds3-content-sizing-tests.log仍通过（2.27秒），实际截图揭示外壳高度预算少计16 DIP导致footer被taskScroll裁切、消息存在双重滚动。本轮明确将该样本视觉判为未通过，补祖先视口裁切反例；消息移除外层scroll只保留技术文本自滚动。未用自动绿掩盖成品问题。新测试归现有UI宿主，tests_linking_ui不增加；架构普通规模变动待最终结算，JSON等债务不放宽。


修正裁切后design_system_tests通过（2.39秒），16张离屏样本已逐张审视；Windows原生UiTests三个样本方法也通过（build/ds3-samples-windows.xml），16张原生图另逐张审视，覆盖两主题/两字号/四类窗口与菜单，未将离屏视为原生。下一片将同一规格应用独立TaskDialog及全部宿主，维护暂缓从全局/托盘撤回更新区域；系统回收逻辑与代理不改。


DS02–07消费者迁移：TaskDialog独立任务统一规格，22个编辑器构造旧resize及其余动态任务的私有初始尺寸退出；设置宿主读取内容公开角色，列表/文本显式声明。SettingsDisclosure用expandedChanged传递真实结构变化，BackupPlanEditor与InlineTaskSection同步迁移，保留待提交拒收起、按需唯一实例和草稿；新增首次展开真实创建、反复收放不重建的反例。check_ui_tokens增加任务私有resize扫描及正反例，避免回归旧尺寸协议。维护暂缓仅留更新区中性Caption，全局告警仍保留真实确认失败；版本引用完整性与删除保护未放宽。

定向首轮build/ds3-targeted-tests.log：10项中8项通过，flat_workspace_tests与ui_components因旧测试分别断言expanded=checked、宿主继承编辑器resize而失败，原始XML/复测保存在build/test-temp/failures-20261203-152104。测试改为展开/选中分离与角色宽度，并保留原草稿、pending、子任务、主动缩放与关闭守卫；小窗测试在角色初始化后主动缩小，不再用show前resize冒充缩放验收。未将该首轮记为通过。随后全目标构建及最终集成见后续实际结果。


首次全目标构建build/ds3-integration-build.log通过。Windows原生四组方法首轮均通过，生成build/ds3-native-final；逐张查看22张联系表的86个场景并放大关键原图后，仍将ProxyEditorDialog的视觉判为不通过：条目数限高让列表不能接收余量，说明被撑高。删除该旧限高并补“说明自然高度、列表超过半窗”几何反例，build/ds3-density-repair-build.log构建通过。首轮截图/行为绿不代替效果；保留原图和修复前联系表。Alarm实际详情截图改抓所属window，避免把透明嵌入编辑器误当整窗。该轮矩阵保存在ds3-native-repaired，仍须复查工具窗口首次打开状态。

窗口尺寸审计build/ds3-geometry-audit.json：TaskDialog编辑器及动态任务的私有初始尺寸入口38→0；共享规格承接初始化，用户缩放仍保留。架构普通规模491→495源文件、38352→38470源行、134→135个CTest（最终输出以ds3-architecture-final.json为准）；增加TaskWindowSpec/MenuToggleItem两个独立模块及一个复用既有宿主的CTest。tests_linking_ui仍29，JSON/Controller等债务上限不增加。普通规模快照随本轮结算，不提升债务预算。


最终工具窗口截图进一步发现：BackupDialog初始高度读取QScrollArea默认hint而非内部表单，基础字段需要滚动；该视觉也判未通过。共享taskContentHeight改读滚动正文的自然/换行高度，内嵌和独立宿主共用，新增初始基础备份表单滚动范围为0的反例。默认集成当时已开始，保留其结果；随后重建全部受影响UI并复测全部UI链接测试，不能以修改前二进制通过冒充该修复。


默认集成首轮134项中132通过，node_links_tests与yaml_forms_tests保留旧show前resize/私有初始尺寸与560宽最小值假设而失败，自动复测仍失败（build/ds3-default-integration-tests.log，首次XML保存在build/test-temp/failures-20261203-154703）。改为角色初始化后主动缩放、按角色最小宽度验证DNS footer，原输入/节点暂存/保存失败/过期来源保护不删。切到后续构建时默认脚本尚在失败复测，立即中断误启动的构建（ds3-compact-dialog-build.log，未链接新产物），待测试结束后再串行重建；此中断不记构建通过。


用户补充弹窗标题条需单独设计：已记录32 DIP紧凑标题条、Body加粗、普通表单仅关闭、大编辑器最大化/关闭，主窗口不改。正文外壳预算与间隙同时收紧，命中区仍为32 DIP；新增窗口角色/标题字阶反例。此补充与正文测量一起重建，未重复全套非UI测试。


紧凑弹窗与正文测量重建ds3-dialog-final-build.log通过；Windows原生四组方法ds3-delivery-native-*.xml均通过，备份首次100/120%文字滚动范围0。选取131个场景，58张与已审视图像字节相同，73张通过19张联系表逐张复看并放大关键原图；已审视清单在build/ds3-delivery-review/review-files.json，不将全部269张生成图等同逐张看过。65项UI链接消费者复验ds3-ui-consumer-final-tests.log全部首轮通过（544.45秒），与默认集成中非UI未变二进制组成软件回归覆盖。

用户随后指出CoreUpdateDialog仍是左侧纵向堆叠，先前截图审视漏掉了“容器内部功能分组/动作关联”的效果标准；接受此反馈，不把可见/不截断视为完整设计合格。TaskSection增加按需标题动作头行，内核按当前/来源、历史分组，单行本地预检直接显示，清理进入历史维护菜单；应用更新同类状态与检查/取消同行。控制器、预检token和维护安全不改；补同行、自然宽度、窄窗与菜单归属反例，后续只复验该改动影响范围。


同类容器审视发现运行参数的文件选择脱离字段、提供者周期全宽/继承参数长期占位、备份计划确认弹窗混入运行/历史及重复展开头。按组件合同修正三族，并新增实际宿主中的明暗/100与120%样本及footer/宽度/条件输入反例。首次build/ds3-maintenance-audit-build.log因测试把无Q_OBJECT的DownloadPolicyEditor用于findChild而失败；测试改用已有子控件和C++动态类型查找，不为测试给生产类增加元对象。


新maintenanceFormsUseTaskLayouts原生首轮失败4次（ds3-maintenance-forms-native.xml），截图揭示覆盖参数展开后的操作区和远端备份长表单裁切，未交付该状态。备份确认模式将字段/嵌套布局正确移交自有滚动正文、footer独立，外层滚动canvas也明确SetMinimumSize；反例等待布局真正稳定并逐祖先检查footer，不降低范围。

滚动修正后的原生用例通过，但逐图检查再次判定备份字段视觉未通过：普通账户/密码误用stacked双行，共享SettingRow又允许低于自然高度分配，输入框在行内裁切。修正标量调用为单行；共享stacked以自然高度的Fixed纵向策略保留完整内容，由所属滚动面处理空间不足。增加字段所属行与复合双行受限视口反例，不只检查footer。用户提供的Clash设置参考用于核对职责分区、字段/动作关联和确认边界，未复制品牌或无依据添加功能。

条件表单增长首轮ds3-growth-native.xml未通过“展开后增高”反例，保留失败。原因是仅监听根LayoutRequest漏掉子布局变化，并把原生初始布局调整当成用户缩放；改为观察正文子布局、始终量根内容，只有原生用户缩放才冻结自动增长。ds3-growth-repaired-native.xml中维护表单方法通过，包含两主题/100与120%、继承/覆盖及所属行/footer检查。原图审视确认覆盖参数完整可用、备份标题补齐和标量字段无行内裁切；收起后保留已增长高度，遵循不自动缩回规则。

最终影响面回归首次在会话改为受限沙箱后运行，ds3-final-affected-tests.log出现GetExtendedTcpTable身份查询失败和本机WebDAV连接失败；在同一输入上停止该轮并保留日志与失败原因，不将这些拒绝记成功，不放宽生产安全校验。获准沙箱外重跑同一隔离选择，结果见ds3-final-affected-unrestricted-tests.log。两轮均未启用--system-proxy-test，未写宿主代理/DNS/路由。


## DS3便携预览收口（2026-12-03）

最终全目标增量构建build/ds3-delivery-freeze-build.log通过。build/ds3-final-affected-unrestricted-tests.log的24项全部首轮通过（279.43秒），包含窗口规格、控件、交互、设置/配置导航、Core维护、备份/提供者、YAML、外观/缩放、token/QSS/架构/CONTRACT。此前一次默认集成132/134及修复后的65项UI链接、22项功能分组复验作为未变范围证据保留，未把数字相加冒充独立覆盖。当前普通规模为495源文件、38552源行、135个CTest；tests_linking_ui仍29，债务预算不增加。38处任务私有初始尺寸入口清零，token检查0命中；文档202份0链接/登记问题，CONTRACT202文件0问题，git diff --check通过。

最终维护布局的20张原生图在build/ds3-growth-repaired-native，经5张联系表及关键原图逐张审视，覆盖Runtime/Provider/Local/WebDAV、继承/覆盖、明暗与100/120%文字；此前四类样本、配置/规则/DNS/节点/组、设置、Core空/满/预检等矩阵及复看修复保留在本节前文。视觉验收检查对齐、层级、动作关联、密度和内容/操作可达，未将“生成图”直接记为看过。

按P级执行scripts/distribute.ps1 -Tier Portable -Preset windows-mingw-open -OutputName Banapig-0.1.7-ds3-preview-20261203，build/ds3-portable-delivery.log通过。ZIP为dist/Banapig-0.1.7-ds3-preview-20261203.zip，46355232字节；SHA256 c1c8582d3062be4efd85bb8978c855ef067dbef475594645cd6140acfcb1b612。包内Banapig.exe SHA256 a9fa931ee79afd61aac80decd35aefa848f49dad9566deb4a4572c2885bd03db，与已验构建一致；源输入清单和二进制清单分别在build/ds3-preview-inputs.json、build/ds3-preview-binaries.json。

包内隔离启动、Schannel TLS可用性、托盘和设置搜索/返回冒烟通过：12目标入口、19功能单元、39个负载文件白名单及ZIP逐文件字节/摘要一致；证据在build/distribution-runs/Banapig-0.1.7-ds3-preview-20261203。21张包内页面截图经build/ds3-package-review的6张联系表逐张审视；这些隔离空数据入口图不代替前述有数据原生矩阵。

本次是P级本地预览，不重编/覆盖冻结0.1.7正式附件，不上传或标记为正式发布资格；未修改宿主代理、DNS、路由或正式权限服务，未运行Computer Use。真实WG继续按用户决定延期；Win10/干净机、签名、真实接管恢复、72小时及性能预算仍未取得本轮实际资格。无关setup.inf/setup.rpt保留。


## DS3第二轮UI评审（2026-12-03）

范围：复核既有delivery/grouped/growth原生矩阵及当前便携包截图，重新使用已构建的当前Qt原生程序生成build/ds3-review-round2-native。maintenanceFormsUseTaskLayouts与addedDialogsFitSmallWindows通过（ds3-review-round2-forms.xml，22.75秒）；工具窗首条命令误写不存在的方法，ds3-review-round2-tools.xml失败；纠正为toolWindowsKeepActionsAndDraftsAccessible后通过（ds3-review-round2-tools-corrected.xml，14.34秒）。未改产品或测试源码，未重建，不修改已交付ZIP。ZIP SHA仍为c1c8582d3062be4efd85bb8978c855ef067dbef475594645cd6140acfcb1b612。

重点逐原图复核：tool-light-120-backupDialog.png、tool-light-120-websiteTargetsDialog.png、maintenance-layout-light-120-3.png、maintenance-layout-light-100-1.png、tool-light-120-tunDialog.png；另复看已有明暗/100与120%联系表，Core以grouped新图为准，不把delivery旧Core堆叠重复登记为现存问题。此次未宣称全部新生成图逐张审完；上述现存缺陷已足以否定“全局视觉质量全部完成”。

| 编号 | 观察与源码证据 | 根因 / 设计方向 |
|---|---|---|
| UI-R01 | BackupDialog.cpp:40–44将backupForm边框容器的内边距置0；ShadowrocketStyleSheet.cpp:274仍给它圆角边框。原图说明/标签贴左框，控件贴右框；41/73仍私有640宽 | 存在布局不等于容器内部排版已设计；容器表面与内容内边距缺少共同职责，改共享组合规则 |
| UI-R02 | BackupPlanEditor.cpp:38–40普通文本字段传给SettingRow；SettingRow.h:44默认每行齿轮，58–62标签独占伸展/输入按自然宽。原图URL/密码只有短输入列 | 对象表单复用了目录行布局而未声明列合同，token统一未覆盖字段组合；需共享表单列与宽度角色 |
| UI-R03 | ProfileTaskWindow.cpp:65–68仅在preferred.height大于现高时resize。Provider原图是展开→收起后的状态，空白被规则主动保留 | 该效果符合上一轮“只增不减”定义，仍不符合紧凑目标；属于定义需修订，不能再给页面叠尺寸覆盖 |
| UI-R04 | WebsiteTargetsDialog.cpp:18直接创建QTableWidget，没有WindowParts::styleTable；WindowUiFactories.h:84–85已有共享无网格/行高规则 | 消费者迁移漏项；token检测不验证必须调用语义renderer，需调用清单和实际行密度检查 |
| UI-R05 | BackupDialog.cpp:61/64同时提示“先预览”和完整操作说明，59–60/140仍向用户展示内核停机前置；原图又并列两个禁用阶段按钮 | 产品状态流程和反馈唯一性未完整落实；将必要停止/恢复保护保持在Controller事务内，用户确认真实影响而非管理内部进程 |

结论：5组P2，当前证据未确认P0/P1；不是无问题。上次完成判断过宽，尤其把几何完整/测试通过等同于视觉与操作设计合格。待办只在项目状态UI-R01–05维护；本轮不直接施工。已修复的标题重复、菜单按钮描边和旧Core堆叠不重新报；TUN“平台不支持”由AppearancePlatform测试替身产生，不能用该图断言真实Windows支持异常。后续除静态状态外须覆盖展开→收起、空态→预览→确认、对象表单列与共享表格实际消费者。


## 全局样式审计与根因设计（2026-12-03）

仅分析设计，未改src、测试、构建、已交付ZIP或系统配置。复核ShadowrocketStyle/UiDesignTokens、UiTheme、QSS、WidgetStyle、WindowUiFactories、FormField/SettingRow/TaskSection/ProfileTaskWindow/ProfileCardWidget及上轮原生截图；方案集中写回组件合同第14节，队列写回项目状态RT00–07，不再新建平行设计文档。

静态审计build/ds3-style-root-audit.json：QSS有127个唯一objectName选择器、25处数字px（去注释、包含合法0值/底层适配，不能直接判25个缺陷）；15个表格创建文件，其中12个本文件没有styleTable文本，只是需逐入口核对的候选，可能由其他owner处理，未将其全部判错。已确认WebsiteTargets的实际原图仍网格/默认密度，与源码未用共享适配对应。token/QSS现有门禁只能证明部分字面值和选择器创建点，不证明角色接入、计算后优先级或生产效果。

build/ds3-style-contrast-audit.json按源码sRGB值计算相对亮度配对：浅/深Ink/Surface 14.76/12.97、Secondary/Surface 6.13/7.71、OnPrimary/Primary 5.00/4.64；Border/Surface 1.35/1.51、Selection/Surface 1.34/1.53、Disabled/Surface 2.97/3.51。高对比两套也记录；这不是实际像素文字测试或标准符合性声明。结论是保留批准基础调色板，重要状态须有结构标记，不能用低对比禁用灰承载必要原因，也不应全局加粗边框。

现有原生tool-font-light-120-backupDialog.json记录Microsoft YaHei UI、正文12.6pt（10.5×120%）、400，强调仍700；字体“细”的历史反馈不能全归因于字体族，需核对实际角色、对比、密度与字形。源码存在C++applyTextRole与QSS对象选择器共同设字阶；ButtonTier、primary/quiet/visualPrimary及Show事件推断共同决定按钮外观，applyButtonTier不清互斥旧标记是确定的实现风险，尚未据此声称实际线上错色已经复现。QSS注释仍有旧36高口径，与当前32不符，后续迁移需同步必要短注释。

文档明确核对并纠正：旧WindowHeader40/WindowTitle12/导航44与当前代码32/Body10.5/RowStandard36冲突；ComponentCatalog/ComponentMetrics/InteractionVisualState仅为旧拟议类名，仓库没有完整实现，不再按名称要求新造框架或把它们视为已完成。现行规则与待实施修订分开，UI-R03的只增不减仍如实记为当前实现，同时由新方案提出生命周期修订。

根因追溯RC1–8覆盖定义缺失/冲突、token与组合混淆、角色/renderer多头、迁移漏项与静态盲区、产品状态/反馈不闭合、转换场景与证据身份缺失、完成结算过宽、缺少组合对照样本。此前对话的问题族逐项映射到这些机制，区分既有已修行为、当前UI-R缺陷、需验证风险和明确延期WG，不宣称重新复现全部历史问题。设计退出条件包括完整角色合同、单一适配/renderer、表单与容器配方、场景序列、生产入口身份及分层结算，而非再调整一组数值。


## RT根治实施（2026-12-03）

RT01先冻结FormLayout/TaskFooter接口及模块归属，迁移备份两计划与恢复容器作样本。首轮rt01-form-sample-build.log缺少原SettingRow间接提供的WindowUiFactories include而失败；补显式依赖后rt01-form-sample-repair-build.log通过。原生rt01-form-samples.xml两方法通过；关键原图复看发现多表单组在120%文字时标签列仍有约7 DIP差异，不能直接批准批量迁移。共享标签预算改用具名7em最小列宽并跟随字体变化，保留长标签自然增长/窄窗重排；待下一轮验证。恢复重复说明/内部停机前置此时尚未改，不用样本局部改善冒充全部关闭。


RT02–05实现：FormLayout覆盖所有生产new QFormLayout创建点，TaskFooter覆盖37处操作区，表格工厂覆盖QTableWidget与QTableView创建点；标签字号迁为显式TextRole，删除按objectName定义字阶与全局Show扫描推断主动作，按钮档位切换清旧态。共享门禁首轮拦下2个无括号的QTableView创建点及1处空白尾迹，立即停止rt-integrated-build.log的早期构建并修正，保留中断；未记为通过。表单/表格/操作区裸创建门禁与正反例现在接入原ui_tokens，例外仅共享owner。配套门禁还覆盖URL字符串后面的创建点，避免把https误识为注释漏检。

尺寸生命周期改为队列合并后测量根内容，Form展开/收起可增长/缩回，手动resize及QSizeGrip变化均保留用户尺寸；样本反例验证往返与人工尺寸后往返。恢复改为同一Restore：完整验证候选→安全释放/停止→保存关闭意图→提交；RuntimeStop是stopCore与Restore共用的app组合，未增加Controller头命令/私有方法/业务状态。只在真实影响时确认，默认取消；档案失败不先断连接，候选提交失败清理候选，原索引/代理journal不绕过。行为与截图待下轮实际结果，当前不记关闭。


rt-integrated-repair-build.log全目标构建通过。原生首轮rt-native-first-forms.xml两方法通过；rt-native-first-components.xml发现真实窗口标题14pt而应为10.5，定位到applyTextRole先setFont后unpolish，Qt样式恢复了缓存的旧字号。改为角色字体最后赋值，原数据不改。rt-native-first-restore.xml未收到提交回执；测试用QMessageBox::done模拟Yes不能代表点击标准按钮，修正为点击对应按钮，保留首次超时结果，尚不据此声称恢复逻辑通过。InputSource中残余的Close隐藏也退出，由TaskEmbedding唯一处理。


修复后的rt-native-repaired-title.xml/restore.xml均通过（0.98/4.02秒），恢复选择取消、索引提交失败保留原订阅/选择及重试成功通过。rt-final-forms.xml、rt-final-appearance.xml、rt-final-components.xml分别26.63/26.52/2.74秒通过；原生269张截图生成于build/rt-native-final，按23张索引图逐项检查并放大关键原图。首轮完整默认集成保留于rt-default-integration-tests.log：134项中6失败，system_test_guard按默认跳过；不是通过。失败包括退役backupForm/restorePrerequisite断言、漏接Section/状态强调字体、普通按钮默认回车，以及ImportSourceStack隐藏节点编辑器参与高度计算。已逐项修正并重建，待定向复验；原图中导入窗空白不批准。普通规模当前501源文件、约38.7k行、419跨模块边，Controller接口/状态和JSON债务上限未增加。


首次修复后的rt-repaired-behavior.xml仍有2项失败（导入滚动范围111、状态字重400）；refinedTaskGeometryAndSemantics通过。未将首个猜测当最终根因：Qt的QWidgetItem直接询问QStackedLayout，虚拟sizeHint/heightForWidth不足以排除隐藏页，现改为当前页在实际宽度下约束自然高度；Qt后续父级/style polish仍可能恢复缓存字体，TextRoleBinding在该控件生命周期事件后恢复最新语义角色，不扫描全局后代。另清退下载表单重设列宽及QStyle重设表格密度的重复所有权。实际结果待下一次复验，保留两次失败。


Qt生命周期修复后rt-repaired-lifecycle.xml三方法通过（3.09秒）；rt-affected-tests.log的69项影响回归全部通过（520.63秒），包含首轮6项失败。身份b20018f3dd771f0f8a942885450e3169a03582848db02e6928a6a2f1cb7c7098只对应该输入，不登记为一次默认全集通过。其余未改领域沿首轮默认通过记录复用。rt-delivery-forms/appearance/components/restore.xml原生共8个测试方法均通过（24.54/28.97/3.27/4.20秒），276张实际Qt图按23张索引逐项审视，关键原图放大；字体强调/标题、表单列、菜单/卡片、表格和输入方式切换达到本轮样式目标。备份恢复成功预览仍有空hint占行，视觉复看不批准该局部，追加隐藏空反馈和断言，只复验备份及其宿主/外观；此前图保留不覆盖。


### RT交付结算（2026-12-03）

最后空反馈修复：rt-empty-feedback-build.log定向增量构建通过；rt-empty-feedback-tests.log的9项全部通过（106.03秒），rt-feedback-native.xml恢复取消/失败/重试及空hint断言通过（3.47秒）。实际恢复原图build/rt-feedback-delivery/selected-restore.png复看确认空行退出，元数据接续偏好开关、唯一恢复动作在固定footer；原先backupDialog空行图片由该局部证据替代，其他未改布局/外观复用rt-native-delivery。预览对象列表需滚动时正文滚动、footer不动，不宣称所有对象同时位于首屏。

RT00–07及UI-R01–05按本轮范围关闭：定义由组件合同§12/14单一拥有；生产new表单/操作盒/表格创建点接入共享适配并有反例门禁；实现、Qt行为和原生效果分别审视。269/276图是迭代生成量，不能当测试数量或全部业务状态覆盖率。最终276图经23张索引逐项检查，重点原图复看表单标签列/短字段、WindowTitle、恢复表面、导入来源切换、Provider展开→收起→手动尺寸及网站目标行密度。包内21图另审，属于空数据启动/入口证据，不能代替填充内容、真实服务或WG能力。明暗/100与120%文字、窄窗及高对比独立编辑器在对应XML/文件名记录。

便携包命令：`scripts/distribute.ps1 -Tier Portable -Preset windows-mingw-open -OutputName Banapig-0.1.7-rt-preview-20261203`，日志build/rt-portable-distribution.log通过；包内隔离启动覆盖12 destinations/19 units、21张截图，Qt6.10.2、TLS schannel可用、托盘图标解码通过。39文件白名单、manifest、构建EXE、ZIP逐字节及sidecar摘要一致性通过（build/distribution-runs/Banapig-0.1.7-rt-preview-20261203/payload.json）。ZIP为46,356,084 bytes，SHA256 `bd7dc7d487c61c9f05b17acc618c37bf1f133b8466e6ac1783955bc2befb6eb2`；包内/构建EXE均为`e706aaa17408e32b21ef9d5563d7070ad0a48e2d879198e2f9c10b60bbda9506`。最终源码/测试/工具输入摘要`c857ad8de84139cc02041f50c94d0ce71811e77aba8ceaf4b5dc2409ffab2be2`见build/rt-delivery-inputs.json；空反馈修改前输入另保留，不将旧图伪称为新EXE图。

规模结算：源文件495→501，新增FormLayout/TaskFooter/RuntimeStop三模块（六文件）；源行当前38,738，跨模块边415→419。Controller公开原型126/私有66/pending16/generation8不增，JSON rows444/files143不增，链接UI测试目标29不增；只更新普通规模基线，债务上限未放宽。必要短注释解释Qt字体缓存、堆栈隐藏页测量、主动作归属、尺寸所有权与恢复候选验证顺序。

资格边界：已实现、自动测试及原生截图范围通过，P级便携预览交付。首次默认134项保留6项失败，修复后69项影响范围通过、最后局部9项通过；没有另记“最终134项完整重跑通过”。未运行宿主真实系统代理接管、真实WG（用户延期）、Win10/干净机/72小时/性能资格；未重做安装器或上传公开版本，不覆盖冻结0.1.7或既有DS3包。setup.inf/setup.rpt保持。文档/CONTRACT/token及diff最终门禁见当次输出。


RT08重新打开：用户指出rt-feedback-delivery恢复图仅两个对象也要滚动，撤回恢复视觉通过及旧RT推荐。真实原因是把恢复候选选择误归短Form、固定单列组合，并以footer完整/可滚动代替任务可用性。旧测试行为通过仍有效，但不足以验视觉；新增真实宿主中的少量对象同时可见断言。RT08设计先记录于组件合同§15，施工后另名便携包。

RT08首轮rt08-layout-build.log构建通过；rt08-native.xml新增真实宿主场景在120%字阶失败：恢复名称换行后单行估算未容纳完整项；另原图左来源区与右对象区顶部未对齐，不批准。修复TaskColumns单项顶部对齐、列表按真实行高计算并响应宽度/字体变化，保留失败；原selectedRestoreNamesValidationAndDialog仍通过。

RT08二次构建rt08-wrapped-selection-build.log通过，rt08-native-repaired.xml两方法通过（10.44秒）；随后严格等待布局回送收敛并断言外层滚动条不可见，rt08-settled-check-build.log与rt08-native-settled.xml通过（12.40秒）。最终17张原生完整窗口（16种主题/字号/宽窄/集合规模组合及恢复选择）于build/rt08-native-settled生成并逐项审视，宽窗两区顶部一致、窄窗堆叠、两项全可见；14项仅列表滚动，按钮固定。长名称按实际行高换行，不裁切；旧图不作为替代。rt08-affected-tests.log直接影响13项全部通过（146.42秒），包含备份、任务规格、平面宿主、组件/外观/字号、边缘缩放与静态门禁。最后只增强测试的布局收敛断言，产品二进制未变化。


RT08交付：`scripts/distribute.ps1 -Tier Portable -Preset windows-mingw-open -OutputName Banapig-0.1.7-rt08-preview-20261203`通过（build/rt08-portable-distribution.log）。新ZIP 46,357,366 bytes，SHA256 `83311ff3888a5ac0e989f7801c9cab2808aa4b9e711fe8daf60deaf9a1235457`；构建/包内EXE `e8ecf63018c757b310528725861b9620858a38f20fe9ca717bfcb7bb95a70574`。39文件白名单/manifest/ZIP字节及摘要一致；包内TLS schannel与托盘通过，12入口/19单元、21图重新审视。源码/测试/EXE/17张原生图精确摘要见build/rt08-delivery-inputs.json，包内结果见build/distribution-runs/Banapig-0.1.7-rt08-preview-20261203。新增TaskColumns两源文件后503文件/38,799行，Controller接口/状态、JSON债务及跨模块边419不变，普通规模基线更新，不放宽债务。

旧RT包/截图不删除不覆盖，但恢复视觉批准已撤回，由RT08替代；不能用修复后结果改写首次失败。此次仅UI组合与验收加强，Controller恢复协议/代理所有权/journal未更改。P预览不作为正式发布资格；真实系统代理/WG/干净机/72小时等仍未验。最终文档、token、CONTRACT、架构度量及diff检查通过。


LG01/RT09分析记录（2026-12-03）：只读核对LogPanel::applyStream强制all→AppController映射debug，筛选仅本地；Settings默认warning，Diagnostics全部采集行同时进入2000行视图及5MiB×5轮转写入，队列512上限。当前没有分离调试预算，详细流可能挤出近期普通证据。上一答“显示级别同步限制采集”修订为采集/视图独立，显式临时排障提升详细流。未据此判订阅健康检查参数有误，未读取用户订阅秘密或改测试规则。

TUN现行代码使用短Form/720宽上限、QScrollArea、SettingsDisclosure高级区和PrivilegeServicePanel菜单详情；与用户要求的专用弹窗全量呈现相违。设计归组件合同§16，日志策略归API合同LG01；状态均待实施，不以文档方案记产品修复。此次未修改src/tests、运行配置或现有便携包。


### LG01 / RT09 同类修复实施与首轮效果（2026-12-03）

根因按层结算：独立任务复用设置目录的Disclosure；来源工厂/测试宿主硬编码Form抵消Selection；TaskColumns先纵向测量产生过高初始sizeHint；验收只看footer与边界，未核对任务内容和多余面积。共享组合及生产调用点一并修复，目录渐进展开与业务条件字段保留；不是给所有滚动条设AlwaysOff。

rt09-lg01-build.log原构建完成；上下文恢复时沙箱进程不可见，重复配置遇到Ninja日志被占用，rt09-lg01-build-resume*.log保留，不将其误当产品编译失败；只读确认原构建后未中断它。后续rt09-layout-build-2.log及rt09-final-build.log增量构建通过。rt09-native-first/second保留首轮效果：TUN初始空白过高、备份宿主角色错误，内核单独内容截图未显示完整校验区。旧图不批准。

rt09-tun-final.txt、rt09-forms-final.txt、rt09-family-final.txt、rt09-core-final.txt分别为新增TUN全量字段、备份两区、原生消息样本/来源事务、内核预检/历史行为通过；实际主窗口宿主截图位于build/rt09-native-final。TUN 8组明暗/100–120%/服务已安装或未安装，参数和技术字段均在祖先边界内且无外层QScrollArea；备份确认两类×两主题×两字号均无Disclosure/外层滚动，来源维护图无隐藏下载设置；告警4组原因直接显示。内核截图仍是独立内容面，不能据此认定实际宿主效果通过，需补宿主证据。

LG01流策略新方法lg01-stream-first.txt通过真实本机HTTP流断言：普通warning，筛选/搜索不换流，显式debug与超时/暂停/运行代次/隐藏/离页边界；临时会话不修改Settings。rt09-lg01-ui-second.txt保留日志隐私旧断言首次失败：100ms批量刷新后测试仍同步读取视图；仅改为等待可观察行出现，脱敏/清空/冻结断言保持。

规模从503文件/38,799行到503文件/38,888行，跨模块边419及Controller/JSON债务不变，只更新普通源行计数；度量零漂移、架构边界、文档203文件、CONTRACT204文件、token零命中已通过。受影响集成与实际包验收仍进行，不以这些局部通过结算整项完成。

LG01/RT09受影响集成：rt09-lg01-affected-tests.log的16项全部通过（412.53秒），覆盖引擎、TUN、工作区、异步流程、日志、内核、备份与外观/静态门禁；rt09-wireguard-ui.log通过（5.02秒），仅界面/模拟观测，不是实际隧道。后续只修改共享任务自然高度与有限校验元数据renderer，重新构建并按窗口影响面复验，不重复已未改变的日志引擎。

实际宿主追加断言保留失败：rt09-core-host.txt发现外层溢出2 DIP；rt09-core-host-repaired.txt证明“视口边距”假设不成立，未保留该无效修补。rt09-core-natural-budget.txt外层已无滚动，但120%字阶仍被固定六行技术文本框截断。最终TaskWindowSpec把有限表单的bodyHeight恢复为初始预算，已知自然内容只受屏幕限制；Core有限版本/大小/SHA/路径使用自然换行可选标签。rt09-core-host-final.txt四组合通过（5.83秒），既检查外层滚动为零，也逐级检查结果标签在所有祖先视口中完整。

截图身份修正：早期rt09-native-final同时用于原生与offscreen批量回归，出现覆盖，不作为最终原生证据；失败/临时文件保留。最终build/rt09-native-delivery单独生成57张Windows原生完整图，之后清除截图环境再跑offscreen。8张索引逐项审视、关键原图复看：45张真实内容与12张共享角色/菜单样本；覆盖TUN三状态12图、两类备份8图、内核结果4图、来源维护1图、告警4图及运行参数/提供者继承条件。继承业务依赖的字段条件显示保留，有限配置无额外高级折叠；长集合/文本的必要滚动不据此删除。


### LG01 / RT09 最终交付结算（2026-12-03）

最终窗口影响面rt09-window-recheck.log的9项全部通过（176.87秒）；不重记为完整默认集成。最后仅缩短TUN网段placeholder为完整两行（无行为变化），rt09-final-copy-build.log增量构建通过，rt09-final-core/tun/forms/family.txt四组原生方法均通过。最终候选重新生成57张图于build/rt09-final-native，8张索引逐项及关键原图复看，包含全部12个TUN状态组合与完整元数据；之前rt09-native-delivery仅保留迭代证据，由本组替代。输入/EXE/57张图精确SHA见build/rt09-delivery-inputs.json。普通源行最终38,888，度量与债务零漂移。

打包命令：scripts/distribute.ps1 -Tier Portable -Preset windows-mingw-open -OutputName Banapig-0.1.7-rt09-preview-20261203；build/rt09-portable-distribution.log通过。ZIP为46,363,842 bytes，SHA256 `55953c68f488bafb1c5c0aac1e1ba8753add5368b79455cae98c9d8aa78068c3`；构建/包内EXE为`c73415a228cd5ca32c7057aa70394371777d6743fbb8dbf78586cc0730371696`。39文件白名单/manifest/ZIP字节与sidecar校验通过；隔离包内启动覆盖12 destinations/19 units，TLS schannel、托盘图标可用；包内21张图经3张索引审视，限空数据启动/入口资格，不代替填充窗口验证。包记录位于build/distribution-runs/Banapig-0.1.7-rt09-preview-20261203。

LG01与RT09含同类调用点关闭：正常打开日志不强制debug，显式临时采集受10分钟/阅读及运行上下文生命周期限制；显示过滤不改变采集；debug预算/独立磁盘及队列预留保护普通证据。有限参数窗口去二次折叠、按实际内容组合和测量，服务危险维护继续显式确认；真正的继承依赖/目录展开及长集合滚动保留。旧设置说明的根目录与专用弹窗范围冲突已修正，必要注释说明测量、状态与协作边界。

这是P级便携预览，未上传公开发布、未重做安装器、不覆盖冻结0.1.7/DS3/RT/RT08。未写宿主系统代理、未安装正式服务；真实WG按用户延期，Win10/干净机/72小时/性能及签名资格仍未验。无关setup.inf/setup.rpt保留。首次失败、错误假设与被替代截图保留，后续修复不改写历史结果。

### VI10 根因与实施记录（2026-12-04，验证进行中）

Daymark只读参考已定位到另一工作树 Daymark的portable-sync07工作树，commit408a160的SettingsAboutPage.qml及UpdateController.cpp。主E:/Code/daymark的About没有更新入口，首次检索范围不足，未据此继续猜测。参考状态/进度/动作组织，不复制其QML或独立更新器，不宣称Banapig新增每日自动准备、撤销就绪候选或便携自动替换。

根因分层：状态定义缺少输入来源与自动焦点迁移；ActionRow的hover/focus轮廓不同，disabled仍绘hover；同类导航使用两种renderer，根设置又覆盖共享内距；secondary按钮使用高对比Track边框；Core列表把历史回执当全部版本，刷新丢失选择；更新以多个按钮的enabled状态推导阶段，位置分散。旧静态边界与token门禁不足以证明交互效果。修复共享renderer、实际KeyPress/MousePress输入epoch、全部纯导航消费者和路径身份投影，原Controller预检/不可变副本/回退及TUN保护不改。

vi10-build-first.log保留QVERIFY初始化器逗号导致的首轮编译失败；修复后构建通过。vi10-native-first保留物理hover未送达的失败；改为显式Qt hover状态样本，只证明renderer，不冒充物理指针或Computer Use。vi10-native-candidate首轮40图覆盖两主题/100–120%六种行状态、完整根设置、许可展开及真实宿主Core校验区；索引与关键原图已审视，无裁切或额外外层滚动，后续注册修复后需重生成最终证据。

vi10-targeted-ctest.log首轮25项298.17秒：22通过、3失败，自动复测仍失败，未记flaky通过。失败归因分别为旧隐藏历史表/Track边框/settingRow数量断言、像素采样落进图标区域，以及导航迁移未同步settingsEntry/搜索登记。实现修复字段合同登记，测试改验实际当前版本行和语义入口，不以降低数量门槛放行；输入状态断言继续由共享行反例守护。最终复测与包资格待结算。

VI10回归结算：vi10-repaired-ctest.log的9项全部通过，151.99秒，无重试：完整工作区、导航合同、行内设置、ui_components、设置值、内核维护、外观、隐私和状态矩阵。首轮已通过的TUN/工作流/配置导航/外观偏好/连接/本地及远端备份/应用更新源与架构等保留实际记录；最后两处仅为共享分隔线按实际文字列定位及字段登记，未改变这些引擎事务，不重复运行其不受影响的引擎验证。最终将ConnectionColumnsPopup已过时的Track颜色注释改为共享语义说明，无行为变化，vi10-delivery-build.log重新链接交付及截图目标通过。

当前普通规模505文件、38,943行、跨模块边420；新增ActionRow独立renderer和CoreVersionCatalog纯投影产生一条UI→domain依赖；Controller宽度/JSON持久债务上限未增加。度量零漂移，token零命中，QSS/组件/功能映射/CONTRACT204文件均零问题。文档检查203份Markdown、隐私234份均通过；首次隐私检查发现参考工作树绝对用户路径，已改为工作树名与相对源文件，不保留本机用户标识。

### VI10 最终效果与P包交付（2026-12-04）

vi10-final-native保留最后一次截图时机缺陷：取消后在布局事件收敛前grab出现动作间距。WrapLayout已排除hidden项，不新增本页私有补丁；截图用例先activate布局，并断言发布说明与主动作之间恰为共享间距。vi10-snapshot-build.log重建AppearanceTests；最终三组原生方法全部通过，见vi10-delivery-native-appearance/settings/core.txt。旧截图不覆盖。

最终build/vi10-delivery-native共52张：24张六态renderer、12张更新检查/取消/便携就绪样本、12张完整根设置组合和4张真实宿主Core预检。四张vi10-delivery-index逐项审视，关键原图复看；主题/100–120%覆盖，同族轮廓/文字列/操作间距一致，disabled无hover，鼠标清除键盘框。有限Core预检区无裁切、无外层滚动。hover属性显式注入，仅证明renderer；原生Qt键鼠事件验证输入模式，未做Computer Use或物理指针资格。更新检查在网络事件处理前取消，不依赖外网成功；便携候选为隔离测试文件。未把这些样本当真实线上下载/受管安装重启演练。

打包命令：scripts/distribute.ps1 -Tier Portable -Preset windows-mingw-open -OutputName Banapig-0.1.7-vi10-preview-20261204；vi10-portable-distribution.log通过。ZIP为46,368,754 bytes，SHA256 `103c0ad5ac13bda400ef4bdbf656491f0d88eff9b0d34d5205d4b35850162451`；构建/包内EXE均为`3a17b7774467825db17ebd9afaf224eabc64e2b446a9a30b9c0a4691f4db1eed`。39文件白名单/ZIP/manifest与sidecar一致；隔离启动12 destinations/19 units，TLS schannel、托盘就绪；21张包内图经3张索引及原图审视，仅空数据入口资格。实际输入、EXE、52截图和日志SHA归build/vi10-delivery-inputs.json；包证据归build/distribution-runs/Banapig-0.1.7-vi10-preview-20261204。

本轮VI10-A/B/C在上述实现、行为与效果范围关闭，非全产品无缺陷承诺。Daymark采用其关于页集中状态与阶段动作，未新增每日后台准备/取消就绪候选协议；Core使用已有受管副本与最多8条历史，未新增删除被引用版本。P包未公开上传，未重做安装器、真实受管在线升级、干净机/Win10/长期稳定/性能/签名资格；真实WG按用户延期，未写宿主代理或安装正式服务。旧RT09包重新核对摘要不变；冻结0.1.7及其他旧包不覆盖。无关setup.inf/setup.rpt保留。

### M20 当前多维成熟度基线与优化排序（2026-12-04）

对象为VI10之后的当前工作树；结论为代码/现有证据审计与本机可验证优化，不开展宿主系统接管。整体判断仍是L3工程化Beta；不对不同维度求平均分，不把L4长期/系统资格写成已具备。

| 维度 | 当前判断 / 置信度 | 现有依据 | 缺口与建议 |
|---|---|---|---|
| 产品边界与核心代理流程 | L3 / 中高 | 导入/候选/活动/LKG与软件管理运行已有合同、事务用例及历史受控真实订阅验证 | 当前输入不能继承所有历史资格；保持端到端失败与取消反例，先稳定日常路径再扩功能 |
| WireGuard与系统能力 | L2–L3 / 软件中、真实系统低 | 独立SDK、权限会话、清理边界与UI已建立 | 真实Peer/路由/DNS恢复按用户延期；不得以模拟代替 |
| UX/视觉/可发现性 | L2–L3 / 中 | 共享token、窗口角色、52张VI10原生状态图及受影响回归 | 多轮用户否决说明静态几何不足；继续按实际任务/状态组合审视，补失败恢复动线而非再改整套VI |
| 架构与可维护性 | L3 / 静态高 | 当前505文件/38,943行、420跨模块边、0越层、0度量漂移 | Controller头520行、126公开原型/58依赖者，JSON444行/143文件，29/51测试程序链接UI；需按真实热点逐步类型化与局部测试，不做无收益拆分 |
| 安全与数据恢复 | L3软件机制 / 中 | 写前意图、完整所有权、写后回读、不可变版本、输入界限与脱敏合同及反例 | 无本轮渗透/真实OS异常恢复资格；保持保护，不为演示绕过未知引用或DNS边界 |
| 异步与可靠性 | L3软件机制 / 中 | 有界worker/日志、代次取消、单写入者；批量延迟与节点选择已解耦 | 72小时、睡眠/切网/Explorer重启未验；先检查失败后可恢复，不凭异步API名判断不卡顿 |
| 性能与资源 | L2 / 低至中 | 有界队列/集合、虚拟节点视图、批量日志刷新 | 缺同机可复跑的大规模P50/P95、长稳内存/CPU证据，不宣称达标；后续专项需固定数据/场景/预算 |
| 测试与证据可信度 | L2–L3 / 中 | 135个CTest入口，组件/事务/取消/负例与原生图已有 | distribution_evidence仅绑定产品EXE，未绑定实际测试EXE/CTest命令和Qt插件；优先补闭包，防止旧通过复用 |
| 分发/安装/在线更新 | P级L3、正式资格L2 / 中 | 39文件白名单、同包冒烟、分版本安装及更新预检/回退已有 | 当前公开版与脏工作树/预览不是同一输入；未作本轮受管在线升级/干净机/签名演练，候选消失等失败动线继续补验 |
| 文档与协作 | L2–L3 / 中 | 唯一owner、CONTRACT、索引/隐私/映射门禁 | 当前推荐包仍指RT09而新交付为VI10；发布说明并存已退役tag触发与现行release事件；先收口现行事实并保留历史 |

基线命令python scripts/measure-architecture.py --json/--check；原始输出build/maturity-20261204-before.json，0 drift。上述数字是规模和定位指标，不是缺陷数量或性能分数。既有VI10通过仅指其记录的输入/范围，本轮审计不重记其为新运行。

初始执行顺序为M20-B证据闭包→M20-C失败恢复→M20-D现行事实；追加发现部分附件风险后，D升为P1发布输入整改，当前优先级和结算仅由项目状态表维护。真实系统与长期资格归M20-E，沿既有用户约束保留，不阻止本机可做工作。

M20-B首轮反例见build/m20-evidence-before.log：8项中3失败，分别为选中测试EXE同路径替换仍同身份、Qt平台插件替换仍同身份、选中程序缺失却可签发收据。实现后build/m20-evidence-after.log的10项全部通过；增加命令属性变更、未选中程序不失效、旧schema拒绝、损坏/空发现拒绝以及正向往返。新收据schema2，旧收据不迁移授信。

真实链路用现有app_update_tests目标执行scripts/test.ps1后，使用运行前身份record，再query得到verified；日志build/m20-evidence-live.log和m20-evidence-reuse.txt。仅发现CTest，不执行其命令来计算身份；发现有30秒界限，信息缺失时不授予复用。未修改产品或运行配置，不因工具改动重跑GUI/全部引擎。

M20-C已实现：候选缺失/变目录复用showCandidate，同步撤销ready及旧阶段说明；系统拒绝打开时保留候选与重试，给可选择的本地路径；URL打开函数可替换，不让测试启动真实浏览器/文件管理器。m20-update-build.log保留测试bool lambda内使用QFAIL导致返回类型冲突的编译失败；改为计数替身并在调用侧断言，m20-update-build-repaired.log通过。m20-update-native.txt新增恢复路径与现有更新阶段两方法通过；8张M20明暗/100–120%失败/缺失原生图位于build/m20-update-native，索引及原图审视无截断、旧说明残留或动作误导。此次为UI外部请求交接结果，不宣称系统已实际打开目标。

M20-D从文档审计追到真实工作流：原release.assets[0]短路使单个附件也跳过全部构建。现为只读release_preflight，空集合构建，14项完整且大小/digest合法才复用，缺项/重复/无摘要/错tag失败；非Release继续正常构建，发布job写权限和tag/同名摘要保护不变。34项release_tools通过，含逐项缺失、重复、坏摘要/大小/版本以及工作流消费预检结果；m20-release-tools.log为实际输出，m20-actionlint.log零诊断。未创建Release或触发远端Actions，完整元数据不代表远端字节/正式资格已验证。

文档D收口删除tag push发布与8附件的过时现行说明，统一release事件/手动入口和14附件；删除架构中已退役Windows标题栏偏好描述；项目状态只保留一个已验推荐包VI10，明确不含M20源码增量，旧结算继续保留。没有新增成熟度方案文件；分析归本报告，队列归项目状态，方案分别归发布合同与UI组件合同。最终源码规模38949行，仅更新普通规模数，Controller/JSON/层边界债务不放宽。

### M20 最终结算与成熟度变化（2026-12-04）

m20-targeted-tests.log的15项全部通过，115.58秒，无复试：外观、完整工作区、UI组件、更新源、证据缓存、发布工具及相关静态合同。末次工具审计发现.github工作流未在身份输入，m20-workflow-input-before.log保留第4种假复用反例；加入.github实际目录输入后m20-evidence-final.log的11项全过。只改变工具输入后，m20-tools-final-ctest.log的2项6.84秒通过，含34项发布工具反例；真实运行前身份→记录→query再次得到verified，见m20-evidence-final-reuse.txt。不重复未改变的GUI/引擎回归。

原生m20-update-native.txt及m20-settings-native.txt通过，build/m20-update-native共32图（8张新增失败恢复、12张既有阶段样本、12张完整根设置），3张索引逐项审视；真实宿主组合与renderer样本分别结算，不当作实际线上下载/浏览器成功。包内21图经3张索引及原图审视。外部打开替身无OS请求，未触及宿主代理或权限服务。

便携命令scripts/distribute.ps1 -Tier Portable -Preset windows-mingw-open -OutputName Banapig-0.1.7-m20-preview-20261204；m20-portable-distribution.log通过。ZIP46,370,203 bytes，SHA256 `85ea6d9ccedba95a08424158102649989a5e0f3f55c36f80d8f561b36a810223`；构建/包内EXE一致为`0e348c4356b230c62ff0b0a6976cac76bf7a49046dfb93836915dc1ce65d0bd2`。39文件/白名单/manifest/ZIP/sidecar一致，12目的地/19单元隔离冒烟，TLS schannel和托盘正常。单次空数据ready_ms=1357，仅一次启动采样，不是P95或性能资格。输入/程序/32截图/日志SHA见build/m20-delivery-inputs.json，包证据归build/distribution-runs/Banapig-0.1.7-m20-preview-20261204。旧VI10 ZIP复算摘要不变，冻结0.1.7及其他旧包不覆盖。

本轮A–D关闭：将证据复用的4种已复现风险收为带反例的输入合同，恢复候选失效/打开请求失败的真实动线，封住部分附件导致Release假跳过，合并过时的当前发布/推荐包事实。整体仍为L3工程化Beta；证据可信度与发布输入守护达到本轮L3本机范围，UX仍只批准已覆盖任务，不能把这些修复写为全局视觉无缺陷。规模由505文件/38943行到505文件/38949行，层越界保持0，Controller126原型、JSON444行及UI测试链接债务未放宽；度量输出maturity-20261204-before/after.json。

仍需补证而非已修复的项：真实受管在线升级、受控VM接管与异常恢复、用户延期WG、干净Win10/11、72小时及固定规模/资源预算、签名与第三方完整对应源码。结构热点仍按实际变更收益再立项，不通过盲拆Controller或堆新文档增加复杂度。未推送/公开发布，GitHub新增预检仅本地34反例及actionlint验证；未把结构齐备当远端字节/资格验证。无关setup.inf/setup.rpt及他人累积改动保留。

## PT21 性能专题（2026-12-04）

测量基准为提交acab017：同一Release/Qt6.10.2/MinGW13.1，真实Windows Qt插件及FreeType；只用生成连接和1000节点隔离配置，MeasurementPlatform拒绝系统写入，不启动代理/Core/WG。模型每规模3个独立进程，2次预热+20次采样；表中为三个进程各自p95的中位数（不是全样本合并p95）。原始JSON和Qt日志分别在build/pt21-before、build/pt21-after，基准程序另存before/bench.exe；每个模型JSON含程序SHA和语义SHA，源码在Git可追溯。

| 场景 / ms | 1000连接之前 | 1000之后 | 10000之前 | 10000之后 |
|---|---:|---:|---:|---:|
| 5个常见列完整遍历 | 75.0082 | 7.4363 | 862.1841 | 73.0809 |
| 无关背景角色遍历 | 14.9058 | 0.0452 | 161.6742 | 0.4820 |
| 下载量数字排序 | 296.4837 | 2.8616 | 3883.0587 | 46.3518 |
| 单行计数变化且保持排序 | 74.0500 | 0.6242 | 4115.0539 | 8.0107 |

根因：data()对每个角色/列格式化15列，数值排序也走此路径；同ID快照变更无差别发整表dataChanged，Qt代理重新处理全部行。优化只在ActivityTableModel：按角色早退、标量直接取数、显示单列延迟格式化、同ID一段首末差异通知；ID/顺序/数量改变reset，没有新增缓存/线程或降低采样和校验。22次含预热的稀疏通知触及行数由22000/220000变为22；12个模型JSON的Display/Sort/Search/Tooltip/无关角色摘要均为`511d82a037f55f55c875ecec769b21395bbff20a2b4556b19d918fc58ce62eeb`。此摘要覆盖前10个生成连接，边缘字段/无效日期/IPv6/未知速率由connection_view_tests另验，不据摘要宣称所有输入穷举。

同时审视LogPanel批量渲染/2000正文上限、NodeRowModel映射、图标缓存与timer；未测得需改动的收益，不实施旧提案中的投影缓存、timer合并或新线程。UI resource budget零漂移；普通source_lines随模型增加37行至38986，Controller/JSON债务不放宽。CONTRACT指向proposal被文档门禁拒绝后，改指现行architecture；未降低检查规则。

GUI第一次脚本用了错误程序路径，随后Qt日志参数拼接失败，均未生成有效样本，不记通过。修正为bin内程序、独立完整Qt日志参数并启用PowerShell Stop后重跑；成功采样单独以JSON及Qt PASS计。CPU仅用首末累计cpu_seconds与实际时间差计算，忽略夹具每秒毫秒截断字段；短时资源结果不能外推72小时、干净机或真实网络负载。

GUI前后各6个独立原生Qt进程（可见3次/隐藏3次，每次30秒）全部PASS。可见private MiB p95范围42.28–43.73→41.80–42.94；隐藏41.88–43.75→41.36–42.86，观察不到新增常驻内存成本，不把微小差值宣称为内存优化。累计CPU按单核计，可见0–0.107%→0.053–0.161%，隐藏0.053–0.107%→0.054–0.214%；全部逻辑核归一值见原始汇总。短样本/累计计数精度不足以据此断言CPU改善或长期无回归，正式资源预算仍未验。模型测量没有与构建/回归并行。

pt21-model-build.log增量构建通过；pt21-targeted-tests.log三项connection_view_tests/connection_return_ui/connection_columns_ui通过19.82秒，无复试。新增单行/多行/无变更信号范围、代理排序、持久选择以及ID重排失效断言通过；原有IPv6、未知速率/日期和偏好兼容断言继续通过。perf_gui默认场景另验以确认未设置环境时跳过显式压力采样。文档导航/隐私、CONTRACT、事实断言及资源/结构检查通过；本轮新版本R级整合与远端发布尚待完成。

pt21-native.txt的4个原生方法（含新增稀疏通知、列/未知值、规则预填取消、暂停迟到读取）通过，含初始化/清理共6 PASS，11.23秒；3张原图逐张审视，连接行、暂停快照和宽窗侧栏显示正确，未见模型优化造成文字/列错位或旧计数。perf_gui默认CTest通过，显式压力未混入默认集成。

### PT21 默认集成首轮失败与修复

冻结98c137b全目标构建通过。pt21-release-candidate.log保留一次完整默认集成：134项中132项通过、system_test_guard按资格开关跳过，feedback_routing_tests失败；780.60秒。脚本自动仅复测失败项，仍在startupUpdateWarningsStayIndependent断言失败（2.08秒），不是偶发通过。失败材料在build/test-temp/failures-20261204-083750，原日志ctest-7d7343cf7ce240e286e2d242abd92b39.log保留。打包尚未开始，没有冻结/覆盖任何0.1.8产物。

追溯至旧测试仍要求技术详情默认隐藏并点击SettingsDisclosure，而现行组件合同RT09同类裁决已明确AlarmDialog原因直接显示，产品实现和nativeRoleSamples也已取消折叠。按现行设计修测试：默认可见、只读、内容精确匹配且不存在Disclosure，并继续验证恢复动作的完整可见/路由和维护中性状态；不把产品退回用户否决的隐藏交互。不修改产品或放宽几何/内容断言。此前进度仅看日志尾部误报“尚无失败”，以本段完整结算为准。

pt21-feedback-repair-build.log仅重建banapig_ui_tests通过。三项复验ui_components/status_bar_tests/feedback_routing_tests通过51.07秒；因测试程序字节变化，按实际CTest命令枚举其31个消费者，另外28个全部通过74.20秒（pt21-ui-consumers-tests.log），不把同一程序的旧结果直接复用。原生startupUpdateWarningsStayIndependent通过，含初始化/清理3 PASS、1.38秒；两图逐张审视，实际告警窗口默认显示完整原因与恢复动作、无隐藏详情，维护状态仍中性。第二图为更新内容renderer，不当作完整窗口验收。

此次为测试合同修复，产品/依赖/工具链保持不变。最终默认覆盖由原集成中102个未变输入通过和1个资格守卫跳过，加重建后的31个UI消费者通过结果构成；不是第二次完整134项全绿运行，原失败继续保留。按实际命令和程序闭包复验，再绑定最终输入生成聚合证据，后续R可复用；不降低测试发现或哈希规则。首次完整运行没有获得通过收据，原UI测试EXE在修复链接前已另存作追溯，Git文本哈希不是预录的工作区字节身份。

### PT21 包内与安装验收

pt21-release-candidate-resumed.log复用与当前字节匹配的聚合收据，未重复整套默认集成；39文件/清单/ZIP/EXE一致性与隔离包内TLS schannel、托盘、12目的地/19单元覆盖通过。ZIP46,369,732 bytes，SHA256 `1c97aea706148319a6428e14cb5cf6ce9d4279dbbb21ccf63013523aae7c4e42`；主程序`49d1136af86973d9e9ee35d8621f6be084218f3fead4936e5be14a94e4359bcc`。新包连接空态、完整设置与搜索3图逐张审视，无模型改动导致的列错位；其它未变界面复用既有有效范围，不宣称全部样式无缺陷。ready_ms=1204只是一次空数据包内采样，不是冷启动或p95。

安装首轮在最终remove.exe返回失败（脚本103行），保留根启动器/证明、完整99.0.0负载和未知文件；停止在正式安装器及源码生成前。原现场另存build/pt21-uninstall-first-failure，原探针stdout/stderr和pt21-release-candidate-resumed.log保留。只读检查发现剩余版本完整且无本安装GUI/服务占用；多版本临时夹具及两份真实负载副本清理成功，不能据此宣称找到了根因。诊断用例/探针仅留build，未改变产品或删除保护。

随后用同一原始卸载程序继续其保留现场，重试完成，并通过默认数据保留、未知文件/外部关联保留、主动清理、恢复journal阻止删除等后半程，见pt21-installer-recovery.log。另用全新隔离目录重新运行未修改的scripts/test-managed-install.ps1，全部步骤通过，结果在build/installer-smoke/b5f590b059314a94b4f72929c02bf1e8/result.json及pt21-installer-clean-retest.log。首轮失败原因仍未定位，不标为已修复，也不把清洁复验覆盖它；这是预发布已知限制，正式安装/干净机资格保留。

临时诊断曾重编managed_install_tests，恢复测试源码后对同一程序的version_gc_tests/managed_install_tests两组重新验证，55.17秒通过（pt21-managed-retest.log）。最终默认覆盖为原始100个未变输入通过+1资格守卫跳过，加33个重建测试消费者通过；首轮完整记录仍为132通过/1失败/1跳过，未再次运行全套134。最终聚合覆盖、实际命令/日志SHA和新旧UI测试程序SHA由build/pt21-r-coverage.json绑定，不声称首次全绿。

性能多维结算：响应/同步工作确认连接表两类根因并有同场景前后数据；内存/CPU仅有原生短时资源观察，没有新增缓存成本，不能得出长期预算；日志批处理/限额、节点映射和缓存为代码/资源门禁审视，不冒充日志压力或真实Core进程树测量。原夹具navigation_us重复同一路由，可能是no-op，明确排除切页速度结论；first_paint_ms起点在窗口构造之后，也不是冷启动。网络吞吐、真实Core/TUN/WG、多实例融合预算、干净机及72小时仍待正式资格。未为无测量收益的timer/缓存/线程改写增加风险。

### 0.1.8 最终公开发布结算（2026-12-04）

实际公开发布：[Banapig 0.1.8 · 性能优化预发布](https://github.com/downdone/banapig/releases/tag/v0.1.8)，UTC01:24:26（上海09:24:26）；Release ID468553700，prerelease=true、latest=false、release_qualified=false。main与不可变注释tag v0.1.8先原子推送，tag/source.zip/source.json/package-verification绑定提交`0a5f829fd5f8a19f992d461e497383277d914888`。后续仅文档结算，不移动tag或替换资产。

R脚本在首轮卸载失败处停止后，用同一test installer完成保留现场恢复，再用原始脚本在新目录完成全流程清洁复验；正式附件按原脚本剩余阶段继续（build-installer.ps1、package-source.ps1，pt21-final-attachments.log），未重编/覆盖已验便携负载。正式NSIS33,216,866 bytes；两份源码ZIP从当前冻结提交和锁定Core提交归档，隐私235文件零发现。R阶段记录明确manual continuation和首轮未定位原因，不伪造一轮完整集成或一次无失败安装。

15资产为14项canonical附件加性能JSON。上传草稿后先核对所有远端size/digest及下载字节/ZIP CRC/源码Git注释，再公开；公开后另一个新目录重新下载全部15项，再核对SHA256、大小、6份侧车、ZIP CRC、源码注释及tag。发布输入预检对完整14项返回无需重编；GitHub Release API按ID读取草稿（tag端点对草稿404），没有因此重复上传或覆盖。最终计划与核验分别为build/pt21-release-assets.json、pt21-publication.json，发布后下载日志pt21-published-download.log，完整验证脚本pt21-verify-remote.py。

便携ZIP与主程序摘要沿本节前述`1c97aea7…e7c4e42`及`49d1136a…4359bcc`不变；完整值在package-verification、ZIP侧车与公开资产元数据。旧v0.1.7仍指向dea63073f8b0ceb12252d549c59442b96573bbd2，旧M20 ZIP复算仍为85ea6d9ccedba95a08424158102649989a5e0f3f55c36f80d8f561b36a810223。build源码/源码归档/远端附件均不包含无关setup.inf/setup.rpt、工作站配置或真实订阅。

默认覆盖最终133通过/1 system_test_guard明确跳过；首轮132通过/1失败/1跳过及33个重建程序消费者复验保留，不把聚合结论写成首次全绿。当前只检查到旧0.1.7的Release事件运行，未观察到本次对应GitHub run，不能声称远端事件已验；按用户平台政策使用本机Windows检查发布，不等待PR、跨平台或云端批准。真实性限制还包括首轮隔离卸载原因未定位、真实系统接管/WG、干净Win10/11、真实受管在线升级、签名、完整第三方对应源码及72小时/固定资源预算；这些不由包结构、短时采样和清洁复验补齐。

补充资格边界：安装“运行中拒绝”段只检查隔离instance锁及安装/卸载退出码；其既有running.json中500节点资格夹具报告不完整、0个采样，不能把该过程计为15秒性能采样、Core就绪或500节点资格通过。真实子进程归属/拒绝另由managed_install_tests等反例守护，本轮有效性能数据只使用前述成功完成的模型/原生GUI夹具。正式资源夹具与真实系统资格仍需修复/补证。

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
