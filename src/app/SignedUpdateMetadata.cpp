// CONTRACT owner=app layer=app
// invariant: signed raw metadata must match exact version, channel, platform and assets
// forbidden: unsigned fallback or network-provided trust keys
// lifecycle: bounded pure verification before any downloadable candidate is exposed
// tests: app_update_tests
// spec: docs/adr/0092-signed-update-metadata.md
#include <QCoreApplication>
#include "domain/LocalizedText.h"
#include "SignedUpdateMetadata.h"
#include "UpdateTrust.h"
#include <QCryptographicHash>
#include <QJsonDocument>
#include <QJsonArray>
#include <QRegularExpression>
#include <QSet>
#include <algorithm>

namespace banapig {
std::vector<UpdateTrustKey> releaseTrustKeys(){
    std::vector<UpdateTrustKey> keys;
    for(const auto item:QJsonDocument::fromJson(QByteArray(BanapigUpdateTrust)).object().value("keys").toArray()){
        const auto key=item.toObject();keys.push_back({key.value("key_id").toString(),QByteArray::fromHex(key.value("x").toString().toLatin1()),QByteArray::fromHex(key.value("y").toString().toLatin1())});
    }
    return keys;
}
Result verifySignedUpdateMetadata(const QByteArray& manifest,const QByteArray& envelope,const SignedUpdateIdentity& expected,
                                  const std::vector<UpdateTrustKey>& keys,UpdateVerifier verifier){
    const auto fail=[] {return Result::fail(localized("SignedUpdateMetadata","Update signature or release identity verification failed; retry or check the release page. The current application is unchanged"));};
    if(manifest.isEmpty()||manifest.size()>65536||envelope.isEmpty()||envelope.size()>4096||!verifier)return fail();
    const auto signature=QJsonDocument::fromJson(envelope).object();
    if(signature.size()!=4||signature.value("format").toInt()!=1||signature.value("algorithm").toString()!="ecdsa-p256-sha256-p1363")return fail();
    const auto key=std::find_if(keys.begin(),keys.end(),[&](const auto& item){return item.id==signature.value("key_id").toString();});
    if(key==keys.end())return fail();
    const auto encoded=signature.value("signature").toString().toLatin1();
    const auto decoded=QByteArray::fromBase64(encoded,QByteArray::AbortOnBase64DecodingErrors);
    if(decoded.size()!=64||decoded.toBase64()!=encoded)return fail();
    // 签名原字节而非重排后的JSON；域分离避免其它产品/协议签名被重用。
    const auto hash=QCryptographicHash::hash(QByteArray("Banapig.UpdateManifest.v1")+QByteArray(1,'\0')+manifest,QCryptographicHash::Sha256);
    if(!verifier(key->x,key->y,hash,decoded))return fail();
    const auto value=QJsonDocument::fromJson(manifest).object();
    if(value.size()!=7||value.value("format").toInt()!=1||value.value("repository").toString()!="downdone/banapig"||
       value.value("version").toString()!=expected.version||value.value("tag").toString()!=expected.tag||
       value.value("channel").toString()!=(expected.prerelease?"preview":"stable")||value.value("platform").toString()!="windows-x64")return fail();
    const auto assets=value.value("assets").toArray();if(assets.size()!=2)return fail();
    QSet<QString> names;bool matched=false;
    for(const auto item:assets){
        const auto asset=item.toObject();const auto name=asset.value("name").toString();
        const auto base="Banapig-"+expected.version+"-windows-x64-";
        const auto size=asset.value("bytes").toDouble();const auto digest=asset.value("sha256").toString();
        if(asset.size()!=3||names.contains(name)||(name!=base+"portable.zip"&&name!=base+"update.zip")||
           size<1||size>128*1024*1024||size!=double(qint64(size))||!QRegularExpression("^[a-f0-9]{64}$").match(digest).hasMatch())return fail();
        names.insert(name);
        if(name==expected.asset){if(size!=expected.bytes||digest!=expected.sha256)return fail();matched=true;}
    }
    return matched?Result{}:fail();
}
}
