# ADR0095：英文源文本与Qt国际化

日期：2026-12-06。状态：接受，完整迁移进行中；跟踪I18N35。

## 范围与执行修订：按用途处理（2026-12-07）

本节接替下文“按类别批量收口”和“完整迁移的源绑定合同”中按模块统一迁移所有自有错误、所有错误均实时重译的宽泛表述；已有安全、协议、草稿和生命周期约束继续有效。中文源码扫描只是发现工具，不代表翻译清单，不能据候选数直接推算批次或完成日期。

| 用途 | 处理规则 | 判定依据 |
|---|---|---|
| 用户操作界面 | 英文源加Qt翻译，包含标题/动作/表单/空态/tooltip/无障碍名称/搜索词 | 实际控件及呈现角色的消费者；所在目录不能代替用途判定 |
| 用户可见的业务摘要 | 翻译结果、阻断原因及恢复动作；只对仍在显示且需随语言更新的内容保留源 | 沿Result/状态到页面、弹窗、状态栏或通知的实际调用链 |
| 内部及技术诊断 | 自有日志、断言、开发/测量诊断和技术详情直接使用英文，不新增翻译键或动态绑定 | 不承担用户决策和恢复说明；即使详情可展开，也不等于普通业务文案。外部原因保持受控原文 |
| 用户数据及稳定协议 | 保留配置键、错误码、路径、名称、匹配值和外部内容，不翻译 | 行为/持久/管道消费者；既有中文稳定值先单独明确兼容方式，禁止直接英文替换 |

注释不进入国际化清理，必要的中文解释与CONTRACT按工程原则保留。混合字符串先拆清摘要与技术原因，不能将有用的恢复提示降为英文详情以规避翻译。状态判断使用稳定代码；不得对已显示文字反向查表或改变隐私/截断边界。

### 复用与收敛

保留已验证的Qt资源、语言偏好、规则代码分离、源传播和界面刷新机制。普通新界面可用tr()/QCoreApplication::translate；既有UiText/TranslationScope继续承担LanguageChange刷新，不为统一写法大面积互换。tr()只返回当前语言的文字，已有控件仍需现成的重译入口。LocalizedText仅用于需要跨异步/缓存并在显示期重译的摘要，不要求每个Result拥有源。

此前已迁移的技术原因可暂留现有翻译，不为清理这些键另起全面回滚或逐条重验；修改所属模块时再按用途收敛，不恢复中文技术源。新增范围停止把ZIP/PE/哈希等技术原因一律接入动态翻译，不新增通用框架、全局扫描绑定或逐字符串任务。

### 实施包与验证

当前I18N35按六个工作包执行；工作包不是固定提交数，不能再按每二三十条文案切片：

1. **用途归类**：对现有候选按调用点/同类消费者批量判定四类；分开报告未分类、待翻译、待英文化与保留项，跨文件同文案合并审译但保留Qt上下文。仅歧义/混合用途保留必要定位依据，不新建逐条流程文档；未分类不得算翻译欠债或完成。
2. **纯文本批量迁移**：内部诊断直接英文；普通UI/业务摘要统一英文词表、一次提取TS、一次审译校验。以同一共享机制及相关业务域作为冻结边界，含文字行为判断/序列化的内容排除机械替换，转入下一包。
3. **动态界面与行为分离**：只处理实际剩余的语言刷新缺口、稳定代码分离及跨层摘要消费者；复用绑定模板，不重新设计已验界面，不将内部历史日志实时重译。
4. **集中效果验收**：从真实程序集中覆盖主窗口、设置、表单/任务窗、菜单/托盘、错误恢复；中英及系统语言、窄窗/大字选择有影响的代表场景。发现共享缺陷按共享组件修复，不复制逐页方案。
5. **集成冻结**：对最终候选运行一次Windows默认集成；首次失败保留，修复只复测影响面。分类、翻译资源及默认/手选语言检查一起收口。
6. **便携预览**：按既有P级分发流程验证QM资源、manifest/摘要、包内隔离启动和入口冒烟；不自动升级为安装包或新公开版本发布。

验证深度唯一归[Codex工作流](../development/codex-workflow.md)。纯文案不重复真实内核回退、OS事务和所有布局用例；动态绑定/业务判断变更才补相应生命周期或回退反例。每个冻结工作批统一构建/定向验证/结算，不为每条文字新写镜像测试、重复截图或多轮报告。

完成标准是：实际用户界面的内置文字和必要业务摘要可按语言正确呈现；自有内部诊断使用英文；保留数据有用途依据；切换语言不改业务/草稿且资源同包可用。源码汉字数量不必为零，词库增加或候选减少本身不证明交付。速度按完成的消费者/业务域、构建测试实际耗时及返工记录评估；用途归类完成前不沿用此前55–60批或25–35批的推算。

## 按类别批量收口（2026-12-07）

逐窗口拆片使通用问题反复暴露，单条文案与单个窗口不再作为实施/提交/完整回归单位。当前数量只由项目状态与check_translations报告维护；源码中文候选、实际待迁移显示内容、动态行为覆盖和分发资格分别结算。

| 阶段 | 批量收口方法 |
|---|---|
| 定义 | 按owner分组统计候选、文件数与跨文件重复，建立全量队列；先核对非显示内容及跨层错误源，再按类别迁移。完成判据同时覆盖英文源、动态重译、业务不变和同包资源 |
| 选型 | 复用现有Python检查器、Qt TS/QM、LocalizedText/Result、UiText/TranslationScope和原生Qt夹具；不新增运行时翻译框架或通用字符串反查表 |
| 架构 | 先解决Controller通用回执的源传播契约，再批量接入命令与消费者；底层Result错误与UI状态投影分别迁移。真实外部错误原文只作受控技术原因，自有摘要/动作拥有英文源 |
| 模块 | 扫描/分类归check_translations；源文本归原模块；不按轮次新建文档或逐页创建工具。共享renderer/模型变化按全部消费者验收 |
| 协议 | 报告schema=1，仅含分类/相对路径/数量，候选不等于UI任务。字符字面量与C++原始字符串必须正确识别。进程内错误源、持久错误快照、服务稳定错误码与安全参数需逐一明确，不能序列化翻译对象或静默修改既有管道 |
| 接口 | --report输出可重算JSON，--inventory保留hash清单，--self-test覆盖字符引号/带引号原始字符串/注释及分类口径。基线仅按真实减少收紧；旧扫描漏项修正须核对该源文件与已提交原文一致并记录差异 |
| 安全 | 不批量翻译用户名称、YAML、协议键或匹配数据；先把行为判断从显示文字改为稳定值。有证据才登记非显示项，不按目录整片豁免；原错误脱敏/截断不能因重译失效 |

执行顺序：口径与非显示审计→通用错误/回执源传播→底层/服务批量源迁移→共用UI组件与模型→MainWindow各业务域的动态投影→完整语言往返/截图矩阵→冻结一次Windows集成及便携同包验收。UI静态属性使用同一绑定模板，动态状态保持唯一renderer与稳定事实；采用经审阅的术语映射生成迁移补丁，再核对上下文，禁止机械替换用户数据。

每批只围绕共享机制或完整业务域：先确定受影响文件、消费者与既有守护用例，批内统一提取TS/审译/增量构建；已有测试补必要边界，不逐文案写镜像测试。UI按布局/交互类型复用语言/草稿/选中/0额外请求断言并生成实际容器截图，统一审视本批变化。定向失败只复验其影响面，最终候选冻结后才执行一次默认集成；不为每个文件重复全量构建/全回归。

在途提供者定义窗口的原生审视发现：FormLayout消耗剩余垂直空间，使字段与紧邻选项分离。沿现有任务表单约定，由父VBox在内容与footer间显式持有剩余空间，字段/选项/错误保持连续；新增真实相邻间距断言，不改共享FormLayout的HFW合同。该布局反例进入本批收尾，不扩展为另一轮全页面重做。

