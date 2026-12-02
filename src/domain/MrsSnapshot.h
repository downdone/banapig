#pragma once
#include "domain/Types.h"
namespace banapig {
// Validate frozen bytes before they reach the core's allocation-based reader.
Result inspectMrs(const QByteArray& compressed, const QString& expectedBehavior = {});
}
