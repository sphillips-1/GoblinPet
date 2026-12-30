#pragma once
// Portable, bounded projection of a player tribe. This is a wire format, not
// a save format or an authentication mechanism. See docs/epic-5-snapshot.md.
#include <stdint.h>
#include <stddef.h>
#include <string.h>

namespace rival_snapshot {
constexpr uint16_t protocolVersion = 1, contentVersion = 1;
constexpr size_t leaderCount = 4, roleCount = 4, wireSize = 140;

// Role IDs match inner_circle::Archetype. Zero denotes a vacant position.
struct Leader {
  uint8_t role = 0;
  uint16_t power = 0;
  uint32_t population = 0, trained = 0;
  uint32_t roles[roleCount] = {};
};
struct Snapshot {
  uint64_t tribeId = 0;  // opaque, provisioned identity, never a credential
  uint32_t revision = 0;
  uint8_t readiness = 0, campTier = 0;
  Leader leaders[leaderCount] = {};
};

inline bool valid(const Snapshot &s) {
  if (!s.tribeId || !s.revision || s.readiness > 100 || s.campTier > 2 ||
      !s.leaders[0].role) return false;
  unsigned used = 0;
  for (const Leader &l : s.leaders) {
    if (!l.role) {
      if (l.power || l.population || l.trained) return false;
      for (uint32_t count : l.roles) if (count) return false;
      continue;
    }
    if (l.role > roleCount || (used & (1u << l.role)) || !l.population ||
        l.power < 10 || l.power > 51 || l.trained >= l.population) return false;
    used |= 1u << l.role;
    uint64_t total = 0;
    for (uint32_t count : l.roles) total += count;
    if (total != l.trained) return false;
  }
  return true;
}

inline uint16_t read16(const uint8_t *p) {
  return uint16_t(p[0]) | uint16_t(p[1]) << 8;
}
inline uint32_t read32(const uint8_t *p) {
  return uint32_t(p[0]) | uint32_t(p[1]) << 8 | uint32_t(p[2]) << 16 | uint32_t(p[3]) << 24;
}
inline void write16(uint8_t *p, uint16_t n) {
  p[0] = uint8_t(n); p[1] = uint8_t(n >> 8);
}
inline void write32(uint8_t *p, uint32_t n) {
  for (unsigned i = 0; i < 4; ++i) p[i] = uint8_t(n >> (8 * i));
}
// CRC-32/ISO-HDLC detects accidental corruption only.
inline uint32_t crc(const uint8_t *p, size_t n) {
  uint32_t c = UINT32_MAX;
  while (n--) {
    c ^= *p++;
    for (unsigned i = 0; i < 8; ++i) c = (c >> 1) ^ (0xedb88320u & (0u - (c & 1u)));
  }
  return ~c;
}

// Encode leaves the destination untouched on failure. Extra capacity is unused.
inline bool encode(const Snapshot &s, uint8_t *out, size_t capacity) {
  if (!out || capacity < wireSize || !valid(s)) return false;
  memset(out, 0, wireSize);
  memcpy(out, "GVRS", 4);
  write16(out + 4, protocolVersion); write16(out + 6, contentVersion);
  write32(out + 8, uint32_t(s.tribeId)); write32(out + 12, uint32_t(s.tribeId >> 32));
  write32(out + 16, s.revision); out[20] = s.readiness; out[21] = s.campTier;
  write16(out + 22, uint16_t(wireSize));
  for (size_t i = 0; i < leaderCount; ++i) {
    const Leader &l = s.leaders[i];
    uint8_t *p = out + 24 + 28 * i;
    p[0] = l.role; write16(p + 2, l.power);
    write32(p + 4, l.population); write32(p + 8, l.trained);
    for (size_t j = 0; j < roleCount; ++j) write32(p + 12 + 4 * j, l.roles[j]);
  }
  write32(out + wireSize - 4, crc(out, wireSize - 4));
  return true;
}

// Require exactly one complete frame. Never publish a partial or invalid result.
inline bool decode(const uint8_t *data, size_t size, Snapshot &out) {
  if (!data || size != wireSize || memcmp(data, "GVRS", 4) ||
      read16(data + 4) != protocolVersion || read16(data + 6) != contentVersion ||
      read16(data + 22) != wireSize || read32(data + wireSize - 4) != crc(data, wireSize - 4))
    return false;
  Snapshot s;
  s.tribeId = uint64_t(read32(data + 8)) | uint64_t(read32(data + 12)) << 32;
  s.revision = read32(data + 16); s.readiness = data[20]; s.campTier = data[21];
  for (size_t i = 0; i < leaderCount; ++i) {
    const uint8_t *p = data + 24 + 28 * i;
    if (p[1]) return false; // reserved, must be zero in v1
    Leader &l = s.leaders[i];
    l.role = p[0]; l.power = read16(p + 2);
    l.population = read32(p + 4); l.trained = read32(p + 8);
    for (size_t j = 0; j < roleCount; ++j) l.roles[j] = read32(p + 12 + 4 * j);
  }
  if (!valid(s)) return false;
  out = s;
  return true;
}
} // namespace rival_snapshot
