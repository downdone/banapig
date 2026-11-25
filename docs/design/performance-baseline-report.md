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