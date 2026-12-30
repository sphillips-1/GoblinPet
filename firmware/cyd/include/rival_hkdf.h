#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>

namespace rival_hkdf {
// Bounded RFC 5869 HKDF-SHA256. HMAC must be supplied by a vetted library.
constexpr size_t hashSize = 32, maxInput = 256, maxInfo = 128, maxOutput = 128;
using Hmac = bool (*)(const uint8_t *key, size_t keySize, const uint8_t *data,
                      size_t dataSize, uint8_t *tag);
inline void erase(void *p, size_t n) {
  volatile uint8_t *b = static_cast<volatile uint8_t *>(p);
  while (n--) *b++ = 0;
}
// Null pointers are accepted only for zero-length inputs. Output is
// untouched on failure, including HMAC failure after partial expansion.
inline bool derive(Hmac hmac, const uint8_t *ikm, size_t ikmSize,
                   const uint8_t *salt, size_t saltSize, const uint8_t *info,
                   size_t infoSize, uint8_t *out, size_t outSize) {
  if (!hmac || (!ikm && ikmSize) || (!salt && saltSize) || (!info && infoSize) ||
      !out || !outSize || ikmSize > maxInput || saltSize > maxInput ||
      infoSize > maxInfo || outSize > maxOutput) return false;
  uint8_t zeros[hashSize] = {}, prk[hashSize] = {}, block[hashSize] = {};
  uint8_t input[hashSize + maxInfo + 1] = {}, result[maxOutput] = {};
  bool ok = hmac(saltSize ? salt : zeros, saltSize ? saltSize : hashSize,
                 ikmSize ? ikm : zeros, ikmSize, prk);
  size_t done = 0, previous = 0;
  uint8_t counter = 1;
  while (ok && done < outSize) {
    if (previous) memcpy(input, block, previous);
    if (infoSize) memcpy(input + previous, info, infoSize);
    input[previous + infoSize] = counter++;
    ok = hmac(prk, hashSize, input, previous + infoSize + 1, block);
    if (ok) {
      size_t n = outSize - done < hashSize ? outSize - done : hashSize;
      memcpy(result + done, block, n);
      done += n; previous = hashSize;
    }
  }
  if (ok) memcpy(out, result, outSize);
  erase(zeros, sizeof zeros); erase(prk, sizeof prk); erase(block, sizeof block);
  erase(input, sizeof input); erase(result, sizeof result);
  return ok;
}
} // namespace rival_hkdf
