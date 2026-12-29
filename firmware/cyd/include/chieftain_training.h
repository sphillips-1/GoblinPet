#pragma once
// Host-testable training/persistence core. The live activation controller
// gates access on a committed archive and safe legacy handoff.
#include "save_migration.h"
#include "chieftain_combat.h"
#include "inner_circle.h"

namespace chieftain {
using save_migration::Store;
using save_migration::Read;
constexpr const char *key = "chief1";
constexpr size_t legacyRecordSize = 40, mentoringRecordSize = 48, combatRecordSize = 72, recordSize = 80;
constexpr uint16_t version = 4;

enum class Activity : uint8_t { Idle, Training, Mentoring, Duel, Warleading, DuelRecovery, WarRecovery };
enum class Outcome { Rejected, Unchanged, Saved, Completed, StorageError };
struct State {
  uint64_t practice = 0; // Earned since migration, not inferred legacy levels.
  // The immutable archive is the cohort: every present follower participates.
  // Each earns this same count; absent/missing slots never receive credit.
  uint64_t mentoring = 0;
  uint64_t duelCredit = 0, warCredit = 0;
  Combat combat{};
  CombatResult lastResult = CombatResult::None;
  inner_circle::Roster circle{};
  uint64_t leaderPractice() const {
    return sumPractice(sumPractice(practice, mentoring), combatPractice(duelCredit, warCredit));
  }
  uint64_t cohortPractice() const { return sumPractice(mentoring, warCredit / 4); }
  bool pristine() const {
    return !busy() && circle.pristine() && !practice && !mentoring && !duelCredit && !warCredit &&
      lastResult == CombatResult::None;
  }
  bool busy() const { return activity != Activity::Idle; }
  bool mentoringBusy() const { return activity == Activity::Mentoring; }
  bool battling() const { return activity == Activity::Duel || activity == Activity::Warleading; }
  bool recovering() const { return activity == Activity::DuelRecovery || activity == Activity::WarRecovery; }
  bool groupBusy() const {
    return mentoringBusy() || activity == Activity::Warleading || activity == Activity::WarRecovery;
  }
  bool combatBusy() const { return battling() || recovering(); }
  uint64_t anchor = 0;   // Trusted UTC seconds at the last durable checkpoint, or 0.
  uint32_t duration = 0, remaining = 0;
  Activity activity = Activity::Idle;
  unsigned progress() const {
    return busy() && duration
      ? unsigned(uint64_t(duration - remaining) * 100 / duration) : 0;
  }
};
inline uint64_t get64(const uint8_t *p) {
  return uint64_t(save_migration::get32(p)) | uint64_t(save_migration::get32(p + 4)) << 32;
}
inline void put64(uint8_t *p, uint64_t v) {
  save_migration::put32(p, uint32_t(v));
  save_migration::put32(p + 4, uint32_t(v >> 32));
}
inline void encode(const State &s, uint8_t seat, uint32_t origin, uint8_t *p) {
  using namespace save_migration;
  memcpy(p, "GVC4", 4); put16(p + 4, version); p[6] = seat; p[7] = uint8_t(s.activity);
  put32(p + 8, origin); put64(p + 12, s.practice);
  put32(p + 20, s.duration); put32(p + 24, s.remaining); put64(p + 28, s.anchor);
  put64(p + 36, s.mentoring);
  put64(p + 44, s.duelCredit); put64(p + 52, s.warCredit);
  put16(p + 60, s.combat.player); put16(p + 62, s.combat.enemy);
  p[64] = s.combat.skulls; p[65] = s.combat.die; p[66] = uint8_t(s.lastResult); p[67] = 0;
  for (unsigned i = 0; i < 4; ++i) p[68 + i] = uint8_t(s.circle.roles[i]);
  for (unsigned i = 0; i < 3; ++i) p[72 + i] = s.circle.followers[i];
  p[75] = 0;
  seal(p, recordSize);
}
inline bool decode(const uint8_t *p, size_t n, uint8_t seat, uint32_t origin, State &s) {
  using namespace save_migration;
  const bool old = n == legacyRecordSize && !memcmp(p, "GVC1", 4) && get16(p + 4) == 1;
  const bool v2 = n == mentoringRecordSize && !memcmp(p, "GVC2", 4) && get16(p + 4) == 2;
  const bool v3 = n == combatRecordSize && !memcmp(p, "GVC3", 4) && get16(p + 4) == 3;
  const bool current = n == recordSize && !memcmp(p, "GVC4", 4) && get16(p + 4) == version;
  if ((!old && !v2 && !v3 && !current) || p[6] != seat ||
      p[7] > uint8_t(old ? Activity::Training : v2 ? Activity::Mentoring : Activity::WarRecovery) ||
      get32(p + 8) != origin || !sealed(p, n)) return false;
  State next;
  next.activity = Activity(p[7]); next.practice = get64(p + 12);
  if (v2 || v3 || current) next.mentoring = get64(p + 36);
  if (v3 || current) {
    next.duelCredit = get64(p + 44); next.warCredit = get64(p + 52);
    next.combat = {get16(p + 60), get16(p + 62), p[64], p[65]};
    if (p[66] > uint8_t(CombatResult::WarLost) || p[67]) return false;
    next.lastResult = CombatResult(p[66]);
  }
  if (current) {
    for (unsigned i = 0; i < 4; ++i) next.circle.roles[i] = inner_circle::Archetype(p[68 + i]);
    for (unsigned i = 0; i < 3; ++i) next.circle.followers[i] = p[72 + i];
    if (p[75] || !next.circle.valid()) return false;
  }
  next.duration = get32(p + 20); next.remaining = get32(p + 24); next.anchor = get64(p + 28);
  if (next.activity == Activity::Idle ? (next.duration || next.remaining || next.anchor)
      : (!next.duration || !next.remaining || next.remaining > next.duration)) return false;
  if (next.combatBusy()) {
    if (!next.combat.valid()) return false;
    if (next.battling() && next.lastResult != CombatResult::None) return false;
    if (next.recovering() && (next.combat.won() || next.lastResult !=
        (next.groupBusy() ? CombatResult::WarLost : CombatResult::DuelLost))) return false;
  } else if (!next.combat.empty()) return false;
  if ((next.lastResult == CombatResult::DuelWon || next.lastResult == CombatResult::DuelLost)
      && !next.duelCredit) return false;
  if ((next.lastResult == CombatResult::WarWon || next.lastResult == CombatResult::WarLost)
      && !next.warCredit) return false;
  s = next;
  return true;
}
inline void idle(State &s) {
  s.activity = Activity::Idle;
  s.duration = s.remaining = 0;
  s.anchor = 0;
  s.combat = Combat{};
}
inline bool advance(State &s, uint64_t elapsed) {
  if (!s.busy()) return false;
  if (elapsed < s.remaining) {
    s.remaining -= uint32_t(elapsed);
    return false;
  }
  elapsed -= s.remaining;
  if (s.battling()) {
    const bool group = s.groupBusy(), won = s.combat.won();
    uint64_t &credit = group ? s.warCredit : s.duelCredit;
    credit = sumPractice(credit, combatReward(s.combat));
    s.lastResult = group ? (won ? CombatResult::WarWon : CombatResult::WarLost)
                         : (won ? CombatResult::DuelWon : CombatResult::DuelLost);
    if (!won) {
      s.activity = group ? Activity::WarRecovery : Activity::DuelRecovery;
      s.duration = s.remaining = recoverySeconds(group);
      // The same elapsed interval may cover both fight and recovery. No
      // further reward after this phase; no additional fight can auto-start.
      if (elapsed < s.remaining) {
        s.remaining -= uint32_t(elapsed);
        return true;
      }
    }
  } else if (!s.recovering()) {
    uint64_t &earned = s.mentoringBusy() ? s.mentoring : s.practice;
    if (earned != UINT64_MAX) ++earned;
  }
  idle(s);
  return true;
}

// Reuse the approved migration verifier, but make every write impossible.
// Only AlreadyMigrated (committed journal, original banks, backups and
// destination all matching) allows this milestone to initialize.
class ReadOnly final : public Store {
  Store &source;
public:
  explicit ReadOnly(Store &s) : source(s) {}
  Read read(const char *k, uint8_t *p, size_t cap, size_t &n) override {
    return source.read(k, p, cap, n);
  }
  bool write(const char *, const uint8_t *, size_t) override { return false; }
};

// Single writer on the game loop. mono is an extended monotonic second count
// in this boot; utc is supplied only after the clock is trustworthy (0 otherwise).
// The caller checkpoints at bounded intervals, before sleep/OTA, and at completion.
// Only a successful atomic checkpoint publishes progress to the caller.
class Session {
  Store &storage;
  State state{};
  uint64_t observed = 0;
  uint8_t seat = 0;
  uint32_t origin = 0;
  bool ready_ = false;
  bool followers[tribe::slots] = {};
  unsigned followerCount_ = 0;
  uint64_t pendingAnchor = 0, bootMono = 0;

