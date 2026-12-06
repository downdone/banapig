#include <QCoreApplication>
// CONTRACT owner=domain layer=domain
// invariant: TUN form serialization preserves hidden options and explicit routing intent
// forbidden: clearing unshown parameters or writing interface state from option conversion
// lifecycle: pure validated options precede the owned privileged transaction
// tests: tun_tests
// spec: docs/architecture.md
#include "TunOptions.h"
#include <QHostAddress>
#include <QRegularExpression>
#include <QSet>

namespace banapig {
QJsonObject tunOptionsJson(const Settings& s) { return {{"enabled",s.tunEnabled},{"stack",s.tunStack},{"strict_route",s.tunStrictRoute},{"mtu",s.tunMtu},{"dns_hijack",s.tunDnsHijack},{"exclude_routes",QJsonArray::fromStringList(s.tunExcludeRoutes)}}; }
Result normalizeTunRoutes(const QString& text) {
    if (text.size()>4096) return Result::fail(QCoreApplication::translate("Tun","TUN exclusions are limited to 4096 characters and 64 subnets"));
    QStringList routes; QSet<QString> seen;
    for (const auto& part:text.split(QRegularExpression("[\\s,;]+"),Qt::SkipEmptyParts)) {
        if (part.count('/')!=1 || !QRegularExpression("^[0-9a-fA-F:.]+/[0-9]{1,3}$").match(part).hasMatch()) return Result::fail(QCoreApplication::translate("Tun","Use IPv4/IPv6 CIDR subnets, for example 192.168.0.0/16"));
        const auto network=QHostAddress::parseSubnet(part); const int maximum=network.first.protocol()==QAbstractSocket::IPv4Protocol?32:128;
        if (network.first.isNull()||network.second<1||network.second>maximum) return Result::fail(QCoreApplication::translate("Tun","Invalid TUN exclusion; the entire default route /0 cannot be excluded"));
        const auto canonical=network.first.toString()+'/'+QString::number(network.second); if (!seen.contains(canonical)) { seen.insert(canonical); routes.append(canonical); } if (routes.size()>64) return Result::fail(QCoreApplication::translate("Tun","TUN exclusions are limited to 64 subnets"));
    }
    return {true,{},{{"routes",QJsonArray::fromStringList(routes)}}};
}
bool validTunOptions(const Settings& s) {
    const auto checked=normalizeTunRoutes(s.tunExcludeRoutes.join('\n'));
    return QStringList{"mixed","system","gvisor"}.contains(s.tunStack)&&s.tunMtu>=1280&&s.tunMtu<=9000&&checked.ok&&checked.data.value("routes").toArray()==QJsonArray::fromStringList(s.tunExcludeRoutes);
}
}
