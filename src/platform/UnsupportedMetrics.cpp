#include "platform/ProcessMetrics.h"
#include <QSysInfo>
namespace banapig {
Result processCounters(qint64) { return Result::fail("Unsupported: lightweight Windows resource counters"); }
Result processMemory(qint64) { return Result::fail("Unsupported: Windows memory measurement"); }
Result processMetrics(qint64) { return Result::fail("Unsupported: Windows resource measurement"); }
QJsonObject measurementEnvironment() { return {{"os",QSysInfo::prettyProductName()},{"controlled_vm_detected",false}}; }
}