  Outcome persist(const State &next, uint64_t mono, bool completed = false) {
    uint8_t old[recordSize], candidate[recordSize];
    encode(state, seat, origin, old); encode(next, seat, origin, candidate);
    const bool changed = memcmp(old, candidate, recordSize) != 0;
    if (changed &&
        !save_migration::verifiedWrite(storage, key, candidate, recordSize)) {
      // A failed read-back can mean the write succeeded. Never retry using
      // stale in-memory data; reopen from durable storage instead.
      ready_ = false;
      return Outcome::StorageError;
    }
    state = next;
    observed = mono;
    return completed ? Outcome::Completed : changed ? Outcome::Saved : Outcome::Unchanged;
  }
  static uint64_t anchorFor(uint64_t previous, uint64_t now) {
    return now && now >= previous ? now : 0;
  }
public:
  explicit Session(Store &s) : storage(s) {}
  Session(const Session &) = delete;
  Session &operator=(const Session &) = delete;
  bool ready() const { return ready_; }
  const State &current() const { return state; }
  unsigned followerCount() const { return ready_ ? followerCount_ : 0; }
  bool presentFollower(int slot) const {
    return ready_ && slot >= 0 && slot < tribe::slots && followers[slot];
  }
  uint64_t followerPractice(int slot) const {
    return presentFollower(slot) ? state.cohortPractice() : 0;
  }
  // Slot zero is the chief; follower slots are one-based (same as camp care).
  bool occupied(int slot) const {
    return ready_ && (slot == 0 ? state.busy() :
      state.groupBusy() && slot > 0 && presentFollower(slot - 1));
  }

