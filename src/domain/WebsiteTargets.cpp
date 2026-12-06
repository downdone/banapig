#include "LocalizedText.h"
// CONTRACT owner=domain layer=domain
// invariant: stored target identifiers and HTTP URLs are bounded and uniquely validated
// forbidden: accepting malformed target lists or silently reassigning stored identities
// lifecycle: pure format conversion; explicit test runs own all requests
// tests: website_tests
// spec: docs/architecture.md
#include "WebsiteTargets.h"
#include <QRegularExpression>
#include <QSet>
#include <QUrl>

namespace banapig {
Result validateWebsiteTargets(const QJsonArray& targets) {
    if (targets.size() > 24) return Result::fail(localized("WebsiteTargets","At most 24 test targets"));
    QSet<QString> ids; static const QRegularExpression idPattern("^[a-z0-9-]{1,64}$");
    for (int i = 0; i < targets.size(); ++i) {
        const auto item = targets[i].toObject(); const auto id = item.value("id").toString(), name = item.value("name").toString(), address = item.value("url").toString(); const QUrl url(address,QUrl::StrictMode);
        if (!targets[i].isObject() || !idPattern.match(id).hasMatch() || ids.contains(id) || name.trimmed().isEmpty() || name.size()>64 || name.contains(QChar::LineFeed) || name.contains(QChar::CarriageReturn) || address.size()>2048 || !url.isValid() || url.scheme()!="https" || url.host().isEmpty() || !url.userInfo().isEmpty() || url.hasFragment() || (item.contains("mark") && (!item.value("mark").isString() || item.value("mark").toString().size()>8))) return Result::fail(localized("WebsiteTargets","Target %1 is invalid: use a 1–64 character name and an HTTPS URL without credentials or fragments; IDs must be unique").arg(i+1));
        ids.insert(id);
    }
    return {};
}
}
