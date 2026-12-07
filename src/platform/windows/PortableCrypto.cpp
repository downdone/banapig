// CONTRACT owner=platform layer=platform
// invariant: authenticated new-brand backup header determines every field offset
// forbidden: accept alternate brand headers or expose passwords and decrypted bytes
// lifecycle: bounded worker; key and password buffers are cleared on every return
// tests: backup_tests, remote_backup_tests
// spec: docs/adr/0074-banapig-clean-identity.md
#include "platform/PortableCrypto.h"
#include <windows.h>
#include <bcrypt.h>

namespace banapig {
namespace {
constexpr int MaxPayload = 96 * 1024 * 1024;
const QByteArray Magic("BANAPIGB01");
struct Algorithm {
    BCRYPT_ALG_HANDLE handle = nullptr;
    ~Algorithm() { if (handle) BCryptCloseAlgorithmProvider(handle, 0); }
};
struct Key {
    BCRYPT_KEY_HANDLE handle = nullptr;
    QByteArray storage;
    ~Key() { if (handle) BCryptDestroyKey(handle); if (!storage.isEmpty()) SecureZeroMemory(storage.data(), size_t(storage.size())); }
};
struct SecretBytes {
    QByteArray bytes;
    explicit SecretBytes(QByteArray value) : bytes(std::move(value)) {}
    ~SecretBytes() { if (!bytes.isEmpty()) SecureZeroMemory(bytes.data(), size_t(bytes.size())); }
};
PUCHAR data(QByteArray& bytes) { return reinterpret_cast<PUCHAR>(bytes.data()); }
Result transform(bool encrypt, const QByteArray& input, const QString& password, QByteArray& output) {
    output.clear();
    const auto saltOffset=Magic.size(),nonceOffset=saltOffset+16,tagOffset=nonceOffset+12,payloadOffset=tagOffset+16;
    if (password.size() < 8 || password.size() > 1024 || input.isEmpty() || input.size() > MaxPayload+(encrypt?0:payloadOffset) || (!encrypt && (input.size() <= payloadOffset || !input.startsWith(Magic)))) return Result::fail("Invalid backup format or size, or password length outside 8-1024 characters");
    QByteArray salt(16, 0), nonce(12, 0), tag(16, 0), payload;
    if (encrypt) {
        if (BCryptGenRandom(nullptr, data(salt), ULONG(salt.size()), BCRYPT_USE_SYSTEM_PREFERRED_RNG) < 0 || BCryptGenRandom(nullptr, data(nonce), ULONG(nonce.size()), BCRYPT_USE_SYSTEM_PREFERRED_RNG) < 0) return Result::fail("Could not generate backup randomness");
        payload = input;
    } else { salt = input.mid(saltOffset,16); nonce = input.mid(nonceOffset,12); tag = input.mid(tagOffset,16); payload = input.mid(payloadOffset); }
    Algorithm hash, aes;
    if (BCryptOpenAlgorithmProvider(&hash.handle, BCRYPT_SHA256_ALGORITHM, nullptr, BCRYPT_ALG_HANDLE_HMAC_FLAG) < 0 || BCryptOpenAlgorithmProvider(&aes.handle, BCRYPT_AES_ALGORITHM, nullptr, 0) < 0) return Result::fail("The system backup cipher is unavailable");
    SecretBytes passwordBytes(password.toUtf8()), derived(QByteArray(32, 0));
    if (BCryptDeriveKeyPBKDF2(hash.handle, data(passwordBytes.bytes), ULONG(passwordBytes.bytes.size()), data(salt), ULONG(salt.size()), 600000, data(derived.bytes), ULONG(derived.bytes.size()), 0) < 0) return Result::fail("Backup key derivation failed");
    if (BCryptSetProperty(aes.handle, BCRYPT_CHAINING_MODE, reinterpret_cast<PUCHAR>(const_cast<wchar_t*>(BCRYPT_CHAIN_MODE_GCM)), sizeof(BCRYPT_CHAIN_MODE_GCM), 0) < 0) return Result::fail("Authenticated backup encryption is not supported by this system");
    DWORD objectSize = 0, received = 0; Key key;
    if (BCryptGetProperty(aes.handle, BCRYPT_OBJECT_LENGTH, reinterpret_cast<PUCHAR>(&objectSize), sizeof(objectSize), &received, 0) < 0 || objectSize > 1024 * 1024) return Result::fail("Invalid backup key object");
    key.storage.resize(objectSize);
    if (BCryptGenerateSymmetricKey(aes.handle, &key.handle, data(key.storage), objectSize, data(derived.bytes), ULONG(derived.bytes.size()), 0) < 0) return Result::fail("Backup encryption key initialization failed");
    BCRYPT_AUTHENTICATED_CIPHER_MODE_INFO info; BCRYPT_INIT_AUTH_MODE_INFO(info);
    auto authenticated = Magic + salt + nonce;
    info.pbNonce = data(nonce); info.cbNonce = ULONG(nonce.size()); info.pbTag = data(tag); info.cbTag = ULONG(tag.size()); info.pbAuthData = data(authenticated); info.cbAuthData = ULONG(authenticated.size());
    QByteArray transformed(payload.size(), 0); ULONG size = 0;
    const auto status = encrypt ? BCryptEncrypt(key.handle, data(payload), ULONG(payload.size()), &info, nullptr, 0, data(transformed), ULONG(transformed.size()), &size, 0) : BCryptDecrypt(key.handle, data(payload), ULONG(payload.size()), &info, nullptr, 0, data(transformed), ULONG(transformed.size()), &size, 0);
    if (status < 0 || size != ULONG(payload.size())) { SecureZeroMemory(transformed.data(), size_t(transformed.size())); return Result::fail("Incorrect backup password, modified content or encryption failure"); }
    output = encrypt ? Magic + salt + nonce + tag + transformed : transformed;
    return {};
}
}
Result sealPortable(const QByteArray& plain, const QString& password, QByteArray& encrypted) { return transform(true, plain, password, encrypted); }
Result openPortable(const QByteArray& encrypted, const QString& password, QByteArray& plain) { return transform(false, encrypted, password, plain); }
}
