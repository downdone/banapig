#pragma once
// CONTRACT owner=platform layer=platform
// invariant: fixed public P256 coordinates and SHA256/P1363 buffers only
// forbidden: private key input or alternative signature encodings
// lifecycle: synchronous bounded verification without persistent handles
// tests: app_update_tests
// spec: docs/adr/0092-signed-update-metadata.md
#include <QByteArray>

namespace banapig {
// P-256公钥坐标与P1363签名均为定长大端；不接收任何私钥或网络信任根。
bool verifyUpdateSignature(const QByteArray& x,const QByteArray& y,
                           const QByteArray& hash,const QByteArray& signature);
}
