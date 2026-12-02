# ADR0077：显式启动健康确认与失败可见

日期：2026-12-01；状态：接受，M09实施与验收结果见执行清单。

启动健康由Controller完成本地初始化且事件循环运行后异步确认；不依赖联网或内核连接成功。初始化接口显式接受是否确认安装版本，smoke/qualification传false；测试和受控测量不会写真实安装状态。StartupHealth为Controller的短生命周期子模块，用可注入Confirm契约及测试替身验证失败与回调；生产默认调用ManagedAppUpdate，IO仍在bounded worker。

确认失败保留trial，不改核心lastError，不把错误当确认成功。Controller在AppState独立保留appUpdateWarning，轻量启动后重开GUI也能看到；状态栏显示“更新确认失败”，按需详情与设置中的应用更新显示原因与重开建议，不自动弹窗。原生启动器读写失败必须返回失败，禁止丢弃saveState结果。进程正常退出码0不再替代健康确认；快速退出但未确认保留trial，下次启动按既有previous回退。只有真正confirm成功才结束试运行。

| 阶段 | 交付 |
|---|---|
| 功能 | 本地健康确认与失败可见，隔离运行禁写 |
| 选型 | 既有Qt Timer/common Async/Result与native安装事务 |
| 架构 | AppController拥有观测，StartupHealth负责延迟/worker生命周期；UI只读独立告警 |
| 模块 | app/StartupHealth.h/.cpp，现有ManagedAppUpdate与native BootstrapProcess |
| 协议 | initialize(confirmManagedStart)、AppState临时告警；install-state schema1保持不变，试运行只能显式确认 |
| 接口 | Confirm函数可替换，失败/销毁/初始化隔离用例；GUI不提供任意状态写入 |
| 安全 | 不触及系统代理/用户秘密/网络，不吞状态损坏或拒写；失败日志脱敏且有界 |

启动器的致命状态读写失败发生在无可用GUI时仍使用现有错误通道；软件运行期间的确认失败始终使用非模态告警。GC是后续M10独立事务，不能让清理失败反向撤销已成功的健康确认。
