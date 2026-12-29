#pragma once
#include <stdint.h>

namespace warbandCombatScene {
// Cosmetic representatives for recruits without individual legacy save slots.
// Coordinates are in the same world space as chiefScene::arena.
struct Group {
  static constexpr unsigned capacity=4;
  unsigned count=0;
  const uint16_t *frame=nullptr; // Existing 36x38 class frame.

  unsigned visible() const { return count<capacity ? count : capacity; }
  void paint(uint16_t *row,int y,int tick) const {
    if (!row || !frame) return;
    for (unsigned i=0;i<visible();++i) {
      const int phase=(tick+int(i)*7)%20;
      const int stride=phase<10 ? phase : 20-phase;
      const int center=26+int(i%2)*55+stride*2;
      const int feet=102+int(i/2)*43+int(i%2)*8;
      const int height=32+int(i/2)*4;
      const int sy=y-(feet-height);
      if (sy<0 || sy>=height) continue;
      const int width=36*height/38;
      for (int x=0;x<width;++x) {
        const int dx=center-width/2+x;
        if (unsigned(dx)>=320) continue;
        const int sx=x*36/width;
        const uint16_t color=frame[(sy*38/height)*36+(phase>=10 ? 35-sx : sx)];
        if (color!=0xf81f) row[dx]=color;
      }
    }
  }
};
} // namespace warbandCombatScene
