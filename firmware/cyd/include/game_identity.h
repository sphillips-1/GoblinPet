#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>

// Public certificate format and private, versioned storage contract.
namespace game_identity {
constexpr size_t certSize = 142, signedSize = 78, publicSize = 65;
constexpr size_t recordSize = 253;
struct Identity {
  uint64_t id = 0;
  uint8_t seat = 0;
  bool ready = false;
  uint8_t privateKey[32]{}, caPublic[publicSize]{}, certificate[certSize]{};
};
inline void erase(void *p, size_t n) {
  volatile uint8_t *b = static_cast<volatile uint8_t *>(p);
  while (n--) *b++ = 0;
}
inline bool nonzero(const uint8_t *p, size_t n) {
  uint8_t v = 0;
  while (n--) v |= *p++;
  return v != 0;
}
inline void putId(uint8_t *p, uint64_t id) {
  for (unsigned i = 0; i < 8; ++i) p[7-i] = uint8_t(id >> (8*i));
}
inline uint64_t getId(const uint8_t *p) {
  uint64_t id = 0;
  for (unsigned i = 0; i < 8; ++i) id = (id << 8) | p[i];
  return id;
}
inline bool certificateMatches(const Identity &i) {
  const uint8_t *c = i.certificate;
  return !memcmp(c, "GVC1", 4) && getId(c+4) == i.id && c[12] == i.seat &&
         c[13] == 4 && nonzero(c+14, 64) && nonzero(c+78, 32) && nonzero(c+110, 32);
}
inline bool structural(const Identity &i, uint8_t seat) {
  if (!i.id || i.seat != seat || seat > 2 || !nonzero(i.privateKey, 32)) return false;
  if (i.ready) return i.caPublic[0] == 4 && nonzero(i.caPublic+1, 64) && certificateMatches(i);
  return !nonzero(i.caPublic, publicSize) && !nonzero(i.certificate, certSize);
}
inline void encode(const Identity &i, uint8_t *out) {
  memcpy(out, "GVI1", 4); out[4] = i.ready ? 1 : 0; out[5] = i.seat;
  putId(out+6, i.id);
  memcpy(out+14, i.privateKey, 32);
  memcpy(out+46, i.caPublic, publicSize);
  memcpy(out+111, i.certificate, certSize);
}
inline bool decode(const uint8_t *in, size_t size, uint8_t seat, Identity &out) {
  if (!in || size != recordSize || memcmp(in, "GVI1", 4) || in[4] > 1) return false;
  Identity i;
  i.ready = in[4] != 0; i.seat = in[5]; i.id = getId(in+6);
  memcpy(i.privateKey, in+14, 32); memcpy(i.caPublic, in+46, publicSize);
  memcpy(i.certificate, in+111, certSize);
  bool ok = structural(i, seat);
  if (ok) out = i;
  erase(&i, sizeof i);
  return ok;
}
enum class Read { Missing, Present, Error };
enum class State { Missing, Pending, Ready, Fault };

// Store.read/write distinguish missing from errors. Crypto.validate checks the
// scalar and, when ready, the certificate signature and matching public key.
template<class Store, class Crypto>
State load(Store &store, Crypto &crypto, uint8_t seat, Identity &out) {
  uint8_t raw[recordSize]{};
  Read r = store.read(raw, sizeof raw);
  if (r == Read::Missing) { erase(raw, sizeof raw); return State::Missing; }
  Identity i;
  bool ok = r == Read::Present && decode(raw, sizeof raw, seat, i) && crypto.validate(i);
  erase(raw, sizeof raw);
  if (ok) out = i;
  State state = !ok ? State::Fault : (i.ready ? State::Ready : State::Pending);
  erase(&i, sizeof i);
  return state;
}
template<class Store, class Crypto>
bool persist(Store &store, Crypto &crypto, uint8_t seat, const Identity &i) {
  if (!structural(i, seat) || !crypto.validate(i)) return false;
  uint8_t raw[recordSize], check[recordSize]{};
  encode(i, raw);
  bool ok = store.write(raw, sizeof raw) && store.read(check, sizeof check) == Read::Present &&
            !memcmp(raw, check, sizeof raw);
  erase(raw, sizeof raw); erase(check, sizeof check);
  return ok;
}
template<class Store, class Crypto>
bool begin(Store &store, Crypto &crypto, uint8_t seat, Identity &out) {
  State s = load(store, crypto, seat, out);
  if (s == State::Pending || s == State::Ready) return true;
  if (s != State::Missing || seat > 2) return false;
  Identity i; i.seat = seat;
  bool ok = crypto.generate(i) && persist(store, crypto, seat, i);
  if (ok) out = i;
  erase(&i, sizeof i);
  return ok;
}
template<class Store, class Crypto>
bool install(Store &store, Crypto &crypto, uint8_t seat,
             const uint8_t *ca, const uint8_t *cert) {
  if (!ca || !cert) return false;
  Identity i;
  bool ok = load(store, crypto, seat, i) == State::Pending;
  if (ok) {
    memcpy(i.caPublic, ca, publicSize); memcpy(i.certificate, cert, certSize);
    i.ready = true;
    ok = persist(store, crypto, seat, i);
  }
  erase(&i, sizeof i);
  return ok;
}
inline int hexDigit(char c) {
  if (c >= '0' && c <= '9') return c-'0';
  if (c >= 'a' && c <= 'f') return c-'a'+10;
  if (c >= 'A' && c <= 'F') return c-'A'+10;
  return -1;
}
inline bool unhex(const char *text, size_t length, uint8_t *out, size_t bytes) {
  if (!text || length != bytes*2) return false;
  for (size_t i = 0; i < bytes; ++i) {
    int a = hexDigit(text[i*2]), b = hexDigit(text[i*2+1]);
    if (a < 0 || b < 0) return false;
    out[i] = uint8_t(a*16+b);
  }
  return true;
}
}