## 通用回执源传播（2026-12-07，实施中）

| 阶段 | 本批契约 |
|---|---|
| 定义 | 直接拒绝、无写入成功与finish完成共用一个出口，已拥有源的错误/通知不得在QString广播处丢源；既有操作归属、背景操作静默和旧信号观测保持 |
| 选型 | 复用Result的不可变Message，增加notice工厂与messageText；Qt typed operationReceipt(Result,OperationId)承载进程内快照，operationFinished仍兼容原bool/QString/ID |
| 架构 | Controller唯一reportOperation出口经OperationReceipts先脱敏/裁剪元数据，再按typed/旧通知发布。UI只消费快照并缓存源；不新增Controller getter/全局最新回执/反向文字查表，也不扩大Controller项目头依赖闭包 |
| 模块 | Result拥有失败/成功源与被改写后的字面回退；app/OperationReceipts独立文件拥有FIFO与广播，Controller现有report/refuse辅助方法只调用已装配的publisher；OperationClaim的typed入口复用原归属/生命周期检查。DNS/运行参数/提供者维护先验证全链路，其余消费者按类别接入 |
| 协议 | typed Result仅保留可见消息及已登记code、bool cancelled，清除业务payload；成功源绑定data.notice，失败源绑定error。默认成功/取消提示使用英文源。每条先typed、后旧通知，FIFO阻止同步重入交错；typed先到使旧观察者触发下一命令前界面已处理本次源回执。每轮至多32条后排队继续；任一通知若销毁owner则停止该对及剩余通知，捕获ID与不可变快照不得换成下一操作数据。finish在通知前冻结并释放本次background标记，回调开始下一操作时不被旧finish覆盖；通知后确认owner仍活着。所有旧直接发射显式保持原Unspecified或传入ID，不能顺手改变归属 |
| 接口 | Result::notice(QString或LocalizedText)、Result::messageText；operationReceipt(const Result&,OperationId)与OperationClaim::onFinished(Result,ID)。private reportOperation接收Result及可选ID，refuseOperation接收Result；仅通过constructor装配的std::function(Result,ID)调用独立dispatcher，局部拷贝publisher守护同步销毁，不引入实现头闭包或新公共命令 |
| 安全 | 脱敏改写error或notice后源自动失效，切语言不得还原；不把源对象或任意Result.data写进JSON/日志/服务管道。广播剥离业务payload，caption刷新不得重启保存/下载/取消；测试覆盖私密值脱敏、元数据边界、typed/旧通知一次性及匹配、排队值拷贝、FIFO重入/销毁、源往返和实际失败草稿保留 |

本批统一全部Controller结果出口，但不把尚为中文字面值的命令错误标成已翻译，也不宣称AppState/持久历史及所有界面已支持动态重译。旧通知在全部消费者迁移并验证后才可另行退役。

## 完整迁移的源绑定合同（2026-12-06）

| 阶段 | 决策与可观察结果 |
|---|---|
| 定义 | 所有内置显示文本采用英文源键；已有错误和异步结果在切换语言后可重绘，输入、选择、版本、操作代次不变。地区识别别名等外部匹配数据保留多语言，不作为显示文本翻译 |
| 选型 | 复用Qt TS/QM和QTranslator；引入QtCore纯值LocalizedText保存源键及按值参数，不扫描/反向匹配已显示字符串，不调用网络翻译。现有TranslationScope继续承担组合级刷新 |
| 架构 | domain拥有不可变文本值，Translation发出语言完成信号；ui/UiText唯一拥有显式呈现属性绑定。引擎仅传递文本值/稳定错误码，不依赖Widgets；语言事件不得调用业务命令 |
| 模块 | domain/LocalizedText独立文件，ui/UiText独立文件；先以QtCore值测试和仅链接Widgets的属性替身验证生命周期，再迁移消费者。每个目标/属性只保留最新绑定，不叠加历史回调 |
| 协议 | 文本上下文/英文源及格式参数仅为进程内值，参数含用户数据时保持原文。持久JSON/YAML及服务协议不写入本地化文本；地区别名与稳定状态字段分离。已有Result/状态的兼容迁移逐片记录 |
| 接口 | localized(context,source).arg(原文或嵌套文本).render()；UiText::set(target,presentationProperty,value)原位替换绑定，目标销毁自动取消。禁止绑定编辑器正文和combo当前值；模型只更新呈现角色，不reset |
| 安全 | 参数按值持有，禁止捕获临时QStringView/对象指针；绑定不存档、不记录参数、不改变脱敏边界；协议码和错误分类不得经过翻译。验收源键/参数保留、往返重译、重绑定覆盖、目标销毁及零输入变更 |

该补充机制及其消费者在验证前仍为进行中，不能由设计表推定全量迁移完成。

内核管理迁移：复用LocalizedText/UiText与TranslationScope，预检和官方检查回执只存源参数，不因locale重复下载或重新预检。coreVersionRows负责按当前语言投影只读历史，CoreUpdateDialog重译更新既有单元格/表头而不调用rebuildHistory，不改路径、预检token、选中身份或待提交状态。标题/维护菜单/动作/详情同源绑定，Controller仍唯一拥有候选及清理。守护已有Core失败/取消/切换集成，并增加双语选中/输入/token可用性及零额外请求/模型reset反例；截图与行为分别结算。

告警迁移：FeedbackSync继续唯一拥有恢复目标/级别投影，AlarmPresentation在原title/explanation快照之外保存对应LocalizedText；原文构造仍用于外部原因或测试，不反向推断。AlarmDialog绑定标题、解释和动作源，技术原因保持显式输入原文；语言事件不重新分类、不读Controller、不复制恢复逻辑、不发送恢复命令。状态栏与任务宿主继续消费同一投影及编辑器windowTitle信号。单元测试固定语言及断言中英投影/目标不变，真实弹窗验证源文字往返、技术原文保留及零恢复点击；其他后台错误逐片迁移，不能用翻译告警壳冒充技术原因已迁移。

标准按钮的自定义名称仍由TaskFooter拥有，setActionText增加LocalizedText重载；在Qt处理LanguageChange重置标准文字之后渲染保留源，不用通用绑定与Qt争夺同一按钮。原QString重载按原文保留，现有消费者兼容。告警Done/完成往返单独断言，不能被标准Close/关闭覆盖。

日志页迁移：仅本页控件、菜单、筛选显示名、空态和动作源参与重译。filter的all/debug/info/warning/error数据保持，使用QSignalBlocker更新标签；原始脱敏日志行、document、文本选择、滚动、暂停快照、换行及调试采集代次保持。TranslationScope只重绘空态和浮动动作几何，禁止refresh/rebuildView/applyStream/clear/setActive或重启采集timer。默认QAction拥有导出工具按钮文字，避免两处渲染；语言切换不能触发toggled/triggered/level变化或新增日志订阅。新增正在暂停/选择/过滤情况下语言往返反例，并复验日志命令/清空/暂停集成及原生截图；后台原始日志不通过逆向匹配重译。

托盘迁移：静态动作/菜单标题按LocalizedText绑定，用户配置/组/成员名不翻译，模式提交仍取rule/global/direct。分离updateState的副作用和refreshPresentation纯呈现，语言通知只更新tooltip、现有状态头和当前组延迟文字，不调用rebuildMenu/cancelTrayTests或重启groupDwell；菜单和当前QAction身份、选中/自动测试偏好与请求代次保持。通知气泡只在原事件发生时按当前语言生成，不因locale重放；coreStateText/proxyStateText按枚举返回本地化文本，不参与逻辑分支。验收打开组菜单/缓存结果时切语言无新请求或取消、活跃action与成员勾选不变、英文根菜单/延迟和tooltip；保留现有接管与路由闸门，不混入行为重设计。

