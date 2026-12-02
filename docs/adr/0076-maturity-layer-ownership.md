# ADR0076：公共原语、配置纯策略和验收组合根归位

日期：2026-12-01。状态：接受；实施与证据按成熟度整改清单M05–M07逐片登记。

## 决策

Async只负责有界池任务回送与接收者存活守卫，归common；保留现有QPointer和QueuedConnection行为，不留旧路径转发头。QA运行入口连接GUI、Controller和测量服务，归qualification组合根；只由main创建，其他层不得依赖它。禁止把带UI编排的文件留在可被引擎引用的diagnostics中。

配置的纯值校验/有界YAML变换归domain，包括ConfigBuilder及其RuleDraft、ProviderEdits、ProxyEdits、MrsSnapshot协作者、TunPolicy、WireGuardConfig。这些模块无磁盘、进程或OS写入，算法与限制原样迁移；删除ConfigBuilder未使用的Diagnostics头。domain可链接已有yaml-cpp和zstd，不引入新依赖或状态。ProfileStore与下载/核心副本维护仍在profile，核心进程探测单独归core，Controller以unique_ptr持有并前置声明，不把进程实现头透给UI；PreparedProfile按值参数也只需前置声明。文件原子读写归common，Types序列化回domain；禁止仅搬头留下反向实现调用。

TunApiGate是平台权限会话的本机协议适配器，归platform，Windows原生API继续仅在platform/windows。服务与客户端复用同一允许列表/配置校验，无复制的降级校验。进程度量OS契约归platform，diagnostics可观测platform，platform不反向依赖日志层；矩阵必须是无环图并由反例自检守护。边界矩阵只删除实际已消除的存量例外；qualification作为最高层组合根，底层无指向它的许可。

## 方案形成与验证顺序

| 阶段 | 本次交付 |
|---|---|
| 功能 | 修复归属，现有协议、功能和用户数据格式不变 |
| 选型 | 复用C++20/Qt/yaml-cpp/zstd；不增加框架、后台服务或权限 |
| 架构 | 本ADR与architecture/engineering目录表明确层归属 |
| 模块 | 一模块一组同名h/cpp，迁移无旧转发头；探测与磁盘维护拆开 |
| 协议 | 现有Result、Completion、配置快照和服务帧保持；Completion归domain公共回调契约 |
| 接口 | 旧消费者一次迁移显式include，现有Fake/单测继续验证同一实现 |
| 安全 | 校验不简化，秘密不新增副本/日志，OS写入和恢复意图顺序不改 |

M05先验证Async故障/接收者销毁及QA入口构建；M06/M07验证配置边界/下载取消/核心维护/服务帧与恢复反例。度量比较实际跨层边，禁止调宽预算冒充整改。文件格式没有升级，因此不新增版本兼容路径。
