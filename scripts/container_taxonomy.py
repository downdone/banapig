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
    "view:home", "view:overview", "view:profiles", "view:rules",
    "view:settings", "view:tunnel",
    # 工作区独立页（8，W2/W3）：每个入口一个视图、一个页面容器。
    # view:proxynodes / view:tunnelpeers 目前仍是占位视图（内容复用运行页成员锚点）。
    "view:proxynodes", "view:proxyprofiles", "view:proxyconnections", "view:proxytests",
    "view:proxylogs", "view:tunnelpeers", "view:tunnelprofiles", "view:tunnellogs",
    # 配置任务（8）
    "profile:source", "profile:versions", "profile:nodes", "profile:rules",
    "profile:dns", "profile:chain", "profile:providers", "profile:compatibility",
    # 托盘（1）
    "tray:menu",
]

SETTINGS_TASKS = [
    "settings:startup", "settings:network", "settings:engine", "settings:tools",
    "settings:backup", "settings:tun", "settings:about", "settings:hotkeys",
]

WORKSPACE_STATES = [
    "proxy:run", "proxy:members", "tunnel:run", "tunnel:members",
]

ROUTE_STATES = SETTINGS_TASKS + WORKSPACE_STATES

NON_UI = ["infra"]

# 说明：设置任务复用设置页、只按字段集过滤行；工作区 Run/Members 是同一视图的锚点。
# 二者都不产生独立控件，因此不进入绑定门禁，但仍作为"屏幕"出现在状态矩阵里。
SCREEN_ROWS = WIDGET_CONTAINERS + SETTINGS_TASKS + WORKSPACE_STATES

assert len(WIDGET_CONTAINERS) == 23, len(WIDGET_CONTAINERS)
assert len(ROUTE_STATES) == 12, len(ROUTE_STATES)
assert len(SCREEN_ROWS) == 35, len(SCREEN_ROWS)