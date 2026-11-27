# 流量账本（TrafficLedger）

2026-11-27。为总览"本次运行累计 + 今日累计"提供唯一数据源。

## 所有权

- 代码：`src/domain/TrafficLedger.{h,cpp}`（纯值模块，无 I/O、无系统时钟）
- 测试：`tests/TrafficLedgerTests.cpp`（CTest `traffic_ledger_tests`，`unit` 标签）
- 持久化：由 app 层负责读写 `traffic-ledger.json`（数据目录根，原子写），domain 只做序列化。

## 语义

| 项 | 定义 |
|---|---|
| 本次运行累计（run） | 进程内累计，不落盘；重启归零 |
| 今日累计（today） | 落盘，跨重启保留；**日期任何变化都清零**（含跨日、时钟回拨、切时区） |
| 链路 | `proxy` / `tunnel` 两条独立计数（不求和） |
| 溢出 | 各方向饱和到 `2^63-1`，不回绕 |
| 坏数据 | 空账本 + `parseError`，不抛异常；`toJson` 前应检查 `valid()` |

**调用约定**：启动 `fromJson → rollover(now)`；每个采样 tick **先 `rollover(now)` 再 `add(link, up, down)`**。
漏调 `rollover` 时 `add` 仍写入旧日期桶，`snapshot(新日期)` 显示 0，下一次 `rollover` 会清零该桶。

## JSON schema（v1）

```json
{
  "schema": 1,
  "date": "2026-11-27",
  "proxy":  { "up": "1536",  "down": "81920" },
  "tunnel": { "up": "4096",  "down": "2048" }
}
```

- 字节一律用**十进制字符串**：`QJsonValue` 是 double，超过 `2^53` 会丢精度；解析时数字字面量 `>= 2^53` 直接拒绝。
- 未知字段、schema 不符、坏日期、负值、小数、非字符串大数 → 空账本 + `parseError`。
- 版本升级需保留旧字段的容错或提供迁移（当前 v1 未知字段整体拒绝，升级时必须改解析器）。

## 已知限制

1. 日期倒退按"新的一天"清零——时钟回拨会丢当日累计；若未来需要单调时钟语义，应改为记录 UTC 日并与当前日取最大。
2. 日累计只覆盖本模块接入后的采样；历史数据不回溯。

## 持久化层（TrafficLedgerStore）

- 文件：数据根下 `traffic-ledger.json`，明文 JSON；只写这一个文件，不碰 `state.dat` 与订阅目录。
- 上限 64 KiB；超大/损坏/符号链接/目录占位：load 报错并保持原文件不动，`add/save/flush` 全部拒绝，只有 `reset(now)` 能解锁。
- `load`：缺失=空账本（不建文件）；**跨日时内存归零并标 dirty**，下次 `flush` 覆写新日期。
- `add` 内部先 `rollover`；`flush` 仅在 dirty 时原子写；`save` 不隐式 rollover；`reset` 清空并允许重新落盘。
