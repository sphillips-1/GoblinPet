#pragma once
#include "local_tribe.h"

namespace dungeonParty {
struct Formation {
  struct Scout { uint8_t id, slot, x, feet; };
  Scout scouts[tribe::slots];
  int count = 0, width = 0;
  bool entering = false;
  bool spacedCombat = false;
  Scout poses[tribe::slots]{};
  int order[tribe::slots]{};
  uint32_t motionTick = 0;

  int visibleCount() const {
    return spacedCombat && count > 8 ? 8 : count;
  }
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
      scouts[count] = {id, uint8_t(i+1), uint8_t(8+seed%116), uint8_t(65+seed%91)};
      ++count;
    }
  }

  void draw(uint16_t *row, int y, int tick, bool battle, bool returning) const;
  void strikes(uint16_t *row, int y, uint32_t ms, int target) const;
};
void prepare(Formation &party);
}
