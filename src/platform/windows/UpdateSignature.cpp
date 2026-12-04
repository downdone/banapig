// CONTRACT owner=platform layer=platform
// invariant: only P256 public keys and SHA256/P1363 signatures are accepted
// forbidden: importing private keys or accepting variable signature formats
// lifecycle: scoped CNG handles; no persistent state or system writes
// tests: app_update_tests
// spec: docs/adr/0092-signed-update-metadata.md
#include "platform/UpdateSignature.h"
#include <windows.h>
#include <bcrypt.h>
#include <cstring>

namespace banapig {
bool verifyUpdateSignature(const QByteArray& x,const QByteArray& y,const QByteArray& hash,const QByteArray& signature) {
    if(x.size()!=32||y.size()!=32||hash.size()!=32||signature.size()!=64)return false;
    BCRYPT_ALG_HANDLE algorithm=nullptr;BCRYPT_KEY_HANDLE key=nullptr;
    if(BCryptOpenAlgorithmProvider(&algorithm,BCRYPT_ECDSA_P256_ALGORITHM,nullptr,0)<0)return false;
    BCRYPT_ECCKEY_BLOB header{BCRYPT_ECDSA_PUBLIC_P256_MAGIC,32};
    QByteArray blob(sizeof(header),Qt::Uninitialized);std::memcpy(blob.data(),&header,sizeof(header));blob+=x;blob+=y;
    bool verified=false;
    if(BCryptImportKeyPair(algorithm,nullptr,BCRYPT_ECCPUBLIC_BLOB,&key,
         reinterpret_cast<PUCHAR>(blob.data()),ULONG(blob.size()),0)>=0) {
        verified=BCryptVerifySignature(key,nullptr,reinterpret_cast<PUCHAR>(const_cast<char*>(hash.constData())),ULONG(hash.size()),
                  reinterpret_cast<PUCHAR>(const_cast<char*>(signature.constData())),ULONG(signature.size()),0)>=0;
    }
    if(key)BCryptDestroyKey(key);
    BCryptCloseAlgorithmProvider(algorithm,0);return verified;
}
}
