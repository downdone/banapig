#pragma once
// CONTRACT owner=app layer=app
// invariant: raw signed bytes bind exact release identity and archive integrity
// forbidden: network-supplied trust roots or unsigned fallback
// lifecycle: bounded pure verification; injected verifier is a test seam
// tests: app_update_tests
// spec: docs/adr/0092-signed-update-metadata.md
#include "domain/Types.h"
#include <QByteArray>
#include <functional>
#include <vector>

namespace banapig {
struct UpdateTrustKey {QString id;QByteArray x,y;};
struct SignedUpdateIdentity {QString version,tag,asset,sha256;bool prerelease=false;qint64 bytes=0;};
using UpdateVerifier=std::function<bool(const QByteArray&,const QByteArray&,const QByteArray&,const QByteArray&)>;
struct SignedUpdatePolicy {std::vector<UpdateTrustKey> keys;UpdateVerifier verifier;};
std::vector<UpdateTrustKey> releaseTrustKeys();
Result verifySignedUpdateMetadata(const QByteArray& manifest,const QByteArray& envelope,
    const SignedUpdateIdentity& expected,const std::vector<UpdateTrustKey>& keys,UpdateVerifier verifier);
}
