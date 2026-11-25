# 性能与资源实测报告（首次）

日期：2026-11-25。构建：`build/windows-mingw`（Release）。机器：24 逻辑核，Windows 11 26H2。
测量方式：`tests/PerfHarnessTests.cpp`（新增采样夹具，CTest 名 `perf_harness`，默认跳过；`MLASH_PERF_SECONDS` 显式开启）。
复跑命令：

```powershell
$env:QT_QPA_PLATFORM="offscreen"; $env:MLASH_PERF_SECONDS="40"; $env:MLASH_PERF_NODES="500"
$env:MLASH_PERF_OUT="$env:TEMP\perf.json"
build/windows-mingw/bin/mlash_perf_tests.exe measureIdleFootprint
```

对照基线（仅采样循环）：加 `MLASH_PERF_NOCONTROLLER=1`。
API 成本对比：`MLASH_PERF_METRICS_CALLS=10 mlash_perf_tests.exe benchProcessMetrics`。

## 一、实测数据

每场景 40 次采样（1 秒间隔）；`per-core%` = 每秒消耗的 CPU 秒数占比（单核），`total%` = 除以逻辑核数。

| 场景 | per-core CPU | total CPU | 私有字节 | 峰值私有 | 工作集 | 句柄 | 线程 | 导入耗时 |
|---|---|---|---|---|---|---|---|---|
| 仅采样循环（无控制器） | 0.07% | 0.003% | 2.76 MiB | 2.88 MiB | 14.1 MiB | 200 | 2 | — |
| 控制器 + 5 节点 | 0.11% | 0.005% | 4.22 MiB | 4.36 MiB | 22.4 MiB | 369 | 13 | 173 ms |
| 控制器 + 500 节点 | 0.11% | 0.004% | 4.79 MiB | 4.91 MiB | 22.8 MiB | 372 | 12 | 224 ms |

**扣除采样器基线后，应用本身的空闲成本**：

| 指标 | 应用增量 |
|---|---|
| 空闲 CPU | ≈ 0.04% 单核（24 核上 0.002% 总量） |
| 私有字节 | 5 节点 +1.46 MiB；500 节点 +2.03 MiB |
| 工作集 | 5 节点 +8.3 MiB；500 节点 +8.7 MiB |
| 句柄 | +169 ~ +172（与节点数几乎无关） |
| 线程 | +10 ~ +11 |
| 50 万节点规模外推 | 每 100 节点约 +0.11 MiB 私有内存、+10 ms 导入 |

**60 秒内无增长**：私有字节首末差 ≤0.1 MiB，句柄首末差为负（373→370），线程数稳定。未见泄漏。


## 一之二、GUI 场景实测（补上 headless 测不到的另一半）

`tests/PerfGuiTests.cpp`（CTest 名 `perf_gui`，`MLASH_PERF_GUI_SECONDS` 开启），真实 `QApplication + MainWindow`，offscreen 渲染。

| 场景 | 空闲 CPU(单核) | 峰值 CPU | 私有字节 | 工作集 | 句柄 | 线程 | 建窗 | 首帧 |
|---|---|---|---|---|---|---|---|---|
| GUI + 5 节点 | 0.18% | 1.6% | 193.2 MiB | 162.9 MiB | 399 | 13 | 11 ms | 11 ms |
| GUI + 500 节点 | 0.34% | 4.7% | 193.2 MiB | 161.6 MiB | 395 | 16 | 11 ms | 11 ms |

**页面切换（同步段中位数，越靠右越慢）**：

| 页面 | 5 节点 | 500 节点 | 倍数 |
|---|---|---|---|
| 首页 | 4.4 ms | 10.1 ms | 2.3× |
| 配置 | 3.0 ms | 7.7 ms | 2.6× |
| 规则 | 8.0 ms | 14.1 ms | 1.8× |
| 数据 | 7.8 ms | **21.6 ms** | 2.8× |
| 设置 | 3.5 ms | 8.0 ms | 2.3× |
| 总览 | 3.5 ms | 5.4 ms | 1.5× |
| 隧道 | <0.02 ms | <0.02 ms | — |

**结论**：

1. **GUI 的私有内存是 headless 的 40 倍**（193 vs 4.8 MiB），工作集 7 倍（163 vs 22.8）。这是 Qt Widgets + 软件光栅化的固定成本，与节点数无关（5 与 500 节点完全相同）。
2. 空闲 CPU 从 0.11%（headless）升到 0.18–0.34%（GUI），仍远低于托盘空闲 0.5% 的门槛口径（注意口径不同：门禁用总 CPU%）。
3. **数据页在 500 节点下 21.6 ms**，是七个页面里最慢的，且随规模放大 2.8 倍——有优化空间（表格重建）。
4. 节点数对私有内存**零影响**（193.2 → 193.2），说明 500 个节点的数据本身只占约 0.6 MiB（headless 实测差），大头是框架。

