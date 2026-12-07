#include "domain/LocalizedText.h"
#include <QCoreApplication>
#include "Validation.h"
#include "ConnectionColumns.h"
#include "ConnectionViewPrefs.h"
#include <QJsonArray>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QSet>
#include <QUrl>
#include <QUuid>

namespace banapig {

Result normalizeProxyBypass(const QString& text) {
    if (text.size()>2048||text.contains(QChar::Null)) return Result::fail(localized("ProxyBypass","Proxy exclusions are limited to 2048 characters")); QString input=text; input.replace('\r','\n'); input.replace('\n',';'); QStringList entries; QSet<QString> seen; static const QRegularExpression token("^[A-Za-z0-9.*_:\\[\\]-]{1,253}$");
    for (auto entry:input.split(';',Qt::SkipEmptyParts)) { entry=entry.trimmed(); if (entry.isEmpty()) continue; if (entry!="<local>"&&!token.match(entry).hasMatch()) return Result::fail(localized("ProxyBypass","Use host/IP patterns, * or <local>; do not enter URLs, paths or credentials")); if (!seen.contains(entry.toLower())) { seen.insert(entry.toLower()); entries.append(entry); } }
    if (entries.size()>64) return Result::fail(localized("ProxyBypass","Proxy exclusions are limited to 64 entries")); return {true,{},{{"bypass",entries.join(';')}}};
}

bool validAppearance(const QString& appearance,int scale) { return QStringList{"system","light","dark"}.contains(appearance)&&QList<int>{90,100,110,120}.contains(scale); }

Result validateConnectionView(const QJsonObject& object) {
    // 规则由类型自身拥有（原则 9/10）；此处只转发，避免两份实现各自演化。
    return ConnectionViewPrefs::fromJson(object).valid();
}

bool validTestUrl(const QString& text) {
    const QUrl url(text, QUrl::StrictMode);
    return text.size() <= 2048 && url.isValid() && QStringList{"http", "https"}.contains(url.scheme()) && !url.host().isEmpty() && url.userInfo().isEmpty() && !url.hasFragment();
}

Result validateNodePreferences(const QJsonObject& object) {
    const auto bad=[] { return Result::fail(localized("Validation","Node preferences have an invalid format or exceed the limits")); };
    if (QJsonDocument(object).toJson(QJsonDocument::Compact).size()>256*1024) return bad();
    const auto name=[](const QString& text) { return !text.isEmpty()&&text.size()<=512&&!text.contains(QChar::Null)&&!text.contains('\n')&&!text.contains('\r'); };
    for (auto it=object.begin();it!=object.end();++it) if (!QStringList{"favorites","common_groups","groups","last_group","disconnect_affected"}.contains(it.key())) return bad();
    for (const auto* key:{"favorites","common_groups"}) if (object.contains(key)) {
        const auto value=object.value(key); if (!value.isArray()||value.toArray().size()>512) return bad(); QSet<QString> seen;
        for (const auto& item:value.toArray()) if (!item.isString()||!name(item.toString())||seen.contains(item.toString())) return bad(); else seen.insert(item.toString());
    }
    if (object.contains("last_group")&&(!object.value("last_group").isString()||!name(object.value("last_group").toString()))) return bad();
    if (object.contains("disconnect_affected")&&!object.value("disconnect_affected").isBool()) return bad();
    if (object.contains("groups")) {
        if (!object.value("groups").isObject()||object.value("groups").toObject().size()>256) return bad(); const auto groups=object.value("groups").toObject();
        for (auto it=groups.begin();it!=groups.end();++it) {
            if (!name(it.key())||!it.value().isObject()) return bad(); const auto row=it.value().toObject();
            for (auto field=row.begin();field!=row.end();++field) {
                if (field.key()=="test_url") { if (!field.value().isString()||(!field.value().toString().isEmpty()&&!validTestUrl(field.value().toString()))) return bad(); }
                else if (field.key()=="view"||field.key()=="sort") { const auto n=field.value().toInt(-1); if (!field.value().isDouble()||field.value().toDouble()!=n||n<0||n>(field.key()=="view"?1:2)) return bad(); }
                else return bad();
            }
        }
    }
    return {};
}

QString newId() { return QUuid::createUuid().toString(QUuid::WithoutBraces); }

bool isId(const QString& id) {
    static const QRegularExpression expression("^[a-f0-9]{8}-[a-f0-9]{4}-[a-f0-9]{4}-[a-f0-9]{4}-[a-f0-9]{12}$");
    return expression.match(id).hasMatch();
}

} // namespace banapig
