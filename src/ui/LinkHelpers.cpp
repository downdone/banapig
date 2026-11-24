#include "LinkHelpers.h"

#include "app/AppController.h"
#include "domain/LinkState.h"

namespace mlash {

bool tunnelHoldsResources(const AppController& controller) {
    const auto* link = findLink(controller.linkStates(), LinkKind::Tunnel);
    if (!link) return false;
    return link->owns(OwnsTun) || link->owns(OwnsRouteLease) ||
           link->session == LinkSession::Starting;
}

} // namespace mlash
