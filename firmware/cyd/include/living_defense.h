#pragma once
#include "living_legendary.h"
#include "living_world.h"

namespace living_defense {
// A snapshot is owned by the caller's versioned save. Serialize fields
// explicitly, never the C++ object representation. Slot bits are stable
// Inner Circle positions (0..3), never the current on-screen roster order.
constexpr uint8_t slots = 4;
constexpr uint8_t allSlots = 0x0f;
constexpr uint8_t noPatrol = living_world::noPatrol;

enum class Phase : uint8_t { Idle, Intercept, Camp, InterceptWon, CampWon, CampLost };

struct State {
  Phase phase = Phase::Idle;
  living_legendary::EnemyId enemy = living_legendary::EnemyId::None;
  uint16_t enemyPower = 0;
  uint16_t power[slots]{}; // Frozen once per joining slot.
  uint8_t patrol = noPatrol;
  uint8_t readiness = 0, die = 0;
  uint8_t participants = 0, fallen = 0;
};

inline uint8_t slotBit(unsigned slot) { return slot < slots ? uint8_t(1u << slot) : 0; }
inline uint8_t active(const State &s) { return uint8_t(s.participants & ~s.fallen); }
inline uint32_t activePower(const State &s) {
  uint32_t total = 0;
  for (unsigned i=0; i<slots; ++i) if (active(s) & slotBit(i)) total += s.power[i];
  return total;
}
// Readiness adds up to ten points, with no penalty at zero. Patrol receives
// a small interception bonus. The single saved die is reused in both phases.
inline bool interceptionWon(const State &s) {
  return s.patrol < slots &&
    uint32_t(s.power[s.patrol]) + s.die + s.readiness / 10u + 2u >= s.enemyPower;
}
inline bool campWon(const State &s) {
  return active(s) && activePower(s) + s.die + s.readiness / 10u >= s.enemyPower;
}
inline bool valid(const State &s) {
  if (s.phase == Phase::Idle) {
    if (s.enemy != living_legendary::EnemyId::None || s.enemyPower ||
        s.patrol != noPatrol || s.readiness || s.die || s.participants || s.fallen) return false;
    for (auto p : s.power) if (p) return false;
    return true;
  }
  const uint16_t fixed = living_legendary::fixedPower(s.enemy);
  if (!fixed || s.enemyPower != fixed || s.readiness > living_world::maxReadiness ||
      s.die < 1 || s.die > 6 || (s.patrol != noPatrol && s.patrol >= slots) ||
      (s.participants & ~allSlots) || (s.fallen & ~s.participants)) return false;
  for (unsigned i=0; i<slots; ++i)
    if (bool(s.power[i]) != bool(s.participants & slotBit(i))) return false;
  if (s.patrol != noPatrol && !(s.participants & slotBit(s.patrol))) return false;
  switch (s.phase) {
    case Phase::Intercept:
      return s.patrol < slots && s.participants == slotBit(s.patrol) && !s.fallen;
    case Phase::InterceptWon:
      return s.patrol < slots && s.participants == slotBit(s.patrol) && !s.fallen && interceptionWon(s);
    case Phase::Camp:
    case Phase::CampWon:
    case Phase::CampLost: {
      const uint8_t patrolBit = slotBit(s.patrol);
      // An intercepted patrol that fell cannot rejoin this encounter.
      if (s.fallen != (s.phase == Phase::CampLost ? s.participants : patrolBit) &&
          s.phase != Phase::CampLost) return false;
      if (patrolBit && (interceptionWon(s) || !(s.fallen & patrolBit))) return false;
      if (s.phase == Phase::Camp) return active(s) != 0;
      if (s.phase == Phase::CampWon) return campWon(s);
      // On a camp loss every remaining defender has fallen. Determine the
      // outcome with the pre-loss camp power, excluding the failed patrol.
      uint32_t total = 0;
      uint8_t campMask = uint8_t(s.participants & ~patrolBit);
      for (unsigned i=0; i<slots; ++i) if (campMask & slotBit(i)) total += s.power[i];
      return s.fallen == s.participants &&
        (!campMask || total + s.die + s.readiness / 10u < s.enemyPower);
    }
    default: return false;
  }
}

namespace detail {
// Validate all new arrivals before mutating the snapshot.
inline bool join(State &s, uint8_t ready, const uint16_t (&power)[slots]) {
  if (ready & ~allSlots) return false;
  const uint8_t arrivals = uint8_t(ready & ~s.participants);
  for (unsigned i=0; i<slots; ++i) if ((arrivals & slotBit(i)) && !power[i]) return false;
  for (unsigned i=0; i<slots; ++i) if (arrivals & slotBit(i)) {
    s.power[i] = power[i];
    s.participants |= slotBit(i);
  }
  return true;
}
} // namespace detail

// ready describes healthy, idle warbands. If patrol is assigned it alone
// intercepts first. Otherwise all ready warbands enter camp immediately.
// The caller consumes Readiness and commits this snapshot atomically. A
// no-defender camp resolves immediately as a loss.
inline bool begin(State &s, living_legendary::EnemyId enemy, unsigned readiness,
                  unsigned die, uint8_t patrol, uint8_t ready,
                  const uint16_t (&power)[slots]) {
  const uint16_t fixed = living_legendary::fixedPower(enemy);
  if (!valid(s) || s.phase != Phase::Idle || !fixed ||
      readiness > living_world::maxReadiness || die < 1 || die > 6 ||
      (ready & ~allSlots) || (patrol != noPatrol && (patrol >= slots || !(ready & slotBit(patrol)))))
    return false;
  State next;
  next.enemy = enemy;
  next.enemyPower = fixed;
  next.readiness = uint8_t(readiness);
  next.die = uint8_t(die);
  next.patrol = patrol;
  next.phase = patrol == noPatrol ? Phase::Camp : Phase::Intercept;
  const uint8_t joining = patrol == noPatrol ? ready : slotBit(patrol);
  if (!detail::join(next, joining, power)) return false;
  if (next.phase == Phase::Camp && !next.participants) next.phase = Phase::CampLost;
  if (!valid(next)) return false;
  s = next;
  return true;
}

// While camp defense is active, call after normal work/recovery completes.
// Existing participants and fallen patrols cannot join twice. No operation
// cancels or changes an existing job; readiness is supplied by the runtime.
inline bool joinReady(State &s, uint8_t ready, const uint16_t (&power)[slots]) {
  if (!valid(s) || s.phase != Phase::Camp) return false;
  return detail::join(s, ready, power);
}

// Call at each phase deadline. Process normal jobs due at the same instant
// first, then pass their healthy idle slots in ready. On interception defeat
// the patrol falls and all other ready warbands enter the camp phase. On
// camp resolution, arrivals at the deadline participate before the result.
// The caller persists transitions and handles elapsed time and recovery.
inline bool finishPhase(State &s, uint8_t ready, const uint16_t (&power)[slots]) {
  if (!valid(s) || (s.phase != Phase::Intercept && s.phase != Phase::Camp) ||
      (ready & ~allSlots)) return false;
  State next = s;
  if (next.phase == Phase::Intercept) {
    if (interceptionWon(next)) next.phase = Phase::InterceptWon;
    else {
      next.fallen |= slotBit(next.patrol);
      next.phase = Phase::Camp;
      if (!detail::join(next, ready, power)) return false;
      if (!active(next)) next.phase = Phase::CampLost;
    }
  } else {
    if (!detail::join(next, ready, power)) return false;
    if (campWon(next)) next.phase = Phase::CampWon;
    else {
      next.phase = Phase::CampLost;
      next.fallen = next.participants;
    }
  }
  if (!valid(next)) return false;
  s = next;
  return true;
}

inline bool won(const State &s) {
  return valid(s) && (s.phase == Phase::InterceptWon || s.phase == Phase::CampWon);
}
inline bool terminal(const State &s) {
  return valid(s) && (s.phase == Phase::InterceptWon || s.phase == Phase::CampWon ||
                      s.phase == Phase::CampLost);
}
// Only participants earn credit. Interception wins carry a bonus. Award
// these quarter-practice units once, in the same durable transaction as
// consuming the terminal snapshot. Fallen groups recover even on a camp win.
inline uint8_t rewardQuarters(const State &s, unsigned slot) {
  if (!terminal(s) || !(s.participants & slotBit(slot))) return 0;
  if (s.phase == Phase::InterceptWon) return 8;
  return s.phase == Phase::CampWon ? 4 : 1;
}
inline bool needsRecovery(const State &s, unsigned slot) {
  return terminal(s) && (s.fallen & slotBit(slot));
}
} // namespace living_defense
