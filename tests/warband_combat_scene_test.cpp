#include "warband_combat_scene.h"
#include <assert.h>
#include <algorithm>

int main() {
  uint16_t sprite[36*38], guarded[322];
  std::fill_n(sprite,36*38,0x1234);
  std::fill_n(guarded,322,0);
  guarded[0]=0xabcd; guarded[321]=0xdcba;
  warbandCombatScene::Group group;
  assert(group.visible()==0);
  group.count=1000000;
  assert(group.visible()==4);
  group.paint(guarded+1,90,0); // Missing art is safe.
  assert(guarded[1]==0);
  group.frame=sprite;
  for (int y=-5;y<180;++y) {
    std::fill_n(guarded+1,320,0);
    group.paint(guarded+1,y,7);
    assert(guarded[0]==0xabcd && guarded[321]==0xdcba);
    if (y==90) assert(std::find(guarded+1,guarded+321,0x1234)!=guarded+321);
  }
  std::fill_n(sprite,36*38,0xf81f);
  std::fill_n(guarded+1,320,0);
  group.paint(guarded+1,90,3);
  assert(std::find(guarded+1,guarded+321,0x1234)==guarded+321);
}
