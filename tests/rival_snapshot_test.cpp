#include "rival_snapshot.h"
#include <assert.h>
#include <string.h>

using namespace rival_snapshot;

static Snapshot fixture() {
  Snapshot s;
  s.tribeId = 0x0102030405060708ULL;
  s.revision = 42; s.readiness = 63; s.campTier = 2;
  s.leaders[0].role = 1; s.leaders[0].power = 31;
  s.leaders[0].population = 9; s.leaders[0].trained = 3;
  s.leaders[0].roles[0] = 1; s.leaders[0].roles[2] = 2;
  s.leaders[1].role = 4; s.leaders[1].power = 10;
  s.leaders[1].population = 1;
  return s;
}
static void reseal(uint8_t *p) {
  write32(p + wireSize - 4, crc(p, wireSize - 4));
}
int main() {
  Snapshot s = fixture(), out;
  uint8_t bytes[wireSize + 1], bad[wireSize];
  memset(bytes, 0xa5, sizeof bytes);
  assert(valid(s) && encode(s, bytes, sizeof bytes) && bytes[wireSize] == 0xa5);
  // Golden CRC generated independently with Node's zlib.crc32.
  assert(read32(bytes + wireSize - 4) == 0x1d45ef09u);
  assert(!memcmp(bytes, "GVRS", 4));
  assert(bytes[8] == 8 && bytes[15] == 1 && bytes[22] == 140);
  assert(decode(bytes, wireSize, out));
  uint8_t again[wireSize];
  assert(encode(out, again, sizeof again) && !memcmp(bytes, again, wireSize));
  assert(out.tribeId == s.tribeId && out.leaders[0].roles[2] == 2);

  // A bit flip anywhere, truncation, trailing bytes, and null inputs fail.
  for (size_t i = 0; i < wireSize; ++i) {
    memcpy(bad, bytes, wireSize); bad[i] ^= 1;
    assert(!decode(bad, wireSize, out) && out.tribeId == s.tribeId);
  }
  for (size_t n = 0; n < wireSize; ++n) assert(!decode(bytes, n, out));
  assert(!decode(bytes, wireSize + 1, out) && !decode(nullptr, wireSize, out));
  memset(bad, 0xa5, sizeof bad);
  assert(!encode(s, nullptr, wireSize) && !encode(s, bad, wireSize - 1));
  for (uint8_t v : bad) assert(v == 0xa5);

  // Resealed invalid frames exercise semantic checks independently of CRC.
  const size_t offsets[] = {0, 4, 6, 8, 16, 20, 21, 22, 24, 25, 26, 28, 32, 36, 52, 80, 81, 82, 84, 88};
  const uint8_t values[] = {'X', 2, 2, 0, 0, 101, 3, 0, 0, 1, 1, 3, 0, 3, 1, 1, 1, 1, 1, 1};
  for (size_t i = 0; i < sizeof offsets / sizeof *offsets; ++i) {
    memcpy(bad, bytes, wireSize);
    // ID and revision are multibyte fields, so clear the entire field.
    if (offsets[i] == 8) memset(bad + 8, 0, 8);
    else if (offsets[i] == 16) memset(bad + 16, 0, 4);
    else bad[offsets[i]] = values[i];
    reseal(bad);
    assert(!decode(bad, wireSize, out));
  }
  Snapshot invalid = s;
  invalid.leaders[1].role = 1;
  assert(!valid(invalid) && !encode(invalid, bad, sizeof bad));
  invalid = s; invalid.leaders[0].roles[0] = UINT32_MAX;
  assert(!valid(invalid)); // sum cannot wrap
  invalid = s; invalid.leaders[0].power = 52;
  assert(!valid(invalid));
  invalid.leaders[0].power = 9; assert(!valid(invalid));
  invalid = s; invalid.leaders[0].trained = invalid.leaders[0].population;
  assert(!valid(invalid));
  invalid = s; invalid.leaders[3].roles[3] = 1; assert(!valid(invalid));
  invalid = s; invalid.leaders[0].role = 0; assert(!valid(invalid));
  invalid = s; invalid.tribeId = 0; assert(!valid(invalid));
  invalid = s; invalid.revision = 0; assert(!valid(invalid));
  invalid = s; invalid.readiness = 100; invalid.campTier = 0;
  invalid.leaders[0].power = 51; invalid.leaders[0].population = UINT32_MAX;
  assert(valid(invalid) && encode(invalid, bad, sizeof bad) && decode(bad, wireSize, out));
  assert(out.leaders[0].population == UINT32_MAX);
}
