#pragma once
// Host-testable migration contract. No Preferences access or gameplay wiring.
#include "local_tribe.h"
#include <string.h>

namespace save_migration {
constexpr size_t legacySize = 80;
constexpr size_t payloadSize = 71;
constexpr size_t envelopeSize = 16 + payloadSize + 4;
constexpr size_t backupSize = 4 + 2 + legacySize + 4;
constexpr size_t journalSize = 24;
constexpr uint16_t saveVersion = 3, contentVersion = 1;

inline uint16_t get16(const uint8_t *p) { return p[0] | uint16_t(p[1]) << 8; }
inline uint32_t get32(const uint8_t *p) {
  return uint32_t(p[0]) | uint32_t(p[1]) << 8 | uint32_t(p[2]) << 16 | uint32_t(p[3]) << 24;
}
inline void put16(uint8_t *p, uint16_t v) { p[0] = v; p[1] = v >> 8; }
inline void put32(uint8_t *p, uint32_t v) {
  for (int i = 0; i < 4; ++i) p[i] = v >> (8 * i);
}
// CRC-32/ISO-HDLC, independent of native layout and alignment.
inline uint32_t crc(const uint8_t *p, size_t n) {
  uint32_t c = ~uint32_t(0);
  while (n--) {
    c ^= *p++;
    for (int i = 0; i < 8; ++i) c = (c >> 1) ^ (0xedb88320u & (0u - (c & 1)));
  }
  return ~c;
}
inline void seal(uint8_t *p, size_t n) { put32(p + n - 4, crc(p, n - 4)); }
inline bool sealed(const uint8_t *p, size_t n) { return get32(p + n - 4) == crc(p, n - 4); }

enum class Legacy { Absent, Valid, Corrupt, Future, WrongSeat };
struct Bank {
  bool present = false;
  size_t size = 0;
  uint8_t bytes[legacySize] = {};
};
inline Legacy inspect(const Bank &b, uint8_t seat) {
  if (!b.present) return Legacy::Absent;
  if (b.size >= 6 && (b.bytes[4] > tribe::roleSave || b.bytes[5] > 1)) return Legacy::Future;
  if (b.size != legacySize) return Legacy::Corrupt;
  const uint8_t *p = b.bytes;
  if ((p[4] != 1 && p[4] != 2 && p[4] != tribe::roleSave) || p[5] != 1) return Legacy::Corrupt;
  uint32_t hash = 2166136261u;
  for (int i = 0; i < 76; ++i) hash = (hash ^ p[i]) * 16777619u;
  if (hash != get32(p + 76)) return Legacy::Corrupt;
  if (p[6] != seat) return Legacy::WrongSeat;
  if (p[7] > tribe::Return || p[8] >= tribe::slots || (p[4] == 1 && get16(p + 74))) return Legacy::Corrupt;
  for (int i = 0; i < tribe::slots; ++i) {
    uint8_t s = p[9 + i], id = s & ~tribe::lost;
    if (s && (p[4] == tribe::roleSave ? (id != tribe::baseGoblin && !tribe::roleClass(id)) :
        (id < 40 || id >= 40 + tribe::bosses[i].classCount))) return Legacy::Corrupt;
  }
  if (p[7] != tribe::Home) {
    uint8_t s = p[9 + p[8]];
    if (!s || bool(s & tribe::lost) != (p[7] != tribe::Return)) return Legacy::Corrupt;
  }
  return Legacy::Valid;
}

// Envelope fields: magic, save version, content version, revision, length,
// reserved flags, payload, CRC. Payload retains legacy phase and format.
// Gold is discarded from the new envelope. Raw backups retain the original
// bytes solely for rollback; the journal records migration provenance.
inline void encode(const Bank &b, uint8_t *out) {
  memset(out, 0, envelopeSize);
  bool leveled = b.bytes[4] == tribe::roleSave;
  memcpy(out, leveled ? "GVS4" : "GVS3", 4);
  put16(out + 4, leveled ? 4 : saveVersion); put16(out + 6, contentVersion);
  put32(out + 8, get32(b.bytes)); put16(out + 12, payloadSize);
  uint8_t *p = out + 16;
  p[0] = b.bytes[6]; p[1] = b.bytes[7]; p[2] = b.bytes[8]; p[3] = b.bytes[4];
  memcpy(p + 6, b.bytes + 9, tribe::slots);
  seal(out, envelopeSize);
}
inline bool validEnvelope(const uint8_t *p, size_t n, uint8_t seat) {
  bool old = n == envelopeSize && !memcmp(p, "GVS3", 4) && get16(p + 4) == saveVersion;
  bool leveled = n == envelopeSize && !memcmp(p, "GVS4", 4) && get16(p + 4) == 4;
  if ((!old && !leveled) ||
      get16(p + 6) != contentVersion || get16(p + 12) != payloadSize || get16(p + 14) || !sealed(p, n)) return false;
  const uint8_t *v = p + 16;
  if (v[0] != seat || v[1] > tribe::Return || v[2] >= tribe::slots ||
      (leveled ? v[3] != tribe::roleSave : (v[3] != 1 && v[3] != 2)) || get16(v + 4)) return false;
  for (int i = 0; i < tribe::slots; ++i) {
    uint8_t s = v[6 + i], id = s & ~tribe::lost;
    if (s && (leveled ? (id != tribe::baseGoblin && !tribe::roleClass(id)) :
        (id < 40 || id >= 40 + tribe::bosses[i].classCount))) return false;
  }
  uint8_t s = v[6 + v[2]];
  return v[1] == tribe::Home || (s && bool(s & tribe::lost) == (v[1] != tribe::Return));
}

enum class Read { Missing, Found, Error };
// Implementations must report oversized values as Error and make each key
// replacement durable before write returns true. Only these keys are used.
struct Store {
  virtual Read read(const char *key, uint8_t *out, size_t capacity, size_t &size) = 0;
  virtual bool write(const char *key, const uint8_t *data, size_t size) = 0;
  virtual ~Store() = default;
};
enum class Result { Migrated, AlreadyMigrated, RolledBack, NoLegacy, InvalidLegacy,
                    Unsupported, Conflict, IoError, Selected };
constexpr const char *legacyKeys[] = {"a", "b"};
constexpr const char *backupKeys[] = {"mig-a", "mig-b"};
constexpr const char *journalKey = "mig-j", *destinationKey = "tribe3";

inline bool verifiedWrite(Store &s, const char *key, const uint8_t *p, size_t n) {
  uint8_t check[envelopeSize]; size_t got = 0;
  return n <= sizeof check && s.write(key, p, n) &&
    s.read(key, check, sizeof check, got) == Read::Found && got == n && !memcmp(p, check, n);
}
inline bool readBank(Store &s, const char *key, Bank &b) {
  Read r = s.read(key, b.bytes, sizeof b.bytes, b.size);
  b.present = r == Read::Found;
  return r != Read::Error;
}
inline void encodeBackup(const Bank &b, uint8_t *out) {
  memset(out, 0, backupSize); memcpy(out, "GVBA", 4);
  out[4] = b.present; out[5] = b.size;
  if (b.present) memcpy(out + 6, b.bytes, b.size);
  seal(out, backupSize);
}
inline bool sameBackup(Store &s, const char *key, const uint8_t *expected) {
  uint8_t data[backupSize]; size_t n = 0;
  return s.read(key, data, sizeof data, n) == Read::Found && n == sizeof data &&
    sealed(data, n) && !memcmp(data, expected, n);
}
// Journal states 1 prepared, 2 committed, 3 rolled back. Its hashes bind both
// immutable backups and the exact destination. Rollback is a logical marker;
// the original banks are never rewritten or removed.
inline void encodeJournal(uint8_t state, uint8_t seat, const uint8_t *a,
                          const uint8_t *b, const uint8_t *dest, uint8_t *out) {
  memset(out, 0, journalSize); memcpy(out, "GVMJ", 4); out[4] = state; out[5] = seat;
  put32(out + 8, get32(a + backupSize - 4));
  put32(out + 12, get32(b + backupSize - 4));
  put32(out + 16, get32(dest + envelopeSize - 4)); seal(out, journalSize);
}

// Read-only selection used by the live activation gate as well as migration.
inline Result selectLegacy(Store &s, uint8_t seat, Bank (&banks)[2], int &selected) {
  if (seat != 1 && seat != 2 && seat != 3) return Result::Conflict;
  Legacy status[2];
  for (int i = 0; i < 2; ++i) {
    if (!readBank(s, legacyKeys[i], banks[i])) return Result::IoError;
    status[i] = inspect(banks[i], seat);
  }
  if (status[0] == Legacy::Future || status[1] == Legacy::Future) return Result::Unsupported;
  if (status[0] == Legacy::WrongSeat || status[1] == Legacy::WrongSeat) return Result::Conflict;
  selected = status[0] == Legacy::Valid ? 0 : -1;
  if (status[1] == Legacy::Valid) {
    if (selected < 0) selected = 1;
    else {
      uint32_t delta = get32(banks[1].bytes) - get32(banks[0].bytes);
      if (delta == 0x80000000u || (!delta && memcmp(banks[0].bytes, banks[1].bytes, legacySize)))
        return Result::Conflict;
      if (delta && delta < 0x80000000u) selected = 1;
    }
  }
  if (selected < 0) return status[0] == Legacy::Absent && status[1] == Legacy::Absent
    ? Result::NoLegacy : Result::InvalidLegacy;

  return Result::Selected;
}

// Run only in an explicit migration release. rollback=true never creates a
// migration and never overwrites legacy data. Unknown or conflicting state
// requires intervention. No caller should start gameplay on an error.
inline Result run(Store &s, uint8_t seat, bool rollback = false) {
  Bank banks[2]; int selected = -1;
  Result selection = selectLegacy(s, seat, banks, selected);
  if (selection != Result::Selected) return selection;

  uint8_t backups[2][backupSize], dest[envelopeSize], journal[journalSize], expected[journalSize];
  for (int i = 0; i < 2; ++i) encodeBackup(banks[i], backups[i]);
  encode(banks[selected], dest);
  size_t n = 0;
  Read jr = s.read(journalKey, journal, sizeof journal, n);
  if (jr == Read::Error) return Result::IoError;
  uint8_t state = 0;
  if (jr == Read::Found) {
    if (n != journalSize || memcmp(journal, "GVMJ", 4) || !sealed(journal, n) ||
        journal[4] < 1 || journal[4] > 3) return Result::Conflict;
    state = journal[4];
    encodeJournal(state, seat, backups[0], backups[1], dest, expected);
    if (memcmp(journal, expected, n)) return Result::Conflict;
    for (int i = 0; i < 2; ++i) if (!sameBackup(s, backupKeys[i], backups[i])) return Result::Conflict;
  } else {
    if (rollback) return Result::Conflict;
    uint8_t scratch[envelopeSize];
    Read dr = s.read(destinationKey, scratch, sizeof scratch, n);
    if (dr == Read::Error) return Result::IoError;
    if (dr != Read::Missing) return Result::Conflict;
    for (int i = 0; i < 2; ++i) {
      Read br = s.read(backupKeys[i], scratch, sizeof scratch, n);
      if (br == Read::Error) return Result::IoError;
      if (br == Read::Found) {
        if (n != backupSize || memcmp(scratch, backups[i], n)) return Result::Conflict;
      } else if (!verifiedWrite(s, backupKeys[i], backups[i], backupSize)) return Result::IoError;
    }
    encodeJournal(1, seat, backups[0], backups[1], dest, journal);
    if (!verifiedWrite(s, journalKey, journal, journalSize)) return Result::IoError;
    state = 1;
  }
  uint8_t actual[envelopeSize];
  Read dr = s.read(destinationKey, actual, sizeof actual, n);
  if (dr == Read::Error) return Result::IoError;
  if (dr == Read::Found && (n != envelopeSize || !validEnvelope(actual, n, seat) || memcmp(actual, dest, n)))
    return Result::Conflict;
  if (state == 3) return Result::RolledBack;
  if (state == 2 && dr != Read::Found) return Result::Conflict;
  if (rollback) {
    encodeJournal(3, seat, backups[0], backups[1], dest, journal);
    return verifiedWrite(s, journalKey, journal, journalSize) ? Result::RolledBack : Result::IoError;
  }
  if (state == 2) return Result::AlreadyMigrated;
  if (dr == Read::Missing && !verifiedWrite(s, destinationKey, dest, envelopeSize)) return Result::IoError;
  encodeJournal(2, seat, backups[0], backups[1], dest, journal);
  return verifiedWrite(s, journalKey, journal, journalSize) ? Result::Migrated : Result::IoError;
}
} // namespace save_migration
