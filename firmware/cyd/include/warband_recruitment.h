#pragma once
#include <stdint.h>

namespace warband {
// The nth recruit costs 5*n more lifetime credit than the previous recruit.
inline unsigned recruitment(uint64_t earned) {
#ifdef KING_GAME_146
  // King grows through completed rescues. Practice never creates followers.
  (void)earned;
  return 0;
#else
  uint64_t low=0, high=UINT32_MAX;
  while (low<high) {
    uint64_t mid=low+(high-low+1)/2;
    if (mid*(mid+1)/2<=earned/5) low=mid;
    else high=mid-1;
  }
  return unsigned(low);
#endif
}
}
