// CONTRACT owner=platform layer=platform
// invariant: unsupported platform mutations return explicit Unsupported results
// forbidden: simulating successful OS writes or installing Windows services
// lifecycle: stateless adapter returns without creating privileged state
// tests: engine, tun_tests
// spec: docs/architecture.md
#include "PlatformServices.h"
#include <QDir>

namespace banapig {
class UnsupportedServices final : public PlatformServices {
public:
    Result readProxy() override { return Result::fail("System proxy settings are not supported on this platform"); }
    Result writeProxy(const QJsonObject&) override { return readProxy(); }
    QJsonObject proxyTarget(int) const override { return {}; }
    bool proxyEnabled(const QJsonObject&) const override { return false; }
    Result autoStart(bool, const QString&) override { return Result::fail("Login startup is not supported on this platform"); }
    Result readAutoStart(const QString&) override { return autoStart(false, {}); }
    Result seal(const QByteArray&, QByteArray&) override { return Result::fail("Secret storage is not supported on this platform"); }
    Result open(const QByteArray&, QByteArray&) override { return Result::fail("Secret storage is not supported on this platform"); }
    Result secureDirectory(const QString& path) override { return QDir().mkpath(path) ? Result{} : Result::fail("Could not create the directory"); }
    Result attachChild(qint64) override { return Result::fail("Managed core processes are not supported on this platform"); }
    Result ownsTcpPort(qint64, int) override { return Result::fail("Core port identity verification is not supported on this platform"); }
};
std::shared_ptr<PlatformServices> createPlatformServices() { return std::make_shared<UnsupportedServices>(); }
std::shared_ptr<PlatformServices> createInstallerPlatformServices(bool) { return createPlatformServices(); }
}
