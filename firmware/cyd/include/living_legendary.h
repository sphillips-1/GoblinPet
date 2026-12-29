#pragma once
#include <stdint.h>

namespace living_legendary {
// IDs are save/content identifiers. Never renumber or reuse them. Trophy IDs
// are independent of encounter IDs and of the bit positions used in records.
enum class EnemyId : uint16_t {
  None = 0, Raiders = 0x0101, Beast = 0x0102, Marauders = 0x0103,
  AshWyrm = 0x0201, IronColossus = 0x0202, MoonStag = 0x0203
};
enum class TrophyId : uint16_t {
  None = 0, AshScale = 0x0301, IronCrest = 0x0302, MoonAntler = 0x0303
};

struct Legend {
  EnemyId enemy;
  TrophyId trophy;
  uint16_t power;
  uint8_t bit;
};

// Catalog positions and record bits are permanent. Append new entries only.
inline const Legend &catalog(unsigned index) {
  static const Legend entries[3] = {
    {EnemyId::AshWyrm, TrophyId::AshScale, 110, 1},
    {EnemyId::IronColossus, TrophyId::IronCrest, 145, 2},
    {EnemyId::MoonStag, TrophyId::MoonAntler, 175, 4}
  };
  return entries[index]; // Precondition: index < legendCount.
}
constexpr unsigned legendCount = 3;
constexpr uint8_t allLegends = 7;
inline const Legend *find(EnemyId id) {
  for (unsigned i=0; i<legendCount; ++i)
    if (catalog(i).enemy == id) return &catalog(i);
  return nullptr;
}
// Enemy strength is a catalog constant, independent of tribe power.
inline uint16_t fixedPower(EnemyId id) {
  switch (id) {
    case EnemyId::Raiders: return 55;
    case EnemyId::Beast: return 70;
    case EnemyId::Marauders: return 90;
    default: break;
  }
  const Legend *entry = find(id);
  return entry ? entry->power : 0;
}

// Persist unlocked and wins with the encounter result in the caller's atomic
// transaction. A trophy is owned exactly when its corresponding wins > 0.
struct Records {
  uint32_t wins[legendCount]{};
  uint8_t unlocked = 0;
};
inline bool valid(const Records &r) {
  if (r.unlocked & ~allLegends) return false;
  for (unsigned i=0; i<legendCount; ++i)
    if (r.wins[i] && !(r.unlocked & catalog(i).bit)) return false;
  return true;
}
struct Accomplishments {
  uint32_t interceptions, defenses, tribalWins;
  constexpr Accomplishments(uint32_t i=0, uint32_t d=0, uint32_t t=0)
    : interceptions(i), defenses(d), tribalWins(t) {}
};
// Unlocks are permanent even if a caller later supplies smaller counters.
inline bool unlock(Records &r, const Accomplishments &a) {
  if (!valid(r)) return false;
  uint8_t mask = r.unlocked;
  if (a.interceptions >= 3) mask |= 1;
  if (a.defenses >= 3) mask |= 2;
  if (a.tribalWins >= 3) mask |= 4;
  r.unlocked = mask;
  return true;
}
// The caller supplies independent random values. A 1-in-12 gate applies only
// when a legend is unlocked; choice selects uniformly among unlocked entries.
inline EnemyId select(const Records &r, uint32_t rarityRoll, uint32_t choiceRoll) {
  if (!valid(r) || rarityRoll % 12 || !r.unlocked) return EnemyId::None;
  unsigned count = 0;
  for (unsigned i=0; i<legendCount; ++i) if (r.unlocked & catalog(i).bit) ++count;
  unsigned choice = choiceRoll % count;
  for (unsigned i=0; i<legendCount; ++i) {
    const Legend &entry = catalog(i);
    if ((r.unlocked & entry.bit) && !choice--) return entry.enemy;
  }
  return EnemyId::None;
}
// Call once on the durable transition to victory. Repeat victories increment
// the same record and retain the same trophy ID. Returns the unique trophy ID.
inline TrophyId recordVictory(Records &r, EnemyId id) {
  const Legend *entry = find(id);
  if (!valid(r) || !entry || !(r.unlocked & entry->bit)) return TrophyId::None;
  unsigned index = 0;
  while (index < legendCount && catalog(index).enemy != id) ++index;
  if (index == legendCount) return TrophyId::None;
  if (r.wins[index] != UINT32_MAX) ++r.wins[index];
  return entry->trophy;
}
inline uint8_t trophies(const Records &r) {
  if (!valid(r)) return 0;
  uint8_t mask = 0;
  for (unsigned i=0; i<legendCount; ++i) if (r.wins[i]) mask |= catalog(i).bit;
  return mask;
}
inline bool owns(const Records &r, TrophyId id) {
  if (id == TrophyId::None) return false;
  for (unsigned i=0; i<legendCount; ++i)
    if (catalog(i).trophy == id) return (trophies(r) & catalog(i).bit) != 0;
  return false;
}
} // namespace living_legendary