英文大字截图发现布局反例：纵向TaskColumns仍沿用横向1:1伸展槽，产生分区间空白；父级测量只消费当前方向，不能提前按拟分配宽度预算高度；换行标签的Qt最小高度仍可退回单行，导致高字阶下被压缩。修正共享容器而非备份专用尺寸：TaskColumns显式heightForWidth按拟宽度计算同一断点下横向max/纵向sum高度，纵向槽不伸展；FormLayout标签按实际轴宽保护文字高度，变化后使父布局失效。增加真实备份任务中英/大字/窄宽标签高度、祖先视口和分区间距断言，等待布局稳定后再截图。原source-binding-native的remote-plan-en-dark/local-plan-en不作为视觉通过资格；全量行为通过不能替代新几何反例。

原生反例继续表明独立TaskDialog只在首次show测量，语言/字阶变化后旧窗口高度不能容纳新自然高度。有限Form/Selection/Message任务收到LanguageChange/FontChange后合并一次重新测量，只在内容放不下时增加高度，受现行屏幕预算约束；若当前宽度在可用屏幕内仍放不下，可增加至该任务既定maximumWidth以触发双栏。不得因一般LayoutRequest或用户主动resize不断回弹窗口尺寸；原首版LayoutRequest触发器已被外观回归反例纠正。嵌入任务由已有宿主负责，列表/文本任务不把全部数据变成窗口高度，不收缩用户已扩大窗口，不调用业务刷新。用真实备份任务验证所有可见标签与输入位于祖先视口，不能以文字不重叠替代整体可见。

后台Result可能在语言切换时生成呈现快照，因此安装后的QTranslator实例保持只读。先在独立candidate加载固定资源，成功后经Qt的install/remove替换并释放旧实例；加载失败继续使用旧实例，禁止对已安装对象调用load。translation_tests以后台持续render和主线程100次中英替换守护此生命周期，不引入翻译工作线程或后台定时器。

Result在进程内附带可选Message（源值/创建时snapshot），原error字段保持兼容。errorMessage仅在error仍等于原snapshot时返回源值；包装/脱敏改写error后自动回退改写后的原文，禁止经重译恢复已被脱敏的数据。此元数据不进入Result.data或任何持久/服务格式。核心回归守护原三字段聚合构造和现有错误传播；translation_tests验证复制、切换及脱敏失效反例。

稳定事实补充：ProxyTableModel的IsGroup/DelayFailed角色与NodeRowModel转发角色拥有分组和失败外观，DisplayRole只呈现；语言刷新发dataChanged/headerDataChanged，不reset/重排身份。MihomoClient把本地计时器、网络TimeoutError与HTTP504记到Result.data.timeout，WebsiteResult.timedOut只消费该事实，不查错误字符串。WireGuardSession的本地服务/传输/认证/协议失败显式带recovery_target=service，其他失败为tunnel；Controller以service_issue传入LinkInputs/LinkState/TunnelDetail，首页和运行页只消费布尔恢复目的地。此为进程内字段，未改变权限、服务协议或路由闸门。

Geo检查进程内数据使用scope=active/default、policy_code=none/automatic/manual/unreadable与custom_source布尔值；用户来源和历史记录按原值保留。GeoDataDialog缓存最后Result，重译只改原单元格/表头/提示，不再次检查或重置选中行。LocalBackupDialog同样将reason/valid保留为角色值，在原行上重译。备份计划、FormLayout、TaskSection、SettingsDisclosure复用源绑定，locale事件禁止loadSaved/submit/备份命令；周期、凭据、路径、展开和确认草稿保持。地区多语别名归编译资源region-aliases.tsv，匹配与缓存保存英文名称/稳定代码，返回时翻译Regions显示名，避免缓存旧语言。对应守护为ui_model_tests、website_tests、wireguard_profile_tests、geo_tests、backup_tests及原生截图；未验证前不结算通过。

| 阶段 | 决策 |
|---|---|
| 定义 | 首批English/简体中文，默认system；中文系统选zh_CN，其他语言回退en；偏好可覆盖。规则类型显示本地化说明，协议代码永不翻译 |
| 选型 | Qt6 QTranslator/QLocale、Linguist TS→QM，翻译编入资源，不增加网络翻译服务或运行依赖 |
| 架构 | common只拥有QtCore语言解析/翻译生命周期；main在创建界面前加载已保存偏好；Controller只保存稳定语言代码；UI响应LanguageChange |
| 模块 | Translation单一translator owner；Settings语言项复用即时偏好事务；规则共享RuleDraft词汇表同时供Builder/Delegate使用 |
| 协议 | Settings增加language=system/en/zh_CN，缺失默认system，未知值读取回退system且写命令拒绝；JSON键、路由、objectName、规则代码、用户节点/配置名称不翻译 |
| 接口 | 英文显示文本通过Qt上下文翻译，中文只进TS；%1/%n等占位符保持一致。规则Combo显示label但itemData保存代码，提交禁止currentText |
| 安全 | 禁止以本地化显示字符串控制业务分支；先改稳定状态码再迁移有关错误。翻译不能改变快照、权限、隐私、配置或恢复行为；不清空语言切换前草稿 |

初查3521个独立中文字符串，含内部比较和搜索键，不以全部字符串都套tr视为完成。分层清单必须区分展示、协议/用户数据、内部判断、注释和测试；显示覆盖、英文源校验及TS占位符校验为门禁。部分迁移期间保持进行中，未迁移、动态刷新或运行包语言资源未验不得宣称全局支持完成。

规则扩展：使用锁定Mihomo已支持的PROCESS-NAME-REGEX/PROCESS-PATH-REGEX及PROCESS-NAME-WILDCARD/PROCESS-PATH-WILDCARD；精确/通配/正则分开显示，示例随类型更新。regexp2为内核权威，Qt正则不能冒充其完整兼容校验；规则总数/长度/逗号字段限制保持，最终内核校验失败保留草稿。

规则编辑器的动态刷新采用原控件就地重译：窗口/表头/按钮/范围/占位符更新，范围选择、搜索、规则内容及表格编辑器不重建。来源状态保留独立英文源键，不由中文显示值反推；用户命名与原始规则内容保持原文。该策略先在规则工作区验证，再推广至其他容器。

导航切片：ViewIds与Route只翻译显示名，整数ID和routeKey不变；主窗口LanguageChange只刷新导航/标题及工作区观测投影，不执行navigate、不重建页面、不改变当前路由/选中/折叠/运行状态。工作区分段保留英文源名，状态文字由原结构化状态重新派生；不根据已显示语言反向解析。

状态切片：共享StatusSentence按同一结构化事实生成本地化展示，语义色仍为稳定标识符，用户配置名保持原文；LinkHelpers仅迁移tooltip。服务恢复目标现已由稳定service_issue/recovery_target字段提供，不再检查显示错误文字。

标准按钮切片：对照本机锁定Qt6.10.2的Qt翻译上下文，为常用Qt标准按钮和详情入口维护应用自己的中英文短词；英文同样安装明确的标准词翻译，不能只移除中文后假设平台默认就是英文。两份应用目录均编入资源；其他Qt控件、原生系统对话框语言与完整发行资源仍需另验，不以少量按钮通过推断全部覆盖。

设置迁移切片（七阶段补充）：目标是同一设置目录、字段草稿和搜索查询在切换语言后就地重译；选择Qt LanguageChange加合并的排队回调，不复制控件或反向识别显示文字。common/TranslationScope仅拥有QObject生命周期与重译回调，UI容器登记其控件及元数据更新，搜索最后按当前元数据重建索引；不新增持久协议或Controller命令。接口bind(target,callback)仅在语言事件后按登记顺序调用存活目标，目标/owner销毁后停止；QtCore测试替身守护合并、顺序及销毁。组合框只改itemText并阻断信号，不改itemData/选中值；行布局和图标按控件ID/显式属性，不按本地化标题判断。重译禁止网络观察、OS写入、重建编辑器和清空查询。验收涵盖中英文、连续切换、查询和未提交地址保留、零平台写入及原生窄窗。

