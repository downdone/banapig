// CONTRACT owner=domain layer=domain
// invariant: rule ordering and syntax are validated before a draft replaces saved edits
// forbidden: dropping existing rules on a failed parse or mutating running configuration
// lifecycle: pure bounded draft conversion; Controller owns commit
// tests: rules_tests
// spec: docs/architecture.md
#include "domain/RuleDraft.h"
#include <QJsonArray>
#include <QHash>
#include <QCoreApplication>

namespace banapig {
QStringList RuleDraft::types() { return {"DOMAIN-SUFFIX","DOMAIN","DOMAIN-KEYWORD","IP-CIDR","IP-CIDR6","SRC-IP-CIDR","SRC-PORT","DST-PORT","PROCESS-NAME","PROCESS-NAME-WILDCARD","PROCESS-NAME-REGEX","PROCESS-PATH","PROCESS-PATH-WILDCARD","PROCESS-PATH-REGEX","GEOIP","GEOSITE","RULE-SET","MATCH"}; }
QString RuleDraft::label(const QString& type) {
    static const QHash<QString,const char*> labels{
        {"DOMAIN-SUFFIX",QT_TRANSLATE_NOOP("RuleDraft","Domain suffix")},{"DOMAIN",QT_TRANSLATE_NOOP("RuleDraft","Exact domain")},{"DOMAIN-KEYWORD",QT_TRANSLATE_NOOP("RuleDraft","Domain keyword")},
        {"IP-CIDR",QT_TRANSLATE_NOOP("RuleDraft","Destination IPv4 subnet")},{"IP-CIDR6",QT_TRANSLATE_NOOP("RuleDraft","Destination IPv6 subnet")},{"SRC-IP-CIDR",QT_TRANSLATE_NOOP("RuleDraft","Source IP subnet")},
        {"SRC-PORT",QT_TRANSLATE_NOOP("RuleDraft","Source port")},{"DST-PORT",QT_TRANSLATE_NOOP("RuleDraft","Destination port")},
        {"PROCESS-NAME",QT_TRANSLATE_NOOP("RuleDraft","Process name (exact)")},{"PROCESS-NAME-WILDCARD",QT_TRANSLATE_NOOP("RuleDraft","Process name (wildcard)")},{"PROCESS-NAME-REGEX",QT_TRANSLATE_NOOP("RuleDraft","Process name (regex)")},
        {"PROCESS-PATH",QT_TRANSLATE_NOOP("RuleDraft","Process path (exact)")},{"PROCESS-PATH-WILDCARD",QT_TRANSLATE_NOOP("RuleDraft","Process path (wildcard)")},{"PROCESS-PATH-REGEX",QT_TRANSLATE_NOOP("RuleDraft","Process path (regex)")},
        {"GEOIP",QT_TRANSLATE_NOOP("RuleDraft","IP region")},{"GEOSITE",QT_TRANSLATE_NOOP("RuleDraft","Site category")},{"RULE-SET",QT_TRANSLATE_NOOP("RuleDraft","Rule set")},{"MATCH",QT_TRANSLATE_NOOP("RuleDraft","Remaining traffic")}};
    return labels.contains(type)?QCoreApplication::translate("RuleDraft",labels.value(type))+" · "+type:type;
}
QString RuleDraft::policyLabel(const QString& policy) {
    if(policy=="DIRECT")return QCoreApplication::translate("RuleDraft","Direct · DIRECT");
    if(policy=="REJECT")return QCoreApplication::translate("RuleDraft","Block · REJECT");
    return policy;
}
QStringList RuleDraft::fields(const QString& rule) { const auto parts=rule.split(','); const bool match=parts.value(0)=="MATCH"; return {parts.value(0),match?QString():parts.value(1),parts.value(match?1:2),parts.value(match?2:3)}; }
QString RuleDraft::compose(const QStringList& fields) { QStringList value; for (const auto& field:fields) value.append(field.trimmed()); return value.value(0)+','+(value.value(0)=="MATCH"?QString():value.value(1)+',')+value.value(2)+(value.value(3).isEmpty()?QString():','+value.value(3)); }
QJsonObject RuleDraft::snapshot(const Profile& profile) { return {{"candidate",profile.candidate},{"active",profile.active},{"provider_edits",profile.ruleProviderEdits},{"prepend",QJsonArray::fromStringList(profile.customRules)},{"append",QJsonArray::fromStringList(profile.appendRules)},{"disabled",QJsonArray::fromStringList(profile.disabledRules)}}; }
Result RuleDraft::check(const QStringList& rules,const QSet<QString>& targets,const QSet<QString>& providers,bool references,const QString& location) {
    const auto bad=[&](int row,int column,const QString& code,const QString& reason,const QString& suggestion) { const auto path=location+'['+QString::number(row)+']'; return Result{false,QCoreApplication::translate("RuleDraft","%1: %2. %3").arg(path,reason,suggestion),{{"row",row+1},{"column",column},{"code",code},{"path",path},{"reason",reason},{"suggestion",suggestion}}}; };
    if (rules.size()>256) return bad(256,0,"RULE_LIMIT",QCoreApplication::translate("RuleDraft","More than 256 rules"),QCoreApplication::translate("RuleDraft","Reduce the number of rules"));
    for (int row=0;row<rules.size();++row) {
        const auto text=rules[row].trimmed(); const auto parts=text.split(','); const auto type=parts.value(0); const bool match=type=="MATCH"; const int count=match?2:3;
        if (text.size()>1024||text.contains('\n')||text.contains('\r')||text.contains(QChar::Null)||!types().contains(type)||(parts.size()!=count&&parts.size()!=count+1)) return bad(row,0,"CUSTOM_RULE",QCoreApplication::translate("RuleDraft","Invalid rule type or field count"),QCoreApplication::translate("RuleDraft","Choose a supported type and check comma-separated fields"));
        if (!match&&parts.value(1).trimmed().isEmpty()) return bad(row,1,"CUSTOM_RULE",QCoreApplication::translate("RuleDraft","The match value is empty"),QCoreApplication::translate("RuleDraft","Enter a domain, subnet, port or process"));
        const auto target=parts.value(count-1).trimmed(); if (target.isEmpty()||(references&&!targets.contains(target))) return bad(row,2,"CUSTOM_RULE",QCoreApplication::translate("RuleDraft","Invalid target policy"),QCoreApplication::translate("RuleDraft","Choose a node or policy group from this subscription"));
        if (parts.size()==count+1&&(parts.last()!="no-resolve"||!QStringList{"IP-CIDR","IP-CIDR6","SRC-IP-CIDR","GEOIP","RULE-SET"}.contains(type))) return bad(row,3,"RULE_OPTION",QCoreApplication::translate("RuleDraft","This rule does not support the option"),QCoreApplication::translate("RuleDraft","Only supported IP, Geo and rule-set types accept no-resolve"));
        if (references&&type=="RULE-SET"&&!providers.contains(parts.value(1))) return bad(row,1,"RULE_SET_REFERENCE",QCoreApplication::translate("RuleDraft","The rule set is not declared"),QCoreApplication::translate("RuleDraft","Choose a declared rule-provider name"));
    }
    return {};
}
}
