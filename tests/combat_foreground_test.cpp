#include <cassert>
#include <cstdint>
#include "combat_foreground.h"

int main() {
  uint16_t first[320], second[320], original[320];
  for (int i = 0; i < 320; ++i) original[i] = first[i] = second[i] = uint16_t(i + 1);
  CombatForeground mask;
  mask.protect(0);
  mask.protect(7);
  mask.protect(8);
  mask.protect(159);
  // Each untouched scanline preserves the protected pixels for the other.
  // Followers and effects may cover both lines during composition.
  for (int i = 0; i < 320; ++i) first[i] = 0x1234;
  mask.restore(first, second);
  for (int i = 0; i < 320; ++i) second[i] = 0x1234;
  mask.restore(second, first);
  for (int x = 0; x < 160; ++x) {
    bool protectedPixel = x == 0 || x == 7 || x == 8 || x == 159;
    for (int i = 2*x; i < 2*x+2; ++i) {
      assert(first[i] == (protectedPixel ? original[i] : 0x1234));
      assert(second[i] == first[i]);
    }
  }
  CombatForeground empty;
  empty.restore(first, original);
  assert(first[2] == 0x1234);
  return 0;
}