  // The activation caller must
  // establish that legacy danger/other activity handoff is safe. Non-home
  // archived phases are not resolved or silently canceled by this milestone.
  // allowInitialize is only for the explicitly verified prepared activation.
  // A normal boot must not turn a missing progressed record into a fresh chief.
  bool open(uint8_t deviceSeat, bool handoffReady, uint64_t mono, uint64_t utc = 0,
            bool allowInitialize = false) {
    using namespace save_migration;
    ready_ = false;
    pendingAnchor = 0; bootMono = mono;
    if (!handoffReady || (deviceSeat != 1 && deviceSeat != 2)) return false;
    ReadOnly readonly(storage);
    if (run(readonly, deviceSeat) != Result::AlreadyMigrated) return false;
    uint8_t archive[envelopeSize]; size_t n = 0;
    if (storage.read(destinationKey, archive, sizeof archive, n) != Read::Found ||
        !validEnvelope(archive, n, deviceSeat) || archive[17] != tribe::Home) return false;
    seat = deviceSeat; origin = get32(archive + envelopeSize - 4);
    followerCount_ = 0;
    for (int i = 0; i < tribe::slots; ++i) {
      const uint8_t id = archive[16 + 6 + i];
      followers[i] = id && !(id & tribe::lost);
      followerCount_ += followers[i];
    }
    uint8_t data[recordSize];
    Read r = storage.read(key, data, sizeof data, n);
    if (r == Read::Error) return false;
    if (r == Read::Missing) {
      if (!allowInitialize) return false;
      state = State{};
      encode(state, seat, origin, data);
      if (!verifiedWrite(storage, key, data, sizeof data)) return false;
    } else {
      if (!decode(data, n, seat, origin, state) ||
          (!followerCount_ && (state.mentoring || state.warCredit || state.groupBusy()))) return false;
      for (auto slot : state.circle.followers)
        if (slot != inner_circle::vacant && (!followers[slot] ||
            state.cohortPractice() < inner_circle::appointmentPractice)) return false;
      if (n != recordSize) {
        // Replace the old record atomically, retaining an in-flight timer and
        // its earned count. Interrupted upgrades reopen either valid version.
        encode(state, seat, origin, data);
        if (!verifiedWrite(storage, key, data, sizeof data)) return false;
      }
    }
    observed = mono;
    ready_ = true;
    if (state.activity == Activity::Idle) return true;

    State next = state;
    // Never infer offline elapsed from a missing or backward clock. When
    // synchronization is unavailable, retain the durable remaining duration.
    uint64_t elapsed = utc && next.anchor && utc >= next.anchor ? utc - next.anchor : 0;
    if (!utc) pendingAnchor = next.anchor;
    next.anchor = utc ? anchorFor(next.anchor, utc) : next.anchor;
    bool completed = advance(next, elapsed);
    return persist(next, mono, completed) != Outcome::StorageError;
  }

