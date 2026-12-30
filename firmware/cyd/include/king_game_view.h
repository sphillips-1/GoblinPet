#pragma once

// The 320 x 240 game fits inside the circular 240 x 240 logical viewport.
// The rectangle's corners lie on the circle, so touch targets remain visible.
namespace kingGameView {
constexpr int x = 24, y = 48, width = 192, height = 144;
constexpr int gameWidth = 320, gameHeight = 240;
inline int index(int u, int v) {
  if (u < x || u >= x + width || v < y || v >= y + height) return -1;
  return ((v - y) * gameHeight / height) * gameWidth +
         (u - x) * gameWidth / width;
}
}
