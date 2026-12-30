#pragma once
#include "rival_envelope.h"

namespace rival_handshake {
constexpr size_t certificateSize = 142, publicSize = 65, nonceSize = 16;
constexpr size_t helloSize = 169, responseSize = 249, finishSize = 152, ackSize = 88;
constexpr uint32_t timeoutMs = 15000;
constexpr uint32_t cryptoWindowMs = 1000;
constexpr unsigned cryptoAttemptsPerWindow = 4;
static_assert(responseSize <= 250, "Handshake exceeds ESP-NOW v1 payload");

// Each instance owns one ephemeral key at a time. Implement with a vetted
// crypto library. Certificates are verified against the locally pinned CA.
// P-256 public keys are SEC1 uncompressed, signatures fixed-width r||s.
struct Crypto {
  virtual bool certificate(const uint8_t *cert) = 0;
  virtual bool random(uint8_t *out, size_t n) = 0;
  virtual bool sha256(const uint8_t *data, size_t n, uint8_t *digest) = 0;
  virtual bool sign(const uint8_t *digest, uint8_t *signature) = 0;
  virtual bool verify(const uint8_t *publicKey, const uint8_t *digest,
                      const uint8_t *signature) = 0;
  virtual bool ephemeral(uint8_t *publicKey) = 0;
  virtual bool ecdh(const uint8_t *peerPublicKey, uint8_t *secret) = 0;
  virtual void clearEphemeral() = 0;
  virtual bool hkdf(const uint8_t *secret, size_t secretSize, const uint8_t *salt,
                    size_t saltSize, const uint8_t *info, size_t infoSize,
                    uint8_t *out, size_t outSize) = 0;
  virtual bool hmac(const uint8_t *key, const uint8_t *data, size_t n, uint8_t *tag) = 0;
  virtual ~Crypto() = default;
};

inline void erase(void *p, size_t n) {
  volatile uint8_t *b = static_cast<volatile uint8_t *>(p);
  while (n--) *b++ = 0;
}
inline uint64_t certificateId(const uint8_t *p) {
  uint64_t id = 0;
  for (size_t i = 4; i < 12; ++i) id = (id << 8) | p[i];
  return id;
}
inline void header(uint8_t *p, uint8_t type, size_t size) {
  memcpy(p, "GVHS", 4); p[4] = 1; p[5] = type;
  rival_snapshot::write16(p + 6, uint16_t(size));
}
inline bool matches(const uint8_t *p, size_t n, uint8_t type, size_t size) {
  return p && n == size && !memcmp(p, "GVHS", 4) && p[4] == 1 && p[5] == type &&
    rival_snapshot::read16(p + 6) == size;
}

enum class State { Idle, WaitHello, WaitResponse, WaitFinish, WaitAck, Ready };
class Exchange {
  Crypto &crypto;
  State state_ = State::Idle;
  bool initiator = false;
  uint32_t started = 0;
  uint32_t cryptoWindow = 0;
  unsigned cryptoAttempts = 0;
  uint64_t idA = 0, idB = 0;
  uint8_t nonceA[nonceSize]{}, nonceB[nonceSize]{};
  uint8_t pubA[publicSize]{}, pubB[publicSize]{}, peerPub[publicSize]{};
  uint8_t certA[32]{}, certB[32]{}, transcript[32]{}, keys[128]{};

