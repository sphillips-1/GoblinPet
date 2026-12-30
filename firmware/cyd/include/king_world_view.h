#pragma once
#include "king_game_view.h"

namespace kingWorldView {
// Native 412-pixel coordinates shared by drawing and touch.
constexpr kingGameView::NativeRect actions[] = {
  {218,136,132,44}, {218,192,132,44}, {136,302,140,44}
};
inline int actionAt(int x,int y) {
  for (int i=0;i<3;++i) if (actions[i].contains(x,y)) return i;
  return -1;
}
}
