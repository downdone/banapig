#include "platform/ProcessMetrics.h"
#include <QSysInfo>
namespace banapig {
Result processCounters(qint64) { return Result::fail("Unsupported: Windows 轻量资源测量"); }
Result processMemory(qint64) { return Result::fail("Unsupported: Windows 内存测量"); }
Result processMetrics(qint64) { return Result::fail("Unsupported: Windows 资源测量"); }
QJsonObject measurementEnvironment() { return {{"os",QSysInfo::prettyProductName()},{"controlled_vm_detected",false}}; }
}
