#pragma once
#include <stdint.h>
#include "inner_circle_archetypes.h"

namespace inner_circle {
constexpr uint8_t vacant = 255;
constexpr uint64_t appointmentPractice = 25;

// Position 0 is the existing chief. Positions 1–3 refer to stable, zero-based
// catalog slots. A vacant position has no archetype.
struct Roster {
  Archetype roles[4] = {};
  uint8_t followers[3] = {vacant, vacant, vacant};

  bool pristine() const {
    for (auto role : roles) if (role != Archetype::Unchosen) return false;
    for (auto slot : followers) if (slot != vacant) return false;
    return true;
  }

  bool valid() const {
    if (roles[0] != Archetype::Unchosen && !validArchetype(roles[0])) return false;
    for (unsigned i = 1; i < 4; ++i) {
      uint8_t slot = followers[i - 1];
      if (slot == vacant) {
        if (roles[i] != Archetype::Unchosen) return false;
        continue;
      }
      if (slot >= 65 || roles[0] == Archetype::Unchosen || !validArchetype(roles[i])) return false;
      for (unsigned j = 0; j < i; ++j) {
        if (roles[j] == roles[i] || (j && followers[j - 1] == slot)) return false;
      }
    }
    return true;
  }
};
} // namespace inner_circle
