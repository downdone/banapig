// CONTRACT owner=core layer=core
// invariant: API payloads become bounded typed observations before consumers use them
// forbidden: promoting malformed fields to readiness or retaining raw API payload as UI state
// lifecycle: pure per-response conversion; owning session decides freshness
// tests: core_dto_tests
// spec: docs/architecture.md
#include "domain/LocalizedText.h"
#include "CoreDtos.h"
#include <cmath>

namespace banapig {

CoreObservation<CoreVersionInfo> parseMihomoVersion(Result response) {
    CoreObservation<CoreVersionInfo> observed{std::move(response), {}};
    if (!observed.ok()) return observed;
    const auto value = observed.result.data.value("version");
    if (!value.isString() || value.toString().trimmed().isEmpty()) {
        observed.result = Result::fail(localized("CoreDtos","The core response does not contain a valid version"));
        return observed;
    }
    observed.value.version = value.toString();
    return observed;
}

CoreObservation<CoreConfigInfo> parseMihomoConfig(Result response) {
    CoreObservation<CoreConfigInfo> observed{std::move(response), {}};
    if (!observed.ok()) return observed;
    const auto port = observed.result.data.value("mixed-port");
    const auto mode = observed.result.data.value("mode");
    const auto tun = observed.result.data.value("tun");
    if (!port.isDouble() || !std::isfinite(port.toDouble()) || std::floor(port.toDouble()) != port.toDouble() ||
        port.toDouble() < 1 || port.toDouble() > 65535 ||
        !mode.isString() || mode.toString().trimmed().isEmpty() ||
        (!tun.isUndefined() && !tun.isObject()) ||
        (tun.isObject() && !tun.toObject().value("enable").isBool())) {
        observed.result = Result::fail(localized("CoreDtos","The core configuration response contains invalid fields"));
        return observed;
    }
    observed.value.mixedPort = port.toInt();
    observed.value.mode = mode.toString().toLower();
    observed.value.tunEnabled = tun.toObject().value("enable").toBool();
    return observed;
}

CoreObservation<CoreProxyGroups> parseMihomoProxies(Result response) {
    CoreObservation<CoreProxyGroups> observed{std::move(response), {}};
    if (!observed.ok()) return observed;
    const auto groups = observed.result.data.value("proxies");
    if (!groups.isObject()) {
        observed.result = Result::fail(localized("CoreDtos","The core proxy group response contains invalid fields"));
        return observed;
    }
    observed.value.groups = groups.toObject();
    return observed;
}

} // namespace banapig
