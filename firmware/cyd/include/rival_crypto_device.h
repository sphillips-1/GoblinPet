#pragma once
#include "rival_handshake.h"
#include "rival_hkdf.h"
#include "game_identity_device.h"
#include <mbedtls/md.h>
#include <mbedtls/sha256.h>

namespace rival_crypto_device {
// ESP32 adapter for the handshake's vetted cryptographic operations. The
// device facade retains the identity key. Each exchange owns one ephemeral key.
class Adapter final : public rival_handshake::Crypto {
  game_identity::Device device;
  game_identity::Ephemeral ephemeralKey;
  game_identity::Crypto verifier{game_identity::hardwareRandom};
public:
  explicit Adapter(uint8_t seat) : device(seat) {}
  bool certificate(const uint8_t *cert) override {
    return cert && device.verifyPeerCertificate(cert);
  }
  bool random(uint8_t *out, size_t n) override {
    return out && n && !game_identity::hardwareRandom(nullptr, out, n);
  }
  bool sha256(const uint8_t *data, size_t n, uint8_t *digest) override {
    return data && digest && !mbedtls_sha256_ret(data, n, digest, 0);
  }
  bool sign(const uint8_t *digest, uint8_t *signature) override {
    return digest && signature && device.signDigest(digest, signature);
  }
  bool verify(const uint8_t *pub, const uint8_t *digest, const uint8_t *signature) override {
    return pub && digest && signature && verifier.verifyDigest(pub, digest, signature);
  }
  bool ephemeral(uint8_t *pub) override {
    if (pub && ephemeralKey.begin() && ephemeralKey.publicKey(pub)) return true;
    ephemeralKey.clear();
    return false;
  }
  bool ecdh(const uint8_t *pub, uint8_t *secret) override {
    return pub && secret && ephemeralKey.sharedSecret(pub, secret);
  }
  void clearEphemeral() override { ephemeralKey.clear(); }
  bool hkdf(const uint8_t *secret, size_t secretSize, const uint8_t *salt,
            size_t saltSize, const uint8_t *info, size_t infoSize,
            uint8_t *out, size_t outSize) override {
    return rival_hkdf::derive(hmacSha256, secret, secretSize, salt, saltSize,
                              info, infoSize, out, outSize);
  }
  bool hmac(const uint8_t *key, const uint8_t *data, size_t n, uint8_t *tag) override {
    return hmacSha256(key, rival_envelope::keySize, data, n, tag);
  }
  static bool hmacSha256(const uint8_t *key, size_t keySize, const uint8_t *data,
                         size_t n, uint8_t *tag) {
    const auto *md = mbedtls_md_info_from_type(MBEDTLS_MD_SHA256);
    return md && key && keySize && data && tag &&
      !mbedtls_md_hmac(md, key, keySize, data, n, tag);
  }
};
} // namespace rival_crypto_device
