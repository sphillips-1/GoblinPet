#include "rival_handshake.h"
#include <assert.h>
#include <string.h>

using namespace rival_handshake;

// Framing/state-machine test double only. Never use this as cryptography.
struct Mock : Crypto {
  uint8_t id;
  uint32_t ephemeralId = 0, counter = 0;
  bool fail = false;
  explicit Mock(uint8_t i) : id(i) {}
  static void hash(const uint8_t *p, size_t n, uint8_t *out) {
    uint32_t h = 2166136261u;
    for (size_t i = 0; i < n; ++i) h = (h ^ p[i]) * 16777619u;
    for (size_t i = 0; i < 32; ++i) {
      h = (h ^ uint32_t(i)) * 16777619u; out[i] = uint8_t(h >> 16);
    }
  }
  bool certificate(const uint8_t *c) override { return !fail && c[78] == 0xa5; }
  bool random(uint8_t *p, size_t n) override {
    if (fail) return false;
    memset(p, 0, n); rival_snapshot::write32(p, uint32_t(id) * 100000u + ++counter); return true;
  }
  bool sha256(const uint8_t *p, size_t n, uint8_t *out) override {
    if (fail) return false; hash(p, n, out); return true;
  }
  static void sig(uint8_t who, const uint8_t *digest, uint8_t *out) {
    for (size_t i = 0; i < 64; ++i) out[i] = digest[i % 32] ^ who ^ uint8_t(i);
  }
  bool sign(const uint8_t *d, uint8_t *out) override {
    if (fail) return false; sig(id, d, out); return true;
  }
  bool verify(const uint8_t *pub, const uint8_t *d, const uint8_t *s) override {
    uint8_t expected[64]; sig(pub[1], d, expected);
    return !fail && !memcmp(expected, s, sizeof expected);
  }
  bool ephemeral(uint8_t *p) override {
    if (fail) return false;
    ephemeralId = uint32_t(id) * 100000u + ++counter;
    memset(p, 0, publicSize); p[0] = 4;
    rival_snapshot::write32(p + 1, ephemeralId); return true;
  }
  bool ecdh(const uint8_t *p, uint8_t *out) override {
    if (fail || !ephemeralId || p[0] != 4) return false;
    uint32_t other = rival_snapshot::read32(p + 1);
    uint8_t pair[8];
    rival_snapshot::write32(pair, ephemeralId < other ? ephemeralId : other);
    rival_snapshot::write32(pair + 4, ephemeralId < other ? other : ephemeralId);
    hash(pair, sizeof pair, out); return true;
  }
  void clearEphemeral() override { ephemeralId = 0; }
  bool hkdf(const uint8_t *s, size_t sn, const uint8_t *salt, size_t saltN,
            const uint8_t *, size_t, uint8_t *out, size_t n) override {
    if (fail || sn != 32 || saltN != 32) return false;
    for (size_t i = 0; i < n; ++i) out[i] = s[i % 32] ^ salt[i % 32] ^ uint8_t(i);
    return true;
  }
  bool hmac(const uint8_t *key, const uint8_t *p, size_t n, uint8_t *out) override {
    if (fail) return false;
    uint8_t h[32]; hash(p, n, h);
    for (size_t i = 0; i < 32; ++i) out[i] = h[i] ^ key[i];
    return true;
  }
};
static void cert(uint8_t *out, uint8_t id) {
  memset(out, 0, certificateSize); memcpy(out, "GVC1", 4);
  out[11] = id; out[12] = id; out[13] = 4; out[14] = id; out[78] = 0xa5;
}
int main() {
  uint8_t ca[certificateSize], cb[certificateSize], invalid[certificateSize];
  cert(ca, 1); cert(cb, 2); memcpy(invalid, cb, sizeof cb); invalid[78] = 0;
  Mock a(1), b(2); Exchange x(a), y(b);
  uint8_t hello[helloSize], response[responseSize], finish[finishSize], ack[ackSize];
  size_t n = 0, m = 0;
  assert(!x.startInitiator(ca, invalid, 0, hello, sizeof hello, n));
  assert(!x.startInitiator(ca, ca, 0, hello, sizeof hello, n));
  assert(x.startInitiator(ca, cb, 0, hello, sizeof hello, n) && n == helloSize);
  assert(y.startResponder(cb, ca, 0));
  assert(y.receive(hello, n, 1, response, sizeof response, m) && m == responseSize);
  assert(x.receive(response, m, 2, finish, sizeof finish, n) && n == finishSize);
  assert(y.receive(finish, n, 3, ack, sizeof ack, m) && m == ackSize);
  assert(x.receive(ack, m, 4, nullptr, 0, n) && !n);
  uint8_t xt[32], xr[32], yt[32], yr[32]; uint64_t xl, xremote, yl, yremote;
  assert(x.session(xt, xr, xl, xremote) && y.session(yt, yr, yl, yremote));
  assert(!memcmp(xt, yr, 32) && !memcmp(xr, yt, 32) && memcmp(xt, xr, 32));
  assert(xl == yremote && xremote == yl && xl && yl && xl != yl);
  assert(!x.receive(ack, m, 5, nullptr, 0, n) && x.state() == State::Ready);
  // An old finish cannot complete a fresh responder handshake.
  assert(y.startResponder(cb, ca, 10));
  assert(y.receive(hello, sizeof hello, 11, response, sizeof response, n));
  assert(!y.receive(finish, sizeof finish, 12, ack, sizeof ack, m) && y.state() == State::WaitFinish);
  // Tampering cannot cancel or corrupt the pending initiator.
  for (size_t i = 0; i < responseSize; ++i) {
    assert(x.startInitiator(ca, cb, 20, hello, sizeof hello, n));
    assert(y.startResponder(cb, ca, 20));
    assert(y.receive(hello, n, 21, response, sizeof response, m));
    response[i] ^= 1;
    assert(!x.receive(response, m, 22, finish, sizeof finish, n));
    assert(x.state() == State::WaitResponse);
    response[i] ^= 1;
    assert(x.receive(response, m, 23, finish, sizeof finish, n));
    assert(y.receive(finish, n, 24, ack, sizeof ack, m));
    assert(x.receive(ack, m, 25, nullptr, 0, n));
  }
  // Both key-confirmation directions are required.
  assert(x.startInitiator(ca, cb, 30, hello, sizeof hello, n));
  assert(y.startResponder(cb, ca, 30));
  assert(y.receive(hello, n, 31, response, sizeof response, m));
  assert(x.receive(response, m, 32, finish, sizeof finish, n));
  finish[151] ^= 1;
  assert(!y.receive(finish, n, 33, ack, sizeof ack, m) && y.state() == State::WaitFinish);
  finish[151] ^= 1;
  assert(y.receive(finish, n, 34, ack, sizeof ack, m));
  assert(x.receive(ack, m, 35, nullptr, 0, n));
  assert(!x.receive(finish, n, 34, nullptr, 0, m)); // reflected message
  assert(x.startInitiator(ca, cb, 40, hello, sizeof hello, n));
  assert(y.startResponder(cb, ca, 40));
  assert(y.receive(hello, n, 41, response, sizeof response, m));
  assert(x.receive(response, m, 42, finish, sizeof finish, n));
  assert(y.receive(finish, n, 43, ack, sizeof ack, m));
  ack[56] ^= 1;
  assert(!x.receive(ack, m, 44, nullptr, 0, n) && x.state() == State::WaitAck);
  ack[56] ^= 1;
  assert(x.receive(ack, m, 45, nullptr, 0, n));
  // Every finish and acknowledgment byte is covered by structure checks,
  // the transcript, a signature, or key confirmation.
  for (size_t i = 0; i < finishSize; ++i) {
    assert(x.startInitiator(ca, cb, 50, hello, sizeof hello, n));
    assert(y.startResponder(cb, ca, 50));
    assert(y.receive(hello, n, 51, response, sizeof response, m));
    assert(x.receive(response, m, 52, finish, sizeof finish, n));
    finish[i] ^= 1;
    assert(!y.receive(finish, n, 53, ack, sizeof ack, m) && y.state() == State::WaitFinish);
    finish[i] ^= 1;
    assert(y.receive(finish, n, 54, ack, sizeof ack, m));
    assert(x.receive(ack, m, 55, nullptr, 0, n));
  }
  for (size_t i = 0; i < ackSize; ++i) {
    assert(x.startInitiator(ca, cb, 60, hello, sizeof hello, n));
    assert(y.startResponder(cb, ca, 60));
    assert(y.receive(hello, n, 61, response, sizeof response, m));
    assert(x.receive(response, m, 62, finish, sizeof finish, n));
    assert(y.receive(finish, n, 63, ack, sizeof ack, m));
    ack[i] ^= 1;
    assert(!x.receive(ack, m, 64, nullptr, 0, n) && x.state() == State::WaitAck);
    ack[i] ^= 1;
    assert(x.receive(ack, m, 65, nullptr, 0, n));
  }
  // Bound expensive signature work without extending the original deadline.
  assert(x.startInitiator(ca, cb, 100, hello, sizeof hello, n));
  assert(y.startResponder(cb, ca, 100));
  assert(y.receive(hello, n, 101, response, sizeof response, m));
  response[185] ^= 1;
  for (unsigned i=0;i<cryptoAttemptsPerWindow;++i)
    assert(!x.receive(response, m, 102, finish, sizeof finish, n));
  response[185] ^= 1;
  assert(!x.receive(response, m, 103, finish, sizeof finish, n));
  assert(x.state()==State::WaitResponse);
  assert(x.receive(response, m, 100+cryptoWindowMs, finish, sizeof finish, n));
  assert(x.expire(100+timeoutMs) && x.state()==State::Idle);
  assert(x.startInitiator(ca, cb, UINT32_MAX - 20, hello, sizeof hello, n));
  assert(!x.expire(5) && x.expire(timeoutMs) && x.state() == State::Idle);
  assert(!x.receive(response, sizeof response, timeoutMs, finish, sizeof finish, m));
  a.fail = true;
  assert(!x.startInitiator(ca, cb, 0, hello, sizeof hello, n));
}
