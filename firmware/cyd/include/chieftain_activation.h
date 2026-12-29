#pragma once
#include "chieftain_training.h"
#include "camp_danger.h"
#include <initializer_list>

namespace chief_activation {
using namespace save_migration;
constexpr const char *activationKey = "chief-act1";
constexpr size_t activationSize = 20;
enum class Mode { Legacy, Prepared, Active, Blocked };

// An absent or dormant first-install warning is safe only with no scouts.
inline bool handoff(const tribe::Save &game, const danger::Event &event, bool present) {
  return game.phase == tribe::Home && event.valid(game) &&
    (event.phase == danger::Quiet || (game.party() == 1 &&
      (!present || event.phase == danger::Warning)));
}

inline bool loadLegacy(Store &store, uint8_t seat, tribe::Save &game, int &bank, bool fresh) {
  Bank banks[2];
  Result r = selectLegacy(store, seat, banks, bank);
  if (r == Result::Selected) {
    memcpy(&game, banks[bank].bytes, sizeof game);
    return game.valid(seat);
  }
  if (r != Result::NoLegacy || !fresh) return false;
  // A missing roster alongside existing gameplay state is not a fresh install.
  for (auto key : {"danger1", "care1", "friends1", "badges-v1", "ota-time1"}) {
    uint8_t byte; size_t n = 0;
    if (store.read(key, &byte, 0, n) != Read::Missing) return false;
  }
  tribe::Save initial;
  initial.leader = seat; initial.revision = 1; initial.checksum = initial.digest();
  if (!verifiedWrite(store, "a", reinterpret_cast<const uint8_t *>(&initial), sizeof initial))
    return false;
  game = initial; bank = 0;
  return true;
}

inline bool loadDanger(Store &store, const tribe::Save &game, danger::Event &event, bool &present) {
  uint8_t bytes[sizeof event]; size_t n = 0;
  Read r = store.read("danger1", bytes, sizeof bytes, n);
  present = r == Read::Found;
  if (r == Read::Missing) { event = danger::Event{}; return true; }
  if (!present || n != sizeof event) return false;
  memcpy(&event, bytes, n);
  return event.valid(game);
}

inline void encodeActivation(uint8_t *p, Mode mode, uint8_t seat, uint32_t origin, uint32_t dangerDigest,
                             bool dangerPresent) {
  memset(p, 0, activationSize);
  memcpy(p, "GVA1", 4); p[4] = 1; p[5] = mode == Mode::Prepared ? 1 : 2;
  p[6] = seat; p[7] = dangerPresent;
  put32(p + 8, origin); put32(p + 12, dangerDigest); seal(p, activationSize);
}
inline Mode inspectActivation(Store &store, uint8_t seat, uint8_t *record) {
  size_t n = 0;
  Read r = store.read(activationKey, record, activationSize, n);
  if (r == Read::Missing) {
    // Never allow the legacy writer near orphaned post-migration state.
    uint8_t scratch[envelopeSize];
    for (auto key : {backupKeys[0], backupKeys[1], journalKey, destinationKey, chieftain::key})
      if (store.read(key, scratch, sizeof scratch, n) != Read::Missing) return Mode::Blocked;
    return Mode::Legacy;
  }
  if (r != Read::Found || n != activationSize || memcmp(record, "GVA1", 4) ||
      record[4] != 1 || (record[5] != 1 && record[5] != 2) ||
      record[6] != seat || record[7] > 1 || !sealed(record, n)) return Mode::Blocked;
  return record[5] == 1 ? Mode::Prepared : Mode::Active;
}

class Activation {
  Store &store;
  Mode mode_ = Mode::Blocked;
public:
  chieftain::Session training;
  explicit Activation(Store &s) : store(s), training(s) {}
  Mode mode() const { return mode_; }

  // On boot, inspect before any legacy writer or initialization.
  Mode inspect(uint8_t seat) {
    uint8_t record[activationSize];
    return mode_ = inspectActivation(store, seat, record);
  }

