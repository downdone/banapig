#pragma once
#include <QString>
namespace banapig {
// One cancellable user intent, separate from the internal runtime operation.
struct WebsiteTestRequest { QString id, profileId, node, targetId; };
}