语言长度预算：有限选项组合框使用内容测量，不能沿用首次中文的尺寸缓存；导航在原窄/宽阈值内增加当前字阶下的最长标签预算，仍由全局SidebarWidth封顶，折叠行为不变。分段状态灯必须与文字分离，原生截图审视英文与120%窄窗，不以无水平滚动条冒充无裁切。

运行参数窗口切片：沿用TranslationScope重译表单标签、有限选项及确认动作；端口、内核路径、日志/IPv6/延迟itemData和初始快照保持。保存失败分离原始reason与本地化包装，过期冲突从稳定快照重新判断；语言变更不得清空失败、重置草稿或触发提交。公共丢弃确认改英文源/中文TS，不改变确认/取消的损失语义。

代理排除切片：只翻译编辑器、默认/保存/丢弃动作、过期提示及normalizeProxyBypass的三个纯校验错误；分号归一化、64项/2048字符界限、expected快照与原恢复事务不变。切换语言不调用observedSettingsChanged，不重置saved_或正文；可重新计算同一输入的局部校验文案，平台/Controller原始失败保留，不从译文反推错误类型。

快捷键切片：动作目录保留append-only ID/顺序与英文titleSource，本地化标题按ID查询，不缓存首次语言。输入始终使用PortableText/稳定动作ID；重译不能调用录制start/stop或注册命令。录制按钮从原capture token推导文字，当前录制与未保存组合键保持；解析器只翻译纯错误文本，不改修饰键规范、F12保留或冲突判断。正常、录制中、输入错误、外部冲突/保存失败与零新增注册分别验证。

快捷键原生复核补充：录制按钮按Record/Cancel两态字体预算取较宽值，组合输入行同步自然宽度。SettingRow的标签允许按词换行，不能让长译文的整行最小宽度挤出右侧编辑控件；使用同一共享renderer和自然行高，不为英文缩字号或隐藏动作。

TUN参数切片：参数标签/枚举显示/单位/校验和动作就地重译，保持stack代码、MTU数值、路由原文、启用意图与初始快照；后端权限/恢复语义不变。网络接口只读查看器保留最后Result及行状态bool，重译只改表头/状态/提示，不重新查询本机、不清空选中行。语言切换不得调用inspect/reloadDraft/updateTunSettings。

任务外壳标题切片：编辑器拥有重译后的windowTitle，TaskWorkspace通过该信号更新已挂载条目/Tab/当前标题；独立根任务同步外壳与context标题，子任务不覆盖根上下文。只更新呈现，不调用configure/select/mount、不触发requested，不销毁或替换草稿；信号以workspace为生命周期owner，并检查当前editor身份，旧实例迟到信号不得覆盖新任务。验收真实设置编辑器中英往返、同实例/草稿/零平台写入，以及后台条目改名不切换当前任务。

TUN排版复核（用户截图纠正）：原生文字完整并不代表视觉通过，前片tun-en不能继续作为布局验收。根因是多行路由被当成普通FormLayout字段，其自然宽度触发整个表单WrapAllRows；独立双栏又放大左右高度差。短字段使用全局有界宽度，路由标签/输入在参数区独占连续块，不参与短表单断点预算；同一FormLayout继续拥有标签轴与窄窗回退，不降低字阶。服务区仅列当前scope且Result实际包含的技术事实，不用Unknown/Unconfirmed填充未返回字段；缺失不冒充成功，服务状态/修复/移除入口与安全闸门不变。验收中英、100/120%、明暗、已安装/未安装/读取失败，正常宽度标签与开关同排、路由块在其后、无裁切/多余滚动，重新审视实际截图。

TUN构图进一步收敛：服务摘要横跨顶部，真实技术事实使用次级文字自然换行的短摘要；参数卡内以TaskColumns分为基础与路由两组短表单，路由文本全宽置底。窄窗仅重排这两组，不改变控件实例、单位或草稿。取消服务/参数等分左右两大卡的布局，避免左侧长期空洞。

DNS及共享YAML表单切片：沿用Qt翻译/TranslationScope，不新增控件副本或持久字段。YamlFields仅标签按当前语言投影，key/kind/choices与patch协议保持；表单重译不得调用fill/pump/enqueue，不改变待同步changes、revision、原始YAML、凭据显隐或选中视图。复杂字段/超长只读提示由已有值与unsupported集合派生；引用选择器只改占位label，保留用户成员及选择。DNS查询保留最后Result，重译结果标题/状态不重发query或inspect，不改变domain/type/当前视图；保存失败原reason保留。纯解析错误及其他业务错误分批迁移，原错误不得反向匹配译文。接口/持久/安全沿ADR既有约束；验收中英往返、未同步失败草稿、复杂字段、秘密回显、引用选择、只读预览/查询结果与零平台写入，原生正常/窄窗截图另行审视。

节点/策略组目录切片：先迁移ProxyEditorDialog列表容器与其拥有的回执，不把尚未迁移的定义/导入/移除子任务计为完成。列表状态改为Unchanged/Edited/Removed稳定枚举，颜色与删改控制不得依赖中文状态文本；Delegate按当前语言投影并为状态文字测量自然宽度。重译只改标题/标签/菜单/空态/当前回执和可访问描述，不调用refresh/loadEntries，不清空model/搜索/选中/滚动，不改变draft/saved/expected或Controller命令。加载失败保留原reason；列表内回执由呈现回调保留参数，就地重译不从已有显示文字反推。复用TranslationScope与TaskFooter，无持久协议、路由及权限变化；验收双语、搜索选中/模型身份/滚动保留、Edited/Removed状态、重置计数、保存失败及零平台写入，并审视真实中英/窄窗截图。子任务独立容器及其动态状态迁移另片完成。

定义编辑子任务设计：将现有内嵌布局抽为独立ProxyDefinitionDialog（ui），输入ProxyDefinitionDraft仅包含kind/稳定名称/YAML/已存在名称/成员/Provider列表；通过current与stage回调与目录集成，组件不依赖Controller、不保存配置。保留原name/YAML一致性、重复/空白/64KiB限制、sourceCurrent检查和DialogDraftGuard；stage仅回交显式名称/YAML，本地父草稿继续由目录拥有。复用YamlFormEditor/ContextNote/TaskFooter，字段与错误枚举就地重译，不复制校验或恢复状态。先用current=false/true与stage计数替身验证；再复验目录真实入口、失败保留、取消和原生中英/窄窗。无持久/网络/权限协议变化；凭据仅在原编辑器内，中文帮助按钮文字由ContextNote自己的renderer重译。

链接导入/移除切片：NodeLinksEditor用稳定Hint状态与已缓存result/reason重译，语言事件只改标签、表头与提示，不清空输入/定义/选中行，不改变revision、不发changed、不调用preview。NodeLinksImportDialog接收唯一共享editor与current/available/stage回调，目录继续拥有before/版本和最终草稿，组件不依赖Controller；父目录将stateChanged接入可用性刷新。ProxyRemovalDialog只消费显式对象名/是否裁剪自身拨号覆盖、异步Result及current/available/stage，按稳定kind重绘引用行，重译保留选中/滚动、不重查引用。两个任务独立文件替代原内嵌布局，无新增路由/持久/网络协议。检查中/失败/迟到/改输入/过期/忙/取消分别守护；stage前再次检查current和available，链接凭据不进入预览/日志，64KiB/100条引用等原预算保持。测试替身用可切换current/available和stage计数；再跑真实目录入口与共享链接导入集成，截图覆盖英语/中文、明暗和全局最小宽度。解析器原始业务错误另片迁移，不以静态文案覆盖完成代替全部错误双语。