  // Only the explicit activation action or recovery of a durable marker calls
  // this. A prepared marker is written before the first migration write.
  bool open(uint8_t seat, bool requested, uint64_t mono, uint64_t utc = 0) {
    uint8_t record[activationSize], expected[activationSize];
    Mode previous = inspectActivation(store, seat, record);
    mode_ = Mode::Blocked;
    if (previous == Mode::Blocked || (previous == Mode::Legacy && !requested)) return false;
    tribe::Save game; int bank = -1;
    if (!loadLegacy(store, seat, game, bank, false)) return false;
    danger::Event event; bool present = false;
    if (!loadDanger(store, game, event, present) || !handoff(game, event, present)) return false;
    Bank source;
    if (!readBank(store, legacyKeys[bank], source) || save_migration::inspect(source, seat) != save_migration::Legacy::Valid)
      return false;
    uint8_t archive[envelopeSize]; encode(source, archive);
    uint32_t origin = get32(archive + envelopeSize - 4);
    uint32_t digest = present ? crc(reinterpret_cast<const uint8_t *>(&event), sizeof event) : 0;
    encodeActivation(expected, previous == Mode::Active ? Mode::Active : Mode::Prepared,
                     seat, origin, digest, present);
    if (previous == Mode::Legacy) {
      if (!verifiedWrite(store, activationKey, expected, sizeof expected)) return false;
    } else if (memcmp(record, expected, sizeof record)) return false;

    if (previous != Mode::Active) {
      Result r = run(store, seat);
      if (r != Result::Migrated && r != Result::AlreadyMigrated) return false;
      // A prepared marker can only contain an absent or pristine chief record:
      // no player action is published until the Active marker is verified.
      uint8_t chief[chieftain::recordSize]; size_t n = 0;
      Read read = store.read(chieftain::key, chief, sizeof chief, n);
      chieftain::State state;
      if (read == Read::Error || (read == Read::Found &&
          (!chieftain::decode(chief, n, seat, origin, state) ||
           state.busy() || state.practice || state.mentoring))) return false;
      if (!training.open(seat, true, mono, utc, true)) return false;
      encodeActivation(expected, Mode::Active, seat, origin, digest, present);
      if (!verifiedWrite(store, activationKey, expected, sizeof expected)) return false;
    } else if (!training.open(seat, true, mono, utc)) return false;
    mode_ = Mode::Active;
    return true;
  }
};

// Separate monotonic elapsed from UTC. Only an actual SNTP notification
// permits an anchor; discontinuities invalidate it until a fresh stable sample.
class Clock {
  uint64_t lastMono = 0, lastWall = 0, stableSince = 0;
  bool seen = false, stable = false;
public:
  uint64_t sample(uint64_t mono, uint64_t wall, bool synchronized) {
    if (!synchronized || wall < 1700000000ULL || wall > 4102444800ULL) {
      seen = stable = false;
      return 0;
    }
    if (!seen || mono < lastMono || wall < lastWall ||
        (wall - lastWall > mono - lastMono + 2) ||
        (mono - lastMono > wall - lastWall + 2)) {
      seen = true; stable = false; stableSince = mono;
    } else if (mono - stableSince >= 2) stable = true;
    lastMono = mono; lastWall = wall;
    return stable ? wall : 0;
  }
};

constexpr uint32_t trainingSeconds = 5 * 60, mentoringSeconds = 10 * 60;
inline uint32_t duration(const chieftain::State &s, bool mentoring) {
  return chieftain::practiceDuration(mentoring ? mentoringSeconds : trainingSeconds,
      s.leaderPractice(), mentoring ? s.mentoring : 0);
}
constexpr uint32_t checkpointSeconds = 15;
inline uint32_t remaining(const chieftain::State &s, uint64_t elapsed) {
  return elapsed >= s.remaining ? 0 : s.remaining - uint32_t(elapsed);
}
inline unsigned progress(const chieftain::State &s, uint32_t left) {
  return s.duration && left <= s.duration ? unsigned(uint64_t(s.duration - left) * 100 / s.duration) : 0;
}
inline bool checkpointDue(uint32_t left, uint64_t elapsed, bool trustChanged) {
  return !left || elapsed >= checkpointSeconds || trustChanged;
}
} // namespace chief_activation