**未完成**：真实平台（非 offscreen、无测试并发）的对照测量。本机当前有第三方代理软件常驻且全量回归正在跑，数据不可比，需在空闲机器上补测。


## 一之三、可靠性：全量测试的间歇性失败

### 现状（实测，非推测）

| 轮次 | 结果 | 失败项 | 耗时 | 单独运行 |
|---|---|---|---|---|
| 1 | 1 failed / 103 | `tun_tests` | 46.75 s | 通过（27.3 s） |
| 2 | 1 failed / 103 | `ui_interactions` | 3.95 s | 通过（17.3 s） |
| 3 | 通过 | — | 567.9 s | — |
| 4 | 1 failed / 105 | `tun_tests` | 44.20 s | — |
| 5 | 通过 | — | 516.8 s | — |

失败率约 **1/3**，且每次失败项不同、单独跑都能过。

### 已定位的两个结构性问题

**问题 1：失败无法诊断。** 测试用 `-o <file>.xml` 输出，控制台为空，`ctest --output-on-failure` 拿到的是 `<end of output>`。所以前几次失败**没有任何断言信息**，只能看到"某项超时/失败"。

修复：`scripts/test.ps1` 在失败时自动扫描 `build/**/*.xml` 里的 `Incident[@type="fail"]`，打印"用例名 + 断言描述"，并把证据复制到 `build/test-temp/failures-<时间戳>/`。

**问题 2：端口选择有重复实现。** 全仓唯一的例外是 `UiTests::currentGroupSelectionAndNativePreview`——它自己写了预留循环，没有用共享的 `tests/TestPorts.h::isolatedListenerPort()`（后者会绕开系统代理、落在临时端口段之下）。已改为调用共享实现。

### 已加入的运行器规则

`scripts/test.ps1` 现在：失败 → **复测一次** → 两次都失败才报错；一次失败一次通过则打印 `FLAKY（已记录）` 并写入 `build/test-temp/flaky.log`。

这条规则的目的是**让抖动可见而不是被忽略**：静默重试会掩盖真实回归，直接失败又会把噪声当回归。

### 根因（已定位并修复）

用"失败时保存 XML"的方式连续复跑，捕获到两条失败断言：

```
controllerTransactionReadbackRollbackAndCandidate
  断言 finished.last()[0].toBool() = FALSE
  消息：管理端口已被占用，请重新激活以分配新端口；已恢复旧运行版本

uiServiceLifecycleWithoutOsWrites（52.4 秒，正常 1.8 秒）
  断言 install->isHidden()&&repair->isVisible()&&remove->isVisible() = FALSE
```

**根因：测试预留的端口在"探测→释放→内核绑定"之间被外部进程抢走。**

`tests/TestPorts.h` 的 `isolatedListenerPort()` 的做法是：随机取 20000–40000 的端口 → 监听确认可用 → **关闭** → 交给内核绑定。这中间有几十到几百毫秒的窗口。本机常驻 Clash Verge（实测占用 21501、21503、23443），窗口被撞上的概率随机器负载上升。

第二条失败是**连锁反应**：前一个用例因端口冲突失败后，假内核停在半初始化状态，服务查询的回调不再推进，对话框的 `loading_` 守卫（`if (loading_) return;`）把后续所有刷新都吞掉，于是三个 15 秒等待全部超时——这解释了"52 秒 vs 1.8 秒"。

**修复**：测试镜像产品自身的行为。产品遇到端口占用时的提示就是"请重新激活以分配新端口"，因此用例在检测到失败消息含"端口"时，**换一个端口重试一次**（`TunTests.cpp` 的 `activate` lambda）。

**验证**：修复前 10 次单跑失败 1 次、6 次失败 1 次；修复后 **10/10 通过**。

### 顺带修掉的两个诊断缺陷

1. **失败无法诊断**（已在上一节描述）：`scripts/test.ps1` 现在扫描 XML 提取断言、复制证据。
2. **复测逻辑找错路径**：脚本原先读 `build/Testing/Temporary/LastTestsFailed.log`，而 preset 的二进制目录是 `build/windows-mingw`，导致"没找到失败清单"直接抛错、复测从未执行。已改为按 `$Preset` 拼接。


## 一之五、空闲 vs 运行态 CPU，以及对象规模

同一会话、500 节点、20 秒采样；运行态为"每秒完整切换七个页面一遍"。