导入原生排版补充：共享NodeLinksEditor默认保持原紧凑入口的预览上限，独立任务显式useTaskPresentation让预览表占据剩余高度，防止多个受限控件把富余空间分散为大间距。输入仍有界，字段/解析逻辑不复制；复验紧凑导入布局原测试及独立任务最小宽度截图。

网站测试迁移：WebsiteTestsPage按原始WebsiteResult状态、当前节点与目标定义就地重译，不调用updateNodes/rebuildCards/selectNode/start/cancel；DIRECT选项只setItemText并阻断信号。卡片可访问名使用target.name，禁止从已翻译按钮截取；详情缓存打开时target/result/node事实，以呈现函数重译，后续测试不能改变快照。WebsiteTargetsDialog仅更新标题/表头/动作/当前校验提示，保持编辑中的model、行身份、选择与未保存输入；新建名称作为用户数据只在创建时生成。校验错误保留LocalizedText来源，不因语言重跑保存或请求。沿用现有模块/协议/草稿保护，无新增持久字段及网络调用；验收语言往返的请求计数、快照冻结、草稿及模型保留和原生布局。

设置搜索归属修正：目录元数据是面包屑唯一来源，手工anchor只补充关键词和缺失入口，不再重复添加同一控件。addAnchor从当前SettingsGroup与settingSearchName组合标题；没有行元数据的动作仅接收短名称，组本身不重复自己的标题。既有自动条目保留实际anchor及顺序，合并同anchor关键词；不从旧译文拆解路径。语言刷新沿原有队列重建只读目录，查询/草稿/实际路由保持；测试实际分组标题、唯一目标、双语往返与零平台写入。

原生反例补充：ActionRow原先未定义settingSearchName，设置搜索只依赖手工条目；由ActionRow构造/setTitle同步唯一元数据，resetCatalog直接取目录所有行，手工补充同anchor合并。网站结果快照打开后，网格同排相邻卡片被拉到快照高度导致内部空间分散；卡片顶部对齐，保留独立自然高度，行仍由最长内容预算。测试只看模型不够，重新审视实际可见卡片/详情。

连接目录迁移设计：ActivityTableModel只通知现有索引的呈现role和表头变化，禁止reset/setRows及修改稳定ID/数值排序role；源快照不变。ProxyConnectionsPage从refresh拆出纯refreshPresentation，locale只更新动作/统计/空态/当前状态，不消费返回书签、不改暂停、采样或source/filter模型。ConnectionOptions只重译选项/列名，保持检查值、列序/宽度、过滤表达式、debounce和未保存偏好，不调用changed/applySearch/defaults/fitDefault；错误保留LocalizedText并只刷新反馈。详情抽屉独立后片迁移，不将目录完成当作详情已迁移。验收暂停快照中英、QPersistentModelIndex/选中ID/过滤/列配置及timer保持、0操作/HTTP/平台写入，正常和窄窗截图。复用既有Qt资源、UiText/TranslationScope与状态枚举，无新增存储协议或依赖。

连接详情切片：DetailsDrawer增加LocalizedText标题/分区/键值标签重载，原QString入口先覆盖为literal以免共用抽屉沿用上次绑定；连接Inspector仅保留打开时row/profile/version，不重建字段。字段标签、复制动作及结果、菜单候选名保留源；候选type/payload/target原协议不变，语言不重新生成或发出rule intent。反馈保留LocalizedText，原始失败不反推。snapshot状态从原row枚举重译，不更新实时值；复制始终为完整原值。语言只updateContext并刷新已有标签，不重读连接、不关闭抽屉、不重选组；验收字段/菜单/快照/复制及上下文失效中英往返。

详情原生审视补充：英文Destination IP / Port自然宽度挤占值列并裁切IPv6；共享DetailsDrawer键轴固定为既有DrawerLabelMinWidth并允许标签换行，值列保留伸展。并非仅给连接页缩字号；复验其他抽屉布局及中英窄窗。

候选版本比较切片：VersionChanges瞬时report的label改为固定英文源字符串（Static nodes/Policy groups/Provider snapshots/Rules/Core options），不增加schema字段、持久化或按译文判断；UI仅对该封闭集合投影本地化，不翻译用户名称。ProfileChangesDialog缓存report及Result源错误，locale只更新现有表头/类别/当前详情/回执，不inspect/reload/reset，保留选中和滚动。confirmProfileVersion增加LocalizedText入口，兼容QString原文；确认目标版本和快照不因重译改变，确认/取消不额外提交。七阶段沿ADR0095既有源绑定方案，无新权限或持久协议；验收差异预算/敏感值、异步比较后中英、选中及0额外比较/激活，截图独立审视。

出口诊断切片七阶段：定义为在保持显式测试与原始事实的前提下重译出口/服务/证据窗口；选型沿用LocalizedText，不从已有evidence或错误译文逆向查源；app/OutboundDiagnostics拥有本轮错误及服务evidence的进程内sidecar，JSON只保留现有兼容快照，不增加持久或网络字段；ServiceDiagnostics分类函数增加可选源值输出，分类判断与HTTP预算不变；ui/OutboundDialog缓存每项返回的源值并分离结果合并和纯呈现，locale不merge/clear/retest/cancel；原始地址、地区与返回链不翻译。只读证据保存打开时事实及当时源值，语言仅改变正文，不读后续结果。接口新增errorMessage/serviceEvidence，sidecar实现隐藏在cpp避免扩散Controller包含闭包；取消销毁同轮sidecar，迟到token继续拒绝。安全继续原脱敏/512字符限额，裁切后的文本源失效回退literal，禁止重译还原未裁切秘密。验收保留路线/页签/选中/滚动/请求数、重测保留其他服务、取消/迟到及原生双语截图；无宿主链路写入。

任务宿主补齐：ViewIds新增titleMessage，title仍为其render兼容入口，唯一维护路由标题源。TaskWorkspace.configure增加LocalizedText标题重载，QString按literal保留用户对象名；语言事件只渲染contextTitle并更新现有heading，不调用configure/activate/select/mount/requested或返回动作。编辑器windowTitleChanged继续拥有各自tab标题，不复制草稿；独立窗口根编辑器改标题时同步literal防止旧上下文回写。共用返回/待提交/容量提示与确认使用Qt源值。验收打开嵌套设置诊断切语言时主heading与tab一致、editor/tab/route身份保留、0根挂载/业务动作，原生宿主图重审。

工作区扩大回归暴露目录定义缺口：ActionRow统一搜索名称后，旧覆盖测试把所有可搜索条目误当普通事务字段。SettingsCatalog.fields明确仅普通设置行；Core管理/文件动作由既有稳定ID任务入口清单验证，普通字段不再混入动作。settingsEntry由动作工厂默认task，语言与普通choice创建者显式inline，目录不覆盖已有角色；测试分别检查普通字段全集与17个目录动作身份、可达及task标记，不用译名判断条目类型。搜索仍索引两类，不删除入口来绕过覆盖。

同一覆盖反例进一步纠正：ActionRow是renderer而非业务种类，语言/外观/字阶同样使用ActionRow却是即时偏好。角色由创建者显式赋值，不能按renderer一刀切。SettingsCatalog补齐外观/字阶普通偏好；测试遍历显式inline与task分别验覆盖，初版“语言缺行”失败保留。

目录覆盖继续定位到实际可访问名缺陷：LanguagePreferenceRow状态刷新调用ActionRow.setTitle后清掉先前组前缀。由ActionRow.setTitle保留已登记settingsDirectorySection，更新其自有title元数据并重新组合可访问名；不让单行状态刷新与页面目录渲染互相覆盖。既有完整前缀断言保留，不能删断言来放行。

