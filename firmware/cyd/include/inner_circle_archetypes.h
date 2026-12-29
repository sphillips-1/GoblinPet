#pragma once
#include <stdint.h>

namespace inner_circle {
// These values are stable identifiers in the Inner Circle save format.
enum class Archetype : uint8_t {
  Unchosen = 0, Melee = 1, Ranged = 2, Stealth = 3, Magic = 4
};

inline bool validArchetype(Archetype value) {
  return value == Archetype::Melee || value == Archetype::Ranged ||
         value == Archetype::Stealth || value == Archetype::Magic;
}

// Only an explicit confirmation can turn an unchosen role into a permanent
// one. The caller must durably commit the resulting state before displaying it.
inline bool confirmArchetype(Archetype &current, Archetype requested, bool confirmed) {
  if (!confirmed || current != Archetype::Unchosen || !validArchetype(requested))
    return false;
  current = requested;
  return true;
}

// The four leaders cover the four roles. Followers may share a role.
// Reject a malformed existing roster as well as a duplicate requested role.
inline bool confirmLeaderArchetype(Archetype (&leaders)[4], unsigned position,
                                   Archetype requested, bool confirmed) {
  if (position >= 4 || !confirmed || !validArchetype(requested)) return false;
  unsigned used = 0;
  for (Archetype leader : leaders) {
    if (leader == Archetype::Unchosen) continue;
    if (!validArchetype(leader)) return false;
    const unsigned bit = 1u << unsigned(leader);
    if (used & bit) return false;
    used |= bit;
  }
  if (used & (1u << unsigned(requested))) return false;
  return confirmArchetype(leaders[position], requested, confirmed);
}
} // namespace inner_circle
