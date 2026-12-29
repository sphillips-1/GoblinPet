#pragma once
#include <stdint.h>

namespace chieftain {
// Cosmetic milestones are derived exclusively from durable whole earned
// practice-equivalents. No separate inventory, RNG, cap or saved tier.
enum class Equipment : uint8_t { Original, Bronze, Iron, Crown, Gold };
constexpr Equipment equipment(uint64_t practice) {
  return practice >= 25 ? Equipment::Gold : practice >= 9 ? Equipment::Crown :
         practice >= 4 ? Equipment::Iron : practice >= 1 ? Equipment::Bronze :
         Equipment::Original;
}
inline const char *equipmentName(Equipment tier) {
  switch (tier) {
    case Equipment::Bronze: return "BRONZE GEAR";
    case Equipment::Iron: return "IRON ARMOR";
    case Equipment::Crown: return "CHIEF CROWN";
    case Equipment::Gold: return "GOLD REGALIA";
    default: return "CAMP GEAR";
  }
}
} // namespace chieftain
