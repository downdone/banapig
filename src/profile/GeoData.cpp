// CONTRACT owner=profile layer=profile
// invariant: Geo downloads are checked before becoming the default snapshot
// forbidden: replacing active version files during a default-data update
// lifecycle: bounded worker staging and hash manifest precede atomic publication
// tests: geo_tests, geo_dependency_tests
// spec: docs/architecture.md
#include "GeoData.h"
#include "domain/LocalizedText.h"
#include "domain/Validation.h"
#include "common/AtomicFile.h"
#include <QJsonArray>
#include <QJsonDocument>
#include <QDateTime>
#include <QCryptographicHash>
#include <QDir>
#include <QFileInfo>
#include <yaml-cpp/yaml.h>

namespace banapig {
namespace {
const QStringList names{"country.mmdb","geoip.dat","geosite.dat","asn.mmdb"};
QString hash(const QByteArray& bytes) { return QString::fromLatin1(QCryptographicHash::hash(bytes,QCryptographicHash::Sha256).toHex()); }
bool validStage(const QString& root,const QString& path) {
    const auto info=QFileInfo(path); const auto parent=QFileInfo(root).canonicalFilePath();
    return !parent.isEmpty()&&info.isDir()&&!info.isSymLink()&&info.fileName().startsWith("geo-update-")&&info.canonicalFilePath().startsWith(parent+'/',Qt::CaseInsensitive)&&QFileInfo(info.canonicalFilePath()).absolutePath().compare(parent,Qt::CaseInsensitive)==0;
}
}
QUrl GeoData::source(const QString& name) { return names.contains(name)?QUrl("https://github.com/MetaCubeX/meta-rules-dat/releases/download/latest/"+(name=="asn.mmdb"?QString("GeoLite2-ASN.mmdb"):name)):QUrl(); }
Result GeoData::inspect(const QString& root,const QString& activeWork) {
    if (QFileInfo(root+"/geodata").isSymLink()) return Result::fail(localized("GeoData","The default Geo directory is a link; it was not read"));
    QJsonArray rows; QByteArray metadata; QJsonObject records;
    if (readFile(root+"/geodata/manifest.json",metadata,1024*1024).ok) for (const auto& value : QJsonDocument::fromJson(metadata).object().value("files").toArray()) { const auto record=value.toObject(); records[record.value("name").toString()]=record; }
    for (const auto& location : QStringList{root+"/geodata",activeWork}) {
        if (location.isEmpty()) continue;
        for (const auto& info : QDir(location).entryInfoList(QDir::Files|QDir::NoSymLinks)) {
            const auto name=info.fileName().toLower(); if (!QStringList{"country.mmdb","geoip.db","geoip.metadb","geoip.dat","geosite.dat","asn.mmdb"}.contains(name)) continue;
            QByteArray bytes; const auto read=readFile(info.absoluteFilePath(),bytes,128*1024*1024); if (!read.ok) return read;
            const auto record=records.value(name).toObject(); const auto digest=hash(bytes); const bool active=location==activeWork;
            rows.append(QJsonObject{{"name",name},{"scope",active?"active":"default"},{"bytes",double(bytes.size())},{"sha256",digest},{"origin",active?QString("active"):record.value("origin").toString()},{"updated_utc",active?info.lastModified().toUTC().toString(Qt::ISODate):record.value("updated_utc").toString(info.lastModified().toUTC().toString(Qt::ISODate))},{"hash_matches",record.contains("sha256")&&record.value("sha256").toString()==digest}});
        }
    }
    QString policy="none";bool customSource=false;
    if(!activeWork.isEmpty()){
        QByteArray bytes;
        if(readFile(activeWork+"/config.yaml",bytes).ok){
            try{const auto config=YAML::Load(bytes.toStdString());policy=config["geo-auto-update"].as<bool>(false)?"automatic":"manual";customSource=bool(config["geox-url"]);}
            catch(const YAML::Exception&){policy="unreadable";}
        }else policy="unreadable";
    }
    return {true,{},{{"files",rows},{"policy_code",policy},{"custom_source",customSource}}};
}
Result GeoData::stage(ProfileStore& store,const QString& name,const QByteArray& bytes) {
    if (!names.contains(name)||bytes.isEmpty()||bytes.size()>128*1024*1024) return Result::fail(localized("GeoData","Invalid Geo file name or size"));
    const auto stage=store.root()+"/geo-update-"+newId();
    // The store creates private ACLs when importing; the staging directory needs them too.
    const auto directory=store.createPrivateDirectory(stage); if (!directory.ok) return directory;
    auto result=writeAtomic(stage+'/'+name,bytes); if (!result.ok) { discard(store.root(),stage); return result; }
    const QString rule=name=="geosite.dat"?"GEOSITE,cn,DIRECT":name=="asn.mmdb"?"IP-ASN,13335,DIRECT":"GEOIP,CN,DIRECT";
    const QByteArray config="mixed-port: 0\nallow-lan: false\nmode: rule\ngeo-auto-update: false\ngeodata-mode: "+QByteArray(name=="geoip.dat"?"true":"false")+"\ngeox-url: {geoip: 'http://127.0.0.1:1/disabled', mmdb: 'http://127.0.0.1:1/disabled', geosite: 'http://127.0.0.1:1/disabled', asn: 'http://127.0.0.1:1/disabled'}\nrules: ['"+rule.toUtf8()+"','MATCH,DIRECT']\n";
    result=writeAtomic(stage+"/config.yaml",config); if (!result.ok) { discard(store.root(),stage); return result; }
    return {true,{},{{"stage",stage},{"name",name},{"sha256",hash(bytes)}}};
}
Result GeoData::commit(ProfileStore& store,const Result& staged) {
    const auto stage=staged.data.value("stage").toString(),name=staged.data.value("name").toString();
    if (!staged.ok||!validStage(store.root(),stage)||!names.contains(name)||QFileInfo(stage+'/'+name).isSymLink()||QFileInfo(store.root()+"/geodata").isSymLink()) return Result::fail(localized("GeoData","Invalid staged Geo snapshot"));
    QByteArray bytes; auto result=readFile(stage+'/'+name,bytes,128*1024*1024); if (!result.ok||hash(bytes)!=staged.data.value("sha256").toString()) { discard(store.root(),stage); return Result::fail(localized("GeoData","The Geo file changed during validation; it was not replaced")); }
    QJsonObject provenance; QByteArray metadata;
    if (readFile(store.root()+"/geodata/manifest.json",metadata,1024*1024).ok) for (const auto& value : QJsonDocument::fromJson(metadata).object().value("files").toArray()) { const auto record=value.toObject(); provenance[record.value("name").toString()]=record; }
    for (const auto& info : QDir(store.root()+"/geodata").entryInfoList(QDir::Files)) {
        const auto other=info.fileName().toLower(); if (other==name||!QStringList{"country.mmdb","geoip.db","geoip.metadb","geoip.dat","geosite.dat","asn.mmdb"}.contains(other)) continue;
        if (info.isSymLink()) { discard(store.root(),stage); return Result::fail(localized("GeoData","An existing Geo file is a link; it was not merged")); }
        result=readFile(info.absoluteFilePath(),bytes,128*1024*1024);
        const auto expected=provenance.value(other).toObject().value("sha256").toString(); if (result.ok&&!expected.isEmpty()&&expected!=hash(bytes)) result=Result::fail(localized("GeoData","An existing Geo snapshot hash changed; it was not merged. Import the file again"));
        if (result.ok) result=writeAtomic(stage+'/'+other,bytes); if (!result.ok) { discard(store.root(),stage); return result; }
    }
    provenance[name]=QJsonObject{{"origin",source(name).toString()},{"updated_utc",QDateTime::currentDateTimeUtc().toString(Qt::ISODate)}};
    result=store.importGeoData(stage,provenance); discard(store.root(),stage); return result;
}
void GeoData::discard(const QString& root,const QString& stage) { if (validStage(root,stage)) QDir(stage).removeRecursively(); }
}