Qt框架目录补齐七阶段：标准编辑菜单、文件选择器及Qt错误由官方Qt6.10.2 qtbase_zh_CN.ts离线lrelease，不逐条复制入产品词库。第三方目录放resources/i18n/qt6，固定原始SHA/版本/来源，保持上游原文（包含其既有未译回退）；自有catalog/debt门禁仅对自有目录，第三方单独检查完整性与许可，不计入自有迁移数量。官方translations/CMakeLists.txt的QT_LICENSE_ID=QT_COMMERCIAL_OR_BSD3及同版SDK SPDX记录明确BSD-3-Clause选项；保留Qt Company及贡献者署名、BSD文本，纳入包白名单。common/Translation拥有独立框架translator与产品translator，候选均先加载成功再替换，框架先安装、产品后安装保留标准按钮自有覆盖，English移除中文框架。仅从编译资源加载，不读取系统Qt路径或用户路径，不下载运行时字典。验收QtCore官方源查译往返、自有覆盖优先/原偏好/worker并发、Widgets标准编辑菜单及同包启动，禁止把目录资源存在等同UI验收。

节点链接业务错误切片：解析器Invalid与每行包装保存LocalizedText而非已渲染QString，Result沿既有完成回调原样传给NodeLinksEditor；编辑器保留源错误并在现有renderHint重译，不重新check/revision或提交。预览的忙/超限/退出三种Controller拒绝同样保留源值，其他import命令回执另片迁移。新生成的默认策略组使用固定英文Node selection，保留名同步，不依locale改变YAML；既有来源/节点名/用户中文名称不改写，导入既有组冲突仍由reserved实际名称控制。对该默认生成名的调整仅影响新建候选，不迁移持久快照。验收完整链接格式/原子批次/机密不回显、错误源往返、既有中文命名与新保留名碰撞、失败草稿/0新检查，固定Core导入回归及原生错误截图；网络/存储协议和预算不改。

配置与规则校验错误切片：CompatibilityError改携带完整Result，reject组装LocalizedText原因/建议/位置并保留原code/path/reason/suggestion快照字段；RuleDraft.check同样在Result保留源，ConfigBuilder传递该源时继续裁剪至原Builder元数据字段，不增加协议键。配置自有格式异常用FormatError源值，外部异常原因仍按原预算保留原文，不反向翻译。YAML定位按行列源参数，未识别路径占位改固定英文，不嵌入实际敏感字段名。仅改呈现值/进程内异常，校验顺序、预算、权限、生成候选、拒绝码/路径及机密边界不变；业务回执的通用源传播尚待后片，不以本片Result覆盖称全部Controller消息已动态。验收无Widgets的源错误往返、RuleDraft透传与原data、敏感输入不出错文，固定Core/规则/TUN定向回归。

领域编辑与权限校验切片：ProxyEdits/ProviderEdits/ConnectionViewPrefs/Validation/MrsSnapshot/TunPolicy/WireGuardConfig的自有拒绝原因统一保留英文源Result，行号包装嵌套LocalizedText；现有协议枚举、规则引用、名称、源YAML、预算与校验顺序保持。ProxyBypass既有英文Qt调用升级源Result，不增加第二套词库。TUN跨进程只传原有渲染错误，不持久或跨管道序列化翻译对象；服务客户端的通用错误源传播仍单独结算。流量账本的持久校验缓存另片处理，禁止将其当前QString强行反译。验收每个纯校验模块的失败Result中英往返、协议/输入不改和既有编辑/快照/权限回归，无宿主系统写入。

缓存校验补齐：TrafficLedger仅将私有parseError缓存改为完整Result，parseError()在cpp按当前语言渲染，rollover清除同一失败状态；序列化字节字段和公开返回类型不变。ConnectionViewPrefs保留公开parseError快照兼容，私有Result保存原源；valid()仅当公开字符串仍等于原快照时返回源，调用者改写后按字面返回，避免重译覆盖脱敏或自定义错误。两者常量均为Qt源键，禁止反查显示字符串。验收跨语言保留解析失败、字节/列格式不变、外部错误改写生效及rollover清除失败。

标准菜单唯一入口纠偏：WidgetStyle仍安装旧QtStandardText全中文translator，该实现与Translation的框架/产品资源并存，English移除新中文translator后会漏回旧中文。删除旧模块及安装调用，样式只拥有样式，Translation继续唯一拥有全部翻译生命周期；无新资源或词库。以真实WidgetStyle安装前后切换中英文、原生编辑菜单/标准按钮及原输入/选中不变证明无幽灵translator，不能只测未装样式的QLineEdit。

导入及下载表单切片：ImportDialog与共用DownloadPolicyEditor复用UiText标签/辅助属性及TranslationScope；组合框稳定data和当前项不变，重译项目名称时阻断信号，不触发下载偏好变更、来源切换或草稿清除。隐私显示按钮只在用户切换时改变echoMode，语言回调只重绘其现有状态。导入的pending/available/选中来源、三类输入及失败回执不重置；待提交提示可纯重算，通用QString业务回执仍按字面保留至统一源回执片。TaskFooter由其源接口拥有Cancel/Close状态，不与Qt LanguageChange竞争。协议链接标题/来源提示以原主机为不可翻译参数，系统文件选择在打开时取当前语言。沿用已批准FormLayout/任务容器与token，不新造布局或开关行为。验收三输入/私有地址遮罩/下载route及自定义字段/在途检查/待提交状态的中英往返、0操作及原生亮/暗大字窄窗。

导入英文原生审视补充：窄窗/120%下底部导入拒绝使用ElidedLabel截断了解决路径，不能只因text属性包含全文便验收。仅该本地反馈改普通PlainText/wordWrap QLabel，沿既有表单HFW/任务外壳分配高度；原输入/已提交回执语义不变，测试直接断言所需换行高度和按钮边界。

提供者编辑切片：ProviderPolicyDialog静态字段/维护快照/小时单位/标准动作使用UiText/TaskFooter源接口，快照参数在打开时冻结，重译不重新加载维护计划或提交；本地校验hint保留Result源，后续通用QString回执替换为字面源。ProviderDefinitionDialog复用FormLayout/ContextNote，行为与目标只更新既有项目caption并阻断信号，name/URL/格式/行为稳定data/引用选项/目标不变；纯validate可重算但不下载或暂存。ProviderPolicy校验返回源Result，已持久策略/尝试记录/时间字符串不加翻译字段，规则引用及校验预算不改。验收两个独立编辑器的中英草稿保留、源错误/名称冲突、0下载/保存/系统写入及原生英文暗色大字，既有提供者失败/恢复和工作流回归保持。列表ProvidersDialog的缓存投影随后独立迁移，不用重开编辑器代替重译。

### 底层Result源错误批次（2026-12-07）

复用既有Result/LocalizedText协议，不新增状态或持久字段。先迁移CoreDtos/CoreVersionProbe、AtomicFile与YamlFields/ProxyImpact/GeoData的自有拒绝摘要：每个owner保有自己的翻译context，英文源及原中文目录一一对应，行号等参数按字面传入。Qt/进程外部原始原因保持原文，不做反向匹配；文件预算、YAML限制、预检取消/超时和校验先后顺序不变。NodeDirectory目前只有QString错误，属于后续缓存协议批次，禁止仅在读出时翻译成快照冒充可重译。

验收复用现有Core DTO/版本预检、YAML表单、代理引用与Geo相关回归；补保存失败Result后中英往返的真实入口反例，包含文件超限、无效响应、YAML行号、原文保留和外部原始原因。纯后端源迁移不改变布局，不重新生成无关UI截图。


本批首次core_update_tests整项两次60秒超时：版本目录/预览宿主、预检取消和真实隔离内核回退等已通过，累计预算在停止态索引测试前耗尽。按实际守护范围拆成更新事务（原名）、历史版本和界面布局三项；全部槽显式且各出现一次，各项仍60秒，不删除用例或延长阈值。测试登记与分层同批更新，独立记录分组后结果；不能由部分已通过槽推断完整通过。


