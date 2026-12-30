#include "rival_envelope.h"
#include <assert.h>
#include <string.h>

using namespace rival_envelope;

// Deterministic test double for framing tests only. This is not cryptography.
static bool mockMac(const uint8_t *key, size_t keyLength, const uint8_t *data,
                    size_t length, uint8_t *tag) {
  uint32_t h = 2166136261u;
  for (size_t i = 0; i < keyLength; ++i) h = (h ^ key[i]) * 16777619u;
  for (size_t i = 0; i < length; ++i) h = (h ^ data[i]) * 16777619u;
  for (size_t i = 0; i < tagSize; ++i) {
    h = (h ^ uint32_t(i)) * 16777619u;
    tag[i] = uint8_t(h >> 16);
  }
  return true;
}
static bool failedMac(const uint8_t *, size_t, const uint8_t *, size_t, uint8_t *tag) {
  memset(tag, 0xff, tagSize);
  return false;
}
int main() {
  uint8_t key[keySize] = {1, 2, 3}, wrong[keySize] = {9}, zero[keySize] = {};
  rival_session::Frame f{7, 11, 22, 3, 42}, result{};
  rival_snapshot::Snapshot s, decoded;
  s.tribeId = 7; s.revision = 42;
  s.leaders[0].role = 1; s.leaders[0].power = 10; s.leaders[0].population = 1;
  uint8_t bytes[wireSize + 1], bad[wireSize];
  memset(bytes, 0xa5, sizeof bytes);
  assert(!encode(f, 8, s, key, keySize, failedMac, bytes, sizeof bytes));
  for (uint8_t b : bytes) assert(b == 0xa5);
  assert(!encode(f, 8, s, zero, keySize, mockMac, bytes, sizeof bytes));
  assert(!encode(f, 8, s, key, keySize - 1, mockMac, bytes, sizeof bytes));
  assert(!encode(f, 8, s, key, keySize, nullptr, bytes, sizeof bytes));
  assert(!encode(f, 8, s, key, keySize, mockMac, bytes, wireSize - 1));
  assert(!encode(f, 8, s, key, keySize, mockMac, nullptr, wireSize));
  assert(!encode(f, 7, s, key, keySize, mockMac, bytes, sizeof bytes));
  assert(!encode(f, 0, s, key, keySize, mockMac, bytes, sizeof bytes));
  rival_session::Frame invalid = f;
  invalid.senderNonce = invalid.echoNonce;
  assert(!encode(invalid, 8, s, key, keySize, mockMac, bytes, sizeof bytes));
  invalid = f; invalid.sequence = 0;
  assert(!encode(invalid, 8, s, key, keySize, mockMac, bytes, sizeof bytes));
  invalid = f; ++invalid.revision;
  assert(!encode(invalid, 8, s, key, keySize, mockMac, bytes, sizeof bytes));
  assert(encode(f, 8, s, key, keySize, mockMac, bytes, sizeof bytes));
  assert(bytes[wireSize] == 0xa5 && !memcmp(bytes, "GVAE", 4));
  assert(bytes[8] == 7 && bytes[16] == 8 && bytes[24] == 11 && bytes[32] == 22);
  assert(decode(bytes, wireSize, 7, 8, key, keySize, mockMac, result, decoded));
  assert(result.id == 7 && result.echoNonce == 11 && result.senderNonce == 22 &&
         result.sequence == 3 && result.revision == 42 && decoded.tribeId == 7);
  assert(!decode(bytes, wireSize, 7, 8, wrong, keySize, mockMac, result, decoded));
  assert(!decode(bytes, wireSize, 9, 8, key, keySize, mockMac, result, decoded));
  assert(!decode(bytes, wireSize, 7, 9, key, keySize, mockMac, result, decoded));
  assert(!decode(bytes, wireSize, 7, 8, key, keySize, failedMac, result, decoded));
  assert(!decode(nullptr, wireSize, 7, 8, key, keySize, mockMac, result, decoded));
  for (size_t n = 0; n < wireSize; ++n)
    assert(!decode(bytes, n, 7, 8, key, keySize, mockMac, result, decoded));
  assert(!decode(bytes, wireSize + 1, 7, 8, key, keySize, mockMac, result, decoded));
  for (size_t i = 0; i < wireSize; ++i) {
    memcpy(bad, bytes, wireSize); bad[i] ^= 1;
    assert(!decode(bad, wireSize, 7, 8, key, keySize, mockMac, result, decoded));
    assert(result.id == 7 && decoded.tribeId == 7);
  }
  // A valid checksum does not authorize a changed snapshot.
  memcpy(bad, bytes, wireSize); bad[headerSize + 20] = 50;
  rival_snapshot::write32(bad + headerSize + rival_snapshot::wireSize - 4,
    rival_snapshot::crc(bad + headerSize, rival_snapshot::wireSize - 4));
  assert(!decode(bad, wireSize, 7, 8, key, keySize, mockMac, result, decoded));
  // An authenticated hello may have a zero echo; session policy handles it.
  f.echoNonce = 0;
  assert(encode(f, 8, s, key, keySize, mockMac, bytes, sizeof bytes));
  assert(decode(bytes, wireSize, 7, 8, key, keySize, mockMac, result, decoded));
  assert(!result.echoNonce);
}
