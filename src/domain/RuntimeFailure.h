#pragma once
#include "Types.h"
namespace banapig {
// Codes are checked against ErrorCategory by architecture_metrics.
inline Result runtimeFailure(const QString& code,const QString& message) {
    if (code.isEmpty()) return Result::fail(message);
    return {false,message,{{"code",code}}};
}
}
