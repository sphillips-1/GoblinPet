#pragma once
#include "chieftain_growth.h"

namespace chieftain {
enum class CombatResult : uint8_t { None, DuelWon, DuelLost, WarWon, WarLost };
constexpr bool skullChoice(unsigned skulls) { return skulls >= 1 && skulls <= 3; }
constexpr uint32_t fightSeconds(bool group, unsigned skulls) {
  return (group ? 90u : 60u) * skulls;
}
constexpr uint32_t recoverySeconds(bool group) { return group ? 180u : 120u; }
constexpr uint16_t fixedEnemy(bool group, unsigned skulls) {
  return group ? (skulls == 1 ? 18 : skulls == 2 ? 30 : 42)
               : (skulls == 1 ? 12 : skulls == 2 ? 17 : 23);
}
// Base chief strength plus automatic diminishing returns from all earned
// activities. Group strength adds present followers and their own practice.
// Enemy strength never scales with roster size or player progression.
inline uint16_t playerPower(uint64_t chief, uint64_t cohort, unsigned followers) {
  return uint16_t(10 + discount(chief, 1200) / 100 +
    (followers ? 20u * followers / (followers + 8) + discount(cohort, 1200) / 100 : 0));
}
struct Combat {
  uint16_t player = 0, enemy = 0;
  uint8_t skulls = 0, die = 0;
  constexpr Combat(uint16_t p=0, uint16_t e=0, uint8_t s=0, uint8_t d=0)
    : player(p),enemy(e),skulls(s),die(d) {}
  bool empty() const { return !player && !enemy && !skulls && !die; }
  bool valid() const {
    return player && enemy && skullChoice(skulls) && die >= 1 && die <= 6;
  }
  constexpr bool won() const { return unsigned(player) + die >= enemy; }
};
inline Combat rollCombat(bool group, unsigned skulls, uint8_t die, uint64_t chief,
                         uint64_t cohort, unsigned followers) {
  return {playerPower(chief, cohort, group ? followers : 0), fixedEnemy(group, skulls),
          uint8_t(skulls), die};
}
// Four combat credits equal one practice-equivalent. Defeat grants a small
// credit; harder victories grant more. Counts saturate, never wrap.
constexpr uint64_t combatReward(const Combat &c) { return c.won() ? 4u * c.skulls : 1u; }
inline uint64_t combatPractice(uint64_t duel, uint64_t war) {
  return sumPractice(sumPractice(duel / 4, war / 4), (duel % 4 + war % 4) / 4);
}
struct Health { unsigned player, enemy; };
// Presentation only: interpolate from full pools to the persisted outcome.
// Actual enemy score is fixed; no extra gameplay RNG or damage transactions.
inline Health health(const Combat &c, unsigned percent) {
  if (percent > 100) percent = 100;
  const unsigned total = unsigned(c.player) + c.die;
  const bool win = c.won();
  const unsigned margin = win ? total - c.enemy : c.enemy - total;
  const unsigned survivor = 20 + (margin > 15 ? 15 : margin) * 3;
  const unsigned healthy = 100 - percent * (100 - survivor) / 100;
  return win ? Health{healthy, 100 - percent} : Health{100 - percent, healthy};
}
} // namespace chieftain
