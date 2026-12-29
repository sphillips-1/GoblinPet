#pragma once
// Epic 1 milestone 1: host-testable training/persistence core.
// Not called by the live firmware until the migration/clock/UI handoff is ready.
#include "save_migration.h"

namespace chieftain {
using save_migration::Store;
using save_migration::Read;
constexpr const char *key = "chief1";
constexpr size_t recordSize = 40;
constexpr uint16_t version = 1;

enum class Activity : uint8_t { Idle, Training };
enum class Outcome { Rejected, Unchanged, Saved, Completed, StorageError };
struct State {
  uint64_t practice = 0; // Earned since migration, not inferred legacy levels.
  uint64_t anchor = 0;   // Trusted UTC seconds at the last durable checkpoint, or 0.
  uint32_t duration = 0, remaining = 0;
  Activity activity = Activity::Idle;
  unsigned progress() const {
    return activity == Activity::Training && duration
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
  memcpy(p, "GVC1", 4); put16(p + 4, version); p[6] = seat; p[7] = uint8_t(s.activity);
  put32(p + 8, origin); put64(p + 12, s.practice);
  put32(p + 20, s.duration); put32(p + 24, s.remaining); put64(p + 28, s.anchor);
  seal(p, recordSize);
}
inline bool decode(const uint8_t *p, size_t n, uint8_t seat, uint32_t origin, State &s) {
  using namespace save_migration;
  if (n != recordSize || memcmp(p, "GVC1", 4) || get16(p + 4) != version ||
      p[6] != seat || p[7] > uint8_t(Activity::Training) ||
      get32(p + 8) != origin || !sealed(p, n)) return false;
  State next;
  next.activity = Activity(p[7]); next.practice = get64(p + 12);
  next.duration = get32(p + 20); next.remaining = get32(p + 24); next.anchor = get64(p + 28);
  if (next.activity == Activity::Idle ? (next.duration || next.remaining || next.anchor)
      : (!next.duration || !next.remaining || next.remaining > next.duration)) return false;
  s = next;
  return true;
}
inline void idle(State &s) {
  s.activity = Activity::Idle;
  s.duration = s.remaining = 0;
  s.anchor = 0;
}
inline bool advance(State &s, uint64_t elapsed) {
  if (s.activity != Activity::Training) return false;
  if (elapsed < s.remaining) {
    s.remaining -= uint32_t(elapsed);
    return false;
  }
  // Saturate rather than wrap even after an impractically large lifetime.
  if (s.practice != UINT64_MAX) ++s.practice;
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
  uint32_t remainingAt(uint64_t mono) const {
    if (state.activity != Activity::Training || mono < observed) return 0;
    uint64_t elapsed = mono - observed;
    return elapsed >= state.remaining ? 0 : state.remaining - uint32_t(elapsed);
  }

  // Explicit host-only activation simulation. A future live caller must
  // establish that legacy danger/other activity handoff is safe. Non-home
  // archived phases are not resolved or silently canceled by this milestone.
  // allowInitialize is only for the explicitly verified first activation.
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
    uint8_t data[recordSize];
    Read r = storage.read(key, data, sizeof data, n);
    if (r == Read::Error) return false;
    if (r == Read::Missing) {
      if (!allowInitialize) return false;
      state = State{};
      encode(state, seat, origin, data);
      if (!verifiedWrite(storage, key, data, sizeof data)) return false;
    } else if (!decode(data, n, seat, origin, state)) return false;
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

  Outcome start(uint32_t duration, bool available, uint64_t mono, uint64_t utc = 0) {
    if (!ready_ || !available || state.activity != Activity::Idle || !duration || mono < observed)
      return Outcome::Rejected;
    State next = state;
    pendingAnchor = 0;
    next.activity = Activity::Training;
    next.duration = next.remaining = duration;
    next.anchor = utc;
    return persist(next, mono);
  }
  Outcome checkpoint(uint64_t mono, uint64_t utc = 0) {
    if (!ready_ || state.activity != Activity::Training || mono < observed) return Outcome::Rejected;
    State next = state;
    next.anchor = anchorFor(next.anchor, utc);
    bool completed = advance(next, mono - observed);
    if (completed) pendingAnchor = 0;
    return persist(next, mono, completed);
  }
  // First trusted SNTP response after an offline boot. Subtract all elapsed
  // time in this boot before crediting the powered-off interval.
  Outcome synchronize(uint64_t mono, uint64_t utc) {
    if (!ready_ || state.activity != Activity::Training || !pendingAnchor || !utc || mono < observed || mono < bootMono)
      return Outcome::Rejected;
    State next = state;
    uint64_t bootElapsed = mono - bootMono;
    uint64_t offline = utc >= pendingAnchor && utc - pendingAnchor >= bootElapsed
      ? utc - pendingAnchor - bootElapsed : 0;
    next.anchor = utc >= pendingAnchor ? utc : 0;
    bool completed = advance(next, mono - observed);
    if (!completed) completed = advance(next, offline);
    pendingAnchor = 0;
    return persist(next, mono, completed);
  }
  Outcome cancel(uint64_t mono) {
    if (!ready_ || state.activity != Activity::Training || mono < observed) return Outcome::Rejected;
    State next = state;
    // Completion wins at or after the deadline; incomplete cancellation is unrewarded.
    bool completed = advance(next, mono - observed);
    idle(next);
    pendingAnchor = 0;
    return persist(next, mono, completed);
  }
};
} // namespace chieftain
