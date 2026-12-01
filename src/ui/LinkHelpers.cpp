#include "LinkHelpers.h"

#include "app/AppController.h"
#include "domain/LinkState.h"

namespace banapig {

bool tunnelHoldsResources(const AppController& controller) {
    const auto link = controller.tunnelLink();
    if (!link) return false;
    return link->owns(OwnsTun) || link->owns(OwnsRouteLease) ||
           link->session == LinkSession::Starting;
}

} // namespace banapig
