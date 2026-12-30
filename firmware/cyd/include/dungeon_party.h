#pragma once
#include "local_tribe.h"

namespace dungeonParty {
// Visual roles inferred from the existing scout class IDs. These do not
// change saved classes or gameplay outcomes.
enum class CombatRole { Melee, Ranged, Caster, Stealth };
constexpr CombatRole combatRole(uint8_t id) {
  return id == 43 ? CombatRole::Stealth :
         id == 40 || id == 47 ? CombatRole::Ranged :
         id == 45 || id == 48 || id == 56 ? CombatRole::Caster : CombatRole::Melee;
}
struct Formation {
  static constexpr int combatLimit = 24;
  struct Scout { uint8_t id, slot; uint16_t x; uint8_t feet; };
  Scout scouts[tribe::slots];
  int count = 0, width = 0;
  bool entering = false;
  bool spacedCombat = false;
  Scout poses[tribe::slots]{};
  int order[tribe::slots]{};
  uint8_t combatScouts[combatLimit]{};
  uint32_t motionTick = 0;

  int visibleCount() const {
    return spacedCombat && count > combatLimit ? combatLimit : count;
  }
  int visibleScout(int index) const { return spacedCombat ? combatScouts[index] : index; }
  void advance(bool battle, int target);

  void prepare(const tribe::Save &save) {
    count = 0;
    const int size = save.party() - 1;
    if (!size) return;
    // 36x38 scout walk canvas, scaled toward 75% / 65% of the
    // leader's 64-pixel render canvas. Keep scale across all phases.
    width = size > 24 ? 40 : 46;
    for (int i = 0; i < tribe::slots; ++i) {
      const auto id = save.scouts[i];
      if (!id || (id & tribe::lost)) continue;
      const int seed = (i+1)*37;
      scouts[count] = {uint8_t(tribe::artClass(id)), uint8_t(i+1), uint8_t(8+seed%116), uint8_t(65+seed%91)};
      if (count < combatLimit) combatScouts[count] = uint8_t(count);
      ++count;
    }
    // Give every present role a place in the visible swarm when possible.
    // Keep the full scout array in save order for travel and rescue.
    if (count > combatLimit) {
      int roles[4]{};
      for (int i=0; i<combatLimit; ++i)
        ++roles[int(combatRole(scouts[combatScouts[i]].id))];
      for (int i=combatLimit; i<count; ++i) {
        int role=int(combatRole(scouts[i].id));
        if (roles[role]) continue;
        for (int j=combatLimit-1; j>=0; --j) {
          int replaced=int(combatRole(scouts[combatScouts[j]].id));
          if (roles[replaced] <= 1) continue;
          --roles[replaced];
          ++roles[role];
          combatScouts[j]=uint8_t(i);
          break;
        }
      }
    }
  }

  void draw(uint16_t *row, int y, int tick, bool battle, bool returning) const;
  void strikes(uint16_t *row, int y, uint32_t ms, int target) const;
};
void prepare(Formation &party);
}