  static bool nonceValid(const uint8_t *p) {
    return rival_envelope::read64(p) != 0;
  }
  bool setup(const uint8_t *local, const uint8_t *peer, bool first, uint32_t now) {
    reset();
    if (!local || !peer || memcmp(local, "GVC1", 4) || memcmp(peer, "GVC1", 4) ||
        local[12] > 2 || peer[12] > 2 || local[13] != 4 || peer[13] != 4 ||
        !crypto.certificate(local) || !crypto.certificate(peer)) return false;
    uint64_t me = certificateId(local), them = certificateId(peer);
    if (!me || !them || me == them) return false;
    initiator = first; started = cryptoWindow = now; cryptoAttempts = 0;
    idA = first ? me : them; idB = first ? them : me;
    memcpy(peerPub, peer + 13, publicSize);
    if (!crypto.sha256(first ? local : peer, certificateSize, certA) ||
        !crypto.sha256(first ? peer : local, certificateSize, certB)) {
      reset(); return false;
    }
    return true;
  }
  bool generate(uint8_t *nonce, uint8_t *pub) {
    return crypto.random(nonce, nonceSize) && nonceValid(nonce) && crypto.ephemeral(pub) && pub[0] == 4;
  }
  void common(uint8_t *p, uint8_t type, size_t size) const {
    header(p, type, size); rival_envelope::write64(p + 8, idA);
    rival_envelope::write64(p + 16, idB);
  }
  bool commonMatches(const uint8_t *p) const {
    return rival_envelope::read64(p + 8) == idA && rival_envelope::read64(p + 16) == idB;
  }
  bool hashTranscript(const uint8_t *bNonce, const uint8_t *bPub, uint8_t *hash) {
    // Canonical role order and explicit domain/version prevent reflection
    // and cross-protocol use. All fields have fixed lengths.
    static const uint8_t domain[] = "GV-RIVAL-HS1";
    uint8_t bytes[sizeof(domain)-1 + 16 + 2*nonceSize + 2*publicSize + 64];
    uint8_t *p = bytes;
    memcpy(p, domain, sizeof(domain)-1); p += sizeof(domain)-1;
    rival_envelope::write64(p, idA); p += 8;
    rival_envelope::write64(p, idB); p += 8;
    memcpy(p, nonceA, nonceSize); p += nonceSize;
    memcpy(p, bNonce, nonceSize); p += nonceSize;
    memcpy(p, pubA, publicSize); p += publicSize;
    memcpy(p, bPub, publicSize); p += publicSize;
    memcpy(p, certA, 32); p += 32; memcpy(p, certB, 32);
    return crypto.sha256(bytes, sizeof bytes, hash);
  }
  bool roleDigest(uint8_t role, const uint8_t *hash, uint8_t *digest) {
    uint8_t input[33]; memcpy(input, hash, 32); input[32] = role;
    return crypto.sha256(input, sizeof input, digest);
  }
  bool signature(uint8_t role, uint8_t *sig) {
    uint8_t digest[32];
    return roleDigest(role, transcript, digest) && crypto.sign(digest, sig);
  }
  bool verifySignature(uint8_t role, const uint8_t *sig, const uint8_t *hash) {
    uint8_t digest[32];
    return roleDigest(role, hash, digest) && crypto.verify(peerPub, digest, sig);
  }
  bool allowCrypto(uint32_t now) {
    if (uint32_t(now-cryptoWindow)>=cryptoWindowMs) {
      cryptoWindow=now; cryptoAttempts=0;
    }
    if (cryptoAttempts>=cryptoAttemptsPerWindow) return false;
    ++cryptoAttempts; return true;
  }
  bool derive(const uint8_t *peerEphemeral) {
    static const uint8_t info[] = "GV-RIVAL-HS1 directional keys";
    uint8_t secret[32];
    bool ok = crypto.ecdh(peerEphemeral, secret) &&
      crypto.hkdf(secret, sizeof secret, transcript, sizeof transcript,
                  info, sizeof(info)-1, keys, sizeof keys);
    erase(secret, sizeof secret); crypto.clearEphemeral();
    return ok;
  }
  bool confirmation(bool fromInitiator, uint8_t *tag) {
    uint8_t input[33]; memcpy(input, transcript, 32); input[32] = fromInitiator ? 0x49 : 0x52;
    return crypto.hmac(keys + (fromInitiator ? 64 : 96), input, sizeof input, tag);
  }
  bool verifyConfirmation(bool fromInitiator, const uint8_t *tag) {
    uint8_t expected[32];
    bool ok = confirmation(fromInitiator, expected) && rival_envelope::equalTag(expected, tag);
    erase(expected, sizeof expected); return ok;
  }
  bool fail() { reset(); return false; }
  void established() {
    erase(keys + 64, 64); crypto.clearEphemeral(); state_ = State::Ready;
  }
public:
  explicit Exchange(Crypto &c) : crypto(c) {}
  Exchange(const Exchange &) = delete;
  Exchange &operator=(const Exchange &) = delete;
  ~Exchange() { reset(); }
  void reset() {
    crypto.clearEphemeral();
    erase(keys, sizeof keys); erase(nonceA, sizeof nonceA); erase(nonceB, sizeof nonceB);
    erase(transcript, sizeof transcript); erase(peerPub, sizeof peerPub);
    idA = idB = 0; state_ = State::Idle;
  }
  State state() const { return state_; }
  bool expire(uint32_t now) {
    if (state_ == State::Idle || state_ == State::Ready ||
        uint32_t(now - started) < timeoutMs) return false;
    reset(); return true;
  }
  bool startResponder(const uint8_t *local, const uint8_t *peer, uint32_t now) {
    if (!setup(local, peer, false, now)) return false;
    state_ = State::WaitHello; return true;
  }
  bool startInitiator(const uint8_t *local, const uint8_t *peer, uint32_t now,
                      uint8_t *out, size_t capacity, size_t &written) {
    written = 0; reset();
    if (!out || capacity < helloSize || !setup(local, peer, true, now)) return false;
    if (!generate(nonceA, pubA)) return fail();
    common(out, 1, helloSize); memcpy(out + 24, nonceA, nonceSize);
    memcpy(out + 40, pubA, publicSize); memcpy(out + 105, certA, 32);
    memcpy(out + 137, certB, 32);
    written = helloSize; state_ = State::WaitResponse; return true;
  }
  // Invalid packets leave pending state intact and never extend its deadline.
  // Bound expensive crypto work even when a spoofed peer sends many frames.
  bool receive(const uint8_t *in, size_t n, uint32_t now, uint8_t *out,
               size_t capacity, size_t &written) {
    written = 0;
    if (state_ == State::Idle || state_ == State::Ready) return false;
    if (expire(now)) return false;
    if (state_ == State::WaitHello) {
      if (!out || capacity < responseSize || !matches(in,n,1,helloSize) || !commonMatches(in) ||
          !nonceValid(in+24) || in[40] != 4 ||
          !rival_envelope::equalTag(in+105,certA) || !rival_envelope::equalTag(in+137,certB))
        return false;
      if (!allowCrypto(now)) return false;
      memcpy(nonceA,in+24,nonceSize); memcpy(pubA,in+40,publicSize);
      if (!generate(nonceB,pubB) || rival_envelope::read64(nonceA)==rival_envelope::read64(nonceB) ||
          !hashTranscript(nonceB,pubB,transcript) || !derive(pubA)) {
        crypto.clearEphemeral(); erase(keys,sizeof keys); return false;
      }
      common(out,2,responseSize); memcpy(out+24,nonceA,nonceSize);
      memcpy(out+40,nonceB,nonceSize); memcpy(out+56,pubB,publicSize);
      memcpy(out+121,certA,32); memcpy(out+153,certB,32);
      if (!signature(0x52,out+185)) {
        erase(keys,sizeof keys); return false;
      }
      written=responseSize; state_=State::WaitFinish; return true;
    }
    if (state_ == State::WaitResponse) {
      if (!out || capacity < finishSize || !matches(in,n,2,responseSize) || !commonMatches(in) ||
          memcmp(in+24,nonceA,nonceSize) || !nonceValid(in+40) ||
          rival_envelope::read64(in+40)==rival_envelope::read64(nonceA) || in[56]!=4 ||
          !rival_envelope::equalTag(in+121,certA) || !rival_envelope::equalTag(in+153,certB))
        return false;
      if (!allowCrypto(now)) return false;
      // A forged response must not overwrite the live transcript or nonce.
      uint8_t candidate[32];
      if (!hashTranscript(in+40,in+56,candidate) ||
          !verifySignature(0x52,in+185,candidate)) return false;
      memcpy(nonceB,in+40,nonceSize); memcpy(pubB,in+56,publicSize);
      memcpy(transcript,candidate,sizeof transcript);
      // Derivation consumes the ephemeral key. A failure here is fatal.
      if (!derive(pubB)) return fail();
      common(out,3,finishSize); memcpy(out+24,transcript,32);
      if (!signature(0x49,out+56) || !confirmation(true,out+120)) return fail();
      written=finishSize; state_=State::WaitAck; return true;
    }
    if (state_ == State::WaitFinish) {
      if (!out || capacity < ackSize || !matches(in,n,3,finishSize) || !commonMatches(in) ||
          !rival_envelope::equalTag(in+24,transcript)) return false;
      if (!allowCrypto(now) || !verifySignature(0x49,in+56,transcript) ||
          !verifyConfirmation(true,in+120)) return false;
      common(out,4,ackSize); memcpy(out+24,transcript,32);
      if (!confirmation(false,out+56)) return false;
      written=ackSize; established(); return true;
    }
    if (state_ == State::WaitAck) {
      if (!matches(in,n,4,ackSize) || !commonMatches(in) ||
          !rival_envelope::equalTag(in+24,transcript)) return false;
      if (!allowCrypto(now) || !verifyConfirmation(false,in+56)) return false;
      established(); return true;
    }
    return false;
  }
  bool session(uint8_t *tx, uint8_t *rx, uint64_t &localNonce, uint64_t &remoteNonce) const {
    if (state_ != State::Ready || !tx || !rx) return false;
    memcpy(tx, keys + (initiator ? 0 : 32), 32); memcpy(rx, keys + (initiator ? 32 : 0), 32);
    localNonce = rival_envelope::read64(initiator ? nonceA : nonceB);
    remoteNonce = rival_envelope::read64(initiator ? nonceB : nonceA);
    return true;
  }
};
} // namespace rival_handshake
