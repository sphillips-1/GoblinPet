#pragma once
#include "game_identity.h"
#include <mbedtls/ecp.h>
#include <mbedtls/ecdsa.h>
#include <mbedtls/ecdh.h>
#include <mbedtls/sha256.h>

namespace game_identity {
// ESP supplies a hardware-backed random callback. The host may supply a
// test-only callback. Never use a deterministic test RNG on a device.
struct Crypto {
  using Random = int (*)(void *, unsigned char *, size_t);
  Random random;
  void *context;
  Crypto(Random r, void *c = nullptr) : random(r), context(c) {}
  struct Curve {
    mbedtls_ecp_group group;
    mbedtls_mpi d, r, s;
    mbedtls_ecp_point q, peer, shared;
    Curve() {
      mbedtls_ecp_group_init(&group);
      mbedtls_mpi_init(&d); mbedtls_mpi_init(&r); mbedtls_mpi_init(&s);
      mbedtls_ecp_point_init(&q); mbedtls_ecp_point_init(&peer); mbedtls_ecp_point_init(&shared);
    }
    ~Curve() {
      mbedtls_ecp_point_free(&shared); mbedtls_ecp_point_free(&peer); mbedtls_ecp_point_free(&q);
      mbedtls_mpi_free(&s); mbedtls_mpi_free(&r); mbedtls_mpi_free(&d); mbedtls_ecp_group_free(&group);
    }
    bool init() { return !mbedtls_ecp_group_load(&group, MBEDTLS_ECP_DP_SECP256R1); }
    bool privateScalar(const uint8_t *d32) {
      return !mbedtls_mpi_read_binary(&d, d32, 32) && !mbedtls_ecp_check_privkey(&group, &d);
    }
    bool point(mbedtls_ecp_point &p, const uint8_t *pub) {
      return pub[0] == 4 && !mbedtls_ecp_point_read_binary(&group, &p, pub, publicSize) &&
             !mbedtls_ecp_check_pubkey(&group, &p);
    }
  };
  bool publicKey(const Identity &i, uint8_t *out) const {
    Curve c; size_t n = 0;
    return random && c.init() && c.privateScalar(i.privateKey) &&
           !mbedtls_ecp_mul(&c.group, &c.q, &c.d, &c.group.G, random, context) &&
           !mbedtls_ecp_point_write_binary(&c.group, &c.q, MBEDTLS_ECP_PF_UNCOMPRESSED,
                                           &n, out, publicSize) && n == publicSize;
  }
  bool generate(Identity &i) const {
    Curve c;
    uint8_t id[8]{};
    bool ok = random && c.init() &&
              !mbedtls_ecp_gen_keypair(&c.group, &c.d, &c.q, random, context) &&
              !mbedtls_mpi_write_binary(&c.d, i.privateKey, 32) &&
              !random(context, id, sizeof id) && (i.id = getId(id)) != 0;
    erase(id, sizeof id);
    return ok;
  }
  bool verifyDigest(const uint8_t *pub, const uint8_t *digest, const uint8_t *sig) const {
    Curve c;
    return c.init() && c.point(c.peer, pub) &&
           !mbedtls_mpi_read_binary(&c.r, sig, 32) &&
           !mbedtls_mpi_read_binary(&c.s, sig+32, 32) &&
           !mbedtls_ecdsa_verify(&c.group, digest, 32, &c.peer, &c.r, &c.s);
  }
  bool validPublicKey(const uint8_t *pub) const {
    Curve c;
    return pub && c.init() && c.point(c.peer, pub);
  }
  bool verifyCertificate(const uint8_t *ca, const uint8_t *cert) const {
    uint8_t digest[32]{};
    bool ok = ca && cert && !memcmp(cert, "GVC1", 4) && getId(cert+4) && cert[12] <= 2 &&
              validPublicKey(cert+13) && !mbedtls_sha256_ret(cert, signedSize, digest, 0) &&
              verifyDigest(ca, digest, cert+signedSize);
    erase(digest, sizeof digest);
    return ok;
  }
  bool signDigest(const Identity &i, const uint8_t *digest, uint8_t *sig) const {
    Curve c;
    return random && c.init() && c.privateScalar(i.privateKey) &&
           !mbedtls_ecdsa_sign(&c.group, &c.r, &c.s, &c.d, digest, 32, random, context) &&
           !mbedtls_mpi_write_binary(&c.r, sig, 32) &&
           !mbedtls_mpi_write_binary(&c.s, sig+32, 32);
  }
  bool sharedSecret(const Identity &i, const uint8_t *peerPublic, uint8_t *out) const {
    Curve c;
    return random && c.init() && c.privateScalar(i.privateKey) && c.point(c.peer, peerPublic) &&
           !mbedtls_ecdh_compute_shared(&c.group, &c.r, &c.peer, &c.d, random, context) &&
           !mbedtls_mpi_write_binary(&c.r, out, 32);
  }
  bool validate(const Identity &i) const {
    uint8_t pub[publicSize]{};
    bool ok = publicKey(i, pub);
    if (ok && i.ready) {
      ok = certificateMatches(i) && !memcmp(pub, i.certificate+13, publicSize) &&
           verifyCertificate(i.caPublic, i.certificate);
    }
    erase(pub, sizeof pub);
    return ok;
  }
};
}
