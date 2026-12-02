#pragma once
#include "Types.h"
namespace banapig {
struct WireGuardProfile {
    QString id, name, candidate, active, lastGood, updated;
    QJsonObject summary;
};

}