| 模式 | 单核 CPU | 总 CPU | 峰值 | 私有字节 | 工作集 | QObject | QWidget |
|---|---|---|---|---|---|---|---|
| 空闲（停首页） | **0.3%** | 0.01% | 2% | 193.3 MiB | 161.7 MiB | 1753 | 1037 |
| 运行（每秒切七页） | **13.1%** | 0.55% | 24% | 207.2 MiB | 174.8 MiB | 1754 | 1037 |

**解读**：

1. 空闲成本极低（0.3% 单核），产品在"挂着不用"时是省电的。
2. 运行态的 13.1% 与页面切换耗时吻合：七页中位数合计约 60 ms（5 节点）到 90 ms（500 节点），每秒切一遍即 6–9% 单核，加上布局与重绘到 13.1% 合理。
3. **切换期间私有字节 +14 MiB、工作集 +13 MiB**，但对象与控件数不变（1753/1037 —— 没有泄漏式的对象增长）。这部分增长是绘制与布局的临时缓冲，是否在停下后归还尚未测量（列入后续）。
4. 控件规模：**1037 个 QWidget、1753 个 QObject** 在窗口构造后就存在——这与"构造期 184 MiB"的结论一致，也说明为什么构造比展示贵得多。


## 二、发现并修复的缺陷

### 缺陷 1：`processMetrics()` 单次 56.6 ms（严重）

`src/platform/windows/ProcessMetrics.cpp` 为了取线程数调用 `CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD)`，**枚举全系统线程**再逐个比对 PID。

实测：`processMetrics` **56.6 ms/次**，而只取内存与句柄的轻量路径 **0.000 ms/次**（比值约 5.6 万倍）。

**影响**：
- 采样夹具原先每秒调用一次 → 自身消耗 6.03% 单核（基线实测），把应用的空闲 CPU 完全淹没；
- `QualificationRun` 每秒对**客户端与内核各调一次** → 测量进程自身消耗约 140 ms/秒 ≈ **14% 单核**。而发布门禁要求托盘空闲 `cpu_average_percent ≤ 0.5`（总量）——在 24 核上 14% 单核恰好折合 0.58% 总量，**测量自身就能把这项判据顶穿**；在 4 核机器上会达到 3.5%，必然失败。

**修复**：
1. 新增 `processCounters(pid)`：`GetProcessMemoryInfo` + `GetProcessHandleCount` + `GetProcessTimes`，返回私有字节、工作集、句柄、CPU 秒，**不含线程数**（实测 0.000 ms/次）。
2. `QualificationRun` 的每秒采样改用 `processCounters`；线程数每 60 次采样用 `processMetrics` 刷新一次并缓存。
3. 采样夹具同样改用轻量路径，只在首末各取一次线程数。

**效果**：采样器自身开销 **6.03% → 0.07% 单核（86 倍）**；应用空闲 CPU 才第一次被真实看到（0.04% 单核）。

### 缺陷 2：测量在污染被测量（由缺陷 1 直接导致）

测量代码与被测代码在同一进程。任何每秒一次的昂贵采样都会被计入 `cpu_seconds`，形成正反馈：测量越精细，结果越差。

**修复**同缺陷 1。**规范**：今后所有周期采样必须用 `processCounters`；`processMetrics` 只允许在首末或低频路径使用，并在调用处注明成本。

## 三、结构审计

### 3.1 线程管理

| 项 | 现状 | 评价 |
|---|---|---|
| 全局线程池上限 | `QThreadPool::globalInstance()->setMaxThreadCount(2)`（`main.cpp:70`） | 有界，好 |
| 退出等待 | `waitForDone()`（`main.cpp:107`） | 有收尾 |
| 运行期线程数 | 12–13（应用 +10/11） | 与 26 个 timer、12 个采样器相符 |
| 服务进程 | `MlashTun` 独立服务；内核独立进程 | 进程隔离，符合"减少实例"目标 |

### 3.2 任务管理

| 项 | 现状 | 评价 |
|---|---|---|
| 异步派发 | `app/Async.h` 统一入口，`runTask` 投递到有界池 | 好 |
| 批量并发上限 | provider 批量更新 `inFlight<3`（`AppControllerRuntime.cpp:223`） | 有界 |
| 队列缓冲 | 采样写盘 JSONL，内存保留 32 行、积压上限 64 行 | 有界，防爆内存 |
| 取消 | 生成计数器 + `QPointer` 守卫 | 有 |

### 3.3 对象管理

