#pragma once
#include <stdint.h>

// The dungeon card renders each source pixel twice horizontally and vertically.
// Preserve opaque leader/boss pixels while compositing the scout layer.
struct CombatForeground {
  uint8_t bits[20]{};

  void protect(int x) {
    bits[x / 8] |= uint8_t(1u << (x % 8));
  }

  void restore(uint16_t *line, const uint16_t *source) const {
    for (int byte = 0; byte < 20; ++byte) {
      const uint8_t mask = bits[byte];
      if (!mask) continue;
      for (int bit = 0; bit < 8; ++bit) {
        if (mask & (1u << bit)) {
          const int x = byte * 8 + bit;
          line[2*x] = source[2*x];
          line[2*x+1] = source[2*x+1];
        }
      }
    }
  }
};
