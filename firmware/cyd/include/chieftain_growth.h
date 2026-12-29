#pragma once
#include <stdint.h>

namespace chieftain {
// Practice is earned indefinitely, limited only by the representation.
inline uint64_t sumPractice(uint64_t a, uint64_t b) {
  return b > UINT64_MAX - a ? UINT64_MAX : a + b;
}

// Each completed session improves the relevant training speed automatically.
// The curve approaches (but never exceeds) a fixed discount. Use integral
// basis points and avoid overflow even for a saturated lifetime count.
inline uint32_t discount(uint64_t practice, uint32_t limit) {
  constexpr uint32_t half = 10;
  if (practice > uint64_t(limit) * half) return limit - 1;
  return uint32_t(uint64_t(limit) * practice / (practice + half));
}
inline uint32_t practiceDuration(uint32_t base, uint64_t leader,
                                 uint64_t followers = 0) {
  const uint32_t reduction = discount(leader, 2000) + discount(followers, 1500);
  const uint32_t seconds = uint32_t(uint64_t(base) * (10000 - reduction) / 10000);
  return seconds ? seconds : 1;
}

struct Growth {
  uint8_t stars, tier; // bronze, silver, gold, platinum, legendary
  unsigned progress;  // to the next earned milestone, even after legendary
};
inline Growth growth(uint64_t practice) {
  // Milestones at 1, 4, 9, 16... sessions: steadily more practice per star.
  // Binary search avoids both an expensive linear scan and overflowing a square.
  uint64_t low = 0, high = UINT32_MAX;
  while (low < high) {
    uint64_t mid = low + (high - low + 1) / 2;
    if (mid * mid <= practice) low = mid;
    else high = mid - 1;
  }
  const uint64_t previous = low * low;
  const uint64_t next = low == UINT32_MAX ? UINT64_MAX : (low + 1) * (low + 1);
  return {uint8_t(low >= 25 ? 5 : low ? (low - 1) % 5 + 1 : 0),
          uint8_t(low >= 25 ? 4 : low ? (low - 1) / 5 : 0),
          unsigned((practice - previous) * 100 / (next - previous))};
}
} // namespace chieftain
