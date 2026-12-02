"""界面容器的唯一分类。

三类，互不重叠：

- WIDGET_CONTAINERS：独立控件，可按标识寻址（`check_container_binding` 要求全部绑定）。
- ROUTE_STATES：不是独立控件，而是同一控件上的位置/筛选状态
  （工作区 Run/Members 是同一视图的锚点；设置任务是同一设置页的行过滤）。
- NON_UI：不参与界面的登记项。

`check_container_binding.py` 与 `check_ui_states.py` 都必须从这里取清单，
避免两个门禁各自定义"什么算容器"而互相矛盾。
"""

WIDGET_CONTAINERS = [
    # 视图根（6）。Data 于 W3 退役，流量并入总览，旧 data:* 键映射到工作区独立页。
    "view:home", "view:overview", "view:rules",
    "view:settings", "view:tunnel",
    # 工作区独立页（7，W2/W3）：每个入口一个视图、一个页面容器。
    # 2026-11-30：view:proxynodes 退役——节点信息回到运行页，旧键归一化到 view:home。
    # view:tunnelpeers 仍是占位视图（内容复用运行页成员锚点）。
    "view:proxyprofiles", "view:proxyconnections", "view:proxytests",
    "view:proxylogs", "view:tunnelpeers", "view:tunnelprofiles", "view:tunnellogs",
    # 设置根页的独立DNS配置选择分区
    "settings:dns", "settings:tun", "settings:network-service", "settings:hotkeys", "settings:about", "settings:tools", "settings:backup",
    # 配置任务（8）
    "profile:source", "profile:versions", "profile:nodes", "profile:rules",
    "profile:dns", "profile:chain", "profile:providers", "profile:compatibility",
    # 托盘（1）
    "tray:menu",
]

SETTINGS_TASKS = [
    "settings:startup", "settings:network", "settings:engine",
]

WORKSPACE_STATES = [
    "proxy:run", "proxy:members", "tunnel:run", "tunnel:members",
]

ROUTE_STATES = SETTINGS_TASKS + WORKSPACE_STATES

NON_UI = ["infra"]

# 退役容器的标识值（W3/2026-11-30）：标识仍在 ContainerIds.h 登记（旧路由键与"不可寻址"
# 回归断言按名字引用），但不再绑定控件，也不得再被功能映射引用。
# 两个门禁共同从这里取退役集合，避免各自维护一份名单而出现"一边退役一边绿"。
RETIRED_VALUES = [
    "view:proxynodes",
    "view:profiles",
    "view:data", "data:traffic", "data:connections", "data:tests", "data:logs",
]

# 旧键别名/影子页：尚未退役，但功能映射须在 P2.4 迁到独立页面；迁移完成前
# 新映射到这些容器同样报错（P1.4a 的 PENDING 棘轮只保留存量）。
PENDING_MIGRATION_VALUES = [
    "view:profiles",  # P2.4：影子配置页退役后仅作旧键别名
]

# 说明：设置任务复用设置页、只按字段集过滤行；工作区 Run/Members 是同一视图的锚点。
# 二者都不产生独立控件，因此不进入绑定门禁，但仍作为"屏幕"出现在状态矩阵里。
SCREEN_ROWS = WIDGET_CONTAINERS + SETTINGS_TASKS + WORKSPACE_STATES

assert len(WIDGET_CONTAINERS) == 28, len(WIDGET_CONTAINERS)
assert len(ROUTE_STATES) == 7, len(ROUTE_STATES)
assert len(SCREEN_ROWS) == 35, len(SCREEN_ROWS)