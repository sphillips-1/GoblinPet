#pragma once
#include "chieftain_training.h"

namespace chief_save {
using namespace save_migration;
constexpr const char *activationKey = "act3";
constexpr const char *liveKeys[] = {"live3-a", "live3-b"};
constexpr size_t liveSize = 4 + 4 + sizeof(tribe::Save) + 4;
constexpr size_t activationSize = 16;
static_assert(offsetof(tribe::Save, checksum) == 76, "Review live save encoding");

// Each key replacement must be atomic and durable. Never publish RAM state
// until the exact bytes have been read back.
inline bool put(Store &s, const char *key, const uint8_t *p, size_t n) {
  uint8_t check[liveSize]; size_t got = 0;
  return n <= sizeof check && s.write(key, p, n) &&
    s.read(key, check, sizeof check, got) == Read::Found && got == n && !memcmp(p, check, n);
}
inline void encodeLive(const tribe::Save &game, uint32_t origin, uint8_t *p) {
  memcpy(p, "GVL3", 4); put32(p + 4, origin);
  memcpy(p + 8, &game, sizeof game); seal(p, liveSize);
}
inline bool decodeLive(const uint8_t *p, size_t n, uint8_t seat, uint32_t origin, tribe::Save &game) {
  if (n != liveSize || memcmp(p, "GVL3", 4) || get32(p + 4) != origin || !sealed(p, n)) return false;
  tribe::Save next;
  memcpy(&next, p + 8, sizeof next);
  if (!next.valid(seat) || next.format != 2) return false;
  game = next;
  return true;
}
inline void encodeActivation(uint8_t phase, uint8_t seat, uint32_t source, uint8_t *p) {
  memset(p, 0, activationSize); memcpy(p, "GVA3", 4); p[4] = phase; p[5] = seat;
  put32(p + 8, source); seal(p, activationSize);
}

enum class Activation { Deferred, Active, Blocked };
class Manager {
  Store &store;
  uint8_t seat = 0;
  uint32_t origin = 0;
  int bank = -1;
  bool active_ = false;
  tribe::Save live{};
  chieftain::Session training_;

  // Reject damaged banks, including a damaged peer, rather than losing a
  // potentially newer committed save through an automatic fallback.
  bool loadLive() {
    tribe::Save records[2]; bool found[2] = {};
    for (int i = 0; i < 2; ++i) {
      uint8_t data[liveSize]; size_t n = 0;
      Read r = store.read(liveKeys[i], data, sizeof data, n);
      if (r == Read::Error) return false;
      found[i] = r == Read::Found;
      if (found[i] && !decodeLive(data, n, seat, origin, records[i])) return false;
    }
    if (!found[0] && !found[1]) { bank = -1; return true; }
    bank = found[0] ? 0 : 1;
    if (found[0] && found[1]) {
      uint32_t delta = records[1].revision - records[0].revision;
      if (delta == 0x80000000u || (!delta && memcmp(&records[0], &records[1], sizeof live))) return false;
      if (delta && delta < 0x80000000u) bank = 1;
    }
    live = records[bank];
    return true;
  }
public:
  explicit Manager(Store &s) : store(s), training_(s) {}
  bool active() const { return active_; }
  const tribe::Save &game() const { return live; }
  chieftain::Session &training() { return training_; }

  // legacy is the selected, verified original bank. safe means home with no
  // attack, missing scouts or rescue. Warning and quiet are preserved.
  Activation open(uint8_t deviceSeat, const tribe::Save &legacy, bool safe,
                  uint64_t mono, uint64_t utc = 0) {
    active_ = false; bank = -1; seat = deviceSeat;
    if ((seat != 1 && seat != 2) || !legacy.valid(seat)) return Activation::Blocked;
    uint8_t data[liveSize], expected[activationSize]; size_t n = 0;
    Read r = store.read(activationKey, data, sizeof data, n);
    if (r == Read::Error) return Activation::Blocked;
    uint32_t source = crc(reinterpret_cast<const uint8_t *>(&legacy), sizeof legacy);
    uint8_t phase = 0;
    if (r == Read::Found) {
      if (n != activationSize || !sealed(data, n) || data[4] < 1 || data[4] > 2) return Activation::Blocked;
      phase = data[4]; encodeActivation(phase, seat, source, expected);
      if (memcmp(data, expected, n)) return Activation::Blocked;
    } else {
      // Orphaned migration or progress keys require intervention.
      const char *keys[] = {journalKey, destinationKey, backupKeys[0], backupKeys[1],
                            liveKeys[0], liveKeys[1], chieftain::key};
      for (auto key : keys) if (store.read(key, data, sizeof data, n) != Read::Missing) return Activation::Blocked;
      if (!safe || legacy.phase != tribe::Home) return Activation::Deferred;
      encodeActivation(1, seat, source, expected);
      if (!put(store, activationKey, expected, sizeof expected)) return Activation::Blocked;
      phase = 1;
    }
    if (phase == 1 && (!safe || legacy.phase != tribe::Home)) return Activation::Blocked;
    Result migration = phase == 1 ? run(store, seat) : runReadonly();
    if (migration != Result::Migrated && migration != Result::AlreadyMigrated) return Activation::Blocked;
    uint8_t archive[envelopeSize];
    if (store.read(destinationKey, archive, sizeof archive, n) != Read::Found ||
        !validEnvelope(archive, n, seat) || archive[17] != tribe::Home) return Activation::Blocked;
    origin = get32(archive + envelopeSize - 4);
    if (!loadLive()) return Activation::Blocked;
    if (phase == 1) {
      tribe::Save initial = legacy;
      initial.format = 2; initial.gold = 0; initial.checksum = initial.digest();
      if (bank < 0) {
        encodeLive(initial, origin, data);
        if (!put(store, liveKeys[0], data, liveSize)) return Activation::Blocked;
        bank = 0; live = initial;
      } else if (bank != 0 || memcmp(&live, &initial, sizeof live)) return Activation::Blocked;
      if (!training_.open(seat, true, mono, utc, true) || training_.current().practice ||
          training_.current().activity != chieftain::Activity::Idle) return Activation::Blocked;
      encodeActivation(2, seat, source, expected);
      if (!put(store, activationKey, expected, sizeof expected)) return Activation::Blocked;
    } else if (bank < 0 || !training_.open(seat, true, mono, utc)) return Activation::Blocked;
    active_ = true;
    return Activation::Active;
  }
  bool commit(tribe::Save candidate) {
    if (!active_ || bank < 0) return false;
    candidate.revision = live.revision + 1; candidate.checksum = candidate.digest();
    if (!candidate.valid(seat) || candidate.format != 2) return false;
    uint8_t data[liveSize]; encodeLive(candidate, origin, data);
    int next = 1 - bank;
    if (!put(store, liveKeys[next], data, sizeof data)) { active_ = false; return false; }
    bank = next; live = candidate;
    return true;
  }
private:
  Result runReadonly() { chieftain::ReadOnly readonly(store); return run(readonly, seat); }
};
} // namespace chief_save
