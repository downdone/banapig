# 0065 监听事实与连接偏好回执

2026-11-30，已接受。[实施清单](../design/dual-link-ui-implementation.md)要求区分内核阶段、监听归属和系统代理归属，并使连接偏好的失败在原页面可处理。

## 决定

AppController 持有独立 ListenerObservation，查询契约为原 PID 和运行会话实际 mixed 端口到 Result。测试以可注入 Query 替换平台观察。查询在既有 runTask worker 上执行，回调以序号和 QObject 生命周期守卫。LinkState 追加状态、采样时间与被核验端口，仅作为运行期只读值。新启动使旧观察失效；已确认原进程退出解除原归属，其他程序占用同端口不构成原进程仍监听的证据。

连接偏好保存在既有串行状态写入内完成，OperationId 末尾追加 ConnectionViewSave，结果回代理连接页。保存失败保留视图草稿并停止自动重试，下一次用户修改或明确刷新保存可再提交。设置任务继续使用 SettingsApply，旧枚举序号保留。

## 后果与验证

观测发布可能先于配置索引提交，界面必须使用 LinkState.listenerPort 表示已确认的监听地址。缺少观测显示待确认。握手状态与分流启用分别显示。默认测试不写系统代理或路由。

守卫为 listener_observation_tests、link_state_tests、connection_view_tests、settings_receipt_timing 和 website_tests。观测属于应用协调层；UI 只格式化事实，平台继续拥有实际 OS 查询。
