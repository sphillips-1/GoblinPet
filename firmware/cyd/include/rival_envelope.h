#pragma once
#include "rival_session.h"
#include "rival_snapshot.h"

namespace rival_envelope {
constexpr uint16_t version = 1;
constexpr size_t keySize = 32, tagSize = 32, headerSize = 48;
constexpr size_t signedSize = headerSize + rival_snapshot::wireSize;
constexpr size_t wireSize = signedSize + tagSize;
static_assert(wireSize <= 250, "Envelope exceeds ESP-NOW v1 payload");

// The caller supplies a vetted HMAC-SHA256 implementation. Return false on
// failure. The key must be a fresh authenticated session key supplied by the
// transport. This codec does not establish identity or derive keys.
using HmacSha256 = bool (*)(const uint8_t *key, size_t keyLength,
                            const uint8_t *data, size_t length, uint8_t *tag);

inline uint64_t read64(const uint8_t *p) {
  return uint64_t(rival_snapshot::read32(p)) | uint64_t(rival_snapshot::read32(p + 4)) << 32;
}
inline void write64(uint8_t *p, uint64_t n) {
  rival_snapshot::write32(p, uint32_t(n));
  rival_snapshot::write32(p + 4, uint32_t(n >> 32));
}
inline bool equalTag(const uint8_t *a, const uint8_t *b) {
  // Always read every byte. Volatile prevents replacement with an early-exit
  // comparison. Use a platform constant-time comparison when integrating.
  volatile uint8_t difference = 0;
  for (size_t i = 0; i < tagSize; ++i) difference = uint8_t(difference | (a[i] ^ b[i]));
  return difference == 0;
}
inline bool validKey(const uint8_t *key, size_t length) {
  if (!key || length != keySize) return false;
  uint8_t any = 0;
  for (size_t i = 0; i < keySize; ++i) any |= key[i];
  return any != 0; // Provisioning must supply a high-entropy key.
}
inline bool validFrame(const rival_session::Frame &f, uint64_t recipient,
                       const rival_snapshot::Snapshot &s) {
  return f.id && recipient && f.id != recipient && f.senderNonce &&
    f.senderNonce != f.echoNonce && f.sequence && f.revision &&
    s.tribeId == f.id && s.revision == f.revision && rival_snapshot::valid(s);
}

// All failures leave the output untouched. No key is retained by the codec.
inline bool encode(const rival_session::Frame &f, uint64_t recipient,
                   const rival_snapshot::Snapshot &s, const uint8_t *key,
                   size_t length, HmacSha256 hmac, uint8_t *out, size_t capacity) {
  if (!validKey(key, length) || !hmac || !out || capacity < wireSize ||
      !validFrame(f, recipient, s)) return false;
  uint8_t data[wireSize] = {};
  memcpy(data, "GVAE", 4);
  rival_snapshot::write16(data + 4, version);
  rival_snapshot::write16(data + 6, uint16_t(wireSize));
  write64(data + 8, f.id); write64(data + 16, recipient);
  write64(data + 24, f.echoNonce); write64(data + 32, f.senderNonce);
  rival_snapshot::write32(data + 40, f.sequence);
  rival_snapshot::write32(data + 44, f.revision);
  if (!rival_snapshot::encode(s, data + headerSize, rival_snapshot::wireSize) ||
      !hmac(key, length, data, signedSize, data + signedSize)) return false;
  memcpy(out, data, wireSize);
  return true;
}

// The caller supplies the authenticated session key and checks certified IDs.
// Successful decoding authenticates the frame, but does not accept its
// nonce/sequence into a session. Call Table::accept afterwards.
inline bool decode(const uint8_t *data, size_t size, uint64_t expectedSender,
                   uint64_t localRecipient, const uint8_t *key, size_t length,
                   HmacSha256 hmac, rival_session::Frame &frame,
                   rival_snapshot::Snapshot &snapshot) {
  if (!data || size != wireSize || !expectedSender || !localRecipient ||
      expectedSender == localRecipient || !validKey(key, length) || !hmac ||
      memcmp(data, "GVAE", 4) || rival_snapshot::read16(data + 4) != version ||
      rival_snapshot::read16(data + 6) != wireSize ||
      read64(data + 8) != expectedSender || read64(data + 16) != localRecipient)
    return false;
  uint8_t tag[tagSize];
  if (!hmac(key, length, data, signedSize, tag) || !equalTag(tag, data + signedSize))
    return false;
  rival_session::Frame f{expectedSender, read64(data + 24), read64(data + 32),
                         rival_snapshot::read32(data + 40), rival_snapshot::read32(data + 44)};
  rival_snapshot::Snapshot s;
  if (!rival_snapshot::decode(data + headerSize, rival_snapshot::wireSize, s) ||
      !validFrame(f, localRecipient, s)) return false;
  frame = f; snapshot = s;
  return true;
}
} // namespace rival_envelope
