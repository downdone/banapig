#include "domain/LocalizedText.h"
// CONTRACT owner=profile layer=profile
// invariant: provider edits retain source identity and explicit per-provider download policy
// forbidden: replacing unrelated providers or logging their credential-bearing source
// lifecycle: pure draft transformation precedes Controller validation and commit
// tests: provider_edits_tests
// spec: docs/architecture.md
#include "ProviderPolicy.h"
#include <QJsonDocument>
#include <QRegularExpression>
#include <cmath>
namespace banapig {
Result validateProviderPolicies(const QJsonObject& policies) {
    static const QRegularExpression id("^providers/[0-9a-f]{24}\\.cache$");
    if (policies.size()>64||QJsonDocument(policies).toJson(QJsonDocument::Compact).size()>64*1024) return Result::fail(localized("ProviderPolicy","Provider policies are limited to 64 entries and 64 KiB per subscription"));
    for (auto it=policies.begin();it!=policies.end();++it) {
        if (!id.match(it.key()).hasMatch()||!it.value().isObject()) return Result::fail(localized("ProviderPolicy","Invalid provider policy identity or object"));
        const auto row=it.value().toObject(); for (auto field=row.begin();field!=row.end();++field) if (!QStringList{"download","automatic","hours"}.contains(field.key())) return Result::fail(localized("ProviderPolicy","Provider policy contains unknown fields"));
        if (row.contains("automatic")&&!row.value("automatic").isBool()) return Result::fail(localized("ProviderPolicy","Provider automatic update must be a boolean"));
        if (row.contains("hours")&&(!row.value("hours").isDouble()||std::floor(row.value("hours").toDouble())!=row.value("hours").toDouble()||row.value("hours").toInt()<1||row.value("hours").toInt()>168)) return Result::fail(localized("ProviderPolicy","Provider update interval must be 1–168 hours"));
        if (row.contains("download")) {
    if (!row.value("download").isObject()) return Result::fail(localized("ProviderPolicy","Invalid provider download policy format"));
    const auto object=row.value("download").toObject();
    const QStringList allowed{"route","user_agent","timeout_seconds","proxy_host","proxy_port"};
    for (const auto& key : object.keys()) if (!allowed.contains(key)) return Result::fail(localized("ProviderPolicy","Provider download policy contains unknown fields"));
    if (!object.value("route").isString()||!object.value("user_agent").isString()||
        !object.value("timeout_seconds").isDouble()||object.value("timeout_seconds").toDouble()!=object.value("timeout_seconds").toInt()||
        !DownloadPolicy::fromJson(object).valid()) return Result::fail(localized("ProviderPolicy","Invalid provider download route, User-Agent, timeout or proxy port"));
}
    }
    return {};
}
QDateTime providerNextDue(const QJsonObject& policy,const QString& updated,const QJsonObject& attempt,const QDateTime& now) {
    if (!policy.value("automatic").toBool()) return {};
    const auto retry=QDateTime::fromString(attempt.value("retry_at").toString(),Qt::ISODate); if (attempt.value("failures").toInt()>0&&retry.isValid()) return retry;
    const auto last=QDateTime::fromString(updated,Qt::ISODate); return !last.isValid()||last>now?now:last.addSecs(policy.value("hours").toInt(12)*3600);
}
Result findDueProvider(ProfileStore& store,const QVector<Profile>& profiles,const Settings& settings,const QHash<QString,QJsonObject>& attempts,int cursor,const QDateTime& now) {
    for (int offset=0;offset<profiles.size();++offset) {
        const int index=(cursor+offset)%profiles.size(); const auto& profile=profiles[index]; bool automatic=false; for (auto it=profile.providerPolicies.begin();it!=profile.providerPolicies.end();++it) automatic|=it.value().toObject().value("automatic").toBool(); if (!automatic) continue;
        const auto inspected=store.inspectProviders(profile,profile.candidate,settings); if (!inspected.ok) continue;
        for (const auto& value:inspected.data.value("providers").toArray()) { const auto row=value.toObject(); const auto id=row.value("id").toString(); const auto config=profile.providerPolicies.value(id).toObject(); if (row.value("type")!="http"||!config.value("automatic").toBool()) continue; const auto due=providerNextDue(config,row.value("updated_utc").toString(),attempts.value(profile.id+'/'+id),now); if (due.isValid()&&due<=now) return {true,{},{{"profile",profile.id},{"provider",id},{"candidate",profile.candidate},{"policy",config},{"cursor",index+1}}}; }
    }
    return {};
}
}
