#pragma once
// Public deterministic fixture only; the production trust root never contains this key.
inline constexpr char TestUpdateManifest[]=R"fixture({"format":1,"repository":"downdone/banapig","tag":"v1.20.0","version":"1.20.0","channel":"stable","platform":"windows-x64","assets":[{"name":"Banapig-1.20.0-windows-x64-portable.zip","bytes":18,"sha256":"9ae81f97354a6c3b729c8488b4462a26078bd3cea7c5f96fc0340f4f3831975b"},{"name":"Banapig-1.20.0-windows-x64-update.zip","bytes":18,"sha256":"9ae81f97354a6c3b729c8488b4462a26078bd3cea7c5f96fc0340f4f3831975b"}]})fixture";
inline constexpr char TestUpdateEnvelope[]=R"fixture({"format":1,"algorithm":"ecdsa-p256-sha256-p1363","key_id":"test-only","signature":"O5ziJbf9wBIO/TL3nnn5sC9z8VTHmgEmK/ZLdRrUaILzzx0Z7ppCb6XH1O1uJWzsexsX80NLp3BODR+NDza2UQ=="})fixture";
inline constexpr char TestUpdateX[]=R"fixture(6b17d1f2e12c4247f8bce6e563a440f277037d812deb33a0f4a13945d898c296)fixture";
inline constexpr char TestUpdateY[]=R"fixture(4fe342e2fe1a7f9b8ee7eb4a7c0f9e162bce33576b315ececbb6406837bf51f5)fixture";
