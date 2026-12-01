#pragma once
#include "domain/Types.h"
namespace banapig {
// Internal Windows adapter; production callers pass the fixed banapig class key.
Result readProtocolRegistry(const QString& path,const QString& executable);
Result writeProtocolRegistry(const QString& path,const QString& executable,bool enabled);
}