| 项 | 现状 | 风险 |
|---|---|---|
| 模型行数上限 | 日志 256 行（`MainWindowData.cpp:400`） | 有界 |
| 有上限缓存 | 4 处（图标 16、位置 1024、搜索结果 8、托盘键 19） | 有界 |
| **无上限缓存** | **5 处**：`NodeNameDelegate::icons_`、`NodePresentation::assets`、`TrayController::icons`、`TrayController::menuIcons_`、`UiIcons::cache` | **本次未改，长跑有单调增长风险**（60 秒实测未见，但键空间随主题×DPI×尺寸扩张） |
| 页面对象 | `PageServices` 端口 + `PageObjects` 工厂 | 生命周期有测试 |

### 3.4 资源加载与释放

| 项 | 现状 | 评价 |
|---|---|---|
| 配置导入 | 500 节点 224 ms（5 节点 173 ms） | 线性、可接受 |
| 目录扫描/文件句柄 | 句柄 369–372，与节点数无关 | 未随规模增长 |
| timer 数量 | 26 常驻 / 12 采样（静态基线） | 已有棘轮；2 条 2000 ms 链可合并（未做） |
| 内核进程 | 独立进程，退出有 watchdog（45 s） | 有兜底 |

## 四、结论与后续

**已达成**：
- 得到首个可复现的实测基线（表一），可随时重跑：`MLASH_PERF_SECONDS=40 MLASH_PERF_NODES=500 MLASH_PERF_OUT=out.json mlash_perf_harness.exe`
- 修掉一个真实且严重的性能缺陷（`processMetrics` 56.6 ms/次），并把采样开销降低 86 倍

**未解决 / 后续项**：
1. 5 处无上限图标缓存（长跑风险，需加 LRU 上限）。
2. 两条 2000 ms 采样链（`connections` 与 `home-metrics`）未合并。
3. 本报告只覆盖 **headless（QCoreApplication）** 场景，**GUI（QApplication + 窗口 + 渲染）未测**——真实用户面对的负载更重，需另跑 GUI 场景。
4. 未测系统代理接管与隧道运行（资格平台不支持，见 `performance-audit-plan.md`）。

**声明**：以上数字均为本机实测，不代表其他机器；GUI 场景与真机并发场景未测，不得据此外推（VP5）。

## 五、优化项（按实测证据排序）

每项都标明"依据"（哪次实测）与"验收方式"（怎么证明有效）。**未测收益不写百分比**（VP6）。

| 编号 | 优化项 | 依据 | 预期方向 | 验收方式 |
|---|---|---|---|---|
| P1 | **数据页刷新改为按行 diff** | 500 节点下数据页切换 21.6 ms，是七页最慢；随规模放大 2.8× | 减少整表重建与重绘 | 同一夹具复测 `navigation_us[3]`，且新增"刷新后选中行/滚动位置不变"用例 |
| P2 | **5 处无界图标缓存加 LRU 上限** | `ui_resource_baseline.json` 的 `unbounded_icon_caches` 5 项 | 长跑内存不单调增长 | `measure_ui_resources.py` 该项归零；10 分钟 soak 的内存斜率不升 |
| P3 | **合并两条 2000 ms 采样链** | `connections` 与 `home-metrics` 同为 2000 ms，各自唤醒 | 减少空闲唤醒 | `perf.timer_callbacks` 下降；空闲 CPU 不升 |
| P4 | **审计 `processMetrics` 的剩余调用点** | 单次 56.6 ms，已从采样路径移除 | 防止再被放进热路径 | `grep processMetrics src/` 逐个确认；新增静态审计规则 |
| P5 | **GUI 私有内存 193 MiB 归因** | GUI 193.2 MiB vs headless 4.8 MiB，与节点数无关 | 判断是否为固定成本（字体/光栅缓冲/QSS） | 分段测量：仅 QApplication、仅空主窗口、加载样式表后、打开各页后，各采一次 |
| P6 | **真实平台对照测量** | 目前只有 offscreen 数据 | 确认 offscreen 是否失真 | 空闲机器上跑打包产物并外部采样 60 s |

**优先级**：P5/P6 是"先搞清楚再优化"，P1/P2/P3 是明确可动的，P4 是防回归。

### P5 的初步假设（待验证，不作结论）

GUI 与 headless 的差值（约 188 MiB 私有）与节点数无关，说明它来自**框架与渲染**而非数据。候选来源：
- 软件光栅化的 draw buffer（1000×700 双缓冲约 5.6 MiB，不足以解释 188 MiB）；
- 字体缓存与 QSS 解析；
- 窗口与 7 个视图的控件树（每个页面都预先构造）。

第 3 条最可能：`MainWindow` 在构造期即创建全部视图与页面对象（这是"切换快"的代价）。若成立，可考虑**按需构造页面**，但要先证明它值得——用 P5 的分段测量决定。
