# 路由与UI组合边界

状态：contract；原大型迭代稿已收敛，本文件只保留Route.h仍引用的路由/工具归属。总体层次归[架构](architecture.md)，操作合同归[界面交互](ui-interactions.md)，旧原文在[历史索引所列Git提交](archive/retired-ui-documents.md)。

## 路由模型

Route是唯一导航键；view表示目的地，category只用于设置分类，anchor区分运行控制/成员，tab用于共享数据视图，area区分全局/代理/隧道。未指定值保留既有上下文；WorkspaceBookmark按工作区保存路由、滚动与选择。导航只改变浏览，不启动/停止核心或改变代理。详情返回保持原对象、筛选与草稿；生命周期归GuiHost/MainWindow，业务写入归AppController。ADR0046/0048保留原决定，工作区以[ADR0060](adr/0060-proxy-tunnel-workspaces.md)为准。

## 更多工具与编辑归属

节点的排序/筛选/最近选择等集合操作归共享工具入口；成员选择仍是Controller命令并回读。工具名称不拼动态长状态。配置编辑按[ADR0085](adr/0085-independent-profile-task-windows.md)打开独立单任务，不能把早期“不得开窗”方案覆盖到当前决定。几何/绘制整改按DS3提案推进，未实现前不声称完成。
