#pragma once
#include <stdint.h>
#include "living_legendary.h"

namespace living_encounters {
// Persist these values explicitly in the versioned caller-owned save record.
// IDs are permanent catalog IDs. Never reuse a retired ID or trophy bit.
enum class Id : uint16_t {
  None = 0,
  Raiders = 0x101, Beast = 0x102, Marauders = 0x103,
  AshWyrm = 0x181, IronColossus = 0x182, MoonStag = 0x183,
  Visitors = 0x401, Recruits = 0x402, Discovery = 0x403,
  Shrine = 0x404, Storyteller = 0x405, Feast = 0x406
};
enum class Kind : uint8_t { None, Friendly, Hostile };
enum class Phase : uint8_t { Idle, Pending, Welcome, Hostile };
struct Entry {
  Kind kind;
  uint16_t enemyPower;
  uint8_t trophyBit; // zero for non-legendaries
  uint8_t quarters; // practice quarter-units per recipient for friendly events
  bool oneRecipient;
};
// Explicit mapping keeps encounter identity independent of enemy/trophy IDs.
inline living_legendary::EnemyId enemyId(Id id) {
  using E = living_legendary::EnemyId;
  switch (id) {
    case Id::Raiders: return E::Raiders;
    case Id::Beast: return E::Beast;
    case Id::Marauders: return E::Marauders;
    case Id::AshWyrm: return E::AshWyrm;
    case Id::IronColossus: return E::IronColossus;
    case Id::MoonStag: return E::MoonStag;
    default: return E::None;
  }
}
inline Entry lookup(Id id) {
  auto enemy = enemyId(id);
  if (enemy != living_legendary::EnemyId::None) {
    const auto *legend = living_legendary::find(enemy);
    return {Kind::Hostile, living_legendary::fixedPower(enemy),
            uint8_t(legend ? legend->bit : 0), 0, false};
  }
  switch (id) {
    case Id::Visitors: return {Kind::Friendly,0,0,1,true};
    case Id::Recruits: return {Kind::Friendly,0,0,1,false};
    case Id::Discovery: return {Kind::Friendly,0,0,2,true};
    case Id::Shrine: return {Kind::Friendly,0,0,1,false};
    case Id::Storyteller: return {Kind::Friendly,0,0,2,true};
    case Id::Feast: return {Kind::Friendly,0,0,2,false};
    default: return {Kind::None,0,0,0,false};
  }
}
constexpr uint32_t minDelay = 30u * 60u, maxDelay = 120u * 60u;
constexpr uint8_t allTrophies = 7;

struct State {
  uint32_t random = 0; // nonzero xorshift state, initialized once per tribe
  uint32_t delay = 0; // running seconds until due, zero may wait for a display
  uint32_t serial = 0; // increments at generation, never wraps
  Id id = Id::None;
  Phase phase = Phase::Idle;
  uint8_t recipients = 0; // stable leader-position mask, frozen at welcome start
};
inline bool oneBit(uint8_t mask) { return mask && !(mask & (mask - 1)); }
inline bool valid(const State &s) {
  if (!s.random || s.delay > maxDelay || (s.recipients & 0xf0)) return false;
  Entry e = lookup(s.id);
  switch (s.phase) {
    case Phase::Idle:
      return s.id == Id::None && !s.recipients;
    case Phase::Pending:
      return s.serial && !s.delay && !s.recipients && e.kind != Kind::None;
    case Phase::Welcome:
      return s.serial && !s.delay && e.kind == Kind::Friendly && s.recipients &&
             (!e.oneRecipient || oneBit(s.recipients));
    case Phase::Hostile:
      return s.serial && !s.delay && !s.recipients && e.kind == Kind::Hostile;
    default: return false;
  }
}
// Internal deterministic random stream. Bounded draws reject the incomplete
// tail of the nonzero 32-bit xorshift cycle.
inline uint32_t draw(State &s, uint32_t bound) {
  if (!bound || !s.random) return 0;
  uint32_t limit = UINT32_MAX - UINT32_MAX % bound;
  uint32_t x;
  do {
    x = s.random;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    s.random = x;
    --x;
  } while (x >= limit);
  return x % bound;
}
inline uint32_t nextDelay(State &s) { return minDelay + draw(s, maxDelay - minDelay + 1); }
// Seed once using device entropy or an existing per-tribe seed. Persist the
// result before using it. Zero is mapped to a fixed nonzero seed.
inline State initialize(uint32_t seed) {
  State s;
  s.random = seed ? seed : 0x6d2b79f5u;
  s.delay = nextDelay(s);
  return s;
}
inline bool blocksActions(const State &s) { return !valid(s) || s.phase != Phase::Idle; }
// Call only with elapsed *running* seconds. Never pass offline/UTC credit.
// suspended is for exclusive tribal battles; displayBusy defers generation
// after the timer reaches zero. Overshoot is discarded, so events never stack.
// unlocked contains permanent trophy bits. Persist a true result before alerting.
inline bool advance(State &s, uint64_t runningSeconds, bool suspended,
                    bool displayBusy, uint8_t unlocked) {
  if (!valid(s) || (unlocked & ~allTrophies) || suspended || s.phase != Phase::Idle)
    return false;
  if (runningSeconds < s.delay) {
    s.delay -= uint32_t(runningSeconds);
    return false;
  }
  s.delay = 0;
  if (displayBusy || s.serial == UINT32_MAX) return false;
  if (draw(s, 100) < 60) {
    // One in twelve hostile rolls uses the unlocked legendary pool.
    if (unlocked && draw(s, 12) == 0) {
      Id pool[3]; unsigned n = 0;
      if (unlocked & 1) pool[n++] = Id::AshWyrm;
      if (unlocked & 2) pool[n++] = Id::IronColossus;
      if (unlocked & 4) pool[n++] = Id::MoonStag;
      s.id = pool[draw(s, n)];
    } else {
      const Id pool[] = {Id::Raiders, Id::Beast, Id::Marauders};
      s.id = pool[draw(s, 3)];
    }
  } else {
    const Id pool[] = {Id::Visitors, Id::Recruits, Id::Discovery,
                       Id::Shrine, Id::Storyteller, Id::Feast};
    s.id = pool[draw(s, 6)];
  }
  ++s.serial;
  s.phase = Phase::Pending;
  return true;
}
// Acknowledgment freezes the welcome recipients. present is the mask of
// appointed leaders, including busy leaders whose jobs continue unchanged.
// For hostile events the combat subsystem owns its frozen fight snapshot.
inline bool acknowledge(State &s, uint32_t serial, uint8_t present, bool displayBusy) {
  if (!valid(s) || s.phase != Phase::Pending || s.serial != serial ||
      displayBusy || !present || (present & 0xf0)) return false;
  Entry e = lookup(s.id);
  if (e.kind == Kind::Hostile) {
    s.phase = Phase::Hostile;
  } else {
    s.recipients = present;
    if (e.oneRecipient) {
      uint8_t bits[4]; unsigned n = 0;
      for (unsigned i = 0; i < 4; ++i)
        if (present & (1u << i)) bits[n++] = uint8_t(1u << i);
      s.recipients = bits[draw(s, n)];
    }
    s.phase = Phase::Welcome;
  }
  return true;
}
struct Award {
  Id id = Id::None;
  uint32_t serial = 0;
  uint8_t recipients = 0;
  uint8_t quarters = 0;
};
// Commit the returned award to each indicated leader's practice together with
// this state in ONE verified save transaction. On failure discard both copies.
// No Readiness is consumed. Repeated/stale calls return an empty award.
inline Award finishFriendly(State &s, uint32_t serial) {
  Award award;
  if (!valid(s) || s.phase != Phase::Welcome || s.serial != serial) return award;
  award.id = s.id; award.serial = s.serial;
  award.recipients = s.recipients; award.quarters = lookup(s.id).quarters;
  s.id = Id::None; s.phase = Phase::Idle; s.recipients = 0;
  s.delay = nextDelay(s);
  return award;
}
// The hostile combat owner commits its result, participant rewards, Readiness
// consumption and this transition together. No separate award is generated.
inline bool finishHostile(State &s, uint32_t serial) {
  if (!valid(s) || s.phase != Phase::Hostile || s.serial != serial) return false;
  s.id = Id::None; s.phase = Phase::Idle; s.delay = nextDelay(s);
  return true;
}
} // namespace living_encounters
