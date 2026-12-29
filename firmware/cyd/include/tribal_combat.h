#pragma once
#include <stdint.h>

namespace tribal_combat {
// The caller reserves all four warbands and commits this state and the
// returned credits in the same transaction. Timers use the session's clock.
enum class Phase : uint8_t { Idle, Fighting, Recovering };
enum class Result : uint8_t { None, Won, Lost };
struct Snapshot {
  uint32_t power = 0;
  uint16_t enemy = 0;
  uint8_t skulls = 0, die = 0;
  constexpr Snapshot(uint32_t p=0,uint16_t e=0,uint8_t s=0,uint8_t d=0)
    : power(p), enemy(e), skulls(s), die(d) {}
  bool empty() const { return !power && !enemy && !skulls && !die; }
  bool won() const { return uint64_t(power) + die >= enemy; }
};
struct State {
  Phase phase = Phase::Idle;
  Result result = Result::None;
  Snapshot fight{};
  uint32_t remaining = 0;
};
inline uint16_t enemyPower(unsigned skulls) {
  return skulls == 1 ? 55 : skulls == 2 ? 85 : skulls == 3 ? 120 : 0;
}
inline uint32_t fightSeconds(unsigned skulls) { return enemyPower(skulls) ? 120u * skulls : 0; }
constexpr uint32_t recoverySeconds = 240;
inline bool valid(const State &s) {
  const auto &f = s.fight;
  bool snapshot = f.power && enemyPower(f.skulls) && f.enemy == enemyPower(f.skulls) &&
                  f.die >= 1 && f.die <= 6;
  if (s.phase == Phase::Idle)
    return !s.remaining && ((s.result == Result::None && f.empty()) ||
      (snapshot && ((s.result == Result::Won && f.won()) || (s.result == Result::Lost && !f.won()))));
  if (!snapshot || !s.remaining) return false;
  if (s.phase == Phase::Fighting)
    return s.result == Result::None && s.remaining <= fightSeconds(f.skulls);
  if (s.phase == Phase::Recovering)
    return s.result == Result::Lost && !f.won() && s.remaining <= recoverySeconds;
  return false;
}
inline bool start(State &s, const uint16_t (&power)[4], uint8_t availableMask,
                  unsigned skulls, unsigned die) {
  if (!valid(s) || s.phase != Phase::Idle || availableMask != 0x0f ||
      !enemyPower(skulls) || die < 1 || die > 6) return false;
  uint32_t total = 0;
  for (auto p : power) {
    if (!p) return false;
    total += p;
  }
  State next;
  next.phase = Phase::Fighting;
  next.fight = {total, enemyPower(skulls), uint8_t(skulls), uint8_t(die)};
  next.remaining = fightSeconds(skulls);
  s = next;
  return true;
}
struct Award {
  // Quarter-practice units per warband. Zero means no reward transition.
  uint8_t quarters = 0;
};
inline Award advance(State &s, uint64_t elapsed) {
  Award award;
  if (!valid(s) || s.phase == Phase::Idle) return award;
  if (elapsed < s.remaining) {
    s.remaining -= uint32_t(elapsed);
    return award;
  }
  elapsed -= s.remaining;
  if (s.phase == Phase::Fighting) {
    bool won = s.fight.won();
    s.result = won ? Result::Won : Result::Lost;
    award.quarters = won ? uint8_t(4 * s.fight.skulls) : 1;
    if (!won) {
      s.phase = Phase::Recovering;
      s.remaining = recoverySeconds;
      if (elapsed < s.remaining) {
        s.remaining -= uint32_t(elapsed);
        return award;
      }
    }
  }
  s.phase = Phase::Idle;
  s.remaining = 0;
  return award;
}
} // namespace tribal_combat
