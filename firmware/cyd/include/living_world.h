#pragma once
#include <stdint.h>

namespace living_world {
// A single standing patrol shares the tribe's Readiness. These are integer
// seconds of actual patrol time; powered-off time never generates Readiness.
constexpr uint8_t noPatrol = 0xff;
constexpr uint8_t maxReadiness = 100;
constexpr uint8_t secondsPerReadiness = 60;
constexpr uint64_t secondsPerPatrolTier = 1800;
struct State {
  uint64_t patrolSeconds[4]{};
  uint8_t leader = noPatrol;
  uint8_t readiness = 0;
  uint8_t remainder = 0;
};
// Permanent mastery applies to the leader who earned it.
inline unsigned patrolBonus(const State &s,unsigned leader) {
  if (leader>=4) return 0;
  const uint64_t tiers=s.patrolSeconds[leader]/secondsPerPatrolTier;
  return tiers>=3 ? 3 : unsigned(tiers);
}

inline bool valid(const State &s) {
  return (s.leader == noPatrol || s.leader < 4) &&
         s.readiness <= maxReadiness && s.remainder < secondsPerReadiness &&
         (s.readiness < maxReadiness || !s.remainder);
}
inline bool pristine(const State &s) {
  if (s.leader != noPatrol || s.readiness || s.remainder) return false;
  for (auto n : s.patrolSeconds) if (n) return false;
  return true;
}
inline uint64_t saturatingAdd(uint64_t a, uint64_t b) {
  return UINT64_MAX - a < b ? UINT64_MAX : a + b;
}
// The caller checks leader availability and event/tribal-battle locks.
inline bool assign(State &s, unsigned leader) {
  if (!valid(s) || leader >= 4 || s.leader != noPatrol) return false;
  s.leader = uint8_t(leader);
  return true;
}
inline bool recall(State &s) {
  if (!valid(s) || s.leader == noPatrol) return false;
  s.leader = noPatrol;
  return true;
}
inline void advance(State &s, uint64_t seconds, bool suspended) {
  if (!valid(s) || suspended || s.leader == noPatrol) return;
  s.patrolSeconds[s.leader] = saturatingAdd(s.patrolSeconds[s.leader], seconds);
  if (s.readiness == maxReadiness) return;
  // Divide first to avoid overflow even for a very large elapsed interval.
  uint64_t points = seconds / secondsPerReadiness;
  unsigned fraction = unsigned(seconds % secondsPerReadiness) + s.remainder;
  points += fraction / secondsPerReadiness;
  if (points >= unsigned(maxReadiness - s.readiness)) {
    s.readiness = maxReadiness;
    s.remainder = 0;
  } else {
    s.readiness += uint8_t(points);
    s.remainder = uint8_t(fraction % secondsPerReadiness);
  }
}
// Call only when committing a hostile encounter's frozen outcome.
inline uint8_t consumeForHostile(State &s) {
  if (!valid(s)) return 0;
  uint8_t benefit = s.readiness;
  s.readiness = s.remainder = 0;
  return benefit;
}
}
