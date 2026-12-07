#include "PortableCrypto.h"
namespace banapig {
Result sealPortable(const QByteArray&, const QString&, QByteArray& output) { output.clear(); return Result::fail("Unsupported: portable backup encryption is not implemented on this platform"); }
Result openPortable(const QByteArray&, const QString&, QByteArray& output) { output.clear(); return Result::fail("Unsupported: portable backup decryption is not implemented on this platform"); }
}