  // The owner-approved threshold counts earned cohort practice from GVC3,
  // including quarter-credit war rewards. Legacy class IDs confer no credit.
  bool eligible(int slot) const {
    if (!presentFollower(slot) || state.cohortPractice() < inner_circle::appointmentPractice) return false;
    for (auto assigned : state.circle.followers) if (assigned == slot) return false;
    return true;
  }

  Outcome chooseChief(inner_circle::Archetype role, bool confirmed) {
    if (!ready_ || !confirmed || state.busy() ||
        state.circle.roles[0] != inner_circle::Archetype::Unchosen ||
        !inner_circle::validArchetype(role)) return Outcome::Rejected;
    State next = state;
    next.circle.roles[0] = role;
    return persist(next, observed);
  }

  Outcome appoint(unsigned position, int slot, inner_circle::Archetype role, bool confirmed) {
    if (!ready_ || !confirmed || state.busy() || position < 1 || position > 3 ||
        state.circle.followers[position - 1] != inner_circle::vacant || !eligible(slot) ||
        state.circle.roles[0] == inner_circle::Archetype::Unchosen ||
        !inner_circle::validArchetype(role)) return Outcome::Rejected;
    State next = state;
    next.circle.followers[position - 1] = uint8_t(slot);
    next.circle.roles[position] = role;
    if (!next.circle.valid()) return Outcome::Rejected;
    return persist(next, observed);
  }

  Outcome start(uint32_t duration, bool available, uint64_t mono, uint64_t utc = 0,
                Activity activity = Activity::Training) {
    if (!ready_ || !available || state.busy() || !duration || mono < observed ||
        (activity != Activity::Training && activity != Activity::Mentoring) ||
        (activity == Activity::Mentoring && !followerCount_))
      return Outcome::Rejected;
    State next = state;
    pendingAnchor = 0;
    next.activity = activity;
    next.lastResult = CombatResult::None;
    next.duration = next.remaining = duration;
    next.anchor = utc;
    return persist(next, mono);
  }
  Outcome startCombat(bool group, unsigned skulls, uint8_t die, bool available,
                      uint64_t mono, uint64_t utc = 0) {
    if (!ready_ || !available || state.busy() || mono < observed ||
        !skullChoice(skulls) || die < 1 || die > 6 || (group && !followerCount_))
      return Outcome::Rejected;
    State next = state;
    pendingAnchor = 0;
    next.activity = group ? Activity::Warleading : Activity::Duel;
    next.combat = rollCombat(group, skulls, die, state.leaderPractice(),
                            state.cohortPractice(), followerCount_);
    next.lastResult = CombatResult::None;
    next.duration = next.remaining = fightSeconds(group, skulls);
    next.anchor = utc;
    return persist(next, mono);
  }
  Outcome checkpoint(uint64_t mono, uint64_t utc = 0) {
    if (!ready_ || !state.busy() || mono < observed) return Outcome::Rejected;
    State next = state;
    next.anchor = anchorFor(next.anchor, utc);
    bool completed = advance(next, mono - observed);
    if (!next.busy()) pendingAnchor = 0;
    return persist(next, mono, completed);
  }
  // A trusted clock may arrive after boot. Credit the interval before this
  // boot once, excluding runtime already measured by the monotonic clock.
  Outcome synchronize(uint64_t mono, uint64_t utc) {
    if (!ready_ || !state.busy() || !pendingAnchor || !utc ||
        mono < observed || mono < bootMono) return Outcome::Rejected;
    State next = state;
    uint64_t bootElapsed = mono - bootMono;
    uint64_t offline = utc >= pendingAnchor && utc - pendingAnchor >= bootElapsed
      ? utc - pendingAnchor - bootElapsed : 0;
    next.anchor = utc >= pendingAnchor ? utc : 0;
    bool completed = advance(next, sumPractice(mono - observed, offline));
    pendingAnchor = 0;
    return persist(next, mono, completed);
  }
  Outcome cancel(uint64_t mono) {
    if (!ready_ || !state.busy() || state.combatBusy() || mono < observed) return Outcome::Rejected;
    State next = state;
    // Completion wins at or after the deadline; incomplete cancellation is unrewarded.
    bool completed = advance(next, mono - observed);
    idle(next);
    pendingAnchor = 0;
    return persist(next, mono, completed);
  }
};
} // namespace chieftain
