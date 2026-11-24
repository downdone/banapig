# 0061 链路状态的单一投影

## 状态

接受。

## 背景

产品把多个内核融合进同一个应用，但两条链路的"现在怎样"从未被建模：

- 托盘对"系统代理接管"与"TUN 运行"返回同一个图标键（`TrayController::appearance()` 对 `ProxyState::Owned` 与 `tunObserved` 都返回 `state.mode`），隧道在运行时与系统代理接管时看起来一样。
- "是否在接管"被手写成多处谓词；隧道状态由 9 个文件直接读取裸 JSON 观测。
- 展示层各自推导，导致同一事实在两处给出不同结论。

## 决定

1. 在 `domain` 增加**纯值契约** `LinkState`：
   - `LinkSession`：未配置 / 已配置 / 启动中 / 运行 / 停止中 / 待清理 / 失败 / 已停止。
   - `LinkOwnership`：**位标志**（本地端口 / 系统代理 / TUN / 路由租约 / 外部管理）。用位标志而非单值枚举，因为"本地端口 + 系统代理"、"TUN + 路由租约"是真实并存的组合。
2. 在 `domain` 增加纯函数 `projectLinks(const LinkInputs&)` 作为**唯一映射**：输入是可观测事实，输出是两条链路的状态；判断不散落在调用方。
3. `AppController` 只做收集与转发，新增一个公开观测面 `QVector<LinkState> linkStates() const`（实现在独立文件 `AppControllerLinkState.cpp`）。
4. 展示层（托盘、状态句、总览）只读该投影；`LinkOwnership` 中"系统代理"与"TUN"必须能产生不同的展示，且该差异不能只靠颜色。

## 后果

- 新增公开面一个（`linkStates()`），其余命令与信号不变。
- 托盘键空间从 13 增至 19（两种接管与"两者兼有"各自成键），图标缓存条目相应增加；这是"能分辨"的必要代价。
- 隧道的运行态来源改为 `runningWireGuardProfile_`；`WireGuardProfile::active` 是版本哈希，不得用作运行态。
- 路由租约只记在隧道链路上，不因共享的闸门对象而记到代理名下。
- 配置消失但隧道仍在运行时，投影报"运行中"，不报"未配置"。

## 未采纳

- **单值 `LinkOwnership` 枚举**：会压扁并存状态。
- **在 UI 内保留一份推导作为兜底**：那会重新制造第二套事实。
- **把投影放进 `app`**：它不依赖控制器与 Qt Widgets，放在 `domain` 才能脱离界面单测。

## 验证

- `link_state_tests`：值语义 6 条 + 投影 6 条（四态可区分、隧道无配置仍运行、未配置与已停止的区分、已接管但未就绪保留归属、租约待清理、代理不持有隧道租约）。
- `UiTests::trayDistinguishesTunFromSystemProxy`：改动前失败（`rule vs rule`），改动后通过。
- `TunTests::uiServiceLifecycleWithoutOsWrites`：旧断言 `"rule"` 已更正为 `"tun-rule"`。

## 相关

- 方案：[界面改进方案](../design/ui-improvement-program.md) 的 U1。
- 契约头：`src/domain/LinkState.h`、`src/domain/LinkProjection.h`。