工作流回归同样按守护类别拆分：workflow_depth_tests保留事务/版本/回读/草稿生命周期，另列节点与偏好数据、设置搜索、字体导航表面、页面组合四组，共23个既有槽。各槽恰好出现一次，由check_test_wiring守护；原90秒预算不变，分组后仍失败则定位该组内具体场景，不以拆分直接宣告通过。ContextNote的布局守护转指页面组合组，事务合同保留原组。


### 内核候选存储与官方下载源批次（2026-12-07）

复用既有Result源协议，完整迁移CoreUpdate和OfficialCoreSource自有错误；PE/x64、目录/哈希、ZIP范围/CRC/解压预算、资产信任、预检和代次取消规则保持。下载检查的上下文前缀使用嵌套源原因，并复制原Result.data；取消仍带布尔cancelled，既有迟到回调不能再次完成。以独立fixture验证前缀/原因中英往返、原始参数不二次替换、元数据不变、语言切换0额外下载/取消；实际存储拒绝与归档/晚到/回退定向用例复用。仅Windows实跑，Unsupported分支只完成源迁移不声称其他平台验证。


### 范围收敛实施：技术诊断集中英文化（2026-12-07）

本批先覆盖Windows平台技术诊断与权限服务端、Unsupported适配器、隔离测量程序及安装恢复诊断。保留ProxyCoordinator的用户接管/恢复摘要、TunNative安装交互和快捷键恢复提示到业务摘要批次；ProfileStore/订阅用量状态等混合显示模块不按目录粗放替换。所选技术文案直接英文，不加Qt词条/LocalizedText；Qt上下文、用户数据、协议字段/错误码、算法、ACL/路由操作和序列化格式不改。服务返回error的内容是受控技术原因，调用方不得依赖其语言；界面的恢复动作/业务摘要由其既有投影负责。

脚本只在已列明的精确字符串映射上改源码token，不改注释、用户配置或外部数据；编译诊断直接英文、注释仍中文可读。冻结整批后统一构建，验证目录/隐私/边界和既有平台/服务隔离测试；不启动真实服务、系统代理或WireGuard。若用例断言技术中文，按新的英文技术契约更正断言，不改变失败条件或缩小原覆盖。


### 共用呈现及配置卡片收口（2026-12-07）

复用原控件和Qt翻译，收口窗口按钮/无障碍名称、状态形状、相对时间、品牌描述、表格无障碍名、节点/策略组弹层、提供者工具条与配置卡片/模型/订阅用量。编译断言直接英文，不加翻译；标点若属于可翻译句子纳入同一格式串。静态属性使用既有UiText，纯呈现函数当前语言渲染；ProfileRowModel在语言变更时只发显示dataChanged，卡片列表复用原syncCard且不reset或重建控件，不改编辑输入或发命令。工具条按既有布尔状态更新最新caption，不在语言回调调用sync业务入口；弹层保留查询、选中和失效筛选原始值。

配置卡片语言往返必须保留同一widget、选中、批量状态和重命名草稿，并隐藏订阅token；中英实际卡片截图和窗口工具提示验证代表性长文案。现有ui_components/subscription_cards/workspace_profiles守护原操作；语言行为反例补到已有相关用例，不新增逐文案测试。无视觉token/几何设计变化；发现翻译导致裁切时只修对应共享容器并审视原图。


共用呈现首轮原图反例：英文三列卡片中“Subscription · Review update / Update failed”挤占状态槽，关键结果被省略。卡片元数据在已有状态时只显示状态，静态类型仍由图标/无状态文字及详情表达；不改token或放宽卡宽。验收英文窄卡的待审/失败/运行状态完整可见，名称/来源等用户长文本仍可按既有策略省略。首轮行为通过不等于截图效果通过，修订后重出对应原图。


### 全局业务摘要与显示缓存（2026-12-07，实施前合同）

| 阶段 | 本批收敛 |
|---|---|
| 定义 | Controller的可操作业务摘要英文源/Qt翻译，回读/哈希/诊断/回退技术原因直接英文；开始提示、当前回执和页面缓存切语言只重绘，不重复命令、通知或定时器 |
| 选型 | 复用LocalizedText、Result.notice/messageText、UiText与既有反馈路由；不新增框架、Controller命令、getter或信号数量 |
| 架构 | private begin/beginPreferences接受只读LocalizedText；进程内operationStarted的payload由QString改为Result notice，ID与触发时机不改，唯一UI消费者及测试同批迁移。operationFinished兼容快照继续保留 |
| 模块 | Controller各owner拥有原文案与用途；FeedbackSync拥有带源的statusNoticeText重载；MainWindow只缓存页面显示源。基础错误快照/acknowledgement保持原文用于相等比较，不随语言改写 |
| 协议 | 仅内部C++信号/函数参数变更；Qt已登记Result，开始通知仅notice源不带业务数据。JSON/YAML、错误码、服务管道与旧归档错误快照不改，不将源对象持久化；历史原因保持受控原文 |
| 接口 | operationStarted(const Result&,OperationId)，begin/beginPreferences(const LocalizedText&,... )；完成消费者接收原Result，不先render再缓存。页面源缓存渲染后复用applyPageFeedback；LanguageChange不调用routeOperationFeedback/updateState以避免业务刷新或clearDelays |
| 安全 | 开始提示只来自自有摘要，结果沿既有脱敏出口；源失效保护保持。界面仅重绘源、告警标题和当前页提示，不读取OS/发网络/保存/重放恢复；待办ID、背景静默、原错误快照和反馈计时器保持 |

先在真实反馈入口补源往返及零额外started/finished/保存/平台写入反例；同步覆盖已打开页面反馈、进行中提示与原归属/取消/失败生命周期。Controller源码中文候选仅为审阅输入，不要求技术原因入词库，批量补丁使用已审精确映射而非按语言反查运行值。


全局反馈实现约束补充：原错误快照继续拥有相等/ack判断，另保留当前业务错误的显示源供告警详情；清除原错误时同步清显示源。状态栏message的所有写入统一UiText，空值也替换绑定，防止语言切换恢复已清除的提示。pageFeedback及分类恢复提示保存显示源，重译只applyPageFeedback；ProxyConnectionsPage.setFeedback仅refreshPresentation，不重设行模型，观测信号仍唯一负责refresh。标准statusNoticeText增加源值重载，QString旧入口委托该重载；原前缀只留一个owner，不复制翻译字串。


### 剩余页面组件集中迁移（2026-12-07，实施前）

本批定义为首页banner/访问/节点/流量、配置集合、提供者列表、代理链及剩余无障碍/入口文字的完整呈现；选型继续UiText/TranslationScope/现有Result，不新增翻译框架。架构上静态属性保留源，动态呈现只重算已有快照；模块仍由原页面/共享renderer拥有，复用原容器/尺寸token。进程内源元数据不持久化，不改变命令/网络/服务协议；提供者表格只重绘已有行的kind/status与表头，不能重新inspect或清行。

接口保持页面公开命令不变；卡片能力空态只更新既有Capabilities文字，不重设数据，输入占位符在LanguageChange重算但保留输入。流量只refreshText/Visibility，不setData/appendSample；访问检查只refresh结果，不rebuildTargets/分页复位或run。代理链只重绘预览、已保存上游及两项内置caption，阻断combo信号并保留draft/current/滚动。失败详情用打开时AccessCheckResult快照生成源标题/摘要/操作名，不重新探测。安全继续plain-text、脱敏与字面用户参数；截图辅助搜索用当前Appearance caption，不假定中文。

验收既有overview/access/traffic、profile/providers/chain/协议入口相关用例；在代表性页面补中英切换，确认草稿/选择/目标widget及测量/样本代次和命令次数保持，原生中英、窄窗/大字实际截图逐张审视。技术文件诊断及主窗口其余编排仍归后续业务批，不将本批称全局完成。

