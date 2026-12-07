#include "domain/LocalizedText.h"
// CONTRACT owner=domain layer=domain
// invariant: provider draft edits preserve unrelated YAML and explicit reference identities
// forbidden: emitting secret source fields in validation text or mutating active files
// lifecycle: pure bounded transformation is validated before persistence
// tests: provider_edits_tests
// spec: docs/architecture.md
#include "domain/ProviderEdits.h"
#include <QCryptographicHash>
#include <QJsonDocument>
#include <QUrl>

namespace banapig {
QString providerSnapshotId(const QString& kind,const QString& name) { return "providers/"+QString::fromLatin1(QCryptographicHash::hash(kind.toUtf8()+name.toUtf8(),QCryptographicHash::Sha256).toHex().left(24))+".cache"; }
QString providerSourceSignature(const QJsonObject& provider) { QJsonObject source; for (const auto* key:{"kind","name","url","format","behavior"}) source[key]=provider.value(key).toString(); return QString::fromLatin1(QCryptographicHash::hash(QJsonDocument(source).toJson(QJsonDocument::Compact),QCryptographicHash::Sha256).toHex()); }
Result validateRuleProviderEdits(const QJsonObject& edits) {
    if (edits.size()>64||QJsonDocument(edits).toJson(QJsonDocument::Compact).size()>128*1024) return Result::fail(localized("ProviderEdits","Rule set declarations are limited to 64 entries and 128 KiB"));
    for (auto it=edits.begin();it!=edits.end();++it) {
        const auto name=it.key(); if (name.trimmed()!=name||name.isEmpty()||name.size()>128||name.contains(',')||name.contains('\n')||name.contains('\r')||name.contains(QChar::Null)) return Result::fail(localized("ProviderEdits","Rule set names must contain 1–128 characters without commas or line breaks"));
        if (it.value().isNull()) continue;
        if (!it.value().isObject()) return Result::fail(localized("ProviderEdits","A rule set declaration must be an object or an explicit removal marker")); const auto row=it.value().toObject();
        if (row.size()!=3||!row.value("url").isString()||!row.value("behavior").isString()||!row.value("format").isString()) return Result::fail(localized("ProviderEdits","Rule set declarations accept only URL, behavior and format"));
        const auto text=row.value("url").toString(); const QUrl url(text,QUrl::StrictMode); if (text.contains('\n')||text.contains('\r')||text.contains(QChar::Null)||text.size()>2048||!url.isValid()||url.scheme()!="https"||url.host().isEmpty()||!url.userInfo().isEmpty()||url.hasFragment()) return Result::fail(localized("ProviderEdits","Rule sets require an HTTPS URL without user credentials or fragments"));
        if (!QStringList{"domain","ipcidr","classical"}.contains(row.value("behavior").toString())||!QStringList{"yaml","text","mrs"}.contains(row.value("format").toString())) return Result::fail(localized("ProviderEdits","Unsupported rule set behavior or format"));
        if (row.value("format")=="mrs"&&row.value("behavior")=="classical") return Result::fail(localized("ProviderEdits","MRS supports domain/ipcidr only; use yaml or text for classical"));
    }
    return {};
}
Result applyRuleProviderEdits(YAML::Node& config,const QJsonObject& edits) {
    const auto valid=validateRuleProviderEdits(edits); if (!valid.ok||edits.isEmpty()) return valid;
    if (config["rule-providers"]&&!config["rule-providers"].IsMap()) return Result::fail(localized("ProviderEdits","Source rule-providers must be a mapping"));
    if (!config["rule-providers"]) config["rule-providers"]=YAML::Node(YAML::NodeType::Map);
    auto providers=config["rule-providers"];
    for (auto it=edits.begin();it!=edits.end();++it) { const auto name=it.key().toStdString(); if (it.value().isNull()) { providers.remove(name); continue; } const auto row=it.value().toObject(); YAML::Node definition(YAML::NodeType::Map); definition["type"]="http"; for (const auto* key:{"url","behavior","format"}) definition[key]=row.value(key).toString().toStdString(); providers[name]=definition; }
    return {};
}
}
