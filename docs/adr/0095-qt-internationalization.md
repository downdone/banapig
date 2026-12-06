# ADR0095：英文源文本与Qt国际化

日期：2026-12-06。状态：接受，完整迁移进行中；跟踪I18N35。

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

状态切片：共享StatusSentence按同一结构化事实生成本地化展示，语义色仍为稳定标识符，用户配置名保持原文；LinkHelpers仅迁移tooltip。既有服务错误文字判断留待稳定错误码切片，不能翻译后破坏控制行为。
