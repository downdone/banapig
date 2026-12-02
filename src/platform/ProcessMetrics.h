#pragma once
#include "domain/Types.h"
namespace banapig {
Result processMetrics(qint64 pid);
Result processMemory(qint64 pid);
// 轻量计数：私有字节、工作集、句柄。**不含线程数**——线程数需要枚举系统全部线程（单次约 70 ms），
// 只在确实需要时用 processMetrics()。高频采样一律用本函数。
Result processCounters(qint64 pid);
QJsonObject measurementEnvironment();
}