提供者inspect DTO的status从显示中文改为稳定inline/frozen/missing/invalid/declaration_mismatch/hash_mismatch；该字段只存在本次进程内检查结果，不进入清单/持久格式。ProvidersDialog唯一映射为本地化状态，重译只读取各行UserRole快照；kind/status与网络加载分离。未知/外部状态保持字面，不按译文反推码值。已有引擎快照/篡改反例同步断言稳定码。

页面组件首轮截图发现英文提供者版本/范围选择框保留首次显示宽度：这两项内容随语言改变，选择器使用既有AdjustToContents，保持原WrapLayout在窄窗换行，不截断当前范围。流量标题/汇总截图新增实际字体所需宽度断言及布局settle后拍摄，以区分语言事件排队中的过渡帧与真实稳定布局；若断言仍失败，必须修复容器而不能仅延迟截图。轻量重开成功提示按用户统一提示原则移除；原旧夹具改为验证重开静默。


### 服务/存储/权限集中收口（2026-12-08，实施前合同）

| 阶段 | 本批决定 |
|---|---|
| 定义 | 剩余380候选按使用语义一次处理；用户可操作的导入/更新/权限/恢复摘要英文源与Qt，协议、哈希、预算、路径/索引/快照等技术诊断直接英文，不能把技术详情全部加入翻译目录 |
| 选型 | 复用Result/LocalizedText及Qt；纯返回QString的租约闸门保持原接口，按当前语言呈现，判断只依赖既有intent/枚举/布尔值 |
| 架构 | 原owner与异步边界保持，只有真正的源错误使用Result.fail(source)；原错误组合继续按技术字面保留，不为所有中间层新增源对象。进程内Result元数据不进入持久或服务协议 |
| 模块 | 核心/文件/下载/服务模块只改既有错误文案；main启动前已加载system语言。LocalizedText增加英文源呈现，和本地化呈现共用同一占位符算法，仅用于已有日志出口 |
| 协议 | YAML/索引/journal/下载路由、码值/标志、身份/ACL及预算完全保持；不修改此前冻结的6个提供者状态码。自有错误文字不是协议标识；外部或历史文字按字面保留，不反向匹配 |
| 接口 | renderEnglish只取自有英文源并递归格式化已有参数，不切换全局locale；Diagnostics仍唯一负责脱敏/限额。日志不调用Qt翻译生成自有技术提示，UI继续使用render，不接入第二套目录 |
| 安全 | 只改已审精确源码token，不改用户数据/凭据，不安装服务或改变宿主代理/路由。所有代理写后回读、恢复所有权、失败日志保留与取消/迟到规则不变 |

集中验证受影响的解析/存储/下载、租约与代理恢复、核心会话及安装隔离反例，相关历史中文技术断言同步改英文而保留条件/元数据验证。补源嵌套参数英文呈现与Qt语言独立、脱敏失效回退的既有翻译测试；本批不增加UI布局，不重复无关页面截图，最终默认集成及便携包仍单独执行。

### 收口门禁与稳定断言（2026-12-09）

| 阶段 | 本批决定 |
|---|---|
| 定义 | 收口只加固可复算的完成度：测试断言稳定事实，门禁同时覆盖源码→目录、目录→源码与基线三个方向；不改文案语义或界面设计 |
| 选型 | 复用 Python 检查器与既有 CTest；新增两个纯 Python 脚本，不引入 lupdate 运行依赖（本机 Qt 的 lupdate.exe 依赖缺失的 Qt6Qml.dll，无法在门禁中执行） |
| 架构 | 门禁归 scripts；允许清单为只减棘轮；测试不链接 Translation，也不断言某一语言的文案 |
| 模块 | 基线归 translation-debt.json（schema 2，expected_total）；目录同步比较 (context,source)；源码规则覆盖 fail(translate)、.error 改写与英文硬编码 sink |
| 协议 | 断言改用 intent/布尔标记/错误码；Result.data 只加进程内布尔（cancelled/timed_out），不进入回执载荷、持久格式或服务协议 |
| 接口 | check_translations 增加 --update-baseline；同步/规则脚本各带 --self-test；CMake 只增加 add_test，不引入新可执行文件 |
| 安全 | 持久 update_error 只存英文技术原文；失败消息以源加参数组合并保留 data；脱敏、预算、取消与迟到规则不变 |

反例：session_gate 测试引入 Translation 会链接失败，故只断言拒绝语义；app_update 的“读前人工尝试”必须在读/写完成后落盘（缺失时该用例 8050ms 超时，补齐后约 2.9s 通过）；英文硬编码 sink 以允许清单收敛（品牌名、协议词 Peer、格式提示各登记原因）。

### M0/M1：共享前置与外壳迁移（2026-12-09）

| 阶段 | 本批决定 |
|---|---|
| 定义 | 先冻结跨页共享点，再按域迁移；每单元独立复核，复核问题同轮修正 |
| 选型 | `ProfileSetupCopy` 改 `LocalizedText` 并由 `UiText` 绑定；`NodeRowModel` 只存源值、绘制时 render；判据夹具 `LanguageRoundTrip` 落 tests |
| 架构 | 共享头改动归 M0 单写者；语言事件只重绘，不 reset/不重建/不发命令；`refreshPresentation` 仅对受影响行发 `dataChanged` |
| 模块 | 外壳/状态/导航 59 条归零；`probeProgress` 改存 `probeDone/probeTotal`；D1 默认配置名在创建时按语言生成，既有配置不动 |
| 协议 | 进程内属性与文本仍不进入持久/服务格式；外部错误按字面保留；不改变权限、预算与取消规则 |
| 接口 | 门禁扩展到 QMessageBox 正文、`tr()` context、`QString/QStringLiteral`、构造器 sink 与 `fail(localized(...).render())`；允许清单 31 条只减 |
| 安全 | 无 OS 写入、无新网络；持久 `update_error` 仍只存英文技术原文；截图与包内资源仍按发布前门禁 |

遗留：代理开关 tooltip 仍是计算字符串（随代理域迁移）、状态告警/测速按钮缺语言断言、语言切换会与 `ProxyTableModel` 各发一次全量 `dataChanged`（低危）。

### M2–M7：主窗口分域迁移与渲染门禁（2026-12-09）

| 阶段 | 本批决定 |
|---|---|
| 定义 | 剩余 503 条按域处置；每批独立实现、独立复核；源码仅保留非 UI 的 QSS 注释 |
| 选型 | UI 文案英文源+Qt 目录；技术诊断英文；用户数据/协议原文；拼接句改格式串+参数，嵌套句用 `arg(LocalizedText)` |
| 架构 | 语言事件只重绘已有快照：不重建卡片/列表、不 appendSample、不重测、不重连、不提交；`probeProgress` 仅存计数 |
| 模块 | M2 总览/首页 94 键、M3 代理/详情 89 键、M4 配置/导入 101 键、M5 隧道/WG 99 键、M6 规则/数据 53 键；债基线 443→1 |
| 协议 | `Result.data` 新键仅进程内；持久 `update_error` 只存英文技术原文；权限、预算、取消/迟到规则未变 |
| 接口 | 门禁扩至构造器 sink、`QString/QStringLiteral`、QMessageBox 正文、`tr()` context、`fail(localized(...).render())`；英文新建界面无汉字与包内 QM 可加载进入测试 |
| 安全 | 未写 OS 网络/代理/服务；未持久本地化文本；5 处中文标点连接改为 ASCII 分隔，避免中英混排 |

后续：非 503 第二渲染点、复数文案（统一为“标签: 数值”）与 D1 默认名往返测试已在 2026-12-10 收口；剩余未验为 M2–M6 原生截图的人工审视、安装/升级/卸载与真实系统资格。