// CONTRACT owner=app layer=app
// invariant: import links have bounded validated structure before application delivery
// forbidden: executing arbitrary protocols or logging subscription-bearing links
// lifecycle: pure parsing returns an explicit rejected or validated value
// tests: protocol_tests
// spec: docs/architecture.md
#include <QCoreApplication>
#include "domain/LocalizedText.h"
#include "ProtocolLink.h"
#include <QUrl>
#include <QUrlQuery>
#include <QSet>
namespace banapig {
Result parseProtocolLink(const QString& link) {
    if (link.size()>8192||link.toUtf8().size()>16384||link.contains(QChar::Null)) return Result::fail(localized("ProtocolLink","The Banapig import link exceeds the size limit")); const QUrl url(link,QUrl::StrictMode);
    if (!url.isValid()||url.scheme()!="banapig"||url.host()!="import"||(!url.path().isEmpty()&&url.path()!="/")||!url.userInfo().isEmpty()||url.port()!=-1||url.hasFragment()) return Result::fail(localized("ProtocolLink","Only banapig://import?url=… subscription confirmation links are supported"));
    const auto items=QUrlQuery(url).queryItems(QUrl::FullyDecoded); QSet<QString> seen; QString source,name;
    for (const auto& item:items) { if (seen.contains(item.first)||!QStringList{"url","name"}.contains(item.first)) return Result::fail(localized("ProtocolLink","The import link contains duplicate or unknown parameters")); seen.insert(item.first); if (item.first=="url") source=item.second; else name=item.second; }
    const QUrl target(source,QUrl::StrictMode); if (source.size()>4096||!target.isValid()||target.scheme()!="https"||target.host().isEmpty()||!target.userInfo().isEmpty()||target.hasFragment()) return Result::fail(localized("ProtocolLink","The subscription URL must be a complete HTTPS URL without credentials or a fragment"));
    if (name.size()>120||name.trimmed()!=name) return Result::fail(localized("ProtocolLink","Invalid import link name")); for (const auto ch:name+source) if (ch.isNull()||ch.category()==QChar::Other_Control) return Result::fail(localized("ProtocolLink","The import link contains control characters"));
    return {true,{},{{"url",source},{"name",name},{"host",target.host()}}};
}
}